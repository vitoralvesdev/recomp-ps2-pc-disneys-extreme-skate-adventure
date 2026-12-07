# Disney's Extreme Skate Adventure — versão para Windows

![Capa de Disney's Extreme Skate Adventure para PlayStation 2](docs/capa-jogo.png)

> **Estado: em desenvolvimento — atualizado em 06/12/2026.**
> Nos testes locais, o projeto já abre o menu, permite escolher personagem e chega ao HUB e a uma fase de Toy Story. Ainda não é um port completo: algumas fases podem travar, o carregamento pode demorar e vários recursos ainda precisam de validação.

## O que é este projeto?

É um projeto não oficial da comunidade para transformar o código de **Disney's Extreme Skate Adventure**, de PlayStation 2, em um programa para **Windows x64**.

Não é um emulador como o PCSX2: o código do jogo é convertido antecipadamente para C++ e os serviços do console são adaptados para o PC. O projeto ainda depende de uma cópia legal da versão americana do jogo.

**O repositório-fonte não inclui o executável pronto, o programa principal que executa o jogo nem os dados do jogo.** O pacote Windows é gerado por `scripts\Empacotar-Instalador.ps1` e pode ser baixado na página [Releases](https://github.com/vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure/releases). As versões 0.5.0 e 0.6.0 são distribuídas sem assinatura Authenticode; por isso, a atualização automática do launcher fica indisponível e a troca de versão deve ser manual.

## Progresso da recompilação

Atualizado em **01/12/2026**. O percentual só é usado quando existe um denominador conhecido; **não mensurável** não significa 0%.

| Componente        | Progresso                        | O que já está feito                                                                                                            | O que ainda impede 100%                                                                           |
| ----------------- | -------------------------------- | ------------------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------- |
| **EE (R5900)**    | **100% da exportação rastreada** | 9.390 funções no escopo do Ghidra, 41.864 handlers únicos na tabela AOT, 55 stubs de runtime, nenhuma entrada ignorada.        | Validar os caminhos executados, tratar os stubs e tornar o build AOT reproduzível em clone limpo. |
| **VU0**           | **Não mensurável globalmente**   | 1 imagem registrada e 27 blocos rápidos; o wrapper de colisão `0x109f48 → VU0 0x7e8` passou na regressão offline com 10 casos. | Inventariar as demais imagens e conferir colisão, normalizações e latências de pipeline em jogo.  |
| **VU1**           | **Não mensurável globalmente**   | 1 imagem registrada e 254 blocos rápidos usados pelo runtime AOT; job cortado pelo orçamento espera o `MSCNT` do jogo.         | Cobrir as variantes de microprograma e validar os jobs em todas as fases e telas.                 |
| **VIF0 / VIF1**   | **Parcial, sem percentual**      | Parser de comandos, DMA direto e em chain, regressões de endereço inválido e END vazio.                                        | Medir a cobertura de opcodes e validar o fluxo gráfico de ponta a ponta.                          |
| **GIF / GS**      | **Parcial, sem percentual**      | Backend OpenGL 3.3, worker GPU e testes sintéticos de contrato.                                                                | Comprovar equivalência visual, transparência, profundidade e frames em todas as fases.            |
| **Jogo completo** | **Em validação**                 | Menu, seleção de personagem, HUB, uma fase de Toy Story e gameplay inicial registrados localmente.                             | Validar fases, personagens, ações, saves, áudio, vídeo, colisão e instalação reproduzível.        |

O marco de **100% do EE** é de exportação/geração, não de fidelidade nem de conclusão do port, e `src/generated-*` não é versionado — um clone limpo ainda não reproduz o runtime AOT, conforme [docs/BUILDING.md](docs/BUILDING.md). O port só poderá ser declarado **100% recompilado e validado** quando todos os itens da tabela estiverem concluídos e o fluxo completo do jogo for testado. A tabela com os endereços, os hashes de imagem e as contagens de cada medição está em [docs/historico-tecnico.md](docs/historico-tecnico.md).

### Evolução de FPS registrada

| Data       | Cenário                               |                           Resultado | Comparação ou limite                                        |
| ---------- | ------------------------------------- | ----------------------------------: | ----------------------------------------------------------- |
| 06/11/2026 | HUB, frame 10500                      | **21,69 FPS** após otimização do GS | 17,06 FPS antes, na mesma cena                              |
| 06/11/2026 | HUB, perfil de 10.500 frames          |       **18,3–27,2 FPS** no gameplay | Menu entre 59 e 60 FPS                                      |
| 23/11/2026 | `ToyStory_Bedroom`, frames 8400–10500 |         **59,98 FPS** (59,82–60,14) | 8 amostras; VIF1 36,9%, VU1 26,2% e GIF/GS 9,4% de ocupação |

## O que já foi corrigido ou funciona nos testes locais

- **Menus e início do jogo:** menu, seleção de personagem, HUB e entrada em uma fase de Toy Story foram registrados em sessões locais.
- **Desempenho:** correções no VU0 melhoraram o fluxo de imagens. Em `ToyStory_Bedroom`, a média foi de **59,98 quadros por segundo (FPS)** em 8 amostras, perto do alvo de 60 FPS. Isso ainda precisa ser confirmado nas outras fases.
- **VU0:** a unidade DIV (`VDIV`/`VSQRT`/`VRSQRT`) e a conversão `VFTOI` foram corrigidas para saturar como o hardware; os registradores MAC/STATUS/CLIP e o par `VLQI`/`VSQI` foram auditados e já estavam certos.
- **Orçamento de ciclos do VU:** o hospedeiro voltou a retomar uma entrada `VCALLMS` cortada até o terminator, em vez de devolver ao jogo um microprograma pela metade. Medido em jogo: nenhuma entrada passa do orçamento, então a correção não muda sintoma visível.
- **EE:** alinhamento forçado de 16 bytes em `LQ`/`SQ`, `MOVZ`/`MOVN` de 64 bits nos corpos recompiled e interpretador de contingência para código montado em RAM, com paridade MMI, COP2, `LQC2` e `SQC2`.
- **VIF e GIF:** `MPG` com envoltória dentro da micro memória e `PMODE` recebido pelo caminho de registradores A+D do GIF.
- **DMA:** gravação de `CHCR` e retomada de cadeia, bit `TAG` travado, numeração das causas para SIF0/SIF1, `UNPACK` do VIF0 em 32/16/8 bits e 5/5/5/1 com o decodificador do VIF1 compartilhado, e gate de Cop0 Status medido no despacho de IRQ (desligado por padrão).
- **Temporização:** cadência do vblank reancorada no relógio do host quando um vblank atrasa mais de um período.
- **IOP:** reinício do `Timrman` no ciclo em que o timer venceu e latência de acordar do `DelayThread` somada ao alvo de despertar.
- **Colisão:** o pool `0x411268` e o buffer global do grid `0x372318` foram isolados por `SP` do quadro durante retomadas cooperativas; a cadeia que popula o espaço de colisão foi fechada por XREF e a hipótese de "chunk de nível que nunca chega ao espaço" foi descartada. Em 07/12/2026 mediu-se que esse snapshot **não** truncava a varredura: no build jogado ele captura 801 listas com 21.703 entradas e atende 22.504 leituras, sem nenhum misses.
- **Carregamento:** o gargalo de ~15 s era o descompressor LZSS `0x270f58`; entrou código nativo equivalente com retomada cooperativa a cada 1 KiB.
- **Áudio:** som inicial e áudio de gameplay confirmados no jogo, com contadores `[native-audio]` medindo o mixer; as 1.285 entradas de áudio vêm da própria ISO.
- **Vídeos:** os cinco `.PSS` da abertura validados offline como MPEG-2 com áudio SS2/PCM 48 kHz estéreo e entregues ao backend Windows.
- **Launcher:** instalação com manifesto SHA-256, `--verificar`, desinstalação que preserva saves e tela de atualizações; só aceita HTTPS com assinatura Authenticode confiável.
- **Memory card:** caminhos que saem da pasta, absolutos e links externos bloqueados; leituras e escritas validam o intervalo inteiro.
- **Controles:** teclado e até dois gamepads por porta do PlayStation 2; a atribuição tem teste com dois gamepads simulados e **ainda não foi jogada com dois controles físicos**.
- **Robustez:** syscalls desconhecidos retornam erro, funções EE ausentes param por padrão e DMA GIF/VIF inválido não sinaliza conclusão.
- **Reproduzibilidade do AOT:** a tree em produção está em dia com o recompiler, mas 91 arquivos carregam patches que uma regeneração pura ainda perde.
- **Build e testes:** `runtime_flow_test` com blocos `PASS` e nenhum `FAIL`, CTest 4/4 e pacote conferido por `--verificar` com 7.568 arquivos — refeito em 07/12/2026 com os quatro arquivos de inicializadores de membro compilados e o manifesto ressincronizado.
- **Fidelidade ao R5900:** desvios com sinal em 64 bits, `c.cond.s` sem denormais/NaN e cadeias DMA acima de 4.096 tags; compilado e testado em 07/12/2026 (CTest 4/4); jogado sem regressão percebida (relato do jogador), sem mudança no FPS percebido.
- **Observabilidade:** entraram as sondas `[quad-align]`, `[vif-gs-parity]`, `[ee-interp]`, `[dispatch-yield]`, `[setup-thread]`, `[hang-dma] modes=` e `[collision-snapshot][stats]` — a de snapshot já tem leitura em fase carregada (`path=spatial captures=801 entries=21.703 hits=22.504 frame-misses=0`); as demais seguem sem leitura registrada. Em 07/12/2026 entrou `triangle_test_oblique`, que grava só raios não verticais com o tipo e as máscaras de cada triângulo; compilada em 07/12/2026 (exe de 10:54, CTest 4/4), ainda **sem sessão de jogo**.
- **Análise estática do grafo:** `scripts/ps2_graph_export.java` exporta o programa do Ghidra uma vez (79.845 arestas de chamada, 1.850 acessos de registrador de EE) e `scripts/re_graph.py` responde cadeia, chamadores e quem toca cada registrador offline, com desenho em Graphviz. Nenhuma sessão de jogo é necessária.
- **Análise estática do C++ do port:** Cppcheck 2.22.0 varre `src/host` e `native/original` sem compilar nem jogar (34 achados, nenhum erro). Os 27 membros de estrutura sem inicializador foram triados caso a caso em 06/12/2026 — nenhum é lido antes de receber valor — e os inicializadores foram adicionados mesmo assim: a varredura reexecutada fecha com 7 achados e o alinhamento de 16 bytes do `Vu1NormShadow` virou `static_assert` compilado no build de 07/12/2026. Detalhe em [docs/historico-tecnico.md](docs/historico-tecnico.md).

O detalhamento técnico de cada item — arquivos e linhas, números medidos, como foi validado e **o que não foi medido** — está em [docs/historico-tecnico.md](docs/historico-tecnico.md).
- **Pull request automático:** um push em qualquer branch fora a `main` abre o PR para ela (`.github/workflows/auto-pull-request.yml`); ainda não executado.

## O que ainda precisa melhorar

1. **Validação completa do jogo:** testar todas as fases, personagens, ações, salvamentos e telas do início ao fim.
2. **Carregamento:** repetir a medição de entrada em uma fase para confirmar o ganho do descompressor nativo.
3. **Desempenho:** medir o HUB e as demais fases. A reancoragem do vblank tem causa identificada e corrigida, mas a melhora do engasgo ainda não foi vista no jogo. A causa da câmera lenta em `ToyStory_Bedroom` foi medida offline no log de 06/12/2026: o jogo avança `vblank` a 55/s mas `logicEntry` só a ~32/s (8/s na sessão instrumentada), e o `cycle` do EE anda 39,3 milhões/s em gameplay contra 245 milhões/s verificados no mesmo binário durante o busy-wait de carregamento — um fator 6,2 de tempo de parede que não é do interpretador. A leitura `VU1 = 76%` **não** isola o custo do VU1: `execute` do VU1 chama o GIF/XGKICK por dentro, e o `MSCAL`/`MSCNT` do VIF1 chama o VU1 de volta, então os dois cronômetros são recursivos entre si. O que as linhas isolam é o ponto de serialização: cada `sw` em `CHCR1` (`0x10009000`) roda a cadeia DMAC → VIF1 → VU1 → GIF → GS **dentro da gravação**, na thread do EE, e por isso um bloco recompiled de ~20 instruções (`0015a548`) acumula 0,93 ms por chamada, 298 ms por segundo. Em média 322 kicks/s × ~0,93 ms = 298 ms/s, e 5.258 jobs de VU1 × 145 µs fecham a mesma conta. Falta tornar o kick assíncrono em relação ao EE; a correção local do `progressXgkick` (máscara de potência de dois no lugar de `% m_activeVuDataSize`, que chegava a 16 divisões por qword quando o qword cruzava o fim da RAM de dados) já entrou, mas vale cerca de 2% da janela, ainda não foi compilado e não muda o sintoma sentido. Leitura estática de 06/12/2026 no grafo: o **jogo** impõe a barreira — `FUN_002dab08` (`0x2dab08`) gira até `CHCR1.STR`, `CHCR2.STR`, `VIF1_STAT` e `GIF_STAT` zerarem e é chamada de 13 sítios, então o kick adiado só vale se o bit `STR` continuar armado até a transferência terminar de fato.
4. **Colisão:** o teste que decide o acerto é microcódigo VU0 (`FUN_00109f48` → `vcallms 0x7E8`, ray/triangle) e a sonda `triangle_test` (`0x10c354`) agora grava os cinco `float4` que entram nele, incluindo a direção do raio. No smoke desassistado o teste acerta 19.816 de 38.160, porém só existem raios **verticais**: nenhum raio frontal foi gravado em jogo, então o sintoma de atravessar rampa segue sem causa nomeada. A sonda `triangle_test_oblique` foi escrita para gravar o primeiro raio frontal; falta jogar contra uma rampa e ler o CSV. Sondas do desvio que pula a grade espacial (`0x10a114`) e das listas de candidatos compiladas em 07/12/2026 (CTest 4/4). A sessão do mesmo dia apontou a causa: `cvt.w.s` arredondando em vez de truncar pula células da grade (reproduzido offline). Correção compilada e testada (CTest 4/4), validada em jogo em 07/12/2026 para a colisão com objetos (relato do jogador). Detalhe em [docs/historico-tecnico.md](docs/historico-tecnico.md).
5. **Áudio:** mixagem em partidas completas com o jogador no controle, evidência de execução das vozes faladas (`11a398`, `11a168`, `11a998`, `11a8c8`) e conferência auditiva por fase.
6. **Vídeos:** confirmar frames, sincronização e áudio das cutscenes no fluxo do jogo.
7. **Saves:** salvar e carregar uma partida completa do começo ao fim.
8. **Gráficos e controles:** revisar fidelidade, cores e transparências; jogar com dois controles físicos e abrir o jogo com o GameSir Nova Lite em XInput.
9. **Runtime AOT distribuível:** montar o programa principal a partir de um clone limpo, sem depender do ambiente local.
10. **Installer assinado:** sem Authenticode o atualizador continua bloqueado e a troca de versão é manual.
11. **Requisitos e direitos:** medir requisitos mínimos em outros computadores e revisar a redistribuição do runtime AOT.
12. **Binários sem desmontagem:** as 811 instruções VU de `.vutext` (`0x2f63a0`) e as imagens VU além dos dois microprogramas registrados; as 995 funções do IOP ROM ainda não foram confrontadas, rotina por rotina, com os serviços nativos.
13. **Builds fechadas em 06/12/2026:** as edições de 05/12 e 06/12 compilaram — `runtime_flow_test` sem erros, CTest 4/4, `ps2EntryRunner`, o interpretador EE em `ps2_runtime` e a sub-build da `DisneyOriginalIop.lib` — e o relink de 20:29 produziu o executável de 92.397.056 bytes do pacote 0.6.0.
14. **Leituras que ainda nenhum log tem:** `[quad-align]`, `[vif-gs-parity]`, `[ee-interp]`, `[setup-thread]`, `[irq-register]`, `[hang-dma] modes=`, `[vif0] unpack dropped` e `[irq-gated]`. Cada linha decide se o caminho correspondente dispara em jogo ou pode ser arquivado.
15. **Arquitetura ainda aberta:** entrada do jogo no `games_database` do upstream, DMAC em modo MFIFO e `GIF` em `PATH3`. Os "59 alvos de despacho sem prólogo" caíram no censo de 06/12/2026: dos 368 alvos apontados por ponteiro no grafo, 366 têm prólogo e os 2 restantes já têm corpo AOT. A população real é outra — 482 corpos `entry_*` fora de toda função do Ghidra (222 sem prólogo). O bloco mais quente deles, `0x15a4c0`–`0x15aad8`, foi functionizado em 07/12/2026: 1.560 bytes, 272 instruções, **nenhum chamador** (só despacho dinâmico), e `0x15a7d4`/`0x15a548` — 58,78% do calor já registrado em log — são cabeças de caminho que terminam em `sw 0x145 → 0x10009000`, o kick do VIF1; a barreira `FUN_002dab08` tem 27 sítios `jal` de 13 funções e nenhuma aresta com o bloco. Metodística e números em [`docs/historico-tecnico.md`](docs/historico-tecnico.md).

## Como instalar e jogar

Você precisa de uma **cópia legal da versão americana de PlayStation 2 (NTSC-U)**. A instalação usa cerca de **2,3 GB** de espaço livre.

1. Baixe `DisneySkateSetup-0.6.0.exe` na página [Releases](https://github.com/vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure/releases) e confira o SHA-256 em `SHA256SUMS.txt`. A build não é assinada; o Windows pode exibir aviso do SmartScreen, e a atualização é manual.
2. Abra o instalador. Não é necessário instalar Python, .NET, CMake ou Visual Studio.
3. Abra `Disney's Extreme Skate Adventure.exe`, escolha a ISO americana e clique em **Instalar jogo**.
4. Quando o pacote estiver pronto, clique em **JOGAR**.

Como alternativa, extraia todo `DisneySkate-0.6.0-portable.zip` e abra o launcher dentro de `DisneySkate-0.6.0`. O marcador `launcher.portable` mantém os dados do jogo, os saves e os logs junto da extração. O ZIP portátil não recebe atualização automática; para trocar de versão, substitua o pacote manualmente preservando os dados do jogo, os saves e a configuração.

A extração é incremental e só pula arquivos cujo tamanho e SHA-256 coincidem com a ISO. O manifesto `package-manifest.sha256` cobre runtime, dados do jogo e assets, exclui saves e é regerado ao final da instalação. A ISO não é enviada para a internet.

**Validação dos pacotes.** O 0.5.0 (27/11/2026) e o 0.6.0 (06/12/2026) passaram pelo mesmo caminho em pastas isoladas, sem Python, .NET, CMake nem Visual Studio: instalação da ISO, extração incremental, `--verificar` sobre 7.568 arquivos, CTest 4/4, launcher aberto e ZIP portátil auditado. Nenhum dos dois teve sessão de jogo nessa validação, e o instalador oficial não pôde conferir registro e atalhos porque a escrita em `HKCU` é restrita neste ambiente. Os hashes dos artefatos publicados estão em `SHA256SUMS.txt` e na página da release.

Alterações no launcher não exigem reinstalar a ISO. Depois de substituir o runtime ou os assets, execute `--atualizar-manifesto` para sincronizar o manifesto; a ISO só é necessária novamente ao instalar ou restaurar os dados extraídos. Em **Configurações → Desinstalar jogo**, o launcher remove os dados e os assets gerados após confirmação, mas preserva o launcher, o runtime, os saves, a configuração e os logs. No modo portátil, a pasta do jogo (incluindo `game\mc0` nesse layout) e `original\extracted\mc0` também são mantidas para não ocultar os saves. O cache do .NET e os temporários do fallback de desenvolvimento ficam em `analysis\preparation`, fora da área removida.

**Importante:** um clone limpo compila o launcher, mas ainda não monta sozinho o runtime AOT completo. O pacote de distribuição incorpora as ferramentas de preparação e consome um runtime confiável; a geração do AOT continua sendo uma etapa separada do ambiente de desenvolvimento.

**Diagnósticos.** `PS2X_CD_LOAD_TRACE=1` separa resolução, leitura, `sceCdRead`, espera de streaming e descompressão no carregamento do runtime. `[native-audio][stats]` sai a cada dois segundos sem nenhuma configuração (`DISNEY_AUDIO_STATS_SECONDS` muda o intervalo e `DISNEY_AUDIO_TRACE=1` acrescenta o traço `[audio-invoke]`; `[native-audio][final]` resume a sessão). `DISNEY_EXPERIMENT=collision` — ou `all` — grava `analysis/experiments/collision-events.csv`, uma linha por sonda, com `pc`, `ra`, `a0..a3`, `sp`, `v0`, objeto, espaço, descritor e os vetores; `DISNEY_COLLISION_TRACE` e `DISNEY_COLLISION_ENTRY` são apelidos desse mesmo gate.

## Controles

| Ação                | Teclado                        |
| ------------------- | ------------------------------ |
| Direção             | WASD ou setas                  |
| Confirmar / botão X | Espaço ou X                    |
| Voltar / círculo    | C                              |
| Start               | Enter                          |
| Select              | Tab                            |
| L1 / R1             | Q / E                          |
| L2 / R2             | Shift esquerdo / Shift direito |

O jogo aceita até **dois controles ao mesmo tempo**: a porta 0 do PlayStation 2 usa
o primeiro gamepad reconhecido e a porta 1 usa o segundo, entre os quatro slots que o
raylib expõe. O teclado continua ativo junto com o controle e pertence ao jogador 1;
analógicos têm zona morta de 18%. As posições de botão estão em [`docs/controles.md`](docs/controles.md).

### Controles de jogo homologados

| Controle | Conexão | Estado |
| -------- | ------- | ------ |

| Controle                        | Conexão                                                 | Estado                                                                                                                                                                  |
| ------------------------------- | ------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **Gamepad tipo Xbox 360** (USB) | XInput                                                  | **Homologado**: usado nas sessões de jogo e medido ativo no slot XInput 0.                                                                                              |
| **GameSir Nova Lite**           | cabo USB-C ou dongle 2,4 GHz com **LED verde** (XInput) | Entra pela mesma porta do Xbox 360, sem arquivo de mapeamento, pelo driver `xusb22` do Windows. **Falta abrir o jogo com ele conectado** para virar "Homologado".       |
| **GameSir Nova Lite**           | fora do modo XInput                                     | **Não é um gamepad neste modo**: aparece só como coleção de fornecedor, sem slot XInput. Trocar o modo do controle resolve; nenhum arquivo de mapeamento funciona aqui. |
| **GameSir Nova Lite**           | Bluetooth (LED azul)                                    | **Indisponível nesta máquina** (sem rádio Bluetooth) e, em Bluetooth, o controle só expõe DirectInput — apareceria "presente e mudo".                                   |

Dois controles conectados entram como jogadores separados: **porta 0 = primeiro gamepad, porta 1 = segundo**, seguindo o índice de porta `device+0xe4` que o próprio binário usa (`hostPadForPort` em `src/host/pc_pad.cpp:40`, `gamepadForPort` em `native/original/input/native_pad_services.cpp:87`). Uma porta sem controle devolve pacote neutro e o teclado pertence ao jogador 1. A atribuição tem teste automatizado com dois gamepads simulados; **falta jogar com dois controles físicos** para confirmar que o jogo abre o canal da porta 1.

A regra que vale para qualquer controle de PC é o **XInput**: no Nova Lite é o modo de LED
verde, escolhido por **View + Menu** (cicla XInput / Switch / DS4) ou pareando o dongle com
**X + Home**; o cabo USB-C já entra em XInput. Controles que só expõem DirectInput — Switch Pro,
DualSense e a maioria dos pads genéricos — funcionam somente com uma linha própria em
`gamecontrollerdb.txt` na raiz do projeto (ou da instalação), lida em `src/host/main.cpp:326`.

Não há software da GameSir para este modelo no Windows: o Nova Lite não aparece nas listas de
dispositivos do **GameSir Connect** nem do **GameSir Nexus**, e a fabricante indica o
**GameSir App** (celular) para firmware, remapeamento, curva e calibração
([manual](https://gamesir.com/support/manuals/gamesir-nova-lite),
[FAQ](https://gamesir.com/pages/faq-questions-about-nova-lite)). Em modo XInput o controle usa o
driver `xusb22` do próprio Windows, sem instalar nada. A própria GameSir registra que o modo
XInput não está disponível em Bluetooth por restrição da Microsoft.

Para homologar um controle novo sem compilar nada, execute
`powershell -ExecutionPolicy Bypass -File scripts\Homologar-Controles.ps1 -Observar 12`: ele lista
os slots XInput ativos, cada coleção HID com VID/PID, página/uso reais e os GUIDs que o GLFW
calcula, os modos que já passaram por esta máquina no registro do Windows (com o `.inf` atrelado),
se existe rádio Bluetooth e quais botões e eixos responderam. O procedimento completo, com
`joy.cpl` e as linhas de log do runtime, está em [`docs/controles.md`](docs/controles.md).

## Requisitos

- Windows x64.
- GPU e driver compatíveis com **OpenGL 3.3**.
- Cerca de **2,3 GB livres** para os dados extraídos.
- As DLLs necessárias do Microsoft Visual C++ acompanham o runtime; o launcher usa CRT estática.

Os requisitos mínimos de processador e memória ainda não foram medidos em diferentes computadores.

## Se algo não abrir

Atualize o driver da GPU pelo fabricante. Se faltar uma DLL do Microsoft Visual C++, instale o [Redistributable x64 mais recente](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist).

O launcher grava `analysis\launcher.log`, `analysis\game-session.log` e relatórios de travamento. Em uma instalação, os logs ficam em `%LOCALAPPDATA%\HighSky\DisneySkate\logs`.

Ao relatar um problema, informe a fase, o personagem, a ação e o resultado. **Nunca anexe ISO, WAD, saves ou outros dados originais do jogo.**

---

<details>
<summary><strong>Detalhes para quem compila ou colabora</strong></summary>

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

Se o `Bootstrap-PS2Recomp.ps1` não reconhecer o checkout de `tools\PS2Recomp` como resultado do `vendor\PS2Recomp-port.patch`, o alvo continua compilando pela configuração já existente, sem alterar nada:

```powershell
cmake --build build\port --config Release --target ps2EntryRunner --parallel 2
```

O patch do diretório de trabalho tem 43 seções contra 40 da versão commitada, então precisa ser commitado antes de um clone limpo reproduzir a árvore. Os detalhes dessa verificação estão em [docs/historico-tecnico.md](docs/historico-tecnico.md).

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
.\scripts\Empacotar-Instalador.ps1 -RuntimeZip .\dist\DisneySkateRuntime-0.6.0.zip -RuntimeSha256 <hash-do-zip>
```

O workflow `.github/workflows/windows-release.yml` automatiza essa entrada por URL HTTPS e hash. Ele não publica por padrão. A publicação exige revisão dos direitos do AOT, certificado Authenticode e uma tag existente no commit em build. Veja [docs/DISTRIBUTION.md](docs/DISTRIBUTION.md).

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
```

Veja [docs/BUILDING.md](docs/BUILDING.md), [docs/arquitetura-nativa.md](docs/arquitetura-nativa.md) e [docs/DISTRIBUTION.md](docs/DISTRIBUTION.md).

</details>

## Aviso legal

O jogo, seus personagens, marcas e a capa pertencem aos respectivos detentores de direitos. Este é um projeto não oficial, sem vínculo com eles. Não são distribuídos ISO, dados originais, saves ou binários prontos neste repositório.

O projeto contém componentes de terceiros com suas próprias licenças, incluindo GPL-3.0. A revisão final da proveniência e da licença global ainda está pendente.
