# Tradução — como o jogo guarda e carrega os textos

A tradução começou como mod e desde 10/12/2026 faz parte do port (pasta `languages/`).

Levantamento de 07/12/2026 sobre o ELF `SLUS_206.07` (NTSC-U, inglês) e os arquivos extraídos da
ISO. Endereços são do ELF (segmento único: arquivo `0x1000` → `0x100000`, ou seja,
`va = offset + 0xFF000`). Decompilação feita no projeto Ghidra `analysis/DisneySkate` em modo
`-readOnly` (Ghidra 12.1.4 headless, linguagem `r5900:LE:32:default`). Nomes como `LoadPre` são
apelidos dados aqui para facilitar a leitura; no Ghidra as funções continuam `FUN_xxxxxxxx`.

## 1. Onde ficam os textos

- **Não estão no ELF.** As strings de interface (menus, metas, dicas, mensagens) ficam dentro dos
  scripts QB compilados do motor Neversoft (o mesmo de THPS4).
- Os scripts globais vêm do pacote `\pre\qb.pre` dentro de `SKATE4.WAD`
  (entrada do `SKATE4.HED`: offset `0x4DF2000`, 974.728 bytes; a próxima entrada,
  `\pre\skaterparts.pre`, começa em `0x4EE0000`, então sobram só 120 bytes no lugar original).
- `qb.pre` contém 188 arquivos `scripts\*.qb` (lista em `\Scripts\qdir.txt`, também no WAD),
  2.208.941 bytes descomprimidos.
- As fases têm QB próprios dentro do `.pre` de cada nível (`Levels\<fase>\<fase>_scripts.qb`,
  `Levels\<fase>\<fase>.qb`) com algumas strings de metas e objetos. Ficam para uma etapa
  posterior; o mecanismo descrito abaixo é o mesmo.

### Formato `HED` / `WAD`

`SKATE4.HED`: sequência de `u32 offset, u32 size, char name[]` com o nome terminado em NUL e
alinhado a 4 bytes; termina com `offset = 0xFFFFFFFF`. 123 entradas. Os offsets no WAD são
múltiplos de 2048 (setor de CD).

### Formato `PRE`

Cabeçalho `u32 tamanho_total, u16 versão (=2), u16 0xABCD, u32 quantidade`; depois, para cada
arquivo: `u32 tamanho_descomprimido, u32 tamanho_comprimido (0 = sem compressão), u32 tamanho_do_nome,
char nome[tamanho_do_nome]`, dados, alinhado a 4. A compressão é LZSS clássico (janela 4096,
comprimento 3..18, início do anel em `4096-18`, bit de flag 1 = literal). Validado offline:
os 188 arquivos de `qb.pre` descomprimem para os tamanhos declarados.

`LoadPre` (`FUN_00270030`) aceita entradas não comprimidas: quando `tamanho_comprimido == 0`
ele copia os bytes direto (ramo `puVar16[1] == 0` da decompilação).

### Formato do texto no QB

Cada string é o token `0x1B`, seguido de `u32 tamanho` (incluindo o NUL) e os bytes. O token
`0x1C` é a string local (nomes internos). Codificação de 8 bits **Latin-1/Windows-1252** — as
fontes usam o próprio código do byte como chave do glifo (ex.: `0x9C` = `œ`).

Tokenizador escrito para este levantamento percorreu os 188 arquivos de ponta a ponta sem
sobra; tamanhos de payload por token: `0x02` linha `u32`, `0x16` nome (checksum `u32`), `0x17`
inteiro, `0x1A` float, `0x1E` vetor (3 floats), `0x1F` par (2 floats), `0x2B` tabela de nomes
(`u32` + string), `0x2E` salto relativo `u32`, `0x2F`/`0x37`/`0x40`/`0x41` `Random` com
`u32 n` + `n` offsets `u32`; o resto não tem payload.

- 12.710 strings (`0x1B`), 5.852 distintas. As que mais pesam: `allanims.qb` (6.041, nomes de
  animação — não são texto de tela), `disneytricks.qb` (625), `gamemenu.qb` (606),
  `strings.qb` (476).
- **Trocar o tamanho de uma string exige reajustar saltos.** Os offsets de `Random` contam a
  partir do fim do próprio campo, e o `0x2E` a partir do fim do seu operando (conferido em
  `CPF_SCRIPTS.qb`, `0x3B4E`). Um reescritor precisa reconstruir o arquivo recalculando esses
  saltos; não há outros ponteiros absolutos nos QB.

## 2. Quem carrega (evidência no Ghidra)

| Função | Papel | Evidência |
| --- | --- | --- |
| `FUN_0023cb98` | Sequência de boot: `FUN_0026f670` (sistema de arquivos) e depois `FUN_0023c850` (scripts). | único chamador de `FUN_0023c850` |
| `FUN_0026f670` | Inicializa o HED (`FUN_0026dbb0("SKATE4")` → `DAT_00300bc0`) e procura `\SKATE4.WAD;1` com `sceCdSearchFile` (`FUN_002cdfa0` → `FUN_002cdc88`); guarda o LSN do WAD em `DAT_00300bb0`. | decompilação |
| `FUN_0026dbb0` | Lê o HED inteiro com `sceOpen("cdrom0:\SKATE4.HED;1")`/`sceLseek`/`sceRead`/`sceClose` (`FUN_002c61f8`, `FUN_002c6600`, `FUN_002c6838`, `FUN_002c6480`) e monta um índice por checksum de pasta e nome. | decompilação |
| `FUN_0023c850` | Carrega os scripts: `LoadPre((&PTR_s_qb_pre_00300998)[DAT_00300be0])`, lê `scripts\qdir.txt` e compila cada `scripts\<nome>.qb`. | decompilação |
| `FUN_00270030` (`LoadPre`) | Monta `pre\<nome>`, pede o tamanho ao HED (`FUN_0026e3b8`) e lê do WAD (`FUN_0026e460`); se o HED não tiver a entrada, abre como arquivo solto (`FUN_0026f918(..., "rb")`). | decompilação |
| `FUN_0026e460` | Lê do WAD com `sceCdRead(DAT_00300bb0 + offset>>11, size>>11, buffer)` (`FUN_002ce9e0`) e um setor extra para a sobra. O offset precisa ser múltiplo de 2048. | decompilação |

