# Contribuindo e detalhes técnicos

Quem quiser contribuir deve falar antes com o responsável pelo projeto. Esta página reúne o que saiu do `README.md` em 12/12/2026, sem alterações: build, pacote, comandos do launcher e diagnósticos. Outros guias: [BUILDING.md](BUILDING.md), [arquitetura-nativa.md](arquitetura-nativa.md), [DISTRIBUTION.md](DISTRIBUTION.md), [controles.md](controles.md), [retroachievements.md](retroachievements.md), [progresso-do-projeto.md](progresso-do-projeto.md) e [historico-tecnico.md](historico-tecnico.md).

## Instalação: detalhes do pacote

Como alternativa, extraia todo `DisneySkate-0.7.0-portable.zip` e abra o launcher dentro de `DisneySkate-0.7.0`. O marcador `launcher.portable` mantém os dados do jogo, os saves e os logs junto da extração. O ZIP portátil não recebe atualização automática; para trocar de versão, substitua o pacote manualmente preservando os dados do jogo, os saves e a configuração.

A extração é incremental e só pula arquivos cujo tamanho e SHA-256 coincidem com a ISO. O manifesto `package-manifest.sha256` cobre runtime, dados do jogo e assets, exclui saves e é regerado ao final da instalação. A ISO não é enviada para a internet.

**Validação dos pacotes.** O 0.5.0 (27/11/2026), o 0.6.0 (06/12/2026) e o 0.7.0 (07/12/2026) passaram pelo mesmo caminho em pastas isoladas, sem Python, .NET, CMake nem Visual Studio: instalação da ISO, extração incremental, `--verificar` sobre 7.568 arquivos, CTest 4/4, launcher aberto e ZIP portátil auditado. Nenhum deles teve sessão de jogo nessa validação, e o instalador oficial não pôde conferir registro e atalhos porque a escrita em `HKCU` é restrita neste ambiente. Os hashes dos artefatos publicados estão em `SHA256SUMS.txt` e na página da release.

Alterações no launcher não exigem reinstalar a ISO. Depois de substituir o runtime ou os assets, execute `--atualizar-manifesto` para sincronizar o manifesto; a ISO só é necessária novamente ao instalar ou restaurar os dados extraídos. Em **Configurações → Desinstalar jogo**, o launcher remove os dados e os assets gerados após confirmação, mas preserva o launcher, o runtime, os saves, a configuração e os logs. No modo portátil, a pasta do jogo (incluindo `game\mc0` nesse layout) e `original\extracted\mc0` também são mantidas para não ocultar os saves. O cache do .NET e os temporários do fallback de desenvolvimento ficam em `analysis\preparation`, fora da área removida.

**Importante:** um clone limpo compila o launcher, mas ainda não monta sozinho o runtime AOT completo. O pacote de distribuição incorpora as ferramentas de preparação e consome um runtime confiável; a geração do AOT continua sendo uma etapa separada do ambiente de desenvolvimento.

**Diagnósticos.** `PS2X_CD_LOAD_TRACE=1` separa resolução, leitura, `sceCdRead`, espera de streaming e descompressão no carregamento do runtime. `[native-audio][stats]` sai a cada dois segundos sem nenhuma configuração (`DISNEY_AUDIO_STATS_SECONDS` muda o intervalo e `DISNEY_AUDIO_TRACE=1` acrescenta o traço `[audio-invoke]`; `[native-audio][final]` resume a sessão). `DISNEY_EXPERIMENT=collision` — ou `all` — grava `analysis/experiments/collision-events.csv`, uma linha por sonda, com `pc`, `ra`, `a0..a3`, `sp`, `v0`, objeto, espaço, descritor e os vetores; `DISNEY_COLLISION_TRACE` e `DISNEY_COLLISION_ENTRY` são apelidos desse mesmo gate.

## Build e ferramentas

### Build isolado do launcher

```powershell
.\scripts\Compilar-Launcher.ps1
# ou:
cmake -S . -B build/launcher -G "Visual Studio 17 2022" -A x64 -DDISNEY_BUILD_LAUNCHER_ONLY=ON
cmake --build build/launcher --config Release --target DisneySkateLauncher DisneyLauncherTests --parallel 2
ctest --test-dir build/launcher -C Release --output-on-failure
```

O workflow Windows executa esse mesmo alvo e os testes. Veja [docs/launcher.md](docs/launcher.md).

### Comandos do launcher

| Comando                                                             | Efeito                                                                                   |
| ------------------------------------------------------------------- | ---------------------------------------------------------------------------------------- |
| `"Disney's Extreme Skate Adventure.exe" --verificar`                | Audita componentes e hashes SHA-256; retorna 0 (válido) ou 2 (falha); não testa gameplay |
| `"Disney's Extreme Skate Adventure.exe" --atualizar-manifesto`      | Regera o manifesto do pacote atual após uma recompilação do runtime                      |
| `"Disney's Extreme Skate Adventure.exe" --iso <imagem> --verificar` | Valida somente a ISO escolhida                                                           |
| `"Disney's Extreme Skate Adventure.exe" --instalar <imagem>`        | Instala sem interface, útil para automação                                               |
| `"Disney's Extreme Skate Adventure.exe" --diagnostico`              | Sessão normal com relatórios em `analysis/hang-reports`                                  |
| `"Disney's Extreme Skate Adventure.exe" --versao`                   | Mostra a versão do launcher                                                              |

### Runtime e instalador local

