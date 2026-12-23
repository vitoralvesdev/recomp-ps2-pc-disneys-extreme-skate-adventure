# Comparação com o projeto em Rust `FrosttysBots/Disney-Extreme-Skaters-Recomp`

Análise de 08/12/2026, feita pela API do GitHub (README, árvore de arquivos e `docs/formats.md`), sem clonar nem
executar nada. Repositório: <https://github.com/FrosttysBots/Disney-Extreme-Skaters-Recomp>, criado em 05/10/2026,
último push em 09/11/2026.

## O que o projeto é

- **Não é uma recompilação, nem é de PS2.** É uma reimplementação do zero em Rust (~2,2 MB de código, mais shaders WGSL)
  feita a partir da versão de **GameCube** (`GEXE52`, `main.dol` em PowerPC). O jogo roda em código novo: renderizador
  próprio em wgpu, física portada à mão das funções do `main.dol`, VM própria dos scripts QB, leitores próprios dos
  formatos `.ngc`.
- Não tem nada de EE, VU0/VU1, VIF, GIF, GS, DMAC nem IOP. Não há código que encaixe no nosso runtime.
- **Sem licença declarada** (a API devolve `license: null`). Sem licença, o código é de todos os direitos reservados:
  não copiamos código nem shaders. Fatos sobre o jogo (formatos, constantes, nomes) e ideias podem ser usados,
  reimplementados por nós.
- Os gráficos avançados (céu, nuvens, chuva, neve, água) foram portados do `bevy_atmos`, este sim com licença MIT ou
  Apache-2.0. Se algum dia algo disso for útil, o caminho é a fonte original, não o projeto em Rust.

## Por que os gráficos dele não servem para nós

O renderizador dele desenha os modelos do disco direto: sabe o que é céu, água, chão e personagem, e por isso consegue
trocar o céu, refletir a água e molhar o chão. O nosso desenha o fluxo de primitivas que o jogo manda ao GS (triângulos
já transformados pelo VU1, com textura e blend), sem saber o que cada triângulo é. Céu físico, nuvens volumétricas,
clima e água exigiriam reconhecer cada material no fluxo do GS e substituí-lo: trabalho grande, frágil, sem relação com o
gargalo de FPS. Na prática, nada do renderizador dele se aplica.

Exceções que cabem no nosso `Present` (código nosso, matemática simples, sem copiar nada):

- **Ajuste de cor** (exposição, temperatura, tom, contraste, saturação), aplicado no shader que compõe o quadro.
- **Proporção de tela 4:3 a 32:9 com barras:** a parte de barras e escala da janela é só apresentação. A tela larga de
  verdade (campo de visão maior) exige alterar a matriz de projeção no código do EE do PS2, como os patches de
  widescreen do PCSX2, e não vem desse projeto.

## O que vale aproveitar (engenharia do jogo)

O motor é o mesmo nas duas versões (Neversoft/THPS4, "Skate4"): os scripts QB, os nomes dos comandos e as constantes de
física são da lógica do jogo, não do hardware. Conferido no nosso disco: o ELF `SLUS_206.07` traz `NodeArray`,
`Obj_FollowPathLinked` e 62 ocorrências de `SetFogColor`, e os dados estão em `SKATE4.WAD`/`SKATE4.HED`, que o port já lê
(`src/host/disc_overlay.cpp`, `native/asset_converter.cpp`).

| Item | O que o documento dele diz | Uso no nosso port | Valor |
| --- | --- | --- | --- |
| **Formato QB** | Tokens de 1 byte; números little-endian; nomes como CRC-32 do nome em minúsculas sem a inversão final; tabela de símbolos no fim de cada arquivo com os nomes originais (41.018 no disco de GC). | Decompilador de QB próprio (Python em `scripts/`) para ler os scripts do Pizza Planet, dos goals e dos objetos ligáveis, e para depurar missões e falas. | Alto |
| **Checksum → nome** | A mesma função de checksum resolve todos os nomes. | Achar no ELF a tabela que registra os comandos de script (ponteiro de função + checksum ou nome) e nomear essas funções em massa no Ghidra. | Alto |
| **Física pelos nomes das constantes** | `PHYSICS.q` tem ~200 constantes; o motor lê cada uma pelo nome ou checksum, e isso leva direto às funções de física. `docs/physics-notes.md` lista as funções lidas. | Mesmo método no ELF do PS2 (string → XREF → função) para mapear física e colisão, que já deram defeito (`cvt.w.s`). Os endereços dele são do `main.dol` e **não** valem para o ELF. | Médio |
| **Objetos e `NodeArray`** | Classes `LevelGeometry`, `LevelObject`, `GameObject`, `Vehicle`, `Pedestrian`; flag `CreatedAtStart`; objetos com `TriggerScript`. | Entender o que "ligar os brinquedos" do Pizza Planet cria (objetos, scripts, partículas) e quanto desenho e VU1 isso acrescenta: dado para o perfil de FPS. | Médio |
| **Vértices com cor animada** | Só três fases usam; no Pizza Planet, as telas dos fliperamas piscam três vezes por segundo. | Explica textura/cor mudando por quadro no Pizza Planet; conferir se isso gera reenvio de textura ou CLUT no GS. | Baixo, mas pontual |
| **Bug do exportador `0x20 → 0x00`** | Contagens de 32 gravadas como 0 nos arquivos de GC. | Só interessa se escrevermos leitores de formato do PS2; conferir se os arquivos do PS2 têm o mesmo defeito antes de assumir. | Baixo |
| **LZSS e arquivos `.prg`** | Descompressor LZSS e formato PRG. | Já temos o LZSS nativo (`0x270f58`); nada a ganhar. | Nenhum |

## O que é lixo para nós

- Leitura de disco de GameCube (`gc_disc`), texturas GX/CMPR, modelos `.ngc`, áudio DSP/DTK: formatos de outra
  plataforma.
- O renderizador wgpu, o pós-processamento e o porte do `bevy_atmos`: dependem de conhecer a cena, o que o nosso
  backend do GS não sabe.
- A física, os truques, a pontuação e a VM de QB reescritos em Rust: nós rodamos o código original do jogo; uma
  reimplementação só serviria de referência de leitura.
- O launcher: já temos o nosso, com instalação, atualização e verificação.
- As observações sobre fog e piscar de olhos são do executável de GameCube (`SetFogColor` "STUBBED",
  `replace_texture` stub); o PS2 usa o próprio código e o FOG do GS, então elas não se aplicam.

## Próximos passos sugeridos

1. Decompilador de QB próprio, a partir do formato descrito, rodado sobre os scripts do `SKATE4.WAD`.
2. Script Ghidra que acha a tabela de comandos de script no ELF e nomeia as funções.
3. Com os dois, ler o script de ligar os brinquedos do Pizza Planet e medir o que ele acrescenta ao quadro.

## O que **não** foi verificado

- Nenhum arquivo do projeto foi baixado ou executado; os shaders e o código Rust não foram lidos linha a linha, só a
  documentação e a lista de arquivos.
- Não foi conferido se os QB do PS2 têm exatamente o mesmo formato de token e checksum que os do GameCube; a mesma
  família de motor sugere que sim, e o mod de idiomas já mexe com QB no PS2.
- A tabela de comandos de script no ELF não foi localizada ainda.