### Idioma: o motor já tem o seletor

- `DAT_00300be0` é o idioma do motor. `FUN_002747a0` dá o nome: 1 Japanese, 2 English,
  3 French, 4 Spanish, 5 German, 6 Italian, 7 Dutch, 8 Portuguese.
- `FUN_00273fd0` (inicialização da configuração) força **2** no disco americano; só muda para 3
  ou 5 se o ELF de boot for `SLES-51721`/`SLES-51722` ou por argumento de linha de comando.
- A tabela em `0x300998` escolhe o pacote de scripts por idioma:
  `0,1,2 → qb.pre`, `3 → qbFRENCH.pre`, `4 → qp.pre`, `5 → qbGERMAN.pre`, `6,7,8 → qb.pre`.
  O disco americano **não tem** `qbFRENCH.pre` nem `qbGERMAN.pre` no HED.
- Os scripts consultam o idioma por funções de script `English`, `French` e `german`
  (`FUN_00230510` faz o caminho inverso, aceitando os checksums `0xD37CFDFF` English,
  `0x508A31A1` French, `0x5DCBBF5E` german). Exemplos em `gamemenu.qb`: `if not English` →
  `bg_x_scale = 1.25..1.3`, `text_scale = (0.8,1)`, menu deslocado; `if French` →
  `bg_x_scale = 1.2` e setas reposicionadas. Ou seja, o layout para textos mais longos já existe.
- Outros leitores de `DAT_00300be0`: `FUN_0023bde0` (escolhe o ELF de reboot `SLES_511.3x`, só
  no caminho de bootstrap) e a impressão de diagnóstico `FUN_002306c0`. Nenhum toca no save
  (`PTR_DAT_00300c08` = `BASLUS-20607` é independente).

## 3. Fontes e acentos

Fontes `.fnt.ps2` nos pacotes `hubpanel.pre`, `lionking.pre`, `tarzan.pre` e `toystory.pre`
(`dialog`, `helper`, `small`, `title`, `timer` e botões). Cabeçalho `u32 tamanho, u32 glifos,
u32 altura, u32 base`, depois `s16 base, u16 código` por glifo e a textura.

As fontes de texto já têm o Latin-1 europeu (versões FR/DE/ES do motor): `é è ê ë à â î ï ô ù û ç
œ ä ö ü ß ¡ ¿`, entre outros. Faltam, nas quatro fontes de texto do HUB:

| Fonte | Faltam |
| --- | --- |
| `dialog` | `ã õ Ã Õ Ç Â Ô Ù Û Î Ï Ë Œ` |
| `small` | `ã õ Ã Õ Ç ú Â Ô Ù Û Î Ï Ë Œ` |
| `helper` | `ã õ Ã Õ Ç á í ú É Í Ó Ú Â Ê Ô À È Ù Û Î Ï Ë Œ` |
| `title` | `ã õ Ã Õ Ç ó ú Í Ú Â Ê Ô À È Ù Û Î Ï Ë Œ ª º` |

Consequência: o francês em minúsculas é coberto; o português precisa de glifos novos para
`ã/õ` (e maiúsculas acentuadas), ou de substituição por letra sem acento até lá.
As fontes de `lionking`/`tarzan`/`toystory` ainda não foram conferidas uma a uma.

## 4. Desenho do texto (árabe, japonês e chinês)

Lido no Ghidra em 10/12/2026 (SLUS_206.07):

| Função | O que faz |
| --- | --- |
| `FUN_0014e678` | Carrega `fonts/%s.fnt.ps2` num `SFont` de `0x1A0` bytes. Textura sempre PSMT8; a VRAM sai de `DAT_0035e514`, a partir do bloco `0x2BC0`, sem checar limite. |
| `FUN_0014ee40` | Mede uma string (`a0` fonte, `a1` texto). |
| `FUN_0014f288` | Desenha um elemento de texto (`a0`; `+0x1C` fonte, `+0x20` texto). |
| `FUN_00166638` | A cada quadro, anexa à lista DMA um REF para o pacote de upload de cada fonte. |
| `FUN_00169540` | Aloca as demais texturas e recusa as permanentes além de `0x2BC0 + DAT_0030d300` (`0xA20` blocos). |

Campos do `SFont`: `+0x00` altura e `+0x04` linha de base (12.4), `+0x08` tabela de glifos (10 bytes:
`u0, v0, u1, v1, base`), `+0x0C` mapa de 256 códigos, `+0x10C` mapa de 32 botões, `+0x12C` pacote
DMA do atlas, `+0x130` tamanho dele (atlas + `0x4C0`; os pixels começam no byte 96).
Códigos no texto: `\bX`, `\mX`, `\sX` (um botão, 3 bytes) e `\cN` (cor).

## 5. O que **não** foi medido

- Nenhuma alteração foi executada no jogo; tudo acima é análise estática e decodificação offline.
- Não se sabe se `FUN_0023c850` roda mais de uma vez por sessão (só há um chamador estático).
- O formato da textura das fontes ainda não foi decodificado.
