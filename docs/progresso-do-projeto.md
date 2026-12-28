# Progresso do projeto

Tabelas de progresso, histórico de FPS, itens concluídos e pendências, movidas do `README.md` em 12/12/2026 sem alterações. O README mostra só o resumo para quem quer jogar.

## Progresso da recompilação

Atualizado em **01/12/2026**. O percentual só é usado quando existe um denominador conhecido; **não mensurável** não significa 0%.

| Componente        | Progresso                        | O que já está feito                                                                                                            | O que ainda impede 100%                                                                           |
| ----------------- | -------------------------------- | ------------------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------- |
| **EE (R5900)**    | **100% da exportação rastreada** | 9.390 funções no escopo do Ghidra, 41.864 handlers únicos na tabela AOT, 55 stubs de runtime, nenhuma entrada ignorada.        | Validar os caminhos executados, tratar os stubs e tornar o build AOT reproduzível em clone limpo. |
| **VU0**           | **Não mensurável globalmente**   | 1 imagem registrada e 27 blocos rápidos; o wrapper de colisão `0x109f48 → VU0 0x7e8` passou na regressão offline com 10 casos. | Inventariar as demais imagens e conferir colisão, normalizações e latências de pipeline em jogo.  |
| **VU1**           | **Não mensurável globalmente**   | 1 imagem registrada e 254 blocos rápidos usados pelo runtime AOT; job cortado pelo orçamento espera o `MSCNT` do jogo.         | Cobrir as variantes de microprograma e validar os jobs em todas as fases e telas.                 |
| **VIF0 / VIF1**   | **Parcial, sem percentual**      | Parser de comandos, DMA direto e em chain, regressões de endereço inválido e END vazio.                                        | Medir a cobertura de opcodes e validar o fluxo gráfico de ponta a ponta.                          |
| **GIF / GS**      | **Parcial, sem percentual**      | Backend OpenGL 3.3, worker GPU e testes sintéticos de contrato.                                                                | Comprovar equivalência visual, transparência, profundidade e frames em todas as fases.            |
| **Jogo completo** | **Em validação**                 | Menu, seleção de personagem, HUB, uma fase de Toy Story e gameplay inicial registrados localmente.                             | Validar fases, personagens, ações, saves, áudio, vídeo e instalação reproduzível.        |

O marco de **100% do EE** é de exportação/geração, não de fidelidade nem de conclusão do port, e `src/generated-*` não é versionado — um clone limpo ainda não reproduz o runtime AOT, conforme [docs/BUILDING.md](docs/BUILDING.md). O port só poderá ser declarado **100% recompilado e validado** quando todos os itens da tabela estiverem concluídos e o fluxo completo do jogo for testado. A tabela com os endereços, os hashes de imagem e as contagens de cada medição está em [docs/historico-tecnico.md](docs/historico-tecnico.md).

### Evolução de FPS registrada

| Data       | Cenário                               |                           Resultado | Comparação ou limite                                        |
| ---------- | ------------------------------------- | ----------------------------------: | ----------------------------------------------------------- |
| 06/11/2026 | HUB, frame 10500                      | **21,69 FPS** após otimização do GS | 17,06 FPS antes, na mesma cena                              |
| 06/11/2026 | HUB, perfil de 10.500 frames          |       **18,3–27,2 FPS** no gameplay | Menu entre 59 e 60 FPS                                      |
| 23/11/2026 | `ToyStory_Bedroom`, frames 8400–10500 |         **59,98 FPS** (59,82–60,14) | 8 amostras; VIF1 36,9%, VU1 26,2% e GIF/GS 9,4% de ocupação |

## Concluído

A coluna **Validação** diz até onde cada item foi conferido: **jogado** (sessão com o jogador no controle), **sessão** (execução medida, sem controle), **teste** (compilado e coberto pelo CTest/`runtime_flow_test`) ou **offline** (análise de log, RAM ou ELF, sem executar).

