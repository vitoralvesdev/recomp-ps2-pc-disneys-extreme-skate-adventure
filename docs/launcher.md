# Launcher nativo

O launcher é o executável `Disney's Extreme Skate Adventure.exe` produzido a partir de
`src/launcher`. Ele é uma aplicação Win32 nativa em C++20, com interface GDI+. A seleção da ISO,
a validação, a extração e a interface não dependem de Electron, 7-Zip ou navegador; a preparação
de assets em um checkout de desenvolvimento usa os scripts PowerShell descritos abaixo.

Versão atual: **0.8.0**.

## O que ele faz

1. Identifica uma imagem de disco do PlayStation 2.
2. Valida a edição NTSC-U esperada: `SYSTEM.CNF` com `BOOT2` exatamente igual a
   `cdrom0:\SLUS_206.07;1`, `VMODE = NTSC`, ELF MIPS little-endian com o SHA-256 de referência
   e arquivos `SKATE4.HED`, `SKATE4.WAD` e módulos IOP não vazios.
3. Lê a ISO9660 diretamente (imagens de 2048 bytes por setor e variantes cruas de 2352/2336)
   e extrai os arquivos para a pasta de dados. Não é necessário instalar o 7-Zip.
4. Prepara os assets nativos e o runtime. Em um checkout de desenvolvimento, delega aos scripts
   existentes do projeto; em um pacote pré-compilado, valida os componentes já presentes.
5. Verifica os componentes necessários antes de liberar o botão **Jogar**. A auditoria integral do
   manifesto SHA-256 é executada na instalação e pelo comando `--verificar`.
6. Abre o runtime, configura o renderer, a escala, o V-Sync, a pasta de saves e os diagnósticos.
7. Mantém o launcher aberto enquanto o jogo roda e volta ao estado pronto quando o jogo fecha.

A extração é incremental: arquivos já presentes só são ignorados quando tamanho e SHA-256
coincidem com a ISO. Alterações no launcher não exigem reinstalar a ISO. Uma atualização do port
também pode substituir o launcher e o runtime sem repetir a extração; depois de substituir o
runtime ou os assets, execute `--atualizar-manifesto` para sincronizar a auditoria integral. A ISO
só é necessária novamente ao instalar ou restaurar os dados extraídos.

## Interface

A janela tem uma barra lateral fixa à esquerda e a página escolhida à direita.

- **Barra lateral:** o ícone do launcher como logo, o título em quatro linhas, a versão do launcher e
  cinco itens com ícone e texto em caixa alta: **JOGAR**, **ATUALIZAÇÕES**, **INSTALAÇÃO**,
  **CONFIGURAÇÕES** e **LOGS**. O item da página aberta ganha fundo, faixa laranja na borda esquerda
  e um marcador; **ATUALIZAÇÕES** mostra o selo **NOVA** quando a verificação achou versão mais nova.
  No rodapé ficam o aviso de projeto não oficial e o link do repositório no GitHub. Enquanto a
  instalação roda, só **INSTALAÇÃO** fica liberado; durante a desinstalação, nenhum item.
- **Jogar:** a capa embutida (`docs/capa-jogo.png`) aparece ampliada, suavizada e escurecida como
  fundo, e nítida à direita. Por cima, o cartão **Novidades** traz a versão e a data da entrada mais
  nova do histórico embutido, até três tópicos e o link para a tela de atualizações; com versão nova
  publicada, o cartão vira **Nova versão**. Abaixo ficam o estado do pacote, **Abrir pasta do jogo** e
  a pasta dos saves.
- **Rodapé da página Jogar:** à esquerda, os atalhos **Vídeo** (renderizador e escala) e **Idioma**,
  que abrem as configurações; no centro, o botão verde **JOGAR** (com o jogo aberto, ele vira
  **TRAZER PARA FRENTE**); à direita, a versão do launcher com o estado da verificação
  (**atualizado**, **nova versão**, **verificando...** ou **não verificado**), o estado do disco e do
  pacote e o carimbo do runtime.
- **Instalação** é a antiga tela inicial e continua acessível depois de instalar, para conferir os
  componentes; com o pacote pronto, **Instalar jogo** fica desligado e a reinstalação passa por
  **Configurações → Desinstalar jogo**.