O runtime completo continua dependente de PS2Recomp, bibliotecas, dados do jogo e código recompilado gerado localmente:

```powershell
.\scripts\Compilar-Candidato-Original.ps1
```

As ferramentas externas ficam em `tools\` (ignorada pelo git) e são obtidas sozinhas: `Bootstrap-PS2Recomp.ps1` (PS2Recomp, commit fixado) e `Bootstrap-Ghidra.ps1` (JDK 21 e Ghidra 12.1.4, com SHA-256 conferido), chamado por `Analisar-ELF.ps1` e `Decompilar-IOPROM.ps1`. Os scripts de Ghidra não usam mais caminhos da máquina do autor; **não executados ainda** ([detalhe](docs/historico-tecnico.md#texto-removido-do-readme-sobre-o-repositório-fonte-12122026)).

Se o `Bootstrap-PS2Recomp.ps1` não reconhecer o checkout de `tools\PS2Recomp` como resultado do `vendor\PS2Recomp-port.patch`, o alvo continua compilando pela configuração já existente, sem alterar nada:

```powershell
cmake --build build\port --config Release --target ps2EntryRunner --parallel 2
```

O `vendor\PS2Recomp-port.patch` está commitado com as alterações de 07/12/2026; os detalhes da verificação do patch estão em [docs/historico-tecnico.md](docs/historico-tecnico.md).

Com o pacote pronto, também é possível abrir o runtime diretamente:

```bat
runtime\DisneySkateRuntime.exe original\extracted\SLUS_206.07
```

Com Visual Studio 2022 C++, CMake, .NET SDK 9 e Inno Setup 6, o script abaixo gera o pacote local:

```powershell
.\scripts\Empacotar-Instalador.ps1
```

**Empacotamento.** O script embute Python 3.12.10 e o Neversoft Multitool CLI v1.3.4 com hashes fixados, compila launcher, conversor COL8 e recuperador de música, valida allowlist, PE x64 e manifesto antes de gerar os dois pacotes, e não inclui ISO, dados extraídos, áudio derivado, saves, logs, PDBs nem capas soltas — a capa do launcher vai embutida no executável.

Para gerar um ZIP de runtime separado e consumi-lo no pacote:

```powershell
.\scripts\Empacotar-Runtime.ps1 -NoticesDirectory .\docs\third-party-runtime
.\scripts\Empacotar-Instalador.ps1 -RuntimeZip .\dist\DisneySkateRuntime-0.7.0.zip -RuntimeSha256 <hash-do-zip>
```

O workflow `.github/workflows/windows-release.yml` automatiza essa entrada por URL HTTPS e hash. Ele não publica por padrão. O corpo de cada release fica em `docs/releases/` e precisa manter a seção `## Histórico de versões` com todas as versões, porque esse arquivo vai embutido no launcher (`launcher.rc`) e é dele que a tela **Atualizações** tira o histórico. A publicação exige revisão dos direitos do AOT, certificado Authenticode e uma tag existente no commit em build. Veja [docs/DISTRIBUTION.md](docs/DISTRIBUTION.md).

### Medição de desempenho de 23/11/2026

| Métrica em ToyStory_Bedroom | Média de 8 amostras |
| --------------------------- | ------------------: |
| FPS lógico                  | 59,98 (59,82–60,14) |
| VIF1                        |               36,9% |
| VU1                         |               26,2% |
| GIF/GS                      |                9,4% |
| Worker GPU ocupado          |               72,4% |
| Espera de GPU               |               25,5% |

As amostras cobriram os frames 8400–10500. O log confirmou `Loading Scene ToyStory_Bedroom ...... done`, `CAREER_STARTED` e `starting a run`. A comparação controlada com o HUB e as demais fases ainda está pendente.

### Estrutura resumida

```text
src/host/          Runtime do host, memória, interrupções, áudio e vídeo
src/launcher/      Instalação, validação, interface, configurações e logs
native/original/   Gráficos, VIF/GIF, VU, IOP, áudio e entrada
native/            Conversor de assets e testes de colisão
tests/             Testes do runtime e dos drivers gráficos
scripts/           Preparação de dados, compilação e análise
recomp/            Configuração da recompilação
docs/              Documentação técnica e arquitetura
languages/         Traduções (textos e glifos acentuados; árabe, japonês e chinês usam as fontes do Windows) que acompanham o port
mods/              Reservada para conteúdo externo; hoje vazia
```

Veja [docs/BUILDING.md](docs/BUILDING.md), [docs/arquitetura-nativa.md](docs/arquitetura-nativa.md) e [docs/DISTRIBUTION.md](docs/DISTRIBUTION.md).

## VS Code sem erros falsos

O gerador Visual Studio do CMake não escreve `compile_commands.json`, e sem ele o IntelliSense do VS Code acusa erros de
sintaxe que o MSVC não dá. Depois de configurar o projeto uma vez (`scripts/Compilar-Port.ps1` ou o configure do build),
rode `python scripts/Gerar-CompileCommands.py`: ele lê os projetos de `build/port` e `build/launcher` e grava
`build/compile_commands.json` com os includes, defines e o padrão C++ de cada arquivo. Em seguida, no VS Code, use
`C/C++: Reset IntelliSense Database`. Com a extensão `ms-vscode.cpptools` e um `.vscode/c_cpp_properties.json` que aponte
`compileCommands` para esse arquivo, os erros que sobrarem são erros reais. Os arquivos gerados (`src/generated-*`) ficam
fora do arquivo de comandos de propósito.
