# Continuar no Mac (Apple Silicon)

Roteiro para quem (pessoa ou agente de IA) vai compilar e abrir o port pela primeira vez num Mac. O que foi verificado até aqui está em [Estado](#estado).

## O que é preciso

- Mac com Apple Silicon (M1 ou mais novo).
- `xcode-select --install` e [Homebrew](https://brew.sh).
- A ISO da sua própria cópia do jogo (EUA, `SLUS-20607`). Ela não faz parte do repositório.
- Uns 20 GB livres. A primeira compilação é demorada: são mais de 40 mil funções recompiladas.

## Passos

```bash
git clone https://github.com/vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure.git
cd recomp-ps2-pc-disneys-extreme-skate-adventure
git checkout feat/macos-arm64   # enquanto o PR não estiver na main
scripts/mac/build.sh "/caminho/para/a/ISO.iso"
scripts/mac/play.sh
```

Não é preciso baixar o Git LFS: o que está nele é o JDK do Windows. O `scripts/mac/build.sh` instala com o Homebrew o `cmake`, `ninja`, `pkg-config`, `ffmpeg` e `python` que faltarem, e pode ser rodado de novo depois de um erro: o que já foi gerado é reaproveitado.

| Etapa | O que faz | Sai em |
| --- | --- | --- |
| 1 | Compila os geradores de VU/IOP e o recompilador do EE | `build/aot-tools`, `build/recompiler` |
| 2 | Copia os arquivos do disco e gera o código do jogo | `original/extracted`, `src/generated-ghidra`, `src/recovered`, `native/original/*/generated`, `build/guest-batches` |
| 3 | Converte efeitos, vozes e trilha sonora | `assets/native/audio` |
| 4 | Compila o jogo | `runtime/DisneySkateRuntime` |

O `play.sh` e o launcher leem o mesmo `config.ini`, em `~/Library/Application Support/HighSky/DisneySkate/launcher`; os saves ficam em `~/Library/Application Support/HighSky/DisneysExtremeSkateAdventure/Saves`.

## Launcher e .dmg

```bash
scripts/mac/package.sh   # gera dist/mac/DisneySkate.dmg
```

O aplicativo (SwiftUI, `src/platform/macos/launcher`) instala a partir da ISO, abre o jogo e guarda configurações, conta RetroAchievements e mods. O `.dmg` leva só o código do port: a instalação copia esse código para `~/Library/Application Support/HighSky/DisneySkate/source` e roda o `scripts/mac/build.sh` lá, então continua exigindo as ferramentas de linha de comando e o Homebrew. Os arquivos do mod do CJ não vão no `.dmg`.

**Nada do que sai da ISO pode ir para o git** (o repositório é público).

## Para o agente de IA

1. Leia o [`AGENTS.md`](../AGENTS.md). Os scripts `.ps1` e a pasta `tools/` de binários são do Windows; no Mac use os scripts de `scripts/mac/`.
2. Peça ao usuário o caminho da ISO. Pedir para rodar o jogo autoriza abri-lo.
3. Rode o `scripts/mac/build.sh` em segundo plano, com a saída num arquivo de log. Corrija os erros de compilação na origem (nunca nos arquivos gerados; se a correção for no código gerado, ela vai em `scripts/Corrigir-Recompilado.py`) e rode de novo.
4. Erros mais prováveis, por nunca terem sido compilados fora do Windows: os lotes em `build/guest-batches`, `src/host/guest_entries.cpp`, `src/host/recovered_functions.cpp`, `src/host/native_visibility.cpp`, o renderizador em `src/platform/macos/metal` e a ligação final (símbolos duplicados: o Windows usa `/FORCE:MULTIPLE`, o `ld` do macOS não aceita).
5. Depois de ligar, abra com `scripts/mac/play.sh`. A janela pertence à thread principal e o jogo roda em outra; se algo falhar na abertura, comece por aí.
6. Se a imagem sair errada, rode com `DISNEY_RENDERER=software scripts/mac/play.sh` para separar o que é do renderizador Metal do que é do jogo. O depurador de Metal do Xcode (opcional) mostra cada desenho.
7. O que é só do Mac fica em `src/platform/macos`, `cmake/platform/macos.cmake` e `scripts/mac`. Não altere `src/platform/windows`, `cmake/platform/windows.cmake` nem o renderizador OpenGL: a versão do Windows está validada.
8. Branches, commits e PRs em inglês; respostas e documentação em português.

## Como é o renderizador no Mac

A lógica (`gs_hw_backend.cpp`) e os sombreadores GLSL são os mesmos do Windows. O `gs_gl_metal.mm` implementa em Metal as chamadas de OpenGL que ela usa, e o `shader_translate.cpp` traduz os sombreadores para Metal quando o jogo abre (glslang e SPIRV-Cross, baixados pelo CMake).

## Limites conhecidos

- Desempenho não medido. Quando um desenho lê a própria tela, o backend Metal copia antes a área alterada; é o primeiro suspeito se ficar lento.
- O quadro pronto volta à janela pela memória (sem textura compartilhada).
- Sem atualização automática.
- Arredondamento de ponto flutuante em ARM64 não foi comparado com o x64.

## Estado

Em 23/12/2026:

- **Windows:** com o código separado por sistema, o jogo recompilou e os 4 testes automatizados passaram. Não foi testado jogando.
- **macOS:** em 23/12/2026 o jogo compilou a partir da ISO num Mac Apple Silicon (8 GB, Xcode 26.6) e rodou pelo renderizador Metal. Uma sessão automática de 6.000 quadros passou pelos logotipos, menu e seleção de fase e entrou em Andy's Room, com o jogo a ~60 quadros por segundo. Não verificado: jogar à mão, som, controle, saves, as demais fases e abrir o `.dmg` (só foi gerado).