- **Configurações** tem as abas Vídeo, Launcher, Mods e Pastas e dados (seção Configurações abaixo).
- **Configurações**, **Atualizações** e **Logs** perderam o botão **Voltar**: a barra lateral e a
  tecla Esc saem da página, e **Cancelar** continua descartando as alterações das configurações.

Nenhuma imagem nova foi adicionada: a interface usa só a capa e o ícone que o launcher já embutia,
e os ícones da barra lateral são desenhados com GDI+.

## Primeira execução

Na primeira vez, a página **Instalação** mostra o estado de cada componente e o botão **Instalar
jogo**.

1. Clique em **Selecionar ISO** e escolha a imagem americana de PlayStation 2.
2. O launcher valida a imagem antes de escrever qualquer arquivo.
3. Clique em **Instalar jogo**. A tela de progresso mostra cinco etapas reais:
   verificação da imagem, extração, assets, runtime e verificação do pacote.
4. Ao terminar, o launcher abre a página **Jogar**, com o botão **JOGAR** no rodapé.

A ISO não é copiada, enviada nem armazenada pelo launcher. Somente os arquivos extraídos ficam no
computador, na pasta de dados indicada em **Configurações → Pastas**.

## Onde ficam os arquivos

A variável `DISNEY_DATA_ROOT` permite apontar a pasta de dados explicitamente (útil para
instalações em outro disco e para testes automatizados); nesse modo o runtime continua sendo
procurado ao lado do executável.

O launcher detecta dois modos:

| Modo | Quando é usado | Dados do jogo | Runtime | Assets | Saves | Logs |
| --- | --- | --- | --- | --- | --- | --- |
| Portátil | A pasta contém `original\extracted`, `runtime` + `assets\native` ou o marcador `launcher.portable` | `original\extracted` no checkout ou `game` no ZIP portátil | `runtime` | `assets` | `mc0` dentro da pasta do jogo | `analysis` |
| Instalado | Executável instalado sem esses diretórios | `%LOCALAPPDATA%\HighSky\DisneySkate\game` | `runtime` ao lado do executável | `%LOCALAPPDATA%\HighSky\DisneySkate\assets` | `%LOCALAPPDATA%\HighSky\DisneySkate\saves\profile-1` | `%LOCALAPPDATA%\HighSky\DisneySkate\logs` |

No modo instalado, os dados do usuário ficam fora da pasta de instalação para sobreviver a
atualizações. O arquivo de configuração é `analysis\launcher\config.ini` no modo portátil e
`%LOCALAPPDATA%\HighSky\DisneySkate\launcher\config.ini` no modo instalado.

## Validação da imagem

O launcher recusa:

- imagens sem ISO9660 reconhecível ou com `SYSTEM.CNF` vazio;
- imagens cujo `BOOT2` não seja exatamente `cdrom0:\SLUS_206.07;1`, ou que declarem `BOOT2`/`VMODE` duplicado;
- imagens PAL ou de outra região (`VMODE` diferente de `NTSC`);
- executáveis vazios, truncados, que não sejam ELF MIPS de 32 bits ou cujo SHA-256 não corresponda à revisão esperada;
- imagens sem os arquivos de dados ou módulos IOP obrigatórios, ou com esses arquivos vazios/truncados.

O SHA-256 de `SLUS_206.07` é comparado com a referência
`2fe6ce3a08aade170be27ea221137c96aa15083a408d61856f605f1a40f321fc` e registrado em
`analysis\launcher\install-state.ini`. O hash da ISO inteira não é calculado porque a imagem tem
vários gigabytes e não é necessária para identificar a revisão.

### Manifesto do pacote

Ao final da instalação, o launcher grava atomicamente `package-manifest.sha256` na pasta de
estado (`analysis\launcher` no modo portátil ou `%LOCALAPPDATA%\HighSky\DisneySkate\launcher`
no modo instalado). Cada linha registra SHA-256, tamanho e caminho lógico de um arquivo em
`runtime/`, `game/` ou `assets/`; saves não entram no manifesto.

