# Mod: Carl "CJ" Johnson como skatista jogável

Pasta única do mod (ativado na aba **Mods** do launcher). Nada do jogo é alterado: o runtime monta tudo em memória.

- `ferramentas/` — conversor do modelo (OBJ → `cj.skin/tex/cas.ps2`) e da foto. Versionado.
- `models/cj/` — `cj.skin.ps2`, `cj.tex.ps2`, `cj.cas.ps2`. **Local, não versionado** (conteúdo da Rockstar).
- `foto.bin` — foto 64x64 da seleção de personagem. **Local, não versionado.**
- `musica/cj.wav` — música da tela de seleção do CJ (WAV PCM 16 bits; opcional). **Local, não versionado.**
- `foto.png` — imagem de origem da foto; `ferramentas/fotopng.py foto.png foto.bin` gera o `foto.bin`. **Local.**
- `vozes/` — `cj_bail01.wav`..`cj_bail10.wav` (quedas) e `cj_trick01.wav`..`cj_trick10.wav` (manobras), WAV PCM 16 bits, do seu próprio GTA San Andreas. **Local, não versionado.**

Passo a passo e detalhes técnicos: `docs/mod-cj.md` e `docs/historico-tecnico.md`.

`ferramentas/validar_saida.py <saida> <pasta-do-jogo>` confere offline os `.pre` gerados (sem abrir o jogo).