| Área                     | O que foi corrigido                                                                                                         | Validação                                                  |
| ------------------------ | --------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------- |
| **Início do jogo**       | Menu, seleção de personagem, HUB e entrada em uma fase de Toy Story.                                                        | Jogado                                                     |
| **Colisão com objetos**  | `cvt.w.s` passou a truncar como o R5900; a grade de colisão voltou a incluir os objetos que o skater atravessava.            | Jogado em 07/12/2026 (relato do jogador) e teste           |
| **Fidelidade ao R5900**  | Desvios com sinal em 64 bits, `c.cond.s` sem denormais/NaN e cadeias DMA acima de 4.096 tags. Desde 08/12/2026 `sqrt.s` lê o registrador `ft`, como no R5900: 186 raízes erradas deixavam tortos o anel de fotos do menu e outras rotações. | Jogado sem regressão e teste; `sqrt.s` jogado em 08/12/2026: anel centralizado (relato) ([detalhe](docs/historico-tecnico.md)) |
| **Áudio**                | Som inicial e áudio de gameplay, com contadores `[native-audio]` medindo o mixer; o runtime aberto direto (sem o launcher) acha os sons e aplica a configuração do launcher desde 08/12/2026. Desde 08/12/2026 as falas dos personagens de missão tocam, na voz original em inglês (22.050 Hz). | Jogado; abertura direta medida no mixer e no Windows; falas jogadas em 08/12/2026 ([detalhe](docs/historico-tecnico.md)) |
| **FPS em Toy Story**     | Correções no VU0 levaram `ToyStory_Bedroom` a **59,98 FPS** em 8 amostras.                                                  | Sessão de 23/11/2026                                       |
| **Thread de vídeo**      | `Flush`/`Sync` deixaram de bloquear o jogo (34–45 → 48 flips/s). A apresentação direta (`PS2X_GS_DIRECT_PRESENT=1`) não chega a ligar: o quadro ainda passa pela RAM ([detalhe](docs/historico-tecnico.md)). | Jogado em 08/12/2026: imagem mais lisa (relato); apresentação direta ausente dos logs |
| **Imagem entrelaçada**   | Na gameplay o jogo desenha um campo por buffer; o campo de baixo agora desce uma linha, sem o sobe-e-desce que parecia câmera tremendo (08/12/2026). | Vídeo do jogador analisado; compilado, CTest 4/4, não jogado ([detalhe](docs/historico-tecnico.md)) |
| **Moldura dos menus**    | Melhoria sobre o original (08/12/2026): na arte do PS2 a peça repetida das linhas do menu "Escolher fase" tem a borda interna 2 texels mais para dentro, o que deixava a moldura torta; o runtime alinha a textura ao carregar, sempre, em qualquer idioma. | Jogado em 08/12/2026: melhorou muito, ainda não perfeito (relato) ([detalhe](docs/historico-tecnico.md)) |
| **Carregamento**         | Descompressor LZSS `0x270f58`, gargalo de ~15 s, trocado por código nativo equivalente.                                     | Teste; tempo real em jogo não medido                       |
| **Telas de loading**     | A imagem de loading de cada fase, que o jogo grava direto na VRAM sem desenhar, passa a aparecer na janela (08/12/2026). | Jogado em 08/12/2026 ([detalhe](docs/historico-tecnico.md)) |
| **VU0 e VU1**            | Saturação de `VDIV`/`VSQRT`/`VRSQRT`/`VFTOI` e retomada de `VCALLMS` cortado pelo orçamento.                                | Teste; orçamento medido em jogo                            |
| **EE**                   | `LQ`/`SQ` alinhados a 16 bytes, `MOVZ`/`MOVN` de 64 bits e interpretador de contingência para código em RAM.                | Teste                                                      |
| **VIF, GIF e DMA**       | `MPG` com envoltória, `PMODE` via A+D, `CHCR`, bit `TAG`, causas SIF0/SIF1 e `UNPACK` do VIF0.                              | Teste                                                      |
| **Temporização e IOP**   | Vblank reancorado no relógio do host; `Timrman` e `DelayThread` com o tempo certo.                                          | Teste; melhora do engasgo não vista em jogo                |
| **Vídeos**               | Os cinco `.PSS` da abertura como MPEG-2 com áudio PCM 48 kHz entregues ao backend Windows.                                  | Offline                                                    |
| **Launcher e saves**     | Manifesto SHA-256, `--verificar`, desinstalação que preserva saves e memory card sem caminhos fora da pasta.                | Teste                                                      |
| **Memory card no PC**    | Salvar, apagar e carregar funcionam: todo o libmc é nativo e a pasta de saves aceita o runtime em integridade baixa (rótulo do sandbox do Codex). | Jogado em 07/12/2026: goal salvo e recarregado |
| **Botões "Abrir" do launcher** | Funcionam numa instalação normal. Na pasta do repositório (rótulo de integridade baixa do Codex) o Windows nega abrir pastas; o launcher registra isso no log, explica na mensagem e copia o caminho. | Cliques conferidos em 07/12/2026 com integridade média e baixa ([detalhe](docs/historico-tecnico.md)) |
| **Layout do launcher**   | Barra lateral com Jogar, Atualizações, Instalação, Configurações e Logs; a página Jogar traz a capa ao fundo, o cartão de novidades e um rodapé com o botão JOGAR. Configurações em abas (Vídeo, Idioma, Launcher, Pastas e dados) e opção de fechar o launcher ao abrir o jogo. | Nada: não compilado nem aberto ([detalhe](docs/historico-tecnico.md)) |
| **Janela e FPS**         | A aba Vídeo do launcher escolhe janela, sem borda ou tela cheia e limite de 30 ou 60 FPS; o ritmo do jogo segue preso ao vblank de 60 Hz. | Nada: não compilado nem aberto ([detalhe](docs/historico-tecnico.md)) |
| **Histórico de atualizações** | A tela lê o histórico embutido no próprio launcher (`docs/releases/<versão>.md`), sem consultar o GitHub; a verificação de versão nova explica quando o GitHub limita as consultas. | Build e CTest do launcher em 07/12/2026; tela não aberta ([detalhe](docs/historico-tecnico.md)) |
| **Controles**            | Teclado e até dois gamepads por porta do PlayStation 2; zona morta dos analógicos radial e contínua desde 08/12/2026.        | Jogado com um controle; dois só em teste simulado; zona morta nova compilada, não jogada |
| **Robustez**             | Syscalls desconhecidos retornam erro, função EE ausente para por padrão e DMA inválido não sinaliza conclusão.              | Teste                                                      |
| **Build e pacote**       | Builds de 05/12 a 07/12 fechadas: CTest 4/4 e `--verificar` sobre 7.568 arquivos.                                           | Teste                                                      |
| **Ferramentas de análise** | Grafo do Ghidra offline (`scripts/re_graph.py`), Cppcheck sem erros e sondas de diagnóstico de colisão, DMA e despacho. Desde 08/12/2026, decompilador dos 348 scripts QB do disco (`scripts/qb_tool.py`) e tabela das 898 funções C que eles chamam (`scripts/qb_cfuncs.py`), a partir da [comparação com o projeto em Rust](docs/comparacao-desa-rust.md). | Offline                                                    |
| **Versão 0.7.0**         | Launcher, instalador e ZIP 0.7.0 refeitos com o memory card e o mod de idiomas; o histórico do launcher lista as duas correções. | Teste: CTest 4/4 e pacote auditado; sem sessão de jogo     |
| **Versão 0.8.0**         | Número do launcher e histórico da tela Atualizações com as novidades e o ganho de desempenho. | Publicada em 10/12/2026                                    |
| **Versão 0.8.1**         | Número do launcher e histórico da tela Atualizações com as correções de desempenho, Sair do Jogo e idiomas nativos. | Build, CTest 5/5; testada pelo responsável e publicada em 10/12/2026 ([detalhe](docs/historico-tecnico.md#versão-081-do-launcher-10122026)) |
| **Versão 0.9.0**         | Número do launcher e histórico da tela Atualizações: mod do CJ, nove idiomas novos, desempenho, som de conquista, relatório de desempenho e cursor oculto. | Launcher compilado e testado; release ainda não publicada ([detalhe](docs/historico-tecnico.md#versão-090-do-launcher-10122026)) |
| **Versão 0.10.0**        | Mac jogável, mod do Dante, co-op de 2 jogadores, multiplayer traduzido, 4K/60 e correções do CJ. | Ver a release e o [detalhe](docs/historico-tecnico.md#versão-0100-do-launcher-28122026) |
| **Aberturas piscando**    | Vídeos da Disney e da Toys for Bob alternavam com quadros pretos: o renderizador lia a textura de um buffer de tela antigo. | Captura sem o pisca-pisca e jogado em 10/12/2026           |
| **Memory card traduzido** | Mensagens de sucesso, títulos e botões de salvar, carregar e apagar em pt-BR e francês no mod de idiomas. | Offline: `simular` sem problemas; não conferido em jogo     |
| **Idiomas nativos**      | PT-BR e FR (menus, falas, metas e memory card) fazem parte do port, em `languages/`, e são escolhidos em Configurações → Idioma; a aba Mods saiu e `mods/` fica para conteúdo externo. | Build, CTest 5/5 e teste offline em pt-BR, fr e inglês; não conferido em jogo ([detalhe](docs/historico-tecnico.md#idiomas-nativos-fim-do-mod-10122026)) |
| **Mais idiomas**         | Espanhol, árabe, japonês (kana) e chinês simplificado em Configurações → Idioma, traduzidos com IA; árabe, japonês e chinês são desenhados com as fontes do Windows. | Jogo e launcher compilados, CTest 5/5 e teste offline dos idiomas em 10/12/2026; não jogado ([detalhe](docs/historico-tecnico.md#espanhol-árabe-japonês-e-chinês-10122026)) |
| **RetroAchievements**    | Conquistas do jogo pela [RetroAchievements](https://retroachievements.org/game/20532) (rcheevos), opcionais: login pela conta do site no quadro Conquistas do launcher (só o token fica salvo), aviso na tela com som ao desbloquear e avaliação a cada vblank ([guia](docs/retroachievements.md)). | Conquista desbloqueada em jogo em 10/12/2026 (relato); som confirmado em jogo (relato), CTest 5/5 ([detalhe](docs/historico-tecnico.md#som-de-conquista-10122026)) |
| **Widescreen 16:9**      | Liga o modo 16:9 do próprio jogo (câmera mais aberta) e mostra a janela em 16:9; opção em Configurações → Vídeo, ligada por padrão. Menus e HUD ficam esticados. | Jogado em 09/12/2026: funcionou (relato) ([detalhe](docs/historico-tecnico.md#widescreen-169-e-texturas-hd-09122026)) |
| **Texturas HD**          | Opção em Configurações → Vídeo (Originais / HD), HD por padrão: a GPU filtra todas as texturas do jogo para ficarem mais nítidas, sem baixar nada. | Jogado em 09/12/2026: sem diferença visível (relato) ([detalhe](docs/historico-tecnico.md#widescreen-169-e-texturas-hd-09122026)) |
| **Tela cheia sem bordas** | A janela perde a barra de título antes de ir para tela cheia; o Windows a limitava abaixo de 1080 linhas e sobravam faixas pretas nas laterais e embaixo. | Compilado, CTest 4/4; não jogado ([detalhe](docs/historico-tecnico.md#tela-cheia-com-faixas-pretas-09122026)) |
| **Ícone do jogo**        | Jogo e launcher usam o mesmo ícone com o nome do jogo (antes o jogo mostrava o ícone genérico do Windows). | Compilado, CTest 4/4; não conferido na tela ([detalhe](docs/historico-tecnico.md#ícone-do-runtime-09122026)) |
| **Sair do Jogo**          | Opção nova no menu principal, abaixo de Opções, com confirmação (Cancelar / Sair), em inglês, pt-BR e francês. | Compilado e pacote verificado em 10/12/2026; não jogado ([detalhe](docs/historico-tecnico.md#opção-sair-do-jogo-no-menu-principal-10122026)) |
| **Pull request automático** | Um push em qualquer branch fora a `main` abre o PR para ela (`.github/workflows/auto-pull-request.yml`).    | Ainda não executado                                        |

Arquivos e linhas, números medidos e **o que não foi medido** de cada item estão em [docs/historico-tecnico.md](docs/historico-tecnico.md).

## Precisa concluir — da mais crítica para a mais leve

Ordem pelo efeito em gameplay, FPS e travadas. Cada item diz o próximo passo concreto.

### Crítico — impede jogar

1. **Kid Skater parado no início da fase:** o controle chega ao jogo, mas a velocidade fica em zero; causa não identificada. Próximo passo: sonda em `estado+0x40` entre as chamadas de `0x207820` (exige build).
2. **Fases que travam ou fecham o jogo:** só o HUB e uma fase de Toy Story foram registrados. Jogar as demais fases e personagens e anotar onde trava.

### Alto — desempenho, do mais crítico para o mais leve

Relato de 09/12/2026: o jogo roda liso nas fases leves, mas o Mundo do Zurg e as fases com muitos objetos em movimento voltam a ter lag e falhas. Lista refeita por leitura do código; nenhum item foi medido nessas fases ([detalhe](docs/historico-tecnico.md#plano-de-desempenho-para-as-fases-pesadas-09122026)).

3. **Código do jogo (EE) compilado com otimização mínima:** os 41.864 handlers do `ps2EntryRunner` usavam `/O1 /Ob1`; desde 09/12/2026 usam `/O2 /Ob2 /bigobj`. Compilado (CTest 4/4) e smoke sem erro; jogado em 09/12/2026: "melhorias pequenas" (relato), sem medição no Zurg.
4. **Medir as fases pesadas:** não há uma linha de contador do Mundo do Zurg nem do Pizza Planet com os brinquedos; sessão com `GOW_GS_HW_STATS=1` e `DISNEY_HANG_DIAGNOSTICS=1` diz se o gargalo é a thread do EE ou a de vídeo.
5. **VU0 e VU1:** em 10/12/2026 cada chamada do VU0 deixou de zerar e copiar dezenas de KB, e o teste de visibilidade passou a C++ nativo; compilado, CTest 5/5, sem teste em jogo ([detalhe](docs/historico-tecnico.md#custo-por-chamada-do-vu0-10122026)). No VU1 falta calcular as esperas por bloco.
6. **VIF1/VU1/GIF em thread própria:** ligado desde 09/12/2026, para o jogo não esperar o 3D a cada envio ([detalhe](docs/historico-tecnico.md#vif1vu1-em-thread-própria-e-chamadas-diretas-09122026)). Compilado, CTest 5/5; jogado em 10/12/2026: "melhorou um pouco" (relato), FPS não medido. Depois disso o jogo passou a esperar só o canal que vai usar; não compilado ([detalhe](docs/historico-tecnico.md#esperas-menores-pela-thread-de-gráficos-10122026)).
7. **Chamadas de função:** o alvo recompilado passou a ser achado com uma única consulta à tabela (compilado, ganho não medido); falta a ligação direta no código gerado.
8. **`ctx->pc` gravado a cada instrução do EE:** o valor só é lido em chamadas, acessos especiais e exceções; tirar as gravações intermediárias exige mudar o gerador e regenerar o AOT.
9. **Estado do OpenGL refeito a cada lote:** ~25 `Uniform`, filtros e um `BufferData` por lote (~130 por quadro no quarto, 2–3 vezes mais em cenas cheias); sombras desenham um triângulo por vez. Trocar por blocos de uniformes e buffer persistente. Em 10/12/2026 os triângulos passaram a cruzar para a thread de vídeo com o estado uma vez por bloco, e o runtime ganhou LTCG (PGO opcional); compilado, CTest 5/5, sem teste em jogo ([detalhe](docs/historico-tecnico.md#envio-em-bloco-para-a-gpu-e-ltcg-10122026)).
10. **Pizza Planet, HUB e carregamento:** cache de texturas, leitura assíncrona do quadro e versões de textura de 08/12/2026 estão compilados, mas o Pizza Planet com brinquedos, o HUB (18–27 FPS em 06/11/2026) e o tempo de entrada em fase não foram jogados de novo.

### Médio — fidelidade da gameplay

11. **Gráficos:** 2x/3x deixou de embaralhar a imagem e, desde 08/12/2026, o campo entrelaçado de 240 linhas é desenhado com as 480 da imagem inteira; compilado com CTest 4/4, não jogado ([detalhe](docs/historico-tecnico.md)); fidelidade, cores e transparências; DMAC em modo MFIFO e `GIF` em `PATH3` dependem da leitura de `[hang-dma] modes=`.
12. **Áudio:** mixagem em partidas completas e conferência das falas de cada personagem e fase.
13. **Vídeos:** frames, sincronização e áudio das cutscenes no fluxo do jogo.
14. **Saves:** salvar e carregar já funcionam; falta uma partida longa com vários saves e o slot 2 do memory card.

### Leve — conferências

15. **Controles:** jogar com dois controles físicos; conferir em jogo a zona morta contínua de 08/12/2026.
16. **Sondas sem leitura:** `[quad-align]`, `[vif-gs-parity]`, `[ee-interp]`, `[setup-thread]`, `[irq-register]`, `[vif0] unpack dropped` e `[irq-gated]` decidem se cada caminho dispara em jogo ou pode ser arquivado.

### Fora da gameplay — distribuição e infraestrutura

- **Runtime AOT reproduzível:** montar o programa principal em clone limpo; 91 arquivos ainda carregam patches que uma regeneração pura perde.
- **Instalador assinado, requisitos e direitos:** sem Authenticode a atualização é manual; faltam requisitos medidos em outros PCs e a revisão da redistribuição do AOT.
- **Binários sem desmontagem e upstream:** 811 instruções VU de `.vutext` (`0x2f63a0`), 995 funções do IOP ROM e a entrada do jogo no `games_database` do PS2Recomp.

O detalhe técnico de cada item está em [historico-tecnico.md](historico-tecnico.md).