Antes de liberar **Jogar**, uma checagem rápida confere o runtime e as DLLs como PE x64, o
cabeçalho e o SHA-256 do ELF, os arquivos essenciais, os módulos IOP, o catálogo de áudio e os
assets nativos. Ela não recalcula os hashes de todo o manifesto. O comando `--verificar` faz a
auditoria integral: caminhos seguros, entradas duplicadas, arquivos ausentes ou extras, tamanhos e
SHA-256. Nessa auditoria, manifesto ausente ou qualquer divergência mantém o pacote inválido. Uma
nova instalação regenera o manifesto.

## Preparação de assets e runtime

O launcher recebe um runtime já compilado e usa o pipeline próprio
(`scripts\Preparar-Dados-Nativos.ps1`, `scripts\Instalar-Audios-Originais.py` e
`scripts\Recuperar-Trilha-ISO.ps1`) para gerar assets a partir da ISO. O pacote de distribuição
inclui esses scripts e ferramentas pré-compiladas em `tools\`: Python 3.12.10 incorporado,
COL8 autocontido, recuperador de música nativo e Neversoft Multitool CLI v1.3.4. Não inclui ISO,
dados extraídos, áudio derivado, assets gerados ou saves. Efeitos, vozes e músicas são convertidos
dos dados da própria ISO selecionada.

Quando os assets e o áudio ainda não estão prontos, o launcher executa o preflight **antes da
extração**:

- procura os scripts em `scripts\` (ou em `source_root`, definido no `config.ini`);
- se o conjunto de ferramentas estiver completo, usa os executáveis incorporados sem consultar
  Python, .NET, CMake ou Visual Studio no `PATH`;
- se faltar alguma ferramenta, mantém o fallback de desenvolvimento: Python 3.9–3.12, SDK .NET 9,
  Neversoft Multitool CLI v1.3.4, CMake 3.21+ e Visual Studio 2022 com C++;
- informa o arquivo ou dependência ausente e interrompe sem começar a extrair.

O launcher usa CRT estática. As DLLs da CRT do runtime ficam em `runtime\`. O cache do .NET e os
temporários do fallback de desenvolvimento ficam em `logs\preparation`
(`analysis\preparation` no modo portátil), fora de `build\setup`. Cada execução do fallback do
conversor COL v8 usa um `NUGET_SCRATCH` próprio e um `TEMP`/`TMP` isolado para não herdar bloqueios
compartilhados do Windows; o build usa `--disable-build-servers`. Se o build falhar, a mensagem
aponta o `col8-build.log` da pasta de preparação. Uma instalação completa não passa por esse
fallback.

A validação dos dados de áudio extraídos pode ser executada sem criar ou substituir assets:

```powershell
python scripts\Instalar-Audios-Originais.py . --game-dir original\extracted --validate-only
```

O modo `--validate-only` confere `STREAMS`/`MUSIC`, os intervalos dos índices e os VAGs já
preparados em `assets\source\wad`. Se os assets e o catálogo de áudio já estiverem completos, o
preflight e a conversão são ignorados. Um checkout completo continua necessário para operações de
runtime não cobertas pelo pacote pré-compilado.

Em 26/11/2026, após a desinstalação, o fluxo foi executado no projeto real: 393 efeitos VAG,
855 streams e 37 músicas resultaram em 1.285 entradas únicas, sem erros de conversão, arquivos
ausentes ou músicas pendentes. O launcher exige as 37 entradas `music/` no catálogo para não
tratar uma preparação parcial como concluída. A preparação nativa compilou o conversor COL v8
sem erros e converteu 272 arquivos de colisão.

O ciclo completo foi exercitado pela interface em 26/11/2026: **Configurações → Desinstalar
jogo → Sim** removeu os dados do jogo, os assets, `build\setup`, o manifesto e o estado de
instalação; os saves permaneceram preservados e os hashes do runtime e do `config.ini` não
mudaram. A ISO foi selecionada no diálogo nativo do Windows e **Instalar jogo** restaurou as
1.285 entradas de áudio. A auditoria final `--verificar` conferiu 7.566 arquivos com tamanho e
SHA-256, e o CTest Release passou 1/1 em 5,35 segundos.

Em 27/11/2026, o pacote 0.5.0 gerado para distribuição foi instalado em pastas isoladas, sem
ferramentas de desenvolvimento no `PATH`. A instalação da ISO retornou 0, usando somente as
ferramentas incluídas, e `--verificar` retornou 0 após auditar 7.569 arquivos. O launcher abriu
na tela pronta e o runtime foi iniciado por Enter; a janela OpenGL permaneceu ativa por 12
segundos antes de o teste fechá-la, e o launcher foi encerrado com código 0. A variante
`-TestInstall` foi usada porque o ambiente
restringe a escrita em `HKCU`; o instalador oficial ainda precisa do teste de registro e atalhos
em uma conta sem essa restrição.

## Configurações

A tela é dividida em quatro abas; **Salvar** e **Cancelar** valem para todas, e o aviso
**Alterações não salvas** aparece ao lado deles.

| Aba | Opção | Efeito | Chave em `config.ini` / variável aplicada ao runtime |
| --- | --- | --- | --- |
| Vídeo | Qualidade de renderização 1x/2x/3x | Resolução interna do GS | `render_scale` / `PS2X_GS_HW_SCALE` |
| Vídeo | Renderizador GPU/Software | Backend de renderização | `renderer` / `DISNEY_RENDERER` |
| Vídeo | V-Sync nativo | Sincronização com o refresh | `native_vblank` / `DISNEY_NATIVE_VBLANK` |
| Vídeo | Modo de janela: janela, sem borda ou tela cheia | Janela redimensionável; janela sem borda do tamanho do monitor; tela cheia na resolução atual do monitor | `window_mode` (`windowed`, `borderless`, `fullscreen`) / `DISNEY_WINDOW_MODE` |
| Vídeo | Limite de FPS 30/60 | Quadros mostrados na janela; o jogo continua no ritmo de 60 Hz | `fps_limit` / `DISNEY_FPS_LIMIT` |
| Launcher | Verificar atualizações | Consulta ao GitHub ao abrir | `check_updates` / — |
| Launcher | Ao abrir o jogo: manter aberto ou fechar launcher | Fecha o launcher assim que a janela do jogo aparece e recebe o título | `close_on_play` / — |
| Launcher | Diagnóstico de travamentos | Relatórios de travamento | `hang_diagnostics` / `DISNEY_HANG_DIAGNOSTICS` e `DISNEY_HANG_OUTPUT` |
| Mods | Idioma do jogo | Seletor com os idiomas de `mods\idiomas` e "Inglês (nativo)" | `language` / `DISNEY_IDIOMA` |
| Mods | Pasta de mods | Abre `mods` ao lado do launcher (cria se faltar) | — |
| Pastas e dados | Dados do jogo, saves, logs, arquivo de configuração, guia de controles e **Desinstalar jogo** | Abrem as pastas; a desinstalação é a descrita abaixo | — |

A aba **Mods** separa o que muda o conteúdo do jogo das opções nativas do port. O atalho **Idioma**
no rodapé da página Jogar abre direto nessa aba; o atalho **Vídeo**, na aba Vídeo.

No modo janela, a janela do jogo é livremente redimensionável; a escala altera só a resolução
interna do GS. O limite de FPS vale só para a janela: o vblank do jogo é contado pelo relógio do
PC a 60 Hz e cada quadro novo do jogo aparece no máximo uma vez por vblank, então 30 FPS mostra um
quadro a cada dois sem deixar o jogo mais lento (o controle passa a ser lido a 30 Hz). Acima de 60
não há quadro novo para mostrar; o runtime limita `DISNEY_FPS_LIMIT` a 15–60 e usa 60 se faltar.
Opções de textura ou sombra não existem no runtime e, por isso, não aparecem no launcher. As opções
valem na próxima vez que o jogo for aberto.

O arquivo `config.ini` também aceita `source_root`, usado para apontar a um checkout do projeto
quando o launcher está instalado separadamente. O caminho é salvo em UTF-8.

### Desinstalação

**Configurações → Desinstalar jogo** remove o conteúdo da pasta de dados do jogo, os assets
gerados, os intermediários de `build\setup`, o manifesto e o registro de instalação. O botão fica
bloqueado enquanto o jogo está aberto e a operação só começa depois de uma confirmação com **Não**
como opção padrão.

O launcher, o runtime, os saves, o `config.ini`, os logs, os relatórios e as ferramentas são
preservados. No modo portátil, a raiz do jogo (incluindo `game\mc0` nesse layout) e
`original\extracted\mc0` permanecem, e `assets\native` é recriada vazia para manter a detecção
do layout. Links dentro da área removida são
apagados sem seguir seus destinos. Falhas transitórias de acesso ou compartilhamento são
repetidas por alguns segundos enquanto o Windows fecha os handles; um bloqueio permanente
continua interrompendo a operação sem remover saves ou runtime. Ao terminar, é preciso
selecionar e instalar a ISO novamente para restaurar o jogo.

## Linha de comando

```text
"Disney's Extreme Skate Adventure.exe"                     abre o launcher
"..." --verificar                                          audita o pacote e retorna 0/2
"..." --atualizar-manifesto                                 regera o manifesto do pacote atual
"..." --iso <imagem> --verificar                           valida somente a ISO
"..." --instalar <imagem>                                  instala sem interface
"..." --diagnostico                                        sessão com diagnósticos
"..." --versao                                             mostra a versão
```

A interface usa uma checagem rápida dos componentes para abrir sem recalcular todos os hashes.
`--verificar` usa essas mesmas checagens e também confere tamanho e SHA-256 de todos os arquivos
do manifesto. Código de saída `0` significa pacote válido; `2`, falha na verificação ou imagem
inválida. Após recompilar o runtime, execute `--atualizar-manifesto` para manter a auditoria
integral sincronizada sem repetir a instalação.

## Atualizações

A tela **Atualizações** mostra o **histórico de versões que vem dentro do próprio launcher**: o
arquivo `docs\releases\<versão>.md` é embutido no executável como recurso `IDR_RELEASE_NOTES`
(`src\launcher\launcher.rc`) e só a seção **`## Histórico de versões`** é lida (`localHistory` em
`src\launcher\update.cpp`). Cada subseção `### 0.8.0 (10/12/2026)` vira uma linha, da versão mais
nova para a mais antiga, com a data do cabeçalho (opcional), o marcador **instalada** / **anterior**
e até quatro tópicos tirados dos bullets. Marcadores `**`, crases e bullets vazios não viram
tópico, e cada linha é cortada com reticências para manter a altura estável. Cada linha abre a
página do release (`github.com/<dono>/<repo>/releases/tag/<versão>`) só quando clicada; abrir a
tela não acessa a rede. A rolagem funciona com a roda do mouse e com as setas, Página+ e Página−.

