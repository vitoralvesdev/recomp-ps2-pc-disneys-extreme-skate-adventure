# Disney's Extreme Skate Adventure — PC port para Windows e Mac (recomp de PS2)

<p align="center">
  <a href="https://recomplauncher.com/game/recomp-ps2-pc-disneys-extreme-skate-adventure"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
</p>

<p align="center">
  <img src="docs/mosaico-fases.png" alt="Mosaico de 16 capturas de tela do jogo rodando no Windows: Mundo do Zurg, selva do Rei Leão e uma cidade com a Mallie Ann" width="100%">
</p>

**[English](#english)** · [Baixar](https://github.com/vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure/releases/latest)

O jogo de PlayStation 2 rodando direto no **Windows x64** e no **Mac (Apple Silicon)**, sem emulador, por recompilação estática (*static recompilation*). Projeto não oficial: você precisa da sua própria **ISO** (só a versão americana, SLUS-20607, foi validada).

> **Em desenvolvimento (28/12/2026).** Já dá para jogar e há conquistas (RetroAchievements). O jogo ainda não foi terminado do início ao fim no port.

## English

**Disney's Extreme Skate Adventure on PC:** an unofficial native port of the PlayStation 2 game for **Windows x64** and **Mac (Apple Silicon)**, made with static recompilation (no emulator). It is playable and still in development; it has not been finished from start to end on the port.

1. Download it from the [latest release](https://github.com/vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure/releases/latest) or from [RecompLauncher](https://recomplauncher.com/game/recomp-ps2-pc-disneys-extreme-skate-adventure).
2. Bring your own disc image (`.iso`) of the USA release, **SLUS-20607**. No game disc is included.
3. Install from your ISO and play. Windows needs an OpenGL 4.6 graphics card and about 2.3 GB free.

Features: widescreen 16:9, up to 4K, RetroAchievements, 11 languages, mods and extra skaters. Found a bug? [Open an issue](https://github.com/vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure/issues) (English is welcome).

## Como jogar

1. Baixe o instalador `DisneySkateSetup-….exe` em [Releases](https://github.com/vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure/releases) (há também um ZIP portátil).
2. Se o SmartScreen avisar, clique em **Mais informações** → **Executar assim mesmo** (o instalador não é assinado).
3. Abra o jogo, escolha a sua **ISO** e clique em **Instalar jogo** (cerca de 2,3 GB; nada é enviado para a internet).
4. Clique em **JOGAR**.

No launcher você escolhe idioma (11 opções), janela ou tela cheia, 16:9, qualidade de vídeo (até 4K), conquistas e mods.

## Personagens extras: CJ e Dante

Além dos skatistas do jogo, dá para jogar com o **CJ** (GTA San Andreas) e com o **Dante** (Devil May Cry). Ligue um ou os dois na página **MODS** do launcher.

<p align="center">
  <img src="docs/mod-cj-gameplay.png" alt="Três capturas do CJ andando de skate no quarto do Andy" width="100%">
</p>

<p align="center"><em>CJ no quarto do Andy.</em></p>

<p align="center">
  <img src="docs/mod-dante-gameplay.png" alt="Três capturas do Dante andando de skate no port: um kickflip, um combo de kickflips no ar e o equilíbrio na borda de uma rampa" width="100%">
</p>

<p align="center"><em>O Dante jogável no port.</em></p>

Os dois usam o esqueleto e os truques do Kid. Arquivos, origem de cada um e o que falta conferir: [mod do CJ](docs/mod-cj.md) e [mod do Dante](docs/mod-dante.md).

## Co-op para 2 jogadores (em construção)

- **Mod `players-co-op`:** menu Multiplayer com disputa CO-OP por meta de pontos regulável; CJ e Dante liberados na tela dividida e com pranchas próprias (não vistas em jogo). Primeira versão jogada; os ajustes estão compilados, ainda não vistos em jogo ([detalhes](docs/mod-players-co-op.md)).
- Menus, opções e mensagens do multiplayer traduzidos nos 11 idiomas; validado offline, ainda não em jogo.

## Mods em emulador de PS2 (em construção)

- **Instalador de ISO:** grava os mods CJ e/ou Dante numa cópia da sua própria ISO; compilado e conferido offline, ainda não testado em emulador ([viabilidade e uso](docs/mod-iso-ps2.md)).

## Controles

| Ação                | Teclado                        |
| ------------------- | ------------------------------ |
| Direção             | WASD ou setas                  |
| Confirmar / botão X | Espaço ou X                    |
| Círculo             | C                              |
| Voltar (triângulo)  | V (ou Esc nos menus)           |
| Start               | Enter (ou Esc durante o jogo)  |
| Select              | Tab                            |
| L1 / R1             | Q / E                          |
| L2 / R2             | Shift esquerdo / Shift direito |

Controles testados: **Xbox 360** e **GameSir Nova Lite** (cabo USB ou dongle, em modo **XInput**). Até dois ao mesmo tempo, ainda sem teste com dois de verdade. Mais em [docs/controles.md](docs/controles.md).

## Requisitos

- Windows x64, placa de vídeo com **OpenGL 4.6** e cerca de **2,3 GB** livres.
- Processador e memória mínimos ainda não foram medidos.

## RecompLauncher

A 0.10.1 traz o `recomplauncher.json`: instalação pela ISO, Jogar direto no jogo e ajustes pela página do [RecompLauncher](https://recomplauncher.com), com dados e saves na pasta `recompdata`. Compilado e com a suíte de testes passando; ainda não testado em jogo ([detalhes](docs/historico-tecnico.md#integração-com-o-recomplauncher-29122026)).

A 0.10.2 leva o mesmo ao Mac (`DisneySkate-0.10.2-macos-arm64.zip`), experimental e só com a ISO, sem Xcode nem Homebrew: a instalação foi testada fora do RecompLauncher; o jogo do pacote ainda não foi aberto ([detalhes](docs/historico-tecnico.md#recomplauncher-no-mac-31122026)).

A 0.10.3 declara o RetroAchievements no `recomplauncher.json`, nos pacotes do Windows e do Mac, sem recompilar o jogo; o selo já aparece no site ([detalhes](docs/historico-tecnico.md#retroachievements-no-recomplauncher-31122026)).

## Desempenho

Fases leves, como o quarto do Andy, rodam a 60 FPS. Fases pesadas, como o Mundo do Zurg, ainda têm quedas. Medições no [histórico técnico](docs/historico-tecnico.md).

**Mac (Apple Silicon):** versão jogável a partir da 0.10.0 (`.pkg` ou `.dmg`), validada pelo responsável; a instalação compila o jogo no Mac, veja [docs/mac.md](docs/mac.md).

**Android (em construção):** APK próprio que pede a ISO na primeira abertura, com renderizador pela GPU (Vulkan), vídeos, mods CJ e Dante. Nos menus, arrasta e toca na tela; na fase, analógico flutuante e botões com vibração; controles físicos reconhecidos. Preenche a tela sem as barras do Android e mantém os controles na área segura. No primeiro celular testado ficou bem mais rápido depois das correções do [renderizador](docs/historico-tecnico.md#desempenho-no-android-renderizador-vulkan-01012027) e das [exceções C++](docs/historico-tecnico.md#desempenho-no-android-exceções-c-e-relógio-01012027), sem FPS medido ([tela](docs/historico-tecnico.md#tela-cheia-e-área-segura-01012027)). A partir da 0.10.4 a release traz o `DisneySkate-<versão>-android-arm64.apk`, assinado com uma chave de teste; no RecompLauncher ainda não foi testado ([detalhes](docs/historico-tecnico.md#recomplauncher-no-android-01012027)).

## Se algo não abrir

Atualize o driver de vídeo. Se faltar uma DLL, instale o [Visual C++ Redistributable x64](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist).

Os logs ficam em `%LOCALAPPDATA%\HighSky\DisneySkate\logs` (no ZIP portátil, na pasta `analysis`). Ao relatar um problema, informe fase, personagem, o que fez e o que aconteceu. **Nunca anexe ISO, saves ou arquivos do jogo.**

## Quer contribuir?

Fale antes com o responsável pelo projeto. Comece por [CONTRIBUINDO.md](docs/CONTRIBUINDO.md), [progresso do projeto](docs/progresso-do-projeto.md) e [histórico técnico](docs/historico-tecnico.md).

## Aviso legal

O jogo, seus personagens, marcas e a capa pertencem aos respectivos donos. Este é um projeto não oficial, sem vínculo com eles. O repositório não distribui ISO, dados originais, saves nem binários prontos.

O código do projeto é distribuído sob a [GPL-3.0](LICENSE). Componentes de terceiros mantêm as próprias licenças e a licença não cobre nada do jogo original. A revisão final da proveniência ainda está pendente.
