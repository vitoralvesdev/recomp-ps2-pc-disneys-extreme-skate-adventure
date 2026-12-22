# Áudio original — integração de 24/10/2026

Atualização de 25/10: as 27 músicas antes ausentes foram recuperadas da ISO; o catálogo passou de 1.258 para 1.285 recursos, incluindo 37 entradas de música. Consulte [recuperação e testes](trilha-sonora-2026-10-25.md). Os números da integração inicial abaixo são históricos.

Atualização de 24/11/2026: o instalador não exige mais os 19 ZIPs externos e converte o áudio diretamente dos dados da ISO selecionada.

O executável principal continua sendo `Disney's Extreme Skate Adventure.exe`.
Ele abre `runtime/DisneySkateRuntime.exe`, agora com mixer PCM nativo para os
eventos originais de efeitos, vozes e os ambientes disponíveis. Mantenha também
a pasta `assets`, onde estão os WAVs e o catálogo `native/audio/catalog.tsv`.

## Arquivos e correspondência

Fonte indicada pelo usuário: [Disney's Extreme Skate Adventure — Sounds Resource](https://sounds.spriters-resource.com/gamecube/disneysextremeskateadventure/).
Foram baixados os 19 pacotes. Contêm 808 WAVs; 480 são variantes francesa/alemã.
Os 328 WAVs de inglês e efeitos foram validados e todos encontraram nomes
correspondentes nos índices/recursos da ISO USA de PS2. A correspondência por
nome não significa que as formas de onda das duas plataformas sejam idênticas.

Há 1.258 recursos lógicos instalados. Os sons ausentes do acervo foram convertidos
dos arquivos VAG e do banco STREAMS da própria ISO. WAVs idênticos compartilham
o mesmo arquivo por SHA-256; nenhuma variante de idioma é escolhida ao acaso.
O manifesto `analysis/audio-asset-installation.json` registra origem, nome,
checksum, duração, taxa de amostragem e loop de cada recurso. A instalação
ocupa aproximadamente 506 MiB de WAVs; os pacotes ZIP permanecem em Downloads.

Exemplos de associação:

| Pedido original | Recurso instalado |
|---|---|
| `Shared\Menu\MenuSelect` | `Menu Sounds/MenuSelect.wav` do acervo |
| CRC `3820e30d` / `woody_bail01` | `Woody/English/woody_bail01.wav` |
| `music\amb_hub` | `amb_hub.wav` |
| `Terrains\RollWood` | VAG correspondente da ISO convertido para PCM |

Não se usa correspondência aproximada. Caminhos de efeitos são exatos; vozes
usam o CRC de nome original. Um recurso desconhecido retorna falha em vez de
reproduzir o último som carregado. Não há colisões nos 855 hashes de vozes.

## Engenharia reversa

O Ghidra analisou o executável original `SLUS_206.07`, SHA-256
`2fe6ce3a08aade170be27ea221137c96aa15083a408d61856f605f1a40f321fc`.
O instalador não altera o ELF original.

As assinaturas foram conferidas na descompilação e nas instruções AOT:

| Endereço | Papel |
|---|---|
| `13e880` | carregar som por nome e preencher descritor |
| `13ecd8` | iniciar efeito: volumes/pitch em f12–f14, descritor/voz em a0/a1 |
| `13e8c8` | atualizar volume e pitch do canal |
| `13e7c8`, `13ec18` | parar canal / todos os canais |
| `13f000`, `13f0d8` | disponibilidade e reprodução dos canais |
| `11a398` | iniciar voz por CRC do nome, não ponteiro de string |
| `11a220` | iniciar música/ambiente por caminho |
| `11a898`, `11a8c8` | estado de música e vozes |
| `107780` | CRC original: inicial FFFFFFFF, minúsculas, barras normalizadas |
| `13e500` | master de efeitos: `mov.S f0,f12` + `swc1 f0,DAT_002fd318`; `f12` é percentual 0..100 |
| `11a0e8` | master de música: percentual em `f12`, convertido a volume de hardware por 163,84 |
| `11a088` | master de streams por inteiro em `a0` (`sw a0,DAT_002fcfe8`) — convenção diferente dos dois acima |
| `11a168`, `11a398`, `11a998`, `11a918` | volume, início, pausa individual e pausa geral das vozes faladas |

Os relatórios `analysis/audio-*-functions.txt`, `audio-name-crc.txt`,
`audio-stream-name-lookup.txt` e `audio-stream-metadata.txt` preservam a evidência.
REA inspecionou a integridade do ZIP de menu; o conjunto de evidências está em
`analysis/audio-menu-rea-evidence.json`, incluindo a inspeção
`ev_1c87c4522a1d3a29123a4fa285238f76e9c860b082182e1a707ce0cb403c1c2c`.
Essa inspeção estática não certifica comportamento em execução nem ausência
universal de malware.

### Unidades de ganho conferidas em 30/11/2026

A dúvida registrada era se os handlers recebem `float` em `f12..f14` ou inteiros em
`a0`, porque `volume()` zera a voz quando o registrador não traz um percentual útil.
A exportação `analysis/audio-abi-2026-11-30.txt` (`scripts/ps2_audio_abi_report.java`,
Ghidra 12.1.4 headless sobre `SLUS_206.07`, sem reanálise) traz a descompilação dos
callers e a janela de instruções antes de cada chamada; `analysis/audio-master-globals-2026-11-30.txt`
(`scripts/ps2_data_access_report.java`) traz os leitores e escritores dos globais de
volume e o valor inicial de cada um na imagem.

Confirmado em `src/generated-ghidra/FUN_0013e8c8_0x13e8c8.cpp:111-146`: a rotina carrega
`lwc1 $f1,-0x2CE8($v0)` (isto é, `DAT_002fd318`), multiplica por `f12` e `f13`
(`mov.S f20,f12` / `mov.S f21,f13`), por `0x4323d70a` (163,84) e por `0x3c23d70a` (0,01),
converte com `cvt.w.s` e saturou o resultado em `±0x3fff` antes de chamar o controle de
voz `2c90f0`. Com `DAT_002fd318` valendo `0x42c80000` (100,0) na imagem, o argumento é
percentual `0..100`, e a conversão `* 0,01` do mixer produz a mesma amplitude linear.
`13ecd8`, `11a398`, `11a168` e `11a0e8` seguem a mesma convenção de `f12..f14`; apenas
`11a088` recebe inteiro em `a0`, e o único chamador dele está dentro de `13e500`, que o
bridge já substitui por inteiro. Nenhuma conversão de unidade foi alterada por esta
conferência.

### Observabilidade do mixer em execução

O build anterior só respondia se houve som dentro de `disneyAudioShutdown()`, que depende
do destruidor — e a sessão limitada termina em `std::_Exit(75)`. Desde 30/11/2026:

* contadores cumulativos de inícios, inícios com ganho zero, chamadas de render, quadros
  pedidos, quadros não nulos, renders mudos e pico de amplitude;
* uma linha `[native-audio][stats]` a cada dois segundos impressa no laço de
  `src/host/pc_runtime.cpp`, com vozes ativas por classe, pausadas, os três masters e os
  deltas; `DISNEY_AUDIO_STATS_SECONDS` liga a linha (desligada por padrão desde 22/12/2026) e define o intervalo;
* `[native-audio][final]` impresso no fim do laço e antes da saída da sessão limitada,
  com o total de chamadas recebido por cada um dos 20 PCs do bridge e a lista dos que
  nunca executaram;
* traço por chamada com `pc`, `a0`, `a1`, `f12`, `f13`, `f14` (valor e bits) somente com
  `DISNEY_AUDIO_TRACE`, limitado a 2.000 linhas para não deslocar o tempo da sessão;
* marcador `SILENCIADA` em toda voz iniciada com ganho ou master zero, fora do cap de
  32 linhas que existia antes.

As escolhas de sons, terrenos e eventos permanecem no código original AOT.
O novo código substitui as operações de reprodução de áudio por PCM no Windows;
não interpreta instruções do processador de áudio do PS2. A arquitetura geral
do port ainda conserva suas pontes de memória/registradores documentadas.

## Validação e limites

`DisneyNativeAudioTest` exercita os mesmos handlers usados pelo jogo:
nomes exatos e desconhecidos, retorno para o chamador original, sobreposição
do mesmo som, canais esquerdo/direito, volume, pitch, finalização, pausa,
retomada, parada individual/global, voz do Woody por CRC e loop de terreno.
Também renderiza um WAV com amostras reais de menu, voz e ambiente.
O teste com `--device` inicializa WASAPI e verifica que o callback consome PCM
não nulo: 92.117 quadros estéreo da voz foram processados no teste de dois segundos.
Isso confirma envio à saída do Windows, não a percepção auditiva
do usuário nem o volume físico do equipamento.

Foi feita uma única inicialização do jogo, com limite de 32 segundos. O jogo
registrou o catálogo, abriu a saída Windows a 48 kHz estéreo e acionou um efeito
original no canal 22. O código 75 é a saída intencional desse teste limitado.
Não foram certificadas partidas completas ou todas as falas em contexto.
O executável normal não contém esse limite de tempo.

Em 30/11/2026 uma sessão desatendida de 8.400 quadros (~145 s, entrada de menu
automática, `DISNEY_HANG_DIAGNOSTICS` desligado) respondeu à pergunta que o build
anterior não respondia: o mixer produziu som. A saída estava aberta (`device=1`),
`14.502` chamadas de render pediram `6.960.959` quadros e `5.191.406` saíram não nulos;
os `3.685` renders mudos são todos anteriores ao primeiro início. O pico chegou a
`1,02367`. Os masters no fim eram `sfx=1,000`, `stream=1,000` e `music=0,500` — os
cinco chamados de `11a0e8` trouxeram `f12` 50 e 100, ou seja, a música a 50% é o próprio
jogo quem pede, não o bridge. `13e500` recebeu `f12=100,0`. Dos `49` inícios, `14`
começaram com ganho zero e todos são loops de terreno ou de objeto, que o código original
inicia em silêncio e sobe por `13e8c8` (máximo observado `f12=20,44` no canal 22 e
`15,31` no canal 24). Nenhuma linha `Resource not mapped` apareceu na sessão. A transcrição
dos contadores, dos registros por chamada e do resumo por PC está em
`analysis/audio-session-stats-2026-11-30.txt`.

Na mesma data `DisneyNativeAudioTest` ganhou quatro asserções de contrato: `f12` em
`13e500` é percentual (50 halve a amplitude e `1,0` equivale a 1%, não a escala cheia),
`f12=0` em `11a0e8` silencia o canal de música e `100` o devolve, e o inteiro de `11a088`
mantém o stream audível. O teste passou, incluindo a nova linha periódica e o resumo final.

Ainda faltam:

* Resolvido em 25/10: as 27 músicas de MUSIC.WAD foram convertidas e integradas; o manifesto não lista mais músicas ausentes.
* Reprodução e áudio dos vídeos originais, que ainda registram `ABORT (4)`.
* Conferência auditiva de todas as fases, reverberação e fidelidade completa da
  mixagem. O mixer respeita volumes, pitch, pausa e loops; não reproduz o DSP
  completo de reverberação do hardware original.
* Voz falada em contexto: `11a398`, `11a168`, `11a998` e `11a8c8` não chegaram a
  executar na sessão de 30/11, então o caminho das vozes por CRC segue sem evidência de
  execução — ausente não significa quebrado.
* Medida com o jogador no controle: a sessão desatendida não segura direcional, e os
  loops de terreno só ganham volume com velocidade.

Os gráficos, o formato dos saves e os controles não foram alterados por esta
integração. Saves existentes permanecem nos mesmos diretórios.
