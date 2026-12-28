# Mod do CJ — personagem novo na seleção de skatista

Estado em 23/12/2026: **corpo, roleta, vídeo, música e vozes funcionando no jogo** (confirmado pelo usuário); o corpo foi
refeito em 23/12 sobre o modelo "GTA SA - Carl Johnson" (já em pose em T) e **ainda não foi visto no jogo**. O CJ é um
personagem novo (14 perfis, 15 posições na seleção) que joga com o esqueleto, as animações e os truques do Kid e
tem corpo próprio (modelo do GTA San Andreas fornecido pelo usuário, convertido por `mods/disneys-extreme-skate-adventure-cj-skater/ferramentas`).

## Como liga e desliga

- Launcher: página **MODS** da barra lateral, linha "CJ (Carl Johnson)", botões **Ligado**/**Desligado**.
  Vale na hora (sem Salvar) e grava `mods=cj` no `config.ini`; o jogo lê na próxima abertura.
- Runtime: o launcher define `DISNEY_MODS_ATIVOS` (ids separados por vírgula). `src/host/disc_overlay.cpp`
  (`modEnabled("cj")`) liga o mod. Como os idiomas, ele só reconstrói em memória os pacotes servidos no lugar
  do `SKATE4.WAD`; a ISO e os arquivos extraídos não mudam.

## Arquivos do mod (versionados no repositório)

`mods/disneys-extreme-skate-adventure-cj-skater/models/cj/cj.skin.ps2`, `cj.tex.ps2` e `cj.cas.ps2` (a pasta `mods/disneys-extreme-skate-adventure-cj-skater/` entra no repositório com o modelo, a textura, o vídeo, as vozes e a música, por decisão do dono do projeto; modelo, textura e falas vêm do GTA San Andreas, da Rockstar). O instalador e o ZIP do release também levam esses arquivos (lista em `scripts/Package.Common.psm1`). O launcher aponta `DISNEY_MOD_CJ_DIR` para `mods\disneys-extreme-skate-adventure-cj-skater` ao lado do executável. Para gerar:

1. `python -I mods/disneys-extreme-skate-adventure-cj-skater/ferramentas/extrair_boy.py <pasta-extraida> <trabalho>` (pesos de referência do Kid).
2. Extrair o modelo `gta-sa-carl-johnson.rar` em `<trabalho>/../cj2_src/` (pasta `GTA SA - Carl Johnson` com `CarlJohnson-GTASA.obj` e os `.png`; caminho em `BASE` de `cjfit.py`).
3. Dentro de `<trabalho>`: `python -I <repo>/mods/disneys-extreme-skate-adventure-cj-skater/ferramentas/cjbuild.py`; copiar `cjout/cj.*.ps2` para `mods/disneys-extreme-skate-adventure-cj-skater/models/cj/`.

## O que o mod altera (em memória, no runtime)

Scripts QB reescritos (`src/host/disc_overlay.cpp`):

1. `scripts\disneytricks.qb` (`qb.pre`): `master_skater_list` ganha uma cópia do Kid (`display_name = "CJ"`,
   `Name = cj`, `hometown = "Grove Street"`, `default_appearance = appearance_cj`, `is_locked = 0`);
   `appearance_cj` (corpo `CJBody`, prancha própria `CJBoard`) e a entrada `CJBody` → `models/cj/cj.skin` na tabela `body`.
2. `Levels\SkateShop\SkateShop_scripts.qb` (`skateshop.pre`): `skater_select_array` ganha a entrada do CJ
   (ped `TRG_Ped_CJ`, vídeo e música do Woody por enquanto, `Name = cj`). As três contas de ângulo da faixa de
   fotos passam a dividir por `cj_strip_size` (= 14), para as fotos existentes não saírem do lugar.
3. `Levels\SkateShop\SkateShop.qb` (`skateshop.pre`): nó `TRG_Ped_CJ`, cópia do ped do Woody com esqueleto e
   animações do Kid (`animload_kid`) e `profile = appearance_cj`.
4. Os 3 arquivos do corpo entram em `anims_kid.pre` (carregado por `load_pro_skater`) e em `skateshopped.pre`
   (peds do palco).

O mod só é aplicado se tudo acima for aplicável; senão o log diz `[mod-cj] ... nao foi aplicado` e o jogo fica original.

**Prancha própria (28/12/2026):** `models/cj/cjboard.*` vem de `ferramentas/pranchabuild.py`: forma da prancha do Kid, com
lixa e rodas verdes, checksums de textura próprios e, por baixo, a arte de `prancha.png` (fornecida pelo usuário) em 128x256. Ainda não vista em jogo.

Com o mod desligado, o perfil `cj` continua cadastrado com o corpo e a prancha do Kid, fora da seleção, para que um save feito com o CJ não carregue sem personagem ([histórico](historico-tecnico.md#save-com-o-cj-ou-o-dante-e-mod-desligado-28122026)).

## O que falta para o CJ ser o CJ

- **Roleta e foto:** a faixa de fotos ganha um 15º cartão só para o CJ (ver [docs/historico-tecnico.md](historico-tecnico.md#mod-do-cj-tambor-de-fotos-com-15-cartões-22122026)); só validado offline. A foto dele ainda não aparece: o cartão novo repete a foto da menina.
- **Falas (mecanismo pronto, sem áudio):** as vozes do jogo ficam em `STREAMS.WAD` (`pros\<nome>\<nome>_bail01..10`,
  `_trick01..`) e o motor as escolhe em `PlaySkaterStream`. O mod troca a chamada de queda do `GeneralBail`
  (`bails.qb`) pelo script novo `cj_voice_bail`: se o perfil é o CJ toca uma de `cj_bail01`, `cj_bail02`... (metade das
  quedas, como o original), senão chama o original. O `native_audio` registra `mods/disneys-extreme-skate-adventure-cj-skater/vozes/cj_*.wav` como
  vozes. **Coloque em `mods/disneys-extreme-skate-adventure-cj-skater/vozes/` seus próprios arquivos `cj_bail01.wav` ... (WAV PCM 16 bits, mono ou
  estéreo, extraídos do seu GTA San Andreas)**; sem eles o CJ usa as vozes do Kid. Manobras: `cj_trick01`, `cj_trick02`... (airtricks, grindscripts, liptricks, manualtricks; script `cj_voice_trick`, com o mesmo sorteio `chance` do original: 5% das manobras; até 32 quedas e 32 manobras, uma por vez). As falas `cj_bail06`..`18` vêm de um vídeo do YouTube indicado pelo dono do projeto (ver histórico). O jogo só toca uma voz cujo nome está no `STREAMS.HED`; por isso o mod acrescenta, em memória, uma entrada por voz presente na pasta (detalhe em [docs/historico-tecnico.md](historico-tecnico.md#mod-do-cj-vozes-de-queda-e-manobra-na-lista-de-streams-23122026)).
- **A conferir no jogo:** corpo com 10 materiais/malhas de até 780 vértices; pesos copiados do Kid; cabeça grande;
  `animload_kid` já carregado no palco; `switch $Name` do menu de fases sem caso `cj`; saves antigos com 13 perfis.
