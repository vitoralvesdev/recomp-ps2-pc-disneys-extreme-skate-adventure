# Continuar no Mac (Apple Silicon)

Roteiro para quem (pessoa ou agente de IA) vai compilar e abrir o port pela primeira vez num Mac. **O port nunca foi executado no macOS**: o que foi verificado até aqui está em [Estado](#estado).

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

**Nada do que sai da ISO pode ir para o git** (o repositório é público).

## Para o agente de IA

1. Leia o [`AGENTS.md`](../AGENTS.md). Os scripts `.ps1` e a pasta `tools/` de binários são do Windows; no Mac use os scripts de `scripts/mac/`.
2. Peça ao usuário o caminho da ISO. Pedir para rodar o jogo autoriza abri-lo.
3. Rode o `scripts/mac/build.sh` em segundo plano, com a saída num arquivo de log. Corrija os erros de compilação na origem (nunca nos arquivos gerados; se a correção for no código gerado, ela vai em `scripts/Corrigir-Recompilado.py`) e rode de novo.
4. Erros mais prováveis, por nunca terem sido compilados fora do Windows: os lotes em `build/guest-batches`, `src/host/guest_entries.cpp`, `src/host/recovered_functions.cpp`, `src/host/native_visibility.cpp` e a ligação final (símbolos duplicados: o Windows usa `/FORCE:MULTIPLE`, o `ld` do macOS não aceita).
5. Depois de ligar, abra com `scripts/mac/play.sh`. A janela pertence à thread principal e o jogo roda em outra; se algo falhar na abertura, comece por aí.
6. Branches, commits e PRs em inglês; respostas e documentação em português.

## Limites conhecidos

- **Gráficos por software** (`DISNEY_RENDERER=software`): o renderizador de GPU do port exige OpenGL 4.6 e o macOS vai até 4.1. Desempenho no Mac ainda não medido. Levar o renderizador para Metal ou Vulkan (MoltenVK) é o próximo trabalho grande.
- Sem launcher e sem `.dmg`: o launcher é Win32.
- Sem RetroAchievements e sem as letras de árabe, japonês e chinês (dependem de APIs do Windows).
- Opções do launcher viram variáveis de ambiente (veja `scripts/mac/play.sh`).
- Arredondamento de ponto flutuante em ARM64 não foi comparado com o x64.

## Estado