Ao lançar uma versão, troque o caminho em `launcher.rc` junto com `FILEVERSION` e repita no
`docs\releases\<versão>.md` novo os verbetes de todas as anteriores: o que não estiver nessa seção
não aparece no launcher.

**Verificar novamente** (e a verificação ao iniciar, se ligada) consulta a lista `releases` do
GitHub por HTTPS com WinHTTP só para saber se há versão mais nova e preparar o download; a resposta
não altera o histórico. Sem login, a API aceita **60 consultas por hora por IP**, e uma rede
compartilhada pode gastar a cota sozinha. Quando o GitHub recusa por esse limite (HTTP 403 com
`X-RateLimit-Remaining: 0`, ou 403/429 com `Retry-After`), o status diz isso e mostra o horário local
em que a cota volta, lido de `Retry-After` ou `X-RateLimit-Reset`.

O download continua ligado à versão mais nova. O nome esperado é derivado da tag do release
(`v0.5.0` seleciona `DisneySkateSetup-0.5.0.exe`), e a URL precisa conter exatamente essa tag e
esse asset no repositório oficial. O tamanho anunciado pelo release é conferido durante o download,
limitado a 512 MiB, e o instalador precisa ter uma assinatura Authenticode confiável do Windows
antes de ser executado. O download é salvo em `%TEMP%` e só é executado depois de uma confirmação;
o launcher se fecha antes para permitir a substituição dos arquivos.

