# Continuar no Mac (Apple Silicon)

Roteiro para quem (pessoa ou agente de IA) vai compilar e abrir o port pela primeira vez num Mac. O que foi verificado até aqui está em [Estado](#estado).

## Para só jogar

O app do `.zip`, `.dmg` ou `.pkg` já leva o jogo compilado: basta a ISO, em um Mac Apple Silicon com macOS 14 ou mais novo. O resto desta página é para quem compila.

## O que é preciso

- Mac com Apple Silicon (M1 ou mais novo).
- `xcode-select --install` e [Homebrew](https://brew.sh).
- A ISO da sua própria cópia do jogo (EUA, `SLUS-20607`). Ela não faz parte do repositório.
- Uns 20 GB livres. A primeira compilação é demorada: são mais de 40 mil funções recompiladas.

## Passos

```bash
git clone https://github.com/vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure.git
cd recomp-ps2-pc-disneys-extreme-skate-adventure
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

## Launcher e instalador

```bash
scripts/mac/dist.sh      # jogo para distribuir (macOS 14, FFmpeg mínimo estático) em build/macos-dist
scripts/mac/package.sh   # gera o .pkg, o .dmg e o zip do RecompLauncher em dist/mac
```

O `dist.sh` é o equivalente do runtime pronto do pacote do Windows: roda depois do `build.sh`, que gera o código a partir da ISO, e na primeira vez baixa o código-fonte do FFmpeg 7.1.1.

O `.pkg` é o instalador (coloca o launcher em Aplicativos); o `.dmg` leva o mesmo aplicativo para arrastar. Eles não são assinados com um certificado da Apple: num Mac que os baixou, o Gatekeeper pede autorização nos Ajustes do Sistema.

O launcher (SwiftUI, `src/platform/macos/launcher`, macOS 14 ou mais novo) tem as páginas do launcher do Windows: Jogar (conquistas, saves, idioma), Atualizações, Instalação (confere a ISO, mostra as etapas, cancela e desinstala), Mods, Configurações e Logs. A instalação só extrai os dados da ISO para `~/Library/Application Support/HighSky/DisneySkate/source`, sem ferramentas de linha de comando nem Homebrew. Como no Windows, o pacote leva os arquivos do mod do CJ (modelo e falas vêm do GTA San Andreas, da Rockstar); o pacote leva o código do jogo compilado, como o do Windows, mas nenhum arquivo do disco.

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

- Jogando em 3x (24/12/2026), a correção do renderizador melhorou, mas o FPS ainda fica um pouco abaixo e há defeitos em partes com sombras. Em 1x há nove vezes menos pixels.
- Desde 25/12, em 2x e 3x o Mac desenha com metade das linhas internas do Windows (menos nitidez vertical nas fases). Para comparar, rode com `PS2X_GS_HW_VSCALE=2`.
- Paletas calculadas a partir de uma tela chegam um quadro depois, para o processador não parar à espera da placa de vídeo (`PS2X_GS_HW_CLUT_LATE=0` volta à espera). Visto só em teste fora do jogo.
- Desde 28/12 o quadro vai direto da GPU para a janela (`PS2X_GS_DIRECT_PRESENT=0` volta à cópia pela memória); ainda não visto em jogo. O launcher do Mac tem a opção `4K/60`; como o jogo não desenha acima do que o monitor mostra, na tela interna de um MacBook ela fica em 3x.
- Sem atualização automática.
- Arredondamento de ponto flutuante em ARM64 não foi comparado com o x64.

## Estado

Em 28/12/2026 o responsável informou que a versão para Mac foi testada e validada como jogável, e ela entra na release 0.10.0. Não foi registrado quais fases e funções foram conferidas. Os itens abaixo são o que havia sido verificado antes:

Em 23/12/2026:

- **Windows:** com o código separado por sistema, o jogo recompilou e os 4 testes automatizados passaram. Não foi testado jogando.
- **macOS:** em 23/12/2026 o jogo compilou a partir da ISO num Mac Apple Silicon (8 GB, Xcode 26.6) e rodou pelo renderizador Metal. Uma sessão automática de 6.000 quadros passou pelos logotipos, menu e seleção de fase e entrou em Andy's Room, com o jogo a ~60 quadros por segundo. Não verificado: jogar à mão, som, controle, saves, as demais fases e o `.dmg`.
- **Launcher do Mac:** compilou e o `.pkg` e o `.dmg` foram gerados; os comandos da instalação, rodados à mão na pasta do app, terminaram sem erros. As telas, o login, os botões Instalar, Cancelar e Desinstalar e o instalador `.pkg` ainda não foram conferidos.
