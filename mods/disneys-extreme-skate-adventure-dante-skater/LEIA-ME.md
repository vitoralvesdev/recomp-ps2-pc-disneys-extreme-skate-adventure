# Mod: Dante (Devil May Cry) como skatista jogável

Ativado na aba **Mods** do launcher. Nada do jogo é alterado: o runtime monta tudo em memória.

- `ferramentas/dantebuild.py` — conversor do modelo. Versionado.
- `fonte/` — modelo que você fornece (`modelo/` com OBJ e MTL, `textures/` com os PNG). Local.
- `models/dante/` — corpo e prancha, gerados pelo conversor. Versionado.
- `ferramentas/preparar_midia.py` — converte a sua música, o seu vídeo e as suas falas (`musica/`, `video/`, `vozes/`). Os arquivos convertidos são versionados.
- `ferramentas/validar.py` — confere offline que os pacotes têm todos os modelos.

Passo a passo e limites: `docs/mod-dante.md`. Ainda não visto no jogo.

A pasta `ferramentas/` é completa: não depende de outro mod.