Ao clicar em **Verificar novamente**, o launcher abre um modal com animação de carregamento. Se a
versão instalada já for a mais recente ou não houver releases publicados, o modal muda para
**Nenhuma atualização encontrada**, com o botão **Entendi**. A checagem automática ao abrir não abre
esse modal.

Não há envio de dados do jogo, da ISO ou de telemetria. A consulta é somente de metadados
públicos.

## Logs e diagnóstico

- `analysis\launcher.log` (ou `logs\launcher.log` no modo instalado): decisões do launcher,
  validação, extração, compilação e inicialização do jogo.
- `analysis\game-session.log`: saída do runtime.
- `analysis\hang-reports\`: relatórios gerados quando o diagnóstico de travamentos está ligado.

A tela **Logs e diagnóstico** mostra os dois logs, permite abrir a pasta e copiar um resumo com a
versão, o layout, o estado do pacote e as últimas linhas do log. Nada é enviado automaticamente.

## Instalador

Com Visual Studio 2022 C++, .NET SDK 9, CMake e Inno Setup 6 instalados:

```powershell
.\scripts\Empacotar-Instalador.ps1
```

O script compila o launcher e seus testes, publica o COL8 autocontido, compila o recuperador de
música, baixa Python e Neversoft Multitool com hashes fixados, monta um staging limpo e valida
allowlist, PE x64, hashes e versão. Gera:

- `dist\DisneySkateSetup-0.8.0.exe`;
- `dist\DisneySkate-0.8.0-portable.zip`;
- `dist\SHA256SUMS.txt`.

O setup instala launcher, runtime, ferramentas, documentação, avisos e atalhos. **Não** inclui ISO,
dados extraídos, assets gerados, saves, logs ou PDBs. A instalação é por usuário
(`PrivilegesRequired=lowest`) e os dados ficam em `%LOCALAPPDATA%\HighSky\DisneySkate`.

Para assinar, informe `-PfxPath` e defina a senha em `DISNEY_SIGNING_PASSWORD`. A Release 0.5.0 é
distribuída sem assinatura Authenticode; por isso, a atualização automática do launcher não funciona
e os usuários devem instalar as versões manualmente. Em ambientes que restringem a escrita em
`HKCU`, use `-TestInstall` para gerar uma variante sem registro de desinstalador; ela não é um
artefato de release.

## Compilar e testar

O launcher compila sem os dados do jogo, sem PS2Recomp e sem o runtime AOT:

```powershell
.\scripts\Compilar-Launcher.ps1
```

Ou manualmente:

```powershell
cmake -S . -B build/launcher -G "Visual Studio 17 2022" -A x64 -DDISNEY_BUILD_LAUNCHER_ONLY=ON
cmake --build build/launcher --config Release --target DisneySkateLauncher DisneyLauncherTests --parallel 2
ctest --test-dir build/launcher -C Release --output-on-failure
```

Os testes cobrem JSON, comparação de versões, configuração, detecção de layout, verificação de
pacote e manifesto, desinstalação segura e preservação de saves, processos, leitura de ISO e
extração. Para executar a integração com uma ISO local:

```powershell
$env:DISNEY_TEST_ISO = "C:\caminho\para\Disney's Extreme Skate Adventure (USA).iso"
$env:DISNEY_TEST_EXTRACTED = "C:\caminho\para\original\extracted"
build\launcher\launcher-tests\Release\DisneyLauncherTests.exe
```

O teste de integração confere assinatura da ISO, serial, ELF, hash de referência do executável e
compara os arquivos extraídos com os dados locais.

## Limitações atuais

- A Release 0.5.0 não possui assinatura Authenticode confiável; o atualizador só executa
  instaladores assinados, portanto a atualização é manual.
- O pacote de distribuição incorpora as ferramentas de preparação. O fallback de desenvolvimento
  continua disponível quando alguma delas está ausente.
- O runtime AOT completo não é reproduzível por um clone limpo; o release workflow consome um ZIP
  de runtime confiável com hash e commit verificados.
- O responsável confirmou autorização para distribuir a Release 0.5.0. Versões futuras continuam
  sujeitas à revisão dos direitos de redistribuição do runtime AOT.
- Imagens BIN/CUE ainda não têm leitor próprio; use ISO.
- A atualização de componentes baixa e executa um instalador publicado; não há atualização
  diferencial nem atualização automática do ZIP portátil.
- Nenhum pacote inclui ISO, dados extraídos, saves, logs ou capas soltas do jogo; a capa do launcher é incorporada ao executável.

## Direitos

Projeto não oficial, sem vínculo com os titulares de Disney, Activision, Pixar ou PlayStation.
O jogo, personagens, músicas e a capa pertencem aos respectivos detentores. Use somente uma cópia
legal do jogo.
