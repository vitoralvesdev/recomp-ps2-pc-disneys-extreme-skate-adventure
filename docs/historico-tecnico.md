# Histórico técnico — Disney's Extreme Skate Adventure (Windows)

Documento de detalhe do [README.md](../README.md). Em 06/12/2026 o README foi simplificado e
cada bloco abaixo é a **redação integral** que estava lá, transferida sem reescrita: arquivos e
linhas, endereços do ELF, números medidos, o que validou cada mudança e o que **não** foi medido.
Ao registrar uma correção nova, escreva o resumo de uma linha no README e o detalhe completo aqui.

As datas estão em dd/mm/aaaa. O texto não foi revisado ao ser movido — correções posteriores
valem sobre o que está escrito aqui.

## RecompLauncher no Mac (31/12/2026)

Base: [SDK](https://recomplauncher.com/sdk) e o [guia](https://recomplauncher.com/sdk-files/guide.md). Mesmo plano do
Windows. Branch `feat/recomplauncher-macos`.

- `recomplauncher.json`: `prepare.program` e `start.program` passam a listar o `.exe` e o `.app`; `system.macos`
  (macOS 14, Metal 3, requisitos próprios) e nota com os pacotes do Homebrew.
- **Só a ISO (mesmo dia):** a primeira versão compilava o jogo no Mac do jogador e pedia Xcode e Homebrew; o
  responsável apontou que a integração serve para evitar isso. O app passa a levar o jogo compilado em
  `Contents/Resources/port` (runtime, conversor de música, idiomas e mods), como o pacote do Windows.
- `scripts/mac/ffmpeg.sh` e `dist.sh`: FFmpeg 7.1.1 estático, LGPL, só MPEG-2 (o do Homebrew é GPL e exige o macOS
  26), e runtime com alvo macOS 14, sem biblioteca de fora do sistema.
- `DiscData.swift`: extrai o disco e converte o áudio sem Python. `RecompLauncher.swift`: `--prepare` emite
  `progress`, `wrong-input game` e `Already built`; `--play` faz `execv` do runtime (sai com 20 sem os dados). O
  botão Instalar do launcher usa o mesmo `--prepare`.
- `support_paths.h`, `DisneyLauncher.swift` e `launch_settings.cpp`: `RECOMPLAUNCHER_DATA` vira a raiz de config,
  saves (`saves/profile-1`), logs e conta; `bigpicture` abre em tela cheia; sem busca de atualização.
- `DISNEY_MOD_COOP_DIR` passa a ser definido no Mac (só o Windows definia). Não visto em jogo.
- `scripts/mac/package.sh` gera também `DisneySkate-<versão>-macos-arm64.zip` (app + manifesto na raiz).
- **Release 0.10.2:** os arquivos do Windows são os da 0.10.1, sem recompilar. O atualizador do launcher do Windows
  compara com a tag, então pode anunciar a 0.10.2 e responder que o release não tem o instalador esperado.
- **Limite do SDK:** o guia diz que no Mac só `{data}` e a pasta temporária do `prepare` chegam ao launcher, e que
  nenhum dos dois foi testado.
- **Validado fora do RecompLauncher** (pacote extraído em pasta com espaço e acento, `env -i` e `sandbox-exec`
  negando `/opt/homebrew`, `/Library/Developer` e o Xcode): `--prepare` com a ISO saiu com 0 em 9 s e ocupou 3,2 GB em
  `recompdata`; o `catalog.tsv` (1285 linhas) e `original/extracted` saíram idênticos aos dos scripts Python; a
  segunda execução respondeu `Already built`; `--play` sem os dados saiu com 20; runtime com `minos 14.0` e só
  bibliotecas do sistema. Manifesto conferido contra o schema publicado com um validador próprio.
- **Não medido:** o jogo compilado para o pacote não foi aberto (nem o vídeo com o FFmpeg mínimo), o app não foi
  testado num macOS 14, nem o Gatekeeper num app baixado, nem nada dentro do RecompLauncher.

## Idiomas nativos, fim do mod (10/12/2026)

Pedido: tirar a aba **Mods** do launcher, pôr o idioma nas Configurações, tornar os idiomas parte do
port e deixar `mods/` vazia para conteúdo externo no futuro.

- `mods/idiomas/` virou `idiomas/` (textos, receitas de fonte, ferramenta Python). `mods/` fica só
  com um `.gitkeep` e não entra mais no pacote nem no instalador.
- `mod.json` removido. A lista de idiomas está em `src/launcher/languages.cpp`; o runtime
  (`src/host/mod_idiomas.cpp`) abre direto `idiomas/textos/<código>.tsv` e `idiomas/fontes/`. O
  leitor de JSON do runtime saiu junto.
- A variável `DISNEY_MODS_DIR` virou `DISNEY_IDIOMAS_DIR`. A chave `language` do `config.ini` não
  mudou, então a escolha do jogador é mantida.
- A escrita do idioma do motor em `0x300be0` foi removida: só rodava com `motor` maior que 0 no
  `mod.json`, e os dois idiomas usavam 0.
- Launcher: `mods.{h,cpp}` viraram `languages.{h,cpp}`; a aba **Mods** (com o botão "Pasta de mods")
  deu lugar à aba **Idioma**, e o atalho Idioma do rodapé abre nela.
- Pacote: `Empacotar-Instalador.ps1` copia `idiomas/textos` e `idiomas/fontes`;
  `Testar-Pacote-Distribuicao.ps1` e o `.iss` foram ajustados. A ferramenta Python e o README da
  pasta deixaram de ir no pacote.
- O arquivo e o namespace do runtime mantêm os nomes `mod_idiomas` / `DisneyMods`.
  **Renomeado em 22/12/2026:** como o arquivo passou a servir também widescreen, "Sair do Jogo", correções de arte e o mod do CJ, `src/host/mod_idiomas.{h,cpp}`, `mod_idiomas_escrita.inl` e `tests/mod_idiomas_offline_test.cpp` viraram `src/host/disc_overlay.{h,cpp}`, `disc_overlay_escrita.inl` e `tests/disc_overlay_offline_test.cpp` (o namespace segue `DisneyMods`). Os registros abaixo mantêm os nomes antigos, que valiam na data de cada um.

**Validação (10/12/2026):** launcher e runtime compilados, testes do launcher e CTest 5/5, manifesto
atualizado e verificado (`analysis/build-native-languages-20261210.log`). Teste offline
(`tests/mod_idiomas_offline_test.cpp`) sobre o disco extraído: em `pt-BR` e `fr`, 1.048 strings
trocadas em 2 pacotes, glifos nas fontes dos 4 pacotes e 6 entradas servidas; em inglês, só as 2
entradas do port (menu com "Quit Game" e moldura do painel).

**O que não foi verificado:** nenhuma sessão de jogo, a aba Idioma não foi aberta na tela e o
empacotamento não foi rodado. Um runtime ou launcher compilado antes desta mudança ainda procura
`mods/idiomas`; os dois precisam ser recompilados juntos. Os executáveis anteriores (da branch de
desempenho) ficaram em `build/backup-pre-native-languages-20261210/`.

Linhas anteriores do `README.md`, na redação integral:

| **Mod de idiomas**       | `mods/idiomas` traduz para PT-BR e FR menus, falas dos personagens, metas e memory card (725 textos), sem tocar no que o jogo grava no save, e completa as fontes com os acentos que faltavam. | Build, CTest 4/4 e sessão automática (menu e load em PT-BR); gravar save com o mod não testado |
| **Layout do launcher**   | Barra lateral com Jogar, Atualizações, Instalação, Configurações e Logs; a página Jogar traz a capa ao fundo, o cartão de novidades e um rodapé com o botão JOGAR. Configurações em abas (Vídeo, Launcher, Mods, Pastas e dados), idioma num seletor da aba Mods e opção de fechar o launcher ao abrir o jogo. | Nada: não compilado nem aberto ([detalhe](docs/historico-tecnico.md)) |

## Progresso da recompilação — tabela e notas na redação integral

_(texto integral das linhas 20–29 do `README.md` anterior a 06/12/2026)_

| Componente | Progresso | O que já está feito | O que ainda impede 100% |
| --- | --- | --- | --- |
| **EE (R5900)** | **100% da exportação rastreada** | 9.390 funções no escopo Ghidra, incluindo 55 stubs de runtime; 41.864 handlers únicos na tabela AOT; nenhuma entrada ignorada na exportação. Metadados em [recomp/ghidra.toml](recomp/ghidra.toml). | Validar e corrigir os caminhos executados, tratar os stubs e tornar o build AOT reproduzível sem os arquivos locais. |
| **VU0** | **Não mensurável globalmente** | 1 imagem registrada (`A71F9755…`) e 27 blocos rápidos gerados. O orçamento de ciclos é fatia, não abortamento: uma entrada `VCALLMS` cortada é retomada até o terminator (o microprograma de colisão custa 50 ciclos; em jogo, 1.009.444 entradas com máximo de 136 ciclos e nenhuma acima da fatia de 4.096). O caminho EE `0x109f48 → VU0 0x7e8` passou na regressão offline do wrapper e do runtime com 10 casos, incluindo chão, rampa, erros, limites e winding invertido. A integração offline também cobre a broadphase BSP, os laços EE `0x10c228`/`0x10c908`, faces pequenas e grandes, callbacks originais e retomadas cooperativas com dois objetos reais de `ToyStory_Bedroom`. | Inventariar as demais imagens e validar colisão, rampas e objetos durante o jogo. Conferir em jogo as normalizações depois da correção de `VDIV`/`VSQRT`/`VRSQRT` de 30/11/2026, que ainda não têm latência de pipeline nem flags IN/DZ no modo macro. |
| **VU1** | **Não mensurável globalmente** | 1 imagem registrada (`87BD03B7…`) e 254 blocos rápidos gerados, usados pelo runtime AOT. Um job cortado pelo orçamento de 65.536 ciclos fica parado até o jogo emitir `MSCNT`; desde 01/12/2026 isso é contado e impresso sem nenhum gate, e em jogo 936.211 jobs têm máximo de 4.219 ciclos, nenhum cortado. | Cobrir as variantes de microprograma e validar os jobs em todas as fases e telas. |
| **VIF0 / VIF1** | **Parcial, sem percentual** | Parser de comandos, DMA direto/em chain e regressões de endereço inválido e END vazio. | Medir cobertura de todos os opcodes/caminhos e validar o fluxo gráfico de ponta a ponta. |
| **GIF / GS** | **Parcial, sem percentual** | Backend OpenGL 3.3, worker GPU e testes sintéticos de contrato GPU e de pacotes GIF. | Comprovar equivalência visual completa, transparência, profundidade e frames em todas as fases. |
| **Jogo completo** | **Em validação** | Menu, seleção de personagem, HUB, entrada em uma fase de Toy Story e gameplay inicial registrados localmente. | Validar todas as fases, personagens, ações, saves, áudio, vídeo, colisão, carregamento e instalação reproduzível. |

Os totais de geração foram conferidos no ambiente local. `src/generated-*` e `native/original/vu/generated/` não são versionados; por isso, um clone limpo ainda não reproduz o runtime AOT completo, conforme [docs/BUILDING.md](docs/BUILDING.md). O marco de **100% do EE** acima é de exportação/geração, não de fidelidade nem de conclusão do port.

## Nota sobre a captura da medição de FPS de 23/11/2026

_(texto integral das linhas 39–39 do `README.md` anterior a 06/12/2026)_

A medição de 23/11 está documentada no histórico do projeto, mas sua captura bruta de FPS não foi localizada no ambiente atual. Ela não foi repetida agora e não deve ser tratada como um benchmark de todas as fases; os cenários de 06/11 e 23/11 também não formam uma comparação A/B. O port só poderá ser declarado **100% recompilado e validado** quando todos os itens da tabela estiverem concluídos e o fluxo completo do jogo for testado.

## Correções e comportamentos verificados localmente — redação integral dos itens

_(texto integral das linhas 45–79 do `README.md` anterior a 06/12/2026)_

- **Unidade DIV do VU0 (`VDIV`, `VSQRT`, `VRSQRT`):** em 30/11/2026 as três instruções foram confrontadas com o manual do VU e com `_vuDIV`/`_vuSQRT`/`_vuRSQRT` do PCSX2. No caminho macro do EE — o que o jogo executa, já que `0x2d2b90` é o normalizador de vetor chamado pelo wrapper de colisão `0x109f48` — o gerador AOT emitia `(ft != 0.0f) ? fs / ft : 0.0f` para VDIV, `sqrtf(std::max(0.0f, ft))` para VSQRT e `(ft > 0.0f) ? 1.0f / sqrtf(ft) : 0.0f` para VRSQRT. Medidas em harness temporário compilado com o mesmo MSVC da build (14.44.35207), valor antigo → valor novo: `1.0 / +0.0` era `0 [00000000]`, agora `3.40282347e+38 [7F7FFFFF]` (MAX.FLOT, não infinito); `1.0 / -0.0` agora é `-3.40282347e+38 [FF7FFFFF]`, sinal do numerador XOR o do divisor; `0.0 / 0.0` agora é `+3.40282347e+38`; raiz de negativo era `0`, agora é a raiz do módulo (`-4.0` → `2`); NaN e desnormal desaparecem da entrada e da saída (`1.0 / NaN` era NaN, agora `0`, porque `1 / MAX.FLOT` é desnormal e a unidade não produz desnormal; `MAX.FLOT / 0.5` era `inf`, agora `MAX.FLOT`); VRSQRT descartava o numerador — com `fs = 2.0` e radicando `4.0` devolvia `0.5`, agora devolve `1.0`. O gerador `tools/PS2Recomp/ps2xRecomp/src/lib/vu_translation_helpers.cpp:71-98` normaliza cada operando com `Ps2VuDivOperand` e satura com `Ps2VuDivOverflow`, helpers novos em `tools/PS2Recomp/ps2xRuntime/include/ps2_runtime_macros.h:962-1001`, que também passaram a ser usados pelos macros `PS2_VSQRT`/`PS2_VRSQRT` — os dois estavam errados (`sqrtf(-4)` = NaN, `1 / sqrtf(0)` = inf) e não tinham nenhum chamador no repositório. Os dois arquivos do AOT preparado que contêm essas instruções receberam exatamente o texto que o gerador produz agora: `src/generated-ghidra/FUN_002d2b90_0x2d2b90.cpp:37,52` e `src/generated-ghidra/FUN_002d2e20_0x2d2e20.cpp:85`. No interpretador de microprograma `divOp` já reproduzia o hardware e não foi tocado; `sqrtOp` e `rsqrtOp` passaram a derivar IN do bit de sinal do operando em vez de `< 0.0f` (`-0.0` marca IN na máquina: flag `0x00` → `0x10`) e `rsqrtOp` soma a flag de divisor zero em vez de substituir a do radicando negativo (`native/original/vu/ps2_vu1_impl.inl:2620-2649`). O que **não** mudou no modo macro: as latências 7/7/13 ciclos do pipeline DIV e as flags IN/DZ continuam só no micro modo — o Q ainda é escrito no ciclo da instrução e `vwaitq` segue sem efeito. A ordem dos operandos foi conferida na palavra do jogo `0x4A6503BC` (decodificada como `vf0w / vf5x`): a tabela do manual inverte os rótulos `ft`/`fs`, os campos de seleção conferem com o decodificador do projeto. Validado em 30/11/2026: `runtime_flow_test` recompilado e executado com 25 blocos `PASS` e nenhum `FAIL`, incluindo o bloco que exige `q = 0` com VF0 zerado e os componentes normalizados dentro de `1e-6`; CTest 4/4; `ps2EntryRunner` recompilado sem erros nem avisos, com o batch `build/guest-batches/guest_0322.cpp` — que inclui os dois arquivos alterados — recompilado; `runtime\DisneySkateRuntime.exe` relinkado (90.929.152 bytes, 22:32); o manifesto foi ressincronizado e `--verificar` conferiu 7.568 arquivos com `RESULTADO: pacote pronto para jogar`. O que **não** foi medido: o efeito dessas instruções durante o jogo — nenhuma sessão de gameplay foi aberta nessa mudança — e a comparação com PS2 real, indisponível nesta máquina; as referências numéricas são o manual do VU e o `VUops.h` do PCSX2.
- **Conversão `VFTOI` no VU0:** em 30/11/2026 as três implementações da instrução (upper `0x14`–`0x17` = `VFTOI0/4/12/15`) foram confrontadas com o manual do VU, que satura o resultado: estouro acima de 2^31 vira `0x7FFFFFFF`, abaixo de −2^31 vira `0x80000000`, com truncamento em direção a zero. A escala estava correta nos três caminhos (`×1`, `×16`, `×4096`, `×32768`; tabela em `tools/PS2Recomp/ps2xRecomp/include/ps2recomp/instructions.h:631-638`). O microprograma já reproduzia o hardware — `ftoi` em `native/original/vu/ps2_vu1_impl.inl:2416` multiplica pela potência de dois exata, trunca com `_mm_cvttps_epi32`, trata `>= 2^31` como `0x7FFFFFFF` e recebe operandos já normalizados por `vnorm`; esse caminho, usado pelos blocos gerados em `native/original/vu/generated/vu0/`, **não** foi alterado. O defeito confirmado estava nos stubs da biblioteca VU0 compilados no runtime: `sceVu0FTOI0Vector` (`tools/PS2Recomp/ps2xRuntime/src/lib/Kernel/Stubs/VU.cpp:535`), `sceVu0FTOI4Vector` (`:552`) e `rotTransPersOne` (`:175`, usada por `sceVu0RotTransPers`/`sceVu0RotTransPersN`, que o ELF patcheia em `0x2D35D0`/`0x2D3578` — `recomp/initial.toml:180-181`) convertiam com `static_cast<int32_t>` puro, sem saturação e com comportamento indefinido fora de faixa; na x64 isso devolve `0x80000000` também para o estouro **positivo**, o inverso do hardware. Entrou um único helper `ftoiSaturate` (`VU.cpp:155`), aplicado nos três pontos, com o teste de limite antes do cast e NaN/±∞ resolvidos pelo sinal do operando. O terceiro caminho, o gerador de modo macro `translateVU_VFTOI` em `tools/PS2Recomp/ps2xRecomp/src/lib/vu_translation_helpers.cpp:755`, emite `_mm_cvttps_epi32` sem o mesmo clamp — a mesma falta — e **não** foi alterado: nenhum fonte compilado contém essa emissão (`src/generated-ghidra` não tem VFTOI, apenas `src/generated-initial`, fora do build), então mexer ali não mudaria o executável. Validação offline em 30/11/2026: harness temporário linkando o `ps2_runtime.lib` real com 6 casos — antes da correção falham exatamente os três de estouro positivo (`+1e30` devolvia `-2147483648` em vez de `2147483647`; `x/w` de um vértice atrás da câmera com `w = 1e-30` idem) e depois passam os 6; os três casos dentro de faixa reproduzem as expectativas já registradas em `tools/PS2Recomp/ps2xTest/src/ps2_vu_tests.cpp:742-827` (`256/512/128/32`, `8/2`, `432/400/656/16`) e passaram antes e depois, ou seja, a projeção normal não muda. `ps2_runtime` recompilado sem erros nem avisos, `runtime_flow_test` executado com 25 blocos `PASS` e nenhum `FAIL`, `runtime\DisneySkateRuntime.exe` relinkado (90.929.152 bytes, 23:52). A alteração na árvore vendada foi registrada como hunk adicional em `vendor/PS2Recomp-port.patch`, que continua reverse-aplicando limpo contra o checkout em `e563698`. O que **não** foi medido: o efeito na gameplay — nenhuma sessão de jogo foi aberta — e a comparação com PS2 real; a suíte `ps2_vu_tests` completa não foi executada, porque no harness ad-hoc ela aborta em `RotMatrix_X_matches_RotMatrixX`, antes dos casos de FTOI, sem comprovação de que isso ocorra no `ps2x_tests` compilado pelo CMake; o manifesto do launcher ainda aponta o tamanho anterior do executável.
- **Registradores MAC, STATUS e CLIP do VU0:** em 01/12/2026 a atualização dos três foi auditada caminho por caminho contra a seção *VU Registers* do manual do VU e contra `VUflags.cpp`/`VUops.cpp` do PCSX2. **Nenhuma divergência nova apareceu no micro modo**, que é o executado pelos blocos gerados: o `FINM` monta os nibbles por campo na ordem `O|U|S|Z` do bit 15 ao 0 (`native/original/vu/ps2_vu1_impl.inl:2144`), o `FINH` guarda as flags correntes em 3..0 e I/D em 5..4 (`:1729`, `:1795`), e os bits 6..11 acumulam por OR porque a máscara `0xFF0u` preserva 6..11 antes do OR — o sticky só é limpo por escrita no registrador, que é o ramo `kSticky` de `queueFssetAt` com `(status & 0x03F) | (record.status & 0xFC0)` (`:2003`, `:1732`). O flush da unidade DIV usa `(status & 0xFCF) | currentDi | (currentDi << 6)` (`:1741`), o mesmo `& 0xFCF` do `fdiv` do PCSX2, e é por isso que o D desaparece a cada SQRT — o manual pede exatamente isso ("is always cleared on SQRT"). A montagem do resultado vem de `fmacExact`, com Z para resultado nulo ou desnormal, U para desnormal não nulo (`underBits = smallBits & ~zeroBits`), O para estouro e todas as máscaras aplicadas por `dest`; nada ali foi alterado. O que **não** foi alterado, com o motivo: o emissor de `VCLIP` do modo macro (`tools/PS2Recomp/ps2xRecomp/src/lib/vu_translator.cpp:264-281`) monta `bit0 = fs < -w` e `bit1 = fs > w`, o inverso do layout do manual (`|-z|+z|-y|+y|-x|+x|`, bit 0 é `+x`), e compara contra `±w` com sinal em vez de `|w|` sem o clamp de desnormal/zero — é divergência real, mas os 41.883 arquivos de `src/generated-ghidra` não citam `vu0_clip_flags`, `vu0_status` nem `vu0_mac_flags` em nenhum ponto: os únicos lugares que tocam esses campos são a declaração em `native/original/vu/include/ps2_runtime.h:81-84` e a sincronização de `src/host/pc_runtime.cpp:288-352`, então corrigir o emissor não mudaria o executável e exigiria regenerar o AOT; a banda `(FLT_MAX, 2^128)`, em que o hardware trunca para `FLT_MAX` com campo de expoente `0xFE` e não marca estouro enquanto `overBits` marca por comparar `|exato| > FLT_MAX`, ficou como está porque não há evidência de que o jogo alcance essa faixa de 2^-24 relativa; e `fmac` com `dest == 0` continua sem empilhar flags, caso que não existe em nenhuma imagem registrada. O que é observável hoje: o MAC, lido pelo programa de colisão no idiom `vi[n] = mac & imediata` (`native/original/vu/generated/vu0/vu1_a71f9755e12af1b2_0.cpp:3726` e mais 41 ocorrências); o CLIP é lido pelos microprogramas de VU1 como `(clip & máscara) != 0`; o STATUS não tem nenhum leitor no build. Validação em 01/12/2026: entrou `tests/test_vu0_flags.inl`, incluído em `tests/runtime_flow_test.cpp:1502` e chamado em `:1801` junto das regressões de vblank e IRQ, com 36 asserções sobre os helpers reais (`fmac`, `queueFssetAt`, `sqrtOp`, `rsqrtOp`, `clipOp`, `commitStatus`, `commitClip`) e o mesmo arredondamento para zero que `native/original/vu/ps2_vu1_core.cpp:1171` aplica ao VU0: estouro → `0xF000` no MAC, flag O corrente e sticky OS; resultado limpo não desperta o sticky; zero exato → Z em todas as faixas e U/O limpos; `1e-20 × 1e-20` → U e sticky US; negativo → S e sticky SS; FSSET → limpa 6..11 e mantém 0..5; `VSQRT(-0.0)` → I e sticky IS; `VRSQRT(1.0, -0.0)` → I e D juntos, que é a correção de 30/11 (antes o `=` descartava o I), com IS e DS latched; `VRSQRT(2.0, 4.0)` → `q = 1`, o par I/D corrente substituído e as cópias sticky preservadas; `VCLIP` com `w = 1`, `w = 0` (clamp `0x007FFFFF`) e `w = NaN` negativo. Duas asserções do próprio teste precisaram de correção durante a escrita — Q já vem `1.0f` do `reset()` e o resultado mais recente do CLIP fica nos bits 5..0 —, ou seja, as asserções pegam de verdade. `runtime_flow_test` recompilado com o MSVC da build passou com 26 blocos `PASS`, nenhum `FAIL` e código de saída zero; CTest 4/4. `runtime\DisneySkateRuntime.exe` **não** foi relinkado porque nenhuma fonte de runtime mudou nesse dia (continua em 90.929.152 bytes de 30/11 23:52) e o manifesto não precisou de ressincronização. O que **não** foi medido: o comportamento em PS2 real, indisponível nesta máquina — as referências são o texto do manual e o código do PCSX2 — e o efeito dessas flags durante o jogo, já que o STATUS não tem leitor e o CLIP/MAC não foram reexecutados em gameplay nessa mudança. A build do `runtime_flow_test` exigiu `-nodeReuse:false` e `TMP` dentro de `build\`: um nó reutilizado do MSBuild 17.14 herdou um ambiente sem acesso de escrita a `%LOCALAPPDATA%\Temp\MSBuildTemp` e a tarefa `Exec` do `ZERO_CHECK` falhou com `UnauthorizedAccessException` antes de qualquer compilação.
- **`VLQI`/`VSQI` do VU0 e a base `0x11004000`:** em 01/12/2026 as duas instruções foram auditadas e **nenhuma implementação compilada estava errada**, então o executável não mudou. Evidência do caminho compilado: exatamente quatro sítios contêm `VLQI`/`VSQI` no AOT em build — `src/generated-ghidra/FUN_002d3848_0x2d3848.cpp:59` e `FUN_002d3888_0x2d3888.cpp:41` (os wrappers `sceVu0SQOne`/`sceVu0LQOne` da libvud0 do próprio jogo) e `src/generated-ghidra/FUN_001616f8_0x1616f8.cpp:2848` e `entry_00162450_0x162450.cpp:33` (o laço de transformação em `0x162450`) — repartidos por `build/guest-batches/guest_0322.cpp`, `guest_0268.cpp` e `guest_0056.cpp`. Os quatro chamam `runtime->readVu0Data`/`writeVu0Data` (`native/original/vu/include/ps2_runtime.h:487-503`), que operam em `m_memory.getVU0Data()`: o buffer local de 4 KiB criado em `native/original/graphics/native_memory.cpp:380` e **o mesmo** ponteiro que `executeVU0Microprogram` entrega ao microinterpretador como `vu0Data` (`src/host/pc_runtime.cpp:1754`). Ou seja, o acesso é à memória local do VU0 e o modo macro vê o que o micro modo escreveu; nenhuma das duas rotas toca a RDRAM do EE. Sobre a base: a aritmética emitida é `(vi & 0x3FF) << 4` e o acessor ainda aplica `& (PS2_VU0_DATA_SIZE - 1)` = `& 0xFFF`, o que equivale a `(vi << 4) & 0xFFF`. A decodificação do ELF `SLUS_206.07` mostra que o `$vi` do jogo é **índice de quadword** no mapa interno de 16 KiB do VU0, em que a RAM de dados começa no byte `0x4000`: os chamadores dos wrappers passam `$a0`/`$a1` = `0x430`–`0x43A` e `0x400 + índice` / `0x420 + índice` (sítios em `0x2d3a7c`, `0x2d3b10`, `0x2d3b50`, `0x2d3c64`, `0x2d3c94`), e `0x400` é exatamente `0x11004000` descalado de 16 bytes e truncado em 16 bits: `(0x11004000 >> 4) & 0xFFFF = 0x400`. O bit que seleciona a janela de dados vira o bit 8 do índice e desaparece na máscara de 12 bits — `0x43A` → `(0x43A & 0x3FF) << 4 = 0x3A0`, byte que o micro modo também alcança porque a máscara de endereço do VU0 é `0x0FFF` (`native/original/vu/ps2_vu1_impl.inl:133-135` e `qaddr` em `:2471-2474`). O incremento `(vi + 1) & 0x3FF` é equivalente ao de hardware para esse fim: só os 8 bits baixos do índice chegam ao offset. O que **está** desatualizado, sem entrar no build: `src/generated-initial/sub_002D3848_0x2d3848.cpp:58` e `sub_002D3888_0x2d3888.cpp:89` ainda usam `READ128`/`WRITE128(addr)` — RDRAM do EE —, mas nenhum alvo CMake compila `src/generated-initial`; só `scripts/Recompilar.ps1 -Config initial` o regenera, e nada foi alterado lá. Validação em 01/12/2026: `tests/runtime_flow_test.cpp` ganhou em `:143-158` dois casos que reproduzem o formato real do jogo — índice `0x420` → byte `0x200` nos dois sentidos —, porque os casos anteriores usavam `0x20` e `0x120` e passariam mesmo se o viés de `0x400` fosse perdido. `runtime_flow_test` recompilado no `build/port` com o MSVC da build passou com 26 blocos `PASS`, nenhum `FAIL` e código de saída zero; CTest com `runtime_flow` e `native_load_decompress` passou 2/2. `graphics_driver` e `DisneyLauncherTests` não foram executados nesse dia e `runtime\DisneySkateRuntime.exe` não foi relinkado porque nenhuma fonte de runtime mudou. O que **não** foi medido: o traço `exp4-vlqi-vsqi` (`DISNEY_EXPERIMENT=vlqi`, `src/host/pc_runtime.cpp:43-60`) nunca foi coletado em sessão de jogo — a conclusão vem da leitura do ELF, dos fontes AOT compilados e do teste, não de runtime trace; e a comparação com PS2 real segue indisponível nesta máquina.
- **Orçamento de execução do VU0 e do VU1:** em 01/12/2026 foi verificado se uma execução que estoura o orçamento de ciclos é truncada, interrompida ou continua indevidamente. **O corte estava correto no motor; quem errava era o hospedeiro do VU0.** No código gerado cada micro-instrução abre com `if (cyc >= budget) { epc = <próprio endereço>; goto exit_budget; }` e as esperas de pipeline clampam `cyc = budget` antes de sair (`native/original/vu/generated/vu0/vu1_a71f9755e12af1b2_0.cpp:144-145`, `:155-156`); `exit_budget` (`:3249`) grava só `ctx.cycle` e o PC, e `runFast` preserva o resto — dobra no estado apenas as flags maduras (`commitFlags(vu,ctx,ctx.cycle)`), devolve as pendentes para o interpretador (`storeFlags`, `native/original/vu/ps2_vu1_impl.inl:1943-1968`) e **não** chama `flushPipelines()` quando o motivo é orçamento (`native/original/vu/ps2_vu1_core.cpp:1183-1186`) — enquanto a memória de dados do VU0 é copiada de volta em todo caminho de saída (`:1148`). Medido no microprograma de colisão `0x7e8`: **50 ciclos**; cortado em 25, ele para em `0x8a8` com exatamente 25 ciclos gastos e, retomado, termina com `VU1State` idêntico byte a byte e o mesmo hash da memória de dados da execução contínua. O defeito estava em `src/host/pc_runtime.cpp`: `executeVU0Microprogram` chamava `execute(..., 4096)` **uma vez** e copiava o estado de volta ao EE sem perguntar se o programa terminou. Como `VCALLMS` congela o EE até o término do microprograma, o jogo recebia `$vi2`, `$vf17` e `$q` de um programa pela metade — as instruções restantes não eram adiadas, simplesmente não aconteciam — e nada era dito fora do gate `DISNEY_EXPERIMENT=budget`, que nunca foi coletado: `analysis/experiments/` tem só os itens de colisão e `exp2-collision-7e8.csv`, nenhum `exp3-vu-*`. Agora a fatia é retomada com `resume()` até o terminator, com teto de 2^20 ciclos por entrada, uma parada quando a fatia não avança ciclos nem PC (é o caso de orçamento menor que a margem de entrada do bloco) e relatório em stderr limitado a oito linhas (`[vu-budget] VU0 entry=… still running after … cycles in … slices`), mais os contadores cumulativos `vu0_runaway`/`vu1_truncated_jobs` impressos no frame final junto de `[vu1-hist]`. **VU1 não foi auto-retomado de propósito:** um job cortado só continua se o jogo emitir `MSCNT` (`tools/PS2Recomp/ps2xRuntime/src/lib/ps2_vif1_interpreter.cpp:640-641`, `:658-659`), e retomar por conta do emulador inventaria um entrelaçamento que o VIF0/VIF1 não faz; ali a mudança é só a linha `[vu-budget] VU1 MSCAL/MSCNT entry=… left mid-program after … cycles`. Não existe segunda porta de entrada: `executeVU0Microprogram` é o único chamador de `m_vu0.execute` no build, `ps2xVu0ExecuteLean`/`executeVu0Lean` não têm chamador em `src/` nem em `native/`, e o `ps2_runtime.cpp` vendado — que repete o mesmo `4096` em `:1442` — é excluído por `CMakeLists.legacy.txt:50-53`. O que **não** foi alterado, com o motivo: os 104 sítios de VU0 (e 1.015 de VU1) da forma `r = rmax(r, …); cyc = r;` sem teste de orçamento na mesma linha, contra 301 com `if (r >= budget)` em VU0, existem e poderiam passar do pedido dentro de um bloco, mas isso é código gerado por `tools/PS2Recomp/ps2xRecomp` e regenerar os blocos está fora do escopo; o teste novo fecha essa ponta verificando 64 orçamentos (1 a 64) e exigindo que nenhum gaste mais do que pediu — a diferença medida foi 0. Continua latente, sem mudança, a tradução de `m_stopRequested` para `StepResult::Budget` (`native/original/vu/ps2_vu1_impl.inl:2762`): ela rotula instrução reservada como orçamento e, como `resume()` não limpa `m_stopRequested` (`native/original/vu/ps2_vu1_core.cpp:1092`), a retomada seguinte cairia em `Fallback` e lançaria; hoje é inalcançável porque o único ponto que o grava é `reportReservedInstruction` (`:1056-1065`), que vive nos arquivos de interpretador excluídos por `CMakeLists.original-aot.txt:72` — com o laço de retomada novo isso deixaria de ser inofensivo se o interpretador voltasse a compilar. Validado em 01/12/2026: entrou `testVu0BudgetSlices` em `tests/runtime_flow_test.cpp:239`, chamado em `:1906`, e o knob `PS2Runtime::setVu0SliceCycles` (`native/original/vu/include/ps2_runtime.h:515-521`), usado só para forçar o corte; com o valor de fábrica de 4.096 o custo medido do microprograma é igual ao de um orçamento largo, então os programas que já cabiam na fatia não mudam de comportamento. `runtime_flow_test` recompilado pelo MSVC da build passou com 27 blocos `PASS`, nenhum `FAIL` e código de saída zero; CTest 4/4 em 6,34 s, repetido após o relink de 12:43 com o `runtime_flow_test` recompilado e os mesmos 27 blocos `PASS`; `runtime\DisneySkateRuntime.exe` relinkado duas vezes (90.932.224 bytes às 11:33, só com os contadores de estouro, e 90.933.760 bytes às 12:43, com os agregados de sessão) e conferido no binário: as linhas novas (`still running after`, `left mid-program after`, `vu0_over_slice=`, `vu1_truncated_jobs=`) estão todas presentes; o manifesto foi ressincronizado e `--verificar` conferiu 7.568 arquivos com `RESULTADO: pacote pronto para jogar`. Medido em jogo em 01/12/2026 em quatro sessões com `DISNEY_DIAG_MENU_INPUT=1` e o ambiente do iniciador (`DISNEY_RENDERER=gpu`, `DISNEY_NATIVE_VBLANK=1`, `PS2X_GS_HW_SCALE=1`, `PS2X_GS_DIRECT_PRESENT=0`), que entram no nível por volta do quadro 2.700: 5.400 quadros em 93,18 s (`gameFps=60,02`) fecharam `vu0_runaway=0 vu1_truncated_jobs=0`; 6.000 quadros em 103,30 s com `DISNEY_HANG_DIAGNOSTICS=1` contaram **1.040.459** chamadas de VU0, ou seja, o caminho `VCALLMS` é exercitado de verdade — e do boot até o menu a contagem é **zero**, o que descarta medir isso sem o nível aberto; 4.200 quadros com `DISNEY_EXPERIMENT=budget` gravaram `exp3-vu-budget.csv` com 195.554 entradas de VU0 de máximo **136** ciclos e 204.446 de `VU1-MSCAL` de máximo 4.219, nenhuma com `budget_hit`, amostra que satura no teto compartilhado de `DISNEY_EXPERIMENT_MAX=400.000` linhas. A sessão final, com o executável de 12:43 e os agregados novos impressos sem nenhum gate, fecha 6.000 quadros em 102,25 s com `[vu-budget] vu0_entries=1009444 vu0_max_cycles=136 vu0_over_slice=0 vu1_jobs=936211 vu1_max_cycles=4219 vu0_runaway=0 vu1_truncated_jobs=0`, e o contador independente do diagnóstico de travamento marca exatamente as mesmas 1.009.444 chamadas. **Nenhuma entrada de VU0 passou de 136 ciclos — um terço da fatia de 4.096 — e nenhum job de VU1 passou de 4.219 contra os 65.536 do orçamento**, então nessa amostra a primeira fatia sempre terminava o microprograma e o laço novo nunca itera: a correção elimina a devolução de estado incompleto, mas não é causa de sintoma visível algum. `gameFps=59,99` com 58,68 quadros/s de parede contra os 58,67 medidos em 30/11, e a colisão continua equilibrada (`path=pool captures=53478 releases=53478 frame-misses=0 outside-misses=0`, `path=spatial captures=3350 releases=3350`). O que **não** foi medido: como nenhuma entrada real passou do orçamento, o comportamento retomado só tem evidência offline, pelo corte forçado do teste; as fases, telas e objetos fora desta amostra do script de menu não foram percorridos; VU1 não tem teste offline equivalente porque não há captura de job versionada (`last-vu-job.bin` só é gravada com o diagnóstico de travamento ligado) nem imagem de 16 KiB do VU1 no repositório; a comparação com PS2 real segue indisponível nesta máquina.
- **Reproduzibilidade da regeneração do AOT:** em 01/12/2026 o AOT foi regenerado por completo a partir do ELF e do CSV atuais, para responder se a tree em produção estava desatualizada em relação ao recompiler fixado. Duas coisas **quebram** o caminho documentado: (a) `scripts/Recompilar.ps1:35-38` grava um TOML plano, sem a tabela `[general]`, e o `ConfigManager` atual exige `toml::find(data, "general")` (`tools/PS2Recomp/ps2xRecomp/src/lib/config_manager.cpp:38`), então o passo 3 morre em `toml::value::at: key "general" not found` — o script não foi corrigido, ficou fora do escopo; (b) caminho absoluto com acento faz o carregamento do ELF falhar (`Could not load ELF file`), e gravar fora do workspace falha (`Failed to open file for writing`). O que funciona: partir do `recomp/ghidra.toml` trocando as três chaves por caminhos **relativos** e rodar o `build/ps2recomp/ps2xRecomp/Release/ps2_recomp.exe` com a raiz do projeto como diretório atual; em 2 min 32 s ele processou as 41.864 funções. Nessa primeira forma a tree **perde os 55 stubs de syscall**: `scripts/rebuild_functions_csv.py:18-19` só grava linhas para arquivos anotados com `// Function:`/`// Address:`, e 56 dos 41.880 `.cpp` da tree — os 55 stubs e mais um — não têm nenhuma das duas anotações, por isso não existe nenhuma linha do CSV cobrindo `0x2c9b60`–`0x2ca3e0`; sem a linha, o endereço nunca vira função descoberta e o call site cai no `dispatchGuestBranch` genérico em vez da chamada direta ao stub. Tentar o atalho de listar esses endereços em `entry_points` foi testado e **não** serve: o corpo promovido começa em `0x2c9b80`, o `start` não bate com `m_stubFunctionStarts` (`ps2_recompiler.cpp:2224`) e saem arquivos recompilados (`entry_2c9b60_0x2c9b80.cpp`) em lugar dos despachantes. O que restaurou os stubs foi alimentar o recompiler com um CSV derivado — as mesmas 41.824 linhas mais 55 linhas `Nome,0xSTART,0xNEXT,tamanho`, com o nome tirado do próprio arquivo de stub da tree ativa — e reaplicar `scripts/prepare_guest_entries.py --patch-collision-only`. Resultado da conferência byte a byte: 41.867 arquivos gerados, **0** arquivos novos que a tree ativa não tenha, 16 arquivos só na ativa (os corpos do bloco relocado em `0x303910`, de 23/11, exigidos por `src/host/guest_entries.cpp:47-57` e por `CMakeLists.original-aot.txt:41`) mais `movie_trace.h` (28/11); dos 91 arquivos que diferem, em **todos** a versão ativa é superconjunto da gerada: 3 carregam os fixes funcionais de FMV marcados como `HLE-port` (ejeção da entrada mais velha da fila PTS em `FUN_00118210_0x118210.cpp`, prazo `2000` → `15000` em `entry_00115f1c_0x115f1c.cpp`, tratar a marca de fim de filme como despachada em `entry_00115f80_0x115f80.cpp`), 4 carregam a sonda `ps2ExpVectorAccess` do `VLQI`/`VSQI` e 84 carregam traços ativados por variável de ambiente. Nenhum arquivo tem linha nova que falte na tree ativa, ou seja, **o AOT em produção já estava em dia com o recompiler**, e `src/generated-ghidra` não foi alterado (0 arquivos com data de 01/12/2026). Como esses 91 patches e os 16 corpos do bloco relocado não são reproduzíveis pelo pipeline, regenerar o AOT sem a árvore de referência continua destruindo trabalho: o merge feito aqui manteve a versão ativa em cada um dos 91. Os lotes foram regerados em diretório à parte: mesmos 328 `guest_NNNN.cpp`, mesmas 41.791 linhas de `#include` e a mesma associação arquivo→lote; 3 lotes (`guest_0255`, `guest_0293`, `guest_0294`) diferiam apenas na ordem das inclusões, e `build/guest-batches` foi atualizado. Compilação: `scripts/Compilar-Candidato-Original.ps1` terminou com código zero, sem `: error` e sem aviso de compilador; `runtime\DisneySkateRuntime.exe` foi relinkado (90.931.712 bytes, 10:11, ante 90.929.152 de 30/11 23:52) e o `Disney's Extreme Skate Adventure.exe` da raiz também (1.401.344 bytes, 10:12, que era de 29/11). Testes: CTest em `build/port` passou 4/4 (`runtime_flow`, `graphics_driver`, `native_load_decompress`, `DisneyLauncherTests`) em 6,90 s; `--atualizar-manifesto` seguido de `--verificar` conferiu 7.568 arquivos com `RESULTADO: pacote pronto para jogar`. O que **não** foi medido: o jogo não foi aberto nesta sessão, portanto o efeito do relink na gameplay continua pendente; e a regeneração foi conferida só contra a tree ativa local — não contra PS2 real.
- **Alinhamento forçado de 16 bytes em `LQ`/`SQ`:** em 05/12/2026 foi importada a correção do PR #400 do PS2Recomp upstream (commit `1acce17`, um único commit à frente do pino `e563698`, que **não** foi movido), aplicada nos caminhos que este build compila e não nos arquivos do upstream. O R5900 descarta os 4 bits baixos do endereço efetivo de `LQ`/`SQ` — o alinhamento de 16 bytes é forçado, nunca cobrado com exceção. O caminho é real neste jogo: `src/generated-ghidra/FUN_002def58_0x2def58.cpp` é o memcpy quadword da libc da Sony, com o `mtsab` gravando `sa = (addr & 0xF) * 8` em `:1906`, dois `READ128` de ponteiros arbitrários em `:1910` e `:1918`, o reparo das faixas por `PS2_QFSRV` em `:1926` e os dois `WRITE128` em `:1938`/`:1946`; com acesso byte a byte o bloco copiado chega deslocado exatamente do reparo que o `$sa` espera. O que mudou: `Ps2FastRead128` (`tools/PS2Recomp/ps2xRuntime/include/ps2_runtime_macros.h:490`) e `Ps2FastWrite128` (`:568`) passaram a mascarar `addr & ~0xFu` antes de `PS2_RAM_MASK`; em `native/original/graphics/native_memory.cpp` o throw `"Unaligned 128-bit …"` de `read128` (`:839-846`) e de `write128` (`:1071-1077`) virou a mesma máscara, aplicada antes de `translateAddress`, antes da comparação com os FIFOs VIF (`0x10004000`/`0x10005000`) e antes de `markModified`. Consequência direta: `PS2Runtime::Load128` (`src/host/pc_runtime.cpp:2548`) e o correspondente `Store128` deixaram de receber a exceção que era convertida em `EXCEPTION_ADDRESS_ERROR_LOAD` (`:2556`), sinal que o hardware não produz, e `raiseCop0Exception` só grava `cop0_epc`/`cop0_cause`/`EXL` e salta para o vetor sem imprimir nada. Varredura do que é compilado: 62.023 sítios `READ128`/`WRITE128` em 11.910 arquivos de `src/generated-ghidra`, **todos** com endereço formado por expressão e nenhum literal, mais 148 chamadas `FAST_READ128`/`FAST_WRITE128` de endereço constante em `src/generated-ghidra` e `native/` — 64 endereços únicos, **todos** múltiplos de 16. Por isso a máscara entrou nos dois helpers de runtime em vez do tradutor: cobre as duas formas de emissão e é invisível para o que já está alinhado. Como a truncagem é silenciosa dos dois lados, entraram contadores — `lqTruncated`, `sqTruncated`, `lqTruncatedFirst`, `sqTruncatedFirst` e o helper `NoteTruncatedQuadAccess` em `tools/PS2Recomp/ps2xRuntime/include/runtime/ps2_profile.h:24-33`, chamados pelos quatro caminhos alterados; a linha `[quad-align] lq_truncated=… lq_first=… sq_truncated=… sq_first=…` sai de `printQuadAlignStats()` (`src/host/pc_runtime.cpp:155`) em três pontos: o bloco do quadro final (`:3386`, o único alcançável numa sessão limitada, porque o encerramento usa `std::_Exit(75)` em `:3393`), o despejo periódico de 2 s (`:3421`) e o encerramento normal (`:3448`). A árvore vendada é customizada por `vendor/PS2Recomp-port.patch` (aplicado por `scripts/Bootstrap-PS2Recomp.ps1`), então as duas seções afetadas foram regeneradas dentro dele: os hunks de `ps2xRuntime/include/ps2_runtime_macros.h` e a seção de arquivo novo de `runtime/ps2_profile.h`, 54 linhas a mais no patch; `git apply --reverse --check` contra o checkout atual devolve zero, e a aplicação das duas seções sobre uma extração limpa de `e563698` (`git archive`) reproduz o `ps2_runtime_macros.h` alterado byte a byte. Regenerar o patch inteiro foi descartado porque a árvore vendada carrega divergência local não relacionada e seções de arquivo novo que um `git diff` puro descartaria — e o arquivo de trabalho tem 43 seções `diff --git` contra 40 da versão commitada, com `ps2_runtime_macros.h`, `Kernel/Stubs/VU.cpp` e `special_translator.cpp` ainda sem commit, o que significa que um clone limpo + `Bootstrap-PS2Recomp.ps1` hoje perde essas três correções. Validação em 05/12/2026: entrou `tests/test_quad_align.inl`, incluído em `tests/runtime_flow_test.cpp:1635` e chamado em `:1941` sob o gate `DISNEY_TEST_ORIGINAL_AOT`, com 12 asserções — `Ps2FastRead128`/`Ps2FastWrite128` em `0x4008` servindo e sobregravando o quadword de `0x4000` e deixando `0x4010` intacto; os macros `READ128`/`WRITE128` pelas mesmas identidades de ponteiro que um corpo recompiled declara (`runtime`, `ctx`, `rdram`) com a aritmética `ADD32(GPR_U32(…), 0)` do memcpy; `read128`/`write128` em endereço especial do scratchpad, a rota que lançava; e os contadores por direção com o primeiro endereço gravado. Duas correções foram necessárias durante a escrita do teste — os operandos do caminho de endereço especial precisavam ficar fora da fronteira de 16 bytes, e os macros exigem ponteiros, não valores — e a primeira versão falhou de verdade, o que mostra que as asserções pegam. `runtime_flow_test` recompilado pelo MSVC da build passou com 29 blocos `PASS`, nenhum `FAIL` e código de saída zero. O que **não** foi alterado, com o motivo: `tools/PS2Recomp/ps2xRuntime/src/lib/ps2_memory.cpp` mantém os dois throws (`:838`, `:1068`), que é onde o upstream corrigiu, porque `CMakeLists.original-aot.txt` exclui esse arquivo do `ps2_runtime` e compila `native/original/graphics/native_memory.cpp` no lugar — mexer ali não mudaria o executável; `publicacao-candidata/` continua com o par antigo por ser snapshot congelado e ignorado pelo git; `WRITE128` ainda entrega o endereço cru para `ps2TraceGuestWrite` (`tools/PS2Recomp/ps2xRuntime/include/ps2_runtime_macros.h:690`), então um traço de escrita 128-bit mostraria o endereço desalinhado enquanto os bytes caem no quadword alinhado — ponta conhecida, fora do escopo pedido; e a correção do tradutor de constantes não foi portada porque nenhuma constante emitida no que é compilado está fora do alinhamento. O que **não** foi medido: nenhum dos 400 arquivos de `analysis/` contém a string `Unaligned 128-bit`, e agora se sabe por quê — a mensagem moria dentro de `Load128`/`Store128` e o salto para o vetor não imprime, então a ausência dela nunca foi evidência de que o caminho não disparava; o caminho é **alcançável**, não **observado**, e o `[quad-align]` ainda não tem leitura em sessão. Nenhuma gameplay foi aberta depois da mudança, e a evidência de sintoma vem do upstream, medida em Medal of Honor: Vanguard (`SLUS_215.97`, `sub_003553F0` com a recarga BRGR 8 bytes atrasada e `memcpy` estourando para `n = -1784`), não neste jogo; a comparação com PS2 real segue indisponível nesta máquina. Ainda em 05/12/2026, ao reclassificar os PRs por arquivo compilado, o censo foi refeito e **confirmou** o fechamento: as anotações de desmontagem de `src/generated-ghidra` têm `lq` 40.403, `sq` 21.579, `lqc2` 119 e `sqc2` 100 ocorrências, e `LQC2`/`SQC2` são emitidos como `ctx->vu0_vf[n] = _mm_castsi128_ps(READ128(...))` (`src/generated-ghidra/FUN_00109f48_0x109f48.cpp:26`), ou seja, entram pela mesma macro. Todos os acessos de 128 bits do código gerado passam por `READ128`/`WRITE128` (40.522 + 21.649 chamadas, contando as `FAST_*`), que só têm dois destinos: `Ps2FastRead128`/`Ps2FastWrite128`, mascarados, e `PS2Runtime::Load128`/`Store128` → `PS2Memory::read128`/`write128`, também mascarados; os 30 `runtime->Load128`/`Store128` diretos do código gerado usam duas constantes — `0x10005000` (10 sítios) e `0x10007010` (20) — ambas múltiplas de 16 e `_mm_loadu_si128` cru aparece **zero** vezes nos corpos gerados. Por isso o PR #319 — mascarar `PS2_QWORD_ADDR` dentro das próprias macros — **não** foi portado: a regra já existe nos dois destinos de cada rota e movê-la para a macro tiraria o endereço desalinhado do ponto onde o contador é incrementado. A ponta solta do parágrafo anterior, o endereço cru que `WRITE128` entrega a `ps2TraceGuestWrite`, foi conferida e não é ponta: a função é um stub com todos os parâmetros `(void)` e o comentário `TODO we dont need this anymore so on next release it will be deleted` (`native/original/vu/include/ps2_runtime.h:241-257`). O que faltava era a rota do interpretador de contingência: as linhas `LQ`/`SQ` do interpretador (hoje `src/host/ps2_ee_interpreter.cpp:591-592`) descartavam `addr[3:0]` **antes** de chamar a macro, duplicando a regra e mantendo um `LQ`/`SQ` interpretado fora de `[quad-align]`; a máscara saiu de lá e entraram 4 asserções em `tests/test_quad_align.inl` — `lq $t0, 8($t1)` com `$t1 = 0x4000` serve o quadword de `0x4000`, `sq $t0, 0x18($t2)` grava em `0x4010` (`ram[0x4010] = 0x40`, `ram[0x4018] = 0x48`, `ram[0x4020]` zero e a origem intacta), e `lqTruncated`/`sqTruncated` sobem com as duas truncagens interpretadas. Nada disso foi compilado nem medido em jogo.
- **MPG do VIF com envoltória na micro memória e `PMODE` pelo caminho A+D do GIF:** em 05/12/2026 foram portadas duas correções do PS2Recomp upstream que **não** estão no pino: o PR #437 (commit `9023b80`, *wrap VIF MPG uploads within micro memory*) e o PR #401 (commit `255264d`, *route GIF A+D 0x58 PMODE writes to the privileged register file*). `git merge-base --is-ancestor` contra `e563698` devolve falso para os dois — eles só existem como `refs/remotes/pr/437` e `refs/remotes/pr/401`, fetchados offline. O que cada uma conserta: o `MPG` grava micro-instruções de 8 bytes num anel, então um upload mirando o topo da micro memória do VU continua no endereço `0` em vez de parar ali — o port truncava o resto; e a escrita de `PMODE` que chega pelo caminho de registradores A+D do GIF (offset `0x58`) caía no `default: break;` do `writeRegister`, de modo que o `pmode` lido pelo pedido de exibição nunca era o que o jogo escreveu. Onde entrou: o helper `uploadMicroMemory` em `tools/PS2Recomp/ps2xRuntime/src/lib/ps2_vif1_interpreter.cpp:192-202` (com `#include <algorithm>` em `:4`), chamado pelo `MPG` do VIF0 (`:405-416`, destino `(imm & 0x1FF) * 8 & (PS2_VU0_CODE_SIZE - 1)`) e pelo do VIF1 (`:701-712`, destino `imm * 8 & (PS2_VU1_CODE_SIZE - 1)`); e o `case 0x58` em `tools/PS2Recomp/ps2xRuntime/src/lib/gs/gs_frontend.cpp:1523-1529`, que escreve `m_privRegs->pmode`. Os dois arquivos estão compilados — `ps2_runtime.vcxproj:373` e `:343` listam `ps2_vif1_interpreter.cpp` e `gs_frontend.cpp` com caminho absoluto dentro de `tools/PS2Recomp`, e `build/port/upstream` é só o diretório binário do `add_subdirectory`, ou seja, não existe cópia a ressincronizar antes do build. Desvios deliberados do PR, com o motivo: a máscara `imm & 0x1FFu` do VIF0 foi mantida (o PR a removeu), e o clamp de bytes disponíveis foi mantido — o PR trocou por `if (sizeBytes - pos < mpgBytes) break;`, que descarta o comando inteiro quando a payload é mais curta que `num * 8` — enquanto aqui continuou `copyBytes = min(available, mpgBytes)` seguido de `pos += mpgBytes; if (pos > sizeBytes) break;`. Os dois caminhos são silenciosos, então entraram contadores: `mpgWrapped` e `pmodeViaGif` em `tools/PS2Recomp/ps2xRuntime/include/runtime/ps2_profile.h:39-40`, impressos pela linha `[vif-gs-parity] mpg_wrapped=… pmode_via_gif=…` dentro de `printQuadAlignStats()` (`src/host/pc_runtime.cpp:159-160`) nos três pontos que já chamavam a função — bloco do quadro final (`:3408`), despejo periódico de 2 s (`:3443`) e encerramento normal (`:3470`). Regressão em `tests/test_vif_parity.inl`, incluído em `tests/runtime_flow_test.cpp:1636` e chamado em `:1943-1944` sob o gate `DISNEY_TEST_ORIGINAL_AOT`: 10 `check()` em duas funções — VIF1 cru com `cmd = (0x4A << 24) | 0x7FE | (8 << 16)` (destino `16368`, 64 bytes → 16 até a borda e 48 a partir do endereço `0`), VU0 com `cmd = (0x4A << 24) | 0x1FF | (4 << 16)` (destino `4088`, 32 bytes → 8 e 24), `mpgWrapped` com `+1`, e `runtime.gs().writeRegister(0x58, 0x000000440000003F)` voltando em `memory().gs().pmode` com `pmodeViaGif` `+1`; o cálculo da janela do VU0 precisou de refação durante a escrita, porque a primeira versão supunha 16 bytes enrolados. Os testes equivalentes do upstream foram para `ps2xTest/src/ps2_memory_tests.cpp` (88 linhas) e `ps2xTest/src/ps2_gs_tests.cpp` (36), e `ps2xTest` não é referenciado por `CMakeLists.original-aot.txt` (zero ocorrências) — por isso a regressão entrou no teste do projeto. Validação do patch: as três seções afetadas foram regeneradas e uma seção nova entrou, o arquivo ficou com 43 seções `diff --git`; `git apply --reverse --check` dentro do clone devolve zero e uma extração limpa de `e563698` (`git archive`) + `git apply -p1` devolve zero e reproduz os 43 arquivos com o mesmo conteúdo da árvore de trabalho — 38 byte a byte e 5 apenas diferentes no final de linha, porque `core.autocrlf=true` nesta máquina faz o `git apply` criar os arquivos novos com CRLF onde a árvore local tem LF (conferido com os CR removidos). `ps2_profile.h` foi convertido para CRLF para bater byte a byte. Método: a mesma checagem feita **dentro** de `build/` devolve `--stat` com `0 files changed` e saída zero sem tocar em nada — não prova nada; precisa rodar num diretório fora de qualquer repositório. O que **não** foi medido: nada disso foi compilado — o `runtime_flow_test` com as duas funções novas nunca rodou, `mpgWrapped`/`pmodeViaGif` não têm nenhuma leitura de sessão, e a correção não foi confrontada com PS2 real; a evidência de sintoma vem do upstream, não deste jogo.
- **`MOVZ`/`MOVN` de 64 bits nos corpos recompiled:** em 05/12/2026 foi corrigida a emissão da moção condicional. No R5900, `MOVZ`/`MOVN` movem apenas o dobro de baixa e preservam a metade alta de `rd` — o PCSX2 faz `GPR.r[rd].UD[0] = GPR.r[rs].UD[0]`. A condição já era testada em 64 bits (`GPR_U64`), o que estava errado era a moção: `SET_GPR_VEC(ctx, rd, GPR_VEC(ctx, rs))` copia os 16 bytes e apaga a metade alta do par, onde vivem os dados do registro vizinho na convenção SIMD do EE. O tradutor `tools/PS2Recomp/ps2xRecomp/src/lib/special_translator.cpp:124-126` foi alterado para emitir `SET_GPR_U64(ctx, rd, GPR_U64(ctx, rs))` e entrou como 43ª seção de `vendor/PS2Recomp-port.patch`; ele **não** participa do build do runtime (zero ocorrências no `ps2_runtime.vcxproj`), então essa edição só vale para uma regeneração futura do AOT. Como `src/generated-ghidra` é ignorado pelo git (`.gitignore:103`, 41.880 `.cpp` locais) e a regeneração do AOT é lossy, a árvore em build foi reescrita no lugar por `scripts/patch_movz_movn_64bit.py` — idempotente, `--apply` explícito, dry-run por padrão, e ancorado no comentário de desmontagem do Ghidra (`// 0x<endereço>: 0x<palavra>  movz|movn …`) para não tocar em nenhum `if` parecido que não seja instrução. Resultado medido: 2.501 sítios em 1.640 arquivos; depois de `--apply` restam zero sítios na forma antiga e a contagem da forma nova (`GPR_U64` na condição + `SET_GPR_U64`) é exatamente 2.501; amostra conferida em `src/generated-ghidra/FUN_00103358_0x103358.cpp:45`. Como `scripts/prepare_batches.py` agrupa **todos** os `*.cpp` de `src/generated-ghidra` em blocos de 128, exceto as fontes listadas em `recomp/host-bridges.json` (`excludedSources`), os arquivos alterados continuam entrando nos 328 batches de `build/guest-batches`. O que **não** foi medido: nenhum dos 2.501 sítios foi executado depois da reescrita — não houve build nem sessão nesse dia —, e a lista de quais funções alcançam esses caminhos só sai de um traço, ainda não coletado.
- **Sondas de despacho, de `SetupThread` e dos modos de CHCR:** em 05/12/2026 entrou só observabilidade, nenhuma mudança de comportamento. Derivadas do PR #398 (`1468fac`), portadas para arquivos do projeto e não para o upstream: `[dispatch-yield] src=… target=… kind=… ra=… sp=…` em `src/host/pc_runtime.cpp:1676-1688`, no ponto de `PS2Runtime::dispatchGuestBranch` onde o checkpoint do agendador vence entre funções (`EeScheduler::kGuestDispatchCycles` = 8 ciclos, `tools/PS2Recomp/ps2xRuntime/include/runtime/ee_scheduler.h:268`); `[dispatch-pc0] src=… target=… kind=… stop=… ra=… sp=… v0=… a0=…` em `:1789-1800`, quando o PC vai a zero; e `[setup-thread] stack=… stack_size=… cur_sp=… -> sp=… base=…` em `src/host/kernel_system.cpp:560-563`, logo antes de `scheduler.setupCurrentThread` (`:564`). As três linhas são gateadas por `disney::diagnostic_flags::portDiagnostics()`/`traceVu()` (`native/original/diagnostic_flags.h:8`, `:20`) com teto de 24 ocorrências cada, porque o despacho é o laço mais quente do processo. A âncora de pilha do mesmo PR (`sp = PS2_RAM_SIZE - 0x10`, `initialStack = sp - stackSize`) **não** foi portada: o `SetupThread` atual ancora em `PS2_RAM_SIZE - requestedSize` ou `stack + size` (`src/host/kernel_system.cpp:491-546`) e nenhuma leitura de `[setup-thread]` existe ainda para dizer qual das duas o jogo espera. Também em 05/12: histograma dos modos de CHCR, porque o DMAC só tem implementação para dois dos quatro — `DisneyHang::dmacChcr`, `dmacMode[4]` e `dmacFirstUnsupported` em `src/host/hang_diagnostics.h:51-64`, chamados por `native/original/graphics/native_memory.cpp:1317` (toda escrita de CHCR com STR na janela `0x10008000`–`0x1000F000`, inclusive os canais que hoje não fazem nada) e por `src/host/pc_runtime.cpp:2672` (`kickGifDmaChainFromMMIO` escreve o CHCR do GIF direto em `writeIORegister` e não passa pelo filtro da `writeWord`), impressos no fim da linha `[hang-dma] … modes=N0/N1/N2/N3 firstUnsupported=<modo><base>` (`src/host/hang_diagnostics.h:171`) sob `DISNEY_HANG_DIAGNOSTICS`. A pergunta que a sonda responde: `native_memory.cpp:1344` decodifica `mode = (chcr >> 2) & 0x3` e só existem ramos `mode == 0` (`:1346`) e `mode == 1` (`:1350`) — não há nenhum `mode == 2` nem `mode == 3` no arquivo, e os canais SPR só andam com `mode == 0` (`:1657-1658`), então um CHCR cross-chain ou MFIFO é descartado em silêncio; antes de escrever MFIFO, é preciso ver se o jogo pede. O que **não** foi portado, com o motivo: o PR #380 já está satisfeito — `GifArbiter::submitDirect` passa direto quando a fila está vazia e o `drainImmediately` cobre o resto; o PR #367 (renumeração de INTC) fica de fora porque nenhum fonte do repositório chama `AddIntcHandler_0x2c9c40`, o `dispatchIrq` daqui filtra pelo bit real (`src/host/pc_scheduler.cpp:1353`, máscara montada em `:1330-1347`) enquanto o upstream numera INTC 4/5, e o log `[irq-register] dmac=%d cause=%u handler=%08x available=%d` (`:1281`) já responde a dúvida numa sessão limitada. O que **não** foi medido: nenhuma dessas linhas foi vista em execução — o dia terminou sem build, `runtime/DisneySkateRuntime.exe` não existe no diretório porque a build interrompida em 05/12 destruiu o executável de 01/12, e as cópias utilizáveis restantes são `build/package/`, `build/collision-retest-package/` e `dist/DisneySkate-0.5.0-portable.zip`, todas anteriores a estas edições.
- **Interpretador EE de contingência para código montado em RAM:** em 05/12/2026 foi portado o item 4 da lista de arquitetura, o `ps2_ee_interpreter.cpp` do PR #396 do PS2Recomp (662 linhas em upstream, `ps2xRuntime/src/lib/`), para arquivos do próprio projeto: `src/host/ps2_ee_interpreter.cpp` (713 linhas) e `src/host/ps2_ee_interpreter.h` novos, uma linha de `target_sources` em `CMakeLists.legacy.txt:55`, e ligações em `src/host/pc_runtime.cpp`, `src/host/pc_scheduler.cpp` e `native/original/vu/include/ps2_runtime.h`. O que resolve: código que o jogo constrói em RAM e que não tem função recompiled caía em `reportMissingFunction` e, com a política padrão `Stop`, derrubava a thread; agora esse endereço é executado instrução por instrução até chegar a uma função recompiled. O gate é `!hasFunction(pc) && (pc&3)==0 && 0x00100000 <= pc < PS2_RAM_SIZE && !isCodeAddress(pc)`, isto é, abaixo de 1 MB (o kernel, onde handler de interrupção retorna) e dentro de região já analisada pelo `isCodeAddress` continuam reportando função ausente, como antes. Desvios do upstream, todos justificados por leitura do código daqui: (1) `ps2HasRecompiledFunction` virou `PS2Runtime::hasFunction`, que também enxerga `registerFunction`/`registerFunctionRange` usados por `src/host/guest_entries.cpp`; (2) `MOVZ`/`MOVN` já saem na forma de 64 bits do R5900, porque o PR #396 ainda movimenta os 128 bits — o mesmo bug do item acima, agora do lado do interpretador; (3) o sinal de unwind é `thread_local`, como `guestCallDepth`, e não membro do runtime; (4) COP0 `Count` avança com os ciclos cobrados no próprio interpretador (checkpoint de 32 instruções) porque o `EeScheduler` daqui não expõe getter de ciclos — não é o rebase no contador do scheduler que o PR faz; (5) a regra deliberada do projeto de "PC igual à entrada não é retorno" foi mantida, só com o flag de unwind acrescentado. Observabilidade criada: `[ee-interp] entry=.. pc=.. ra=.. sp=..` para as 8 primeiras entradas, uma única linha `[ee-interp] running guest code at 0x..`, e a linha de contadores (`entries`, `instructions`, `exits recompiled|range|checkpoint|unwound`, `first=`) impressa nos três pontos onde `printQuadAlignStats()` já era chamado. `DISNEY_NO_EE_INTERPRETER` (`native/original/diagnostic_flags.h`) desliga o gate e volta ao comportamento anterior. Onde o gate **não** foi aplicado de propósito: `src/host/kernel_system.cpp:411` e os registros de handler em `src/host/pc_scheduler.cpp:1138`/`1277`/`1367`/`2016` continuam só com `hasFunction`, para que um ponteiro de handler absurdo seja reportado em vez de executado. Teste novo `tests/test_ee_interpreter.inl` (133 linhas, 25 `check()` em 3 funções, incluído em `tests/runtime_flow_test.cpp:1637` e chamado em `:1946-1948` sob `DISNEY_TEST_ORIGINAL_AOT`): o gate em si, um trecho com ADDIU/SW/LW/BNE tomado e não tomado com delay slot de BNE e de JR saindo pelo endereço fora do gate, e a metade alta preservada em MOVZ/MOVN. **Nada foi compilado neste turno.**
- **Paridade MMI, COP2, `LQC2` e `SQC2` no interpretador EE:** em 05/12/2026 o interpretador de contingência deixou de tratar como não implementados os grupos que os próprios corpos recompiled do jogo emitem, fechando o item 9 da lista de arquitetura. O censo foi feito decodificando a palavra de 32 bits de cada anotação de desmontagem em `src/generated-ghidra` (41.883 arquivos): **965 sítios de MMI** (opcode `0x1C`) distribuídos por `MMI0` 326, `MMI1` 178, `MMI2` 145, `MMI3` 139, `MULT1` 31, `MADD` 24, `PSRLH` 100, `PSLLH` 8, `PSRAH` 8 e `MFHI1`/`MTHI1`/`MFLO1`/`MTLO1` 6 — e **nenhum** sítio em `PLZCW`, `MADDU`, `DIV1`, `MADD1`/`MADDU1`, `PMFHL`/`PMTHL` nem nos shifts empacotados de palavra; **641 sítios de COP2** (opcode `0x12`), dos quais 137 são transferências (`qmtc2` 81, `qmfc2` 27, `cfc2` 15, `ctc2` 14) e 4 são `vcallms`; **119 `lqc2` e 100 `sqc2`**. Cruzamento do censo com a lista implementada, par a par `(funct, sa)`: os 965 sítios de MMI caem **todos** em entradas cobertas, porque `MMI2` só aparece com `sa` 0x08/0x09/0x0E/0x12/0x13 e `MMI3` só com 0x0E/0x12/0x13/0x1B — o que dispensa `PMADDW`, `PSLLVW`, `PMSUBW`, `PINT*`, `PMULT*`, `PDIV*`, `PECH` e `PEXCW` neste jogo. O que mudou em `src/host/ps2_ee_interpreter.cpp` (713 → 874 linhas): o bloco `case 0x1C` (`:432-567`) ganhou os quatro sub-switchs por `sa` — MMI0 em `:476`, MMI1 em `:505`, MMI2 em `:529`, MMI3 em `:540` — e os shifts `PSLLH`/`PSRLH`/`PSRAH`/`PSLLW`/`PSRLW`/`PSRAW` em `:557-562`, cada linha repetindo a emissão de `tools/PS2Recomp/ps2xRecomp/src/lib/mmi_translation_helpers.cpp` para a mesma sub-instrução; entrou `case 0x12` (`:349-419`) com `QMFC2`/`CFC2`/`QMTC2`/`CTC2`, os registradores de controle que `vu_translator.cpp` expõe (16, 17, 18 com a máscara de 24 bits, 20, 21, 22, 26, 27, 28 com `& 0xC0C`, 29, 31), `BC2` reportado e `VCALLMS` despachando por `runtime->executeVU0Microprogram`; `LQC2` entrou em `:672` e `SQC2` em `:684`, ambos pelas macros `READ128`/`WRITE128` já mascaradas do item de alinhamento. Três pontos que só a palavra do jogo resolve: `QFSRV` usa o registrador `$sa` (`ctx->sa & 0x7F`) e não o campo `sa` da instrução (`src/host/ps2_ee_interpreter.cpp:525`); `PS2_PEXTLB`/`PS2_PEXTLW`/`PS2_PCPYLD` já inverem a ordem dos operandos dentro do macro (`tools/PS2Recomp/ps2xRuntime/include/ps2_runtime_macros.h:123-127`), então o interpretador passa `(rs, rt)` como o tradutor; e **`SQC2` é opcode `0x3E`, não `0x3A`** — `OPCODE_SDC2 = 0x3E` e `OPCODE_SQC2 = OPCODE_SDC2` em `tools/PS2Recomp/ps2xRecomp/include/ps2recomp/instructions.h:122-126`, confirmado na palavra `0xFA060000` (`sqc2 $vf6, 0x0($s0)` em `0x141680`), cujo corpo recompiled é `WRITE128(ADD32(GPR_U32(ctx, 16), 0), _mm_castps_si128(ctx->vu0_vf[6]))` em `src/generated-ghidra/FUN_00141138_0x141138.cpp:1363`. A primeira versão portada usou `0x3A` e a asserção do teste apanharia: o store nunca aconteceria. `VCALLMS` conferido do mesmo jeito — `0x4A0001B8` em `src/generated-ghidra/entry_0016247c_0x16247c.cpp:29-31` emite `{ ctx->vu0_tpc = 0x30; runtime->executeVU0Microprogram(rdram, ctx, 0x30); }`, exatamente a forma portada, com o endereço vindo de `((word >> 6) & 0x1FF) << 3`. Limite deixado de propósito: os sítios de **aritmética macro do VU0** — 498 por mnemônico no censo (`vsub*` 116, `vadd*` 106, `vmadd*` 105, `vmul*` 77, `vmove` 68, `vmr32` 6, `vnop` 6, `vwaitq` 3, `viaddi` 2, `vopmula`/`vopmsub` 3, `vsqi` 3, `vlqi` 1, `vdiv` 1, mais 2 fora das listas) — continuam caindo em `reportUnimplemented(pc, word, "COP2 VU0 macro")` e viram NOP: reproduzi-los no interpretador seria duplicar as regras de máscara de campo e de destino de `vu_translation_helpers.cpp`, e não há interpretador macro de VU0 reaproveitável do lado do EE (`executeVU0Microprogram` roda microprograma, não instrução macro). Validação offline: `tests/test_ee_interpreter.inl` passou de 133 para 261 linhas e de 25 para 42 `check()` em 4 funções — a nova `testEeInterpreterPackedAndVU0Ops`, com 17 asserções, roda um programa de 18 palavras em `0x00400200` cobrindo `paddh`, `pextlb`, `pextlw`, `pcgth`, `psubb`, `qfsrv`, `ppacb`, `psrlh`, `psrah`, `psllh`, `ctc2` (inclusive em `$vi0`, ignorado), `cfc2`, `qmtc2`+`qmfc2` e `lqc2`+`sqc2` em endereço desalinhado, saindo por `jr $ra`; a chamada entrou em `tests/runtime_flow_test.cpp:1949`, sob o mesmo gate `DISNEY_TEST_ORIGINAL_AOT`. Os operandos de meia palavra são montados com `_mm_set_epi64x` porque o protótipo MSVC de `_mm_set_epi16` recebe `char` e truncaria o `0x7FFF` que exercita o estouro de `paddh`. O que **não** foi feito: nada compilado neste turno — o interpretador alterado e o teste novo nunca passaram pelo compilador; nenhuma sessão de jogo foi aberta; e como o gate do interpretador ainda não tem nenhuma leitura (`entries` nunca foi observado em sessão), esta paridade é equivalência **condicionada** a o caminho ser alcançado, não evidência de que ele alcança.
- **Reinício do `Timrman` no ciclo do match e latência de acordar do `DelayThread`:** em 05/12/2026 foram aplicadas, na cópia viva do projeto, as duas correções do PS2Recomp upstream dos PRs #447 e #448 — não em `tools/PS2Recomp/ps2xIOP`, que `CMakeLists.original-aot.txt:65` tira do link. `native/original/iop/runtime/src/emulator/imports/iop_timrman.cpp:439` passa a guardar `dueCycle`, o ciclo em que o timer venceu, e `:465` reinicia `counterBaseCycle` nele em vez de `currentCycle`, com a guarda `currentCycle - dueCycle < period`: se o serviço atrasou um período inteiro ou mais, o contador volta a `currentCycle` para não disparar rajada de callbacks vencidos. `native/original/iop/runtime/src/emulator/core/iop_kernel.cpp:18` introduz `kDelayThreadWakeLatencyCycles = 1466u`, somado em `:269` ao alvo de despertar do `DelayThread` — 558 ciclos para a thread ler o relógio do alarme depois da chamada e 908 para a interrupção do alarme devolvê-la ao thread, números medidos no upstream rodando o próprio kernel instrução por instrução sobre a RAM de IOP de dois save states do PCSX2. Estado do build, conferido por leitura: os dois arquivos entram na lib estática `DisneyOriginalIop` pelo glob de `native/original/iop/CMakeLists.txt:5`, mas o runtime consome a **pré-compilada** `build/native/native/original/iop/Release/DisneyOriginalIop.lib` (`CMakeLists.original-aot.txt:57`), cujo arquivo em disco é de 23/11/2026 — nenhuma das duas correções chega ao executável atual antes de a sub-build de `native/` rodar de novo e o runtime ser relinkado. Nenhuma das duas tem teste aqui: `native/original/iop/boot_test.cpp` (97 linhas) não menciona `Timrman` nem `DelayThread`, `tests/` não tem nenhuma referência a `Timrman`, e o `tests/iop_import_tests.cpp` da árvore vendada não é compilado neste projeto. O que **não** foi medido: o efeito das duas correções no jogo, offline ou em sessão, e a latência real de `DelayThread` neste título — o valor é o do upstream, não uma medição daqui.
- **Cadência do vblank após um atraso:** em 30/11/2026 foi portada do PS2Recomp upstream (commit `ccc1655`, PR #359, 24/11/2026 — um commit à frente do pino `e563698`, que **não** foi movido) a reancoragem do relógio do host em `EeScheduler::processDueDeadlines()`. O encadeamento anterior calculava o próximo `VBlankEnd` e o próximo `VBlankStart` a partir do `hostDeadline` do vblank que venceu; quando o vblank disparava mais de um período (16.667 µs) atrasado, ficava uma fila de prazos já passados que disparava em sequência assim que a carga caía, rodando o jogo mais rápido que o tempo real até quitar a dívida — o padrão de engasgo seguido de aceleração relatado na gameplay. Agora, se `now - hostDeadline > kVBlankPeriod`, a base passa a ser `now`; os deadlines em ciclos do guest continuam encadeados, então nada no virtual-ps2 vê a mudança. O patch foi aplicado em `src/host/pc_scheduler.cpp`, não no arquivo do upstream: `CMakeLists.legacy.txt:63` exclui `EeScheduler.cpp` do `ps2_runtime` e a linha 65 compila `src/host/pc_scheduler.cpp`, que reimplementa o método — por isso o `vendor/PS2Recomp-port.patch` não mudou. Validado offline em 30/11/2026: build Release sem erros, `runtime_flow_test` com 25 blocos `PASS` e nenhum `FAIL`, CTest 4/4, e a regressão de cadência fechou com `ticks=11 callbacks=10 deviceCycles=269` dentro da faixa `[8,16]` que ela exige; `runtime\DisneySkateRuntime.exe` foi relinkado no mesmo dia (21:00, 90.929.664 bytes). O que **não** foi medido: a regressão mantém os vblanks perto do próprio deadline, então ela prova que o caminho normal não mudou, mas não exercita o ramo de reancoragem; a melhora do engasgo em jogo continua pendente. Do restante do `ccc1655`, nada foi trazido porque o projeto substitui o código correspondente — os 33 arquivos de `ps2xIOP` ficam de fora (o build remove `ps2_iop`/`ps2x::iop` e linka `DisneyOriginalIop`), `ps2_memory.cpp`, `ps2_vu1_core/upper/lower.cpp` e `Kernel/Stubs/Pad.cpp` são excluídos por `list(FILTER ...)`, e `gs_cpu_backend.cpp` compila mas nenhum arquivo em `native/` ou `src/` o referencia, já que a apresentação passa por `native/original/graphics/gpu/gs_gl.cpp`.
- **Carregamento de fases:** a instrumentação por etapa separou resolução e leitura de arquivo, `sceCdRead`, espera de streaming e descompressão. O log existente registrou leitura de 0–17 ms, enquanto uma amostra de 1 s concentrou cerca de 93% do tempo quente em `FUN_00270f58` (`0x270f58`), o descompressor LZSS de dicionário de 4 KiB usado pelos carregadores de arquivo. Ele foi substituído por código nativo equivalente, com retomada cooperativa a cada 1 KiB de saída. `DisneyNativeLoadDecompressTest` passou para literais, backreferences, wrap do dicionário, entrada vazia, retomadas cooperativas e os cinco handlers internos de retomada; a eliminação do hitch ainda precisa ser medida no jogo.
- **Launcher experimental:** o programa de instalação exige o `BOOT2` exato e o SHA-256 de referência do ELF americano `SLUS_206.07`, extrai os arquivos com progresso, compara extrações por hash, configura o jogo e mostra logs. O pacote recebe um manifesto SHA-256; a abertura usa uma checagem rápida dos componentes, sem recalcular todos os hashes, e `--verificar` mantém a auditoria integral. Depois de recompilar o runtime, `--atualizar-manifesto` regera o manifesto sem pedir a ISO novamente. **Configurações → Desinstalar jogo** remove dados e assets gerados após confirmação, preservando launcher, runtime, saves, configuração e logs; bloqueios transitórios de arquivos são repetidos por alguns segundos. A verificação manual de atualizações mostra carregamento e um modal quando não há versão nova.
- **Atualizações mais seguras:** o launcher só aceita HTTPS e deriva o nome do instalador da tag do release, conferindo a URL oficial e o tamanho anunciado pelo GitHub. Antes de executar, exige uma assinatura Authenticode confiável do Windows. A Release 0.5.0 não é assinada; por isso, sua atualização automática fica indisponível e a troca deve ser manual.
- **Cartão de memória (memory card):** caminhos com drive, caminhos absolutos do Windows, caminhos que tentam sair da pasta (`..`) ou links externos agora são bloqueados. Leituras e escritas também verificam o intervalo inteiro de memória.
- **Controles:** teclado e controle têm mapeamento inicial, com posições baseadas em um controle tipo Xbox. Todo controle que expõe XInput funciona sem arquivo extra; os que só expõem DirectInput dependem de `gamecontrollerdb.txt` (tabela em "Controles de jogo homologados"). Em 06/12/2026 a leitura do controle passou a ser por porta do PlayStation 2, para os dois jogadores: porta 0 usa o primeiro gamepad e porta 1 o segundo, o teclado ficou restrito ao jogador 1 e uma porta sem controle devolve pacote neutro. O índice de porta é o `device+0xe4` que o próprio `FUN_00112770` usa nas tabelas por porta (`analysis/ghidra-pad2p-decompile.txt`). A mudança tem teste automatizado com dois gamepads simulados e **ainda não foi compilada nem jogada com dois controles físicos**.
- **Gráficos e áudio:** menus e cenas são exibidos e testes básicos de textura passaram. Em 24/11/2026, o som inicial e o áudio da gameplay foram confirmados funcionando no jogo. Em 30/11/2026 o build deixou de ser incapaz de responder a essa pergunta: contadores cumulativos, uma linha `[native-audio][stats]` a cada dois segundos no laço do jogo e um resumo `[native-audio][final]` impresso também na saída da sessão limitada passaram a medir o mixer, e o traço `[audio-invoke]` por chamada fica atrás de `DISNEY_AUDIO_TRACE`. A sessão desatendida de 8.400 quadros relinkada no mesmo dia registrou saída aberta, `14.502` chamadas de render, `5.191.406` de `6.960.959` quadros não nulos, pico `1,02367` e masters `sfx=1,000` / `stream=1,000` / `music=0,500` — os `3.685` renders mudos são todos anteriores ao primeiro início. Dos `49` inícios, `14` começaram em ganho zero e são loops de terreno ou de objeto que o próprio código original inicia em silêncio e sobe depois; nenhum som do catálogo faltou na sessão. A conferência da convenção de `f12..f14` está em `docs/audio-original-2026-10-24.md`, com a evidência exportada em `analysis/audio-abi-2026-11-30.txt`, `analysis/audio-master-globals-2026-11-30.txt` e `analysis/audio-session-stats-2026-11-30.txt`. A fidelidade visual e a cobertura integral do áudio ainda não estão validadas.
- **Build do launcher:** compila separadamente, sem ISO ou código gerado do jogo. Em 27/11/2026, o launcher foi reconstruído do zero em Release, o CTest do pacote passou 4/4 e o executável `DisneyLauncherTests` passou; em 26/11/2026, o CTest passou 1/1, incluindo os testes de desinstalação e preservação de saves, e a integração automatizada com ISO real foi ignorada porque `DISNEY_TEST_ISO` não estava definida. O ciclo real pela interface também foi concluído: a desinstalação removeu jogo, assets e intermediários, preservou os saves e manteve os hashes do runtime e do `config.ini`; a reinstalação restaurou o pacote. Em 28/11/2026, o launcher da raiz foi novamente reconstruído do zero e o CTest passou 1/1. Após relinkar o runtime com a correção de colisão, o manifesto foi regenerado e `--verificar` conferiu 7.567 arquivos. O instalador e o ZIP portátil 0.5.0 foram regenerados; os hashes de distribuição e o runtime embarcado no ZIP conferiram. Em 29/11/2026, depois da correção do índice dos candidatos do grid espacial, o runtime da raiz foi relinkado e o launcher da raiz foi reconstruído; `runtime_flow_test` e `DisneyLauncherTests` passaram, o manifesto foi regenerado e `--verificar` conferiu 7.567 arquivos. O jogo não foi aberto nessa validação offline.
- **Áudio pela ISO:** o instalador não exige pacotes externos; converte VAGs/streams e recupera as músicas de `MUSIC.WAD` da própria imagem selecionada. Em 26/11/2026, após a desinstalação, a preparação no projeto real produziu **1.285 entradas** — 393 efeitos, 855 streams e 37 músicas — sem erros de conversão, arquivos ausentes ou músicas pendentes. A preparação nativa também foi repetida: o conversor COL v8 compilou sem erros e 272 colisões foram convertidas.
- **Vídeos da abertura:** os cinco `.PSS` iniciais contêm vídeo MPEG-2 e áudio SS2/PCM incorporado. O leitor foi validado offline em todos eles como PCM16 little-endian, 48 kHz e estéreo; a quantidade de áudio decodificada corresponde exatamente ao tamanho declarado em cada arquivo. O áudio agora é entregue continuamente ao backend Windows, e os frames são gravados no guest como macroblocos RGBA 16×16 column-major, com pixels row-major e stride de `0x400` bytes por bloco, conforme o consumidor original. O ELF contém caminhos genéricos `host`/`hdd` do motor, mas não há evidência de dependência de áudio externo nessa abertura. Em 24/11/2026, o áudio inicial foi confirmado funcionando no jogo; a apresentação visual e a mixagem completa ainda precisam de validação.
- **Auditoria de recursos:** os 26 `.PSS` nomeados no ELF têm correspondente extraído, e todos contêm o mesmo cabeçalho de áudio SS2. O diretório real da ISO não contém duas referências explícitas do ELF: `IOP/USBKB.IRX` e `IOP/DIAL_SPD.CNF`. As strings vizinhas de `USBKB.IRX` indicam teclado USB/debug; `DIAL_SPD.CNF` aparece em `dial=cdrom0:\IOP\DIAL_SPD.CNF;1`. Nenhuma das duas tem relação conhecida com a abertura, mas classificar seus fluxos como opcionais exige os XREFs no Ghidra.
- **Handlers originais copiados:** o runtime registra os blocos do kernel copiados para `0x80075000` e `0x80076000`, com aliases físicos/KSEG0 e retomada nos pontos internos. Os testes confirmam a tabela original de syscalls, o despacho dos handlers e a chamada aninhada `0x75158 → 0x3042ac`.
- **Falhas de runtime explícitas:** syscalls desconhecidos retornam erro e funções EE ausentes param por padrão; DMA GIF/VIF direto ou em chain com endereço inválido não sinaliza conclusão nem IRQ. Em 25/11/2026, registro, remoção e habilitação inválidos de IRQ, `Deci2Call` indisponível e `sceSifSetDChain` não implementado passaram a retornar erro explícito; OSD e descritores SIF DMA validam o intervalo guest completo. O build Release e o teste `runtime_flow` (1/1) passaram.
- **Dados de colisão:** o preparador converte os arquivos de colisão COL v8 das fases extraídas. Além do wrapper `0x109f48 → VU0 0x7e8`, a regressão offline cobre o carregador e a relocação BSP com dois objetos reais de `ToyStory_Bedroom` (faces pequenas e grandes), a broadphase, os callbacks originais `0x10c610`/`0x10c648`, os laços EE `0x10c228`/`0x10c908`, transformações e retomadas cooperativas. Foi corrigida a perda de candidatos quando outra consulta reutilizava o pool global `0x411268` enquanto a varredura estava suspensa: a chamada `0x10e7d8` agora mantém a geração BSP e a captura dos candidatos em uma seção crítica, e cada varredura mantém uma cópia privada, identificada pelo `SP` do quadro do guest, até o retorno real. Os testes reproduzem a sobrescrita do pool durante a retomada e na janela entre o retorno da broadphase e a leitura pelo caller, exigindo o acerto original. Em 28/11/2026, a regressão também expôs e corrigiu os entries de retomada `0x10c2b8`, `0x10c334`, `0x10c9f8`, `0x10ca74` e `0x10cc5c`: eles agora leem a cópia privada em vez da RDRAM no offset do candidato, e os epílogos `0x10c4ac`/`0x10cc78` liberam essa cópia. O teste força um candidato inválido na RDRAM e exige o segundo candidato válido do snapshot nos caminhos direto e transformado; `runtime_flow_test` passou após a inclusão da seção crítica e da regressão de realocação do contexto. `Recompilar.ps1` reaplica esses patches após regenerar o AOT Ghidra. O fallback do único objeto real sem BSP não foi alterado porque sua alcançabilidade pelo caminho ativo não foi comprovada. A correção e a captura dos logs ainda precisam de validação durante o jogo.
- **Candidatos do grid espacial:** a análise do ELF no Ghidra confirmou que `0x1ad6a0` grava a lista terminada em nulo no buffer global `0x372318`, consumido por `0x10a038` e `0x1094f0`. Esses percursos têm checkpoints cooperativos durante a leitura; sem cópia privada, outra consulta podia substituir a lista antes de a leitura terminar. O runtime agora captura também o terminador; os snapshots de colisão e do grid são identificados pelo `SP` do quadro do guest, pois o crescimento de `std::vector<GuestInvocation>` pode realocar `R5900Context` e invalidar seu endereço; os dois consumidores leem o snapshot e liberam-no pelo `SP` do chamador. `scripts/prepare_guest_entries.py` reaplica as alterações ao preparar o AOT. Em 28/11/2026, o log `analysis/game-session.log` registrou `Spatial candidate frame is not captured` depois da abertura dos três WADs; a causa foi a perda da identidade do contexto durante uma retomada cooperativa. A regressão offline de `runtime_flow_test` passou ao simular realocação do contexto nos snapshots de colisão e do grid, além de sobrescrita do buffer global, capturas aninhadas, liberação e reutilização. Em 29/11/2026, o log `analysis/game-session.log` terminou com `invalid vector subscript` após a abertura dos três WADs. `spatialCandidateAt()` recebia o endereço guest absoluto (`0x372318 + deslocamento`), mas o dividia por quatro sem subtrair a base capturada. O buffer agora registra essa base e calcula o índice pelo deslocamento relativo; a regressão offline usa o endereço real e `runtime_flow_test` passou pelo executável e pelo CTest (1/1). Em 30/11/2026 confirmou-se que a sessão encerrada com `invalid vector subscript` já usava o executável relinkado em 29/11, ou seja, a correção da base não eliminou o lançamento. A mensagem do MSVC só vem de indexador verificado de `std::vector`; a varredura por `.at(` em `src/`, `native/` e `tools/PS2Recomp/ps2xRuntime` não encontra mais nenhum outro ponto — o único remanescente é `native/original/audio/native_audio.cpp:172`, que usa `unordered_map` e mensagem diferente. Restavam duas falhas nos snapshots. A primeira: o coletor `0x1ad6a0` grava o terminador nulo da lista em `0x1ada34`, depois do ponto de captura em `0x1ada04`, então a varredura do consumidor alcançava a posição que a cópia privada não cobriu. A segunda: os consumidores `0x10a038` e `0x1094f0` liberavam a cópia com a chave `SP + 0xd0`, que é o quadro do chamador — a entrada própria vazava e ainda podia apagar a do pai, o sintoma `Spatial candidate frame is not captured` de 28/11. `captureSpatialCandidates` passou a receber a contagem de entradas e a acrescentar o terminador garantido; `releaseCollisionCandidates` e `releaseSpatialCandidates` agora usam o `SP` do próprio quadro. As capturas validam o intervalo em RDRAM (32 MB, excluído o scratchpad) antes de copiar, e os dois accessors deixaram de lançar exceção: `collisionCandidateAt` abandonou o `indices.at()` verificado e, junto com `spatialCandidateAt`, serve o snapshot quando ele cobre o endereço e refaz a leitura viva do guest fora dele, com o diagnóstico `[collision-snapshot]` (pc, sp, endereço, base e posições) limitado a oito linhas por motivo em `stderr`, o que permite acompanhar a divergência durante o jogo sem derrubar a thread. O encerramento silencioso tem causa própria: `src/host/pc_runtime.cpp` captura `std::exception`, imprime em `stderr` e chama `reportFatalError()`, que apenas pede parada, então o processo devolve código zero. `scripts/prepare_guest_entries.py` agora emite as chamadas dos accessors com `rdram`, e os fontes AOT preparados foram reaplicados com esse contrato. A regressão offline passou a verificar `hasCollisionCandidateFrame`/`hasSpatialCandidateFrame` em vez de exceções e inclui uma posição após a contagem ainda ocupada por ponteiro antigo, que precisa ler como o terminador acrescentado; `runtime_flow_test` foi recompilado e executado em 30/11/2026 com 23 blocos `PASS` e nenhum `FAIL`, e `runtime\DisneySkateRuntime.exe` foi relinkado no mesmo dia; a conferência do binário encontra as quatro sondas `[collision-snapshot]` (`collision frame not captured`, `collision index outside snapshot`, `spatial frame not captured`, `spatial address outside snapshot`), o que confirma que os fontes AOT reaplicados entraram na build. A chave, porém, nunca esteve errada: `register_functions.cpp` associa os pcs `0x1ada04`, `0x10e824`, `0x10a338` e `0x10a398` a corpos de retomada (`entry_001ada04`, `entry_0010e824`, `entry_0010a338`, `entry_0010a398`), e o patch só tocava os arquivos `FUN_*`, então a captura simplesmente não existia no caminho que a gameplay usa — o que explica as linhas com `base=0x0 slots=0x0`. A tag `[collision-queue]` citada na triagem não existe no código; as ocorrências reais eram `[collision-snapshot]`. Em 30/11/2026 `scripts/prepare_guest_entries.py` passou a resolver, para cada endereço, todos os corpos que executam aquela instrução (o `FUN_*`, o corpo registrado na tabela e os `entry_*` cuja faixa cobre o endereço) e a aplicar captura, consulta, liberação e sondas em cada um deles, de forma idempotente; entraram nessa regra as leituras `0x10a338`/`0x10a388`/`0x109604`/`0x109640` (`entry_0010a338`, `entry_0010a384`, `entry_0010963c`), as liberações `0x10a398`/`0x1096f4`/`0x10c4ac`/`0x10cc78` e as duas capturas. `captureSpatialCandidates` agora valida o intervalo em RDRAM antes de dimensionar a cópia e, quando o intervalo é inválido, limpa o buffer em vez de deixar os ponteiros da captura anterior. Cada caminho (`pool` e `spatial`) passou a ter contadores cumulativos sem teto — `captures`, `entries`, `hits`, `frame-misses`, `outside-misses`, `releases`, `buffers` e `frames-peak` — impressos na linha `[collision-snapshot][stats]` a cada dois segundos e no encerramento. Em 30/11/2026 `runtime_flow_test` foi recompilado e executado com 24 blocos `PASS` e nenhum `FAIL`, incluindo o bloco novo que verifica capturas, acertos, os dois tipos de falta, liberações, pico de quadros simultâneos e a independência do teto de log entre motivos; `runtime\DisneySkateRuntime.exe` foi relinkado no mesmo dia (90.927.104 bytes, 19:35) e a conferência do binário encontra a sonda `[collision-snapshot][stats]`. Na sessão real de 30/11/2026 com `DISNEY_DIAG_MENU_INPUT=1 DISNEY_SESSION_FRAMES=9000` (153,41 s, 9000 quadros, com o Woody sobre o skate dentro do nível na captura final), o caminho do pool fechou com `captures=109633 entries=2323183 hits=2355060 frame-misses=0 outside-misses=0 releases=109633 buffers=1 frames-peak=1` e o do grid com `captures=5424 entries=460686 hits=466110 frame-misses=0 outside-misses=0 releases=5424 buffers=1 frames-peak=1`; a primeira janela ativa já registrava `pool captures=390` e `spatial captures=32`, e a sessão inteira não produziu nenhuma linha de fallback. Ou seja, a cópia privada vale desde o primeiro frame de gameplay, toda consulta é atendida pelo snapshot e `captures` iguala `releases`, sem vazamento de buffer. O efeito do snapshot na jogabilidade (colisão com o cenário) ainda não foi medido.
- **Diagnóstico de colisão no jogo:** os pontos de carregamento dos dados, seleção de espaço, broadphase, laço de candidatos, narrowphase VU0 e movimento do personagem agora recebem sondas no AOT preparado; quando a opção de diagnóstico `collision` está ativa, elas registram etapas, endereços, parâmetros e vetores para correlacionar consultas e acertos. A leitura do ELF confirma que `0x10e7d8` chama a broadphase BSP `0x10e6d8` e retorna candidatos pelo pool global `0x411268`. O preparador agora mantém toda essa chamada e a cópia dos candidatos em uma seção crítica, impedindo checkpoints cooperativos antes da captura privada. Em 28/11/2026, os patches foram aplicados às fontes AOT existentes e o runtime foi recompilado. A captura `analysis/experiments/collision-live-20261128-121209` atingiu o limite configurado de 250.000 eventos: registrou 25/25 retornos do carregador com sucesso, 46.179 registros estáticos e 1.492 dinâmicos de espaços, 15.787 resultados do VU0 e 3.905 retornos positivos dos testes estáticos. Na rotina de consulta frontal `0x204ab8`, a chamada `0x203e68` retornou sem colisão em 421 de 423 eventos registrados; a sonda está no endereço de retorno do `JAL`, onde `v0` contém o resultado da consulta. Isso aponta a investigação para antes da resposta física, mas o limite da captura impede associar esses eventos a uma tentativa específica contra a barreira de dominós. A sonda da rotina `0x109c10` grava seu retorno em `s7`; o campo `v0` é capturado antes da instrução de retorno e não deve ser usado para classificar esse narrowphase. O Ghidra 12.1.4 com `ghidra-emotionengine-reloaded` também foi executado em modo headless sobre o ELF original; foram decompiladas rotinas selecionadas de colisão (`0x10c228`, `0x10c908`, `0x10e7d8`, `0x1ede98`, `0x203e68`, `0x204ab8`, `0x204268` e `0x207820`). O provedor Windows do REA recusa ELF MIPS; a análise direta foi feita no Ghidra. O relato de 28/11 é que a gameplay continuou igual. A análise posterior identificou uma segunda fonte de perda de candidatos: o buffer global do grid `0x372318` também podia ser sobrescrito durante checkpoints nos consumidores `0x10a038` e `0x1094f0`; a proteção estática correspondente foi adicionada e, em 28/11/2026, o runtime corrigido foi compilado e relinkado, o manifesto passou a verificar 7.567 arquivos e os testes offline continuaram aprovados. Nesta sessão o jogo não foi executado, conforme solicitado; a validação durante a gameplay continua pendente.
- **Quem popula o espaço de colisão:** em 06/12/2026 os XREFs dos apensores foram resolvidos no Ghidra 12.1.4 headless (`build/ghidra-collision-xrefs-20261206.ps1`, listador novo `scripts/ps2_ref_index.java`, saída `analysis/ghidra-collision-xrefs.txt`, código de saída zero) e a cadeia tem **um único chamador em cada elo, todos por chamada direta, `data=0` em todos os alvos** — nenhuma tabela de ponteiros popula o espaço: `FUN_001F9EF8` (salto em `0x1f9f40`) → `FUN_002115F0` → `FUN_001094F0` (`jal` em `0x21178c`, com `a0 = *(skater+0x3C50)` lido em `0x211788` e o global `0x2FE4D8` gravado **depois** do retorno, em `0x21179c`) → `FUN_001AD6A0` (varredura da grade, `jal` em `0x109554`), `FUN_00109700` (apensor estático, `jal` em `0x109634`) e `FUN_00109740` (apensor dinâmico, `jal` em `0x1096b0`). A consulta não vem de um passe de carregamento do nível: vem da caixa do próprio skater, montada em `FUN_002115F0` a partir de `*($s2+0x700)+0x10..0x1C` com folgas de `180.0f` e `3000.0f`. O layout do array saiu da desmontagem de `src/generated-ghidra/FUN_00109700_0x109700.cpp:24-76`: o slot é `espaço + 0x20 + 8 * *(espaço+0xFC0)`, recebe `{ objeto, *(objeto+8)+0x10 }` e o cursor em `0xFC0` é incrementado em `:59`, com um total separado em `*(espaço+0xFC4)` incrementado no atraso do retorno (`:75`) — ou seja, `0xFC0` é contagem **viva por quadro**, não capacidade. O funil dentro de `FUN_001094F0` (`src/generated-ghidra/FUN_001094f0_0x1094f0.cpp:599-708`): a grade vem de `func_192FF8` (`0x109530`) e um retorno nulo ali salta direto ao epílogo (`beql` em `0x10953c`) sem registrar nada; a lista devolvida por `func_1AD6A0` começa em `0x372318` (o próprio coletor monta `lui 0x37` + `addiu 0x2318` em `0x1ad930/0x1ad934` e escreve o terminador em `0x1ada34`); cada candidato passa por uma chamada virtual `*(*(obj+0xC)+0x74)` com `a0 = obj + lh(*(obj+0xC)+0x70)` (`0x109624`) e **`$v0 == 0` descarta o candidato sem registrá-lo** (`beqz` em `0x10962c`). O laço seguinte (`0x10964c`–`0x1096b0`) percorre uma lista ligada do global `0x34EDB0`, filtra `lhu *(x+4) & 6 == 0`, faz a mesma chamada virtual e registra como dinâmico.
- **O que a sessão de 0.6.0 já media, relido:** a conta cumulativa `path=spatial` em `analysis/game-session.log` é `captures=1773 entries=146308` — **82,5 candidatos por captura** em média, e por janela de 2 s a taxa fica em **115–173** na maior parte da sessão (`captures` 121→1243), com janelas em 2,0 (`1243→1587`), 49,3, 54,1 e 232,0 no final. O `entries` é o `$s3` vivo entregue a `captureSpatialCandidates` (`src/host/pc_runtime.cpp:2969-3017`), então a grade **já entrega mais de 100 candidatos por consulta** nessa sessão: a premissa de que o caminho spatial estava num platô de 2,0 estava errada — o 2 é `*(espaço+0xFC0)`, o cursor de registrados, e a distribuição dele em `analysis/session-20261206/experiments/collision-events.csv` é `2` em 350 das 735 linhas de `space_select`, máximo `30`, e `loader_block` tem **25 linhas todas antes de `seq=12.750`** e nenhuma depois. No mesmo CSV: `space_register_static` são 4.943 linhas com **62 objetos únicos num único espaço `0x8b2290`**, em dois conjuntos (33 em `0x01369f30`–`0x0137c680` e 29 em `0x015a11a0`–`0x015a2400`); 25 dos 62 também aparecem em `sweep_candidates`, **37 não aparecem em nenhum teste**, e a coluna `object` de `narrowphase_mask` não cruza com a de `space_register_static` (zero em comum), então não serve para medir cobertura. Resposta à pergunta "qual chunk nunca chega": **nenhum chunk falta ao espaço** — não existe alimentação pós-carregamento; o que nunca chega aos 62 registrados é o restante da lista da grade, e o ponto exato da perda ainda não está medido porque as duas hipóteses têm assinatura idêntica nos dados atuais: o gate virtual devolver zero para quase todos, ou a lista terminar num ponteiro nulo antes do fim.
- **Sonda que separa as duas hipóteses:** em 06/12/2026 entrou o evento `grid_gate_exit` em `0x109650` — único ponto do laço que executa uma vez por consulta — gravando o cursor final `$s3`, o espaço `$s4`, o global `0x2FE4D8`, `*(espaço+0xFC0)` e `*(espaço+0xFC4)`. Como a lista começa em `0x372318`, **iterações = (cursor − `0x372318`) / 4**, comparável direto com o total da varredura. Leitura prevista: iterações ≈ total e registrados = 2 ⇒ o gate `*(*(obj+0xC)+0x74)` é quem descarta; iterações ≪ total ⇒ há ponteiro nulo no meio da lista (caminho do snapshot/terminador); total = 2 ⇒ a grade está vazia. Na mesma revisão, a emissão `spatial_candidates` foi corrigida: o global `0x2FE4E8` só recebe store quando `global < $s3` (`src/generated-ghidra/FUN_001ad6a0_0x1ad6a0.cpp` em `0x1ad9bc`/`0x1ad9c4`/`0x1ad9cc`), ou seja, é **marca de máximo** e nunca o total daquela varredura — era isso que produzia os agrupamentos de 285 no CSV enquanto o hospedeiro reportava janelas de 2. A linha agora registra `$s3` vivo, o ponteiro da grade (`$s2`) e as dimensões dela (`grade+0x28`, `grade+0x2C`), o que distingue "grade nunca construída" de "células vazias" numa única sessão. Editados: a tabela de sondas de `scripts/prepare_guest_entries.py:282-291` e `:318-322`, e os quatro corpos já em árvore `src/generated-ghidra/FUN_001ad6a0_0x1ad6a0.cpp:942`, `entry_001ada04_0x1ada04.cpp:26`, `FUN_001094f0_0x1094f0.cpp:778` e `entry_00109650_0x109650.cpp:24`, com `#include "ps2_collision_trace.h"` acrescentado nos dois últimos porque o preparador só injeta o include quando regenera. O que **não** foi medido: nada foi compilado nem regenerado em 06/12/2026 — as duas sondas novas não têm nenhuma linha de log; o endereço do método virtual do gate só sai de runtime (`*(obj+0xC)+0x74` é lido por `jalr`, não existe nenhuma constante no AOT); nenhuma varredura em `src/generated-ghidra` encontrou quem preenche as células da grade (48 bytes por célula, 20 colunas, passo de linha 960, contagem em `célula+0x54`, lista em `célula+0x5C`), então a origem do conteúdo da grade continua por confirmar; e a comparação com PS2 real segue indisponível nesta máquina.
- **DMAC, CHCR.TAG e UNPACK do VIF0:** em 06/12/2026 a lista de arquitetura de 05/12 foi conferida item por item antes de editar e **dois itens estavam errados**: (a) "nenhum interrupt de DMAC é entregue" — `Kernel/Syscalls/Interrupt.cpp:26` (compartilhado por `AddDmacHandler`, em `:133`) já popula a tabela de handlers, `D_STAT` já era ligado em `completeDmacChannel` e a causa já era despachada por `dispatchDmacHandlersForCause` (`:68`) para VIF0/VIF1/GIF/SBUS/SIF; (b) "não existe modelo de TLB" — `tlbRead`/`tlbWrite` existem em `native/original/graphics/native_memory.cpp:626`/`:641` e são usados por `src/host/pc_runtime.cpp:2075`/`:2097`/`:2124`. As lacunas reais do caminho de DMA eram três, todas em `native/original/graphics/native_memory.cpp`: a porta de entrada era `if ((address & 0xFF) == 0x00 && (value & 0x100))`, ou seja, **só** uma gravação de `CHCR` que já trouxesse o bit 8 (`TAG`) iniciava transferência — um start puro (`0x0001`, MODE 0 sem TAG) caía no armazenamento simples do registrador e não movia nada, o `0x100` isolado de arming do SIF entrava no caminho de start, e `STR` nunca se auto-limpava; agora toda gravação de `CHCR` de canal é armazenada, `STR` sai do valor gravado (`chcr = value & ~0x1u`), um valor sem `STR` nem `TAG` limpa o estado da cadeia, e `MODE == 1`, `MODE == 2` ou retomada de canal estacionado disparam a transferência; um tag IRQ encerrava a cadeia sem travar `CHCR.TAG` nem sinalizar — agora `tagIrqLatched` interrompe a cadeia no tag marcado, avança o cursor quando o ramo do tag não o fez, o `CHCR` gravado ao final carrega o bit 8 e, depois de `processPendingTransfers()` (que limpa o bit ao reportar a conclusão), o bit é reafirmado junto com `m_dmaChainParked`, que marca o canal como parado na tag, antes de `raiseDmacInterrupt(bit)`; e as conclusões de scratchpad/SIF chamavam `completeDmacChannel(base, 8u/9u)`, que são as posições do IPU2/SBUS — `dmacChannelBit()` é agora uma tabela explícita (VIF0=0, VIF1=1, GIF=2, IPU0=3, IPU1=4, SIF0=5, SIF1=6, SIF2=7, IPU2=8, SBUS=9), necessária porque os canais SIF ficam a `0x400` de distância e a divisão por `0x1000` daria 5 e 6 para ambos. No `ps2_vif1_interpreter.cpp` o UNPACK do VIF0 copiava quatro bytes por componente qualquer que fosse a largura de origem, ou seja, um upload V2-16/V3-8 empurrava os bytes do vetor vizinho para a lane, e um comando não modelado encerrava a varredura sem nenhum registro: `unpackSequential` foi parametrizado pelo tamanho da memória-alvo (4 KB no VU0, 16 KB no VU1 — o índice precisa mascarar pelo tamanho), passou a decodificar 32/16/8 bits com `ZEXT`/extensão de sinal e o formato 5/5/5/1, e o decodificador geral — ciclos `cl`/`wl`, `MASK`, `STMOD` e `VPN+REG22` — foi extraído do laço do VIF1 para `unpackGeneral(UnpackSpec)`, compartilhado pelas duas unidades com o registro e o tamanho corretos; o VIF0 ganhou `OFFSET`/`BASE` (recupera `TOPS` de `BASE`) e cada descarte ou opcode desconhecido passa a ser contado (`vif0DropCount`/`vif0UnknownCount`) e impresso com teto de dezesseis linhas mais uma a cada 1024. Em `src/host/pc_scheduler.cpp` foi acrescentado o gate de Cop0 Status em `dispatchIrq`: a máscara de motorista (`m_enabledDmacMask`/`m_enabledIntcMask`, alimentada pelos `EnableDmac`/`EnableIntc` do próprio guest) já existia, e agora a permissão da CPU também é **medida** — `irqStatusEnabled`, `irqStatusSuppressed[64]` e `irqStatusUnknown` em `src/host/hang_diagnostics.h`, publicados nos campos novos `irqSeen`/`irqSuppDmac`/`irqSuppIntc` da linha `[hang-queue]` — mas só retém o handler quando `DISNEY_IRQ_STATUS_GATE` está definido (`native/original/diagnostic_flags.h`), porque a regra nunca foi medida em jogo, o código recompiled testa o bit 16 de `Status` enquanto a convenção MIPS usa o bit 0, e habilitar um filtro errado troca lentidão por travamento. Cobertura offline: `tests/test_vif_parity.inl`, que já cobria o wrap de MPG em VU0/VU1 e o `PMODE` pela rota GIF, ganhou a função `testVif0UnpackWidths` com 8 `check()` — dois de preparo e seis sobre as três larguras (V2-16 com extensão de sinal e preservação dos campos não escritos, V3-8 com `ZEXT` e o quarto byte não consumido, V4-5 em 5/5/5/1), chamados em `tests/runtime_flow_test.cpp:1945` sob `DISNEY_TEST_ORIGINAL_AOT`. O arquivo ainda não estava no git. As seções `ps2xRuntime/include/runtime/ps2_memory.h` e `ps2xRuntime/src/lib/ps2_vif1_interpreter.cpp` de `vendor/PS2Recomp-port.patch` foram regeradas a partir do diff de trabalho (ainda 43 seções; `git apply --reverse --check` dentro de `tools/PS2Recomp` retorna zero). **Nada foi compilado nem executado em 06/12/2026**, por decisão de fluxo: as mudanças são de modelo de hardware e não têm medição. A evidência existente até aponta na direção contrária de uma causa única de colisão — 40.062 probes no wrapper, 5 estados distintos de `VI`, taxa de acerto 3,3%, 23 valores distintos em `vf4` e 12 em `vf5` —, ou seja, o microprograma já recebia geometria variada; falta uma sessão real para saber se as correções de DMA alteram o resultado da consulta.
- **Inventário da ISO e dos módulos do IOP ROM:** em 30/11/2026, `analysis/iso-manifest.py` percorreu o diretório raiz ISO 9660 (recorde raiz no setor 261, 546 bytes) e comparou com `original/extracted`: 4 diretórios e **42 arquivos**, nenhum ausente e nenhuma divergência de tamanho, com 2.155.681.592 bytes referenciados dentro da imagem de 3.179.773.952 bytes. Não existe arquivo do disco que ainda não estivesse extraído. Os 15 módulos ELF de `IOP/IOPRP270.IMG` (249.121 bytes), que nunca tinham sido analisados, foram recortados por `analysis/iop-rom-carve.py` a partir da ROMDIR — entradas de 16 bytes com nome de 10, versão `u16` e tamanho `u32`; os 248.147 bytes declarados mais o cabeçalho fecham exatamente o tamanho do arquivo — e descompilados no Ghidra 12.1.4 por `scripts/Decompilar-IOPROM.ps1` com `scripts/ps2_export_program.java`, linguagem `MIPS:LE:32:default`: **995 funções decompiladas, nenhuma falha**, pseudocódigo em `analysis/iop-rom/decompiled/`. A primeira tentativa usou a linguagem detectada sozinha pelo Ghidra (`MIPS:LE:64:64-32R6addr`), rendeu 919 funções e foi descartada. O ROM não é pendência de portagem: `src/launcher/validate.cpp:266` apenas verifica se o arquivo existe e informa que o runtime usa os módulos IOP individuais, e as importações são resolvidas pelo decodificador de stubs com magic `0x41E00000`/`0x41C00000` em `native/original/iop/runtime/src/emulator/imports/iop_imports.cpp`. A descompilação fica como referência de API (LOADCORE = `Module_Manager`, THREADMAN = `Multi_Thread_Manager`, CDVDMAN = `cdvd_driver`, CDVDFSV = `cdvd_ee_driver`, FILEIO = `FILEIO_service`, e assim por diante), com as bibliotecas que cada módulo importa. O cabeçalho EXTINFO registra a cadeia de build `20030304-144430,configure,ioprp270.img,xokano@rel-linux/~\tmp_27`. Tabela completa em `analysis/iop-rom/RELATORIO.md`.
- **Cobertura AOT conferida nos logs:** `analysis/ee-corpo-faltante.py` contou 42.367 endereços únicos com corpo em `src/generated-*`, dos quais 42.354 dentro de `.text` do `SLUS_206.07` (segmento lido do próprio ELF: base `0x100000`, tamanho `0x1f63a0`). Dos 90 endereços de `.text` que aparecem nos 44 logs e relatórios lidos, 32 têm corpo no endereço exato, 57 estão a até `0x400` bytes depois de um corpo já gerado — caem dentro de função existente, como `0x2cdfb0` em `FUN_002cdfa0` — e 1 não tem corpo próximo, sem aparecer em contexto de execução. Não há, portanto, alvo executado conhecido sem corpo AOT; a lista fica em `analysis/ee-corpo-faltante.json`.

## Pendências — os 17 itens na redação integral

_(texto integral das linhas 83–99 do `README.md` anterior a 06/12/2026)_

1. **Validação completa do jogo:** testar todas as fases, personagens, ações, salvamentos e telas do início ao fim.
2. **Carregamento:** o gargalo associado à espera de cerca de 15 segundos foi isolado no descompressor de assets, não na leitura ou sincronização de CD. A substituição nativa e os quatro testes registrados passaram, e o runtime foi recompilado; falta repetir a medição de entrada em uma fase no jogo para confirmar o tempo real.
3. **Desempenho nas demais fases:** repetir a mesma medição controlada no HUB e nas outras etapas. O engasgo seguido de aceleração relatado na gameplay tem causa candidata identificada e corrigida em 30/11/2026 (reancoragem do vblank, detalhe acima), mas a melhora ainda não foi medida no jogo: a regressão offline mantém os vblanks perto do próprio deadline e não exercita o ramo novo.
4. **Colisão:** o pipeline offline agora cobre carregamento real, faces pequenas e grandes, broadphase, callbacks, transformações e isolamento dos candidatos durante retomadas cooperativas. Falta validar no jogo se todas as rampas e objetos de `ToyStory_Bedroom` respondem corretamente e se a entrada em gameplay deixa de encerrar o processo; o diagnóstico `[collision-snapshot]` em `analysis/game-session.log` indica qual snapshot ficou de fora. O fallback do único objeto sem BSP permanece sem alteração até que sua alcançabilidade seja comprovada. Em 06/12/2026 foram corrigidos os caminhos de hardware que alimentam o microprograma de narrowphase — `CHCR`/`CHCR.TAG` e a retomada de cadeia, numeração das causas de `D_STAT` para SIF0/SIF1, `UNPACK` do VIF0 nas larguras de 16/8 bits e 5/5/5/1 com o decodificador compartilhado do VIF1, e o gate de Cop0 Status medido no despacho de IRQ — tudo sem compilação e sem sessão; ver a entrada de 06/12/2026 acima e o item 17. Ainda em 06/12/2026 a cadeia de alimentação do espaço foi fechada por XREF (`FUN_001F9EF8 → FUN_002115F0 → FUN_001094F0 → FUN_001AD6A0`/`FUN_00109700`/`FUN_00109740`, sem chamada indireta em nenhum elo) e **a hipótese de chunk de nível que nunca chega foi descartada**: `loader_block` roda 25 vezes só no carregamento e o espaço é repleto por quadro a partir da caixa do skater. A perda está entre a lista da grade — que nessa sessão já entrega 115–173 candidatos por consulta, não 2 — e os 2 registros em `*(espaço+0xFC0)`, e a sonda `grid_gate_exit` em `0x109650` é o que decide entre o gate virtual `*(*(obj+0xC)+0x74)` e um ponteiro nulo no meio da lista; falta regenerar o AOT, compilar e abrir uma sessão com `DISNEY_EXPERIMENT=collision` para ter essa leitura.
5. **Áudio:** o som inicial e o áudio da gameplay estão funcionando, e desde 30/11/2026 existe medição disso no próprio build (linha `[native-audio][stats]` no laço e resumo `[native-audio][final]`, detalhe em `docs/audio-original-2026-10-24.md`). Falta validar a mixagem em partidas completas e com o jogador no controle: a sessão desatendida não segura direcional, então os loops de terreno — que o código original inicia em ganho zero — ficaram abaixo do nível audível. Ainda faltam evidência de execução das vozes faladas (`11a398`, `11a168`, `11a998` e `11a8c8` não chamaram na sessão de 30/11) e a conferência auditiva por fase. A varredura de catálogo não encontrou WAVs vazios ou ausentes; quanto à divergência antes registrada como `couldn't load` para sons existentes, a mensagem atual do mixer é `Resource not mapped` e nenhuma das duas aparece nos logs conservados em `analysis/`, incluindo a sessão de 30/11 — a afirmação não pôde ser reproduzida neste ambiente e continua sem causa isolada.
6. **Vídeos:** o demux PSS, os timestamps PES/DTS, o áudio incorporado e o layout de macroblocos foram corrigidos e validados offline. Em 24/11/2026, `runtime_flow`, `graphics_driver` e `DisneyLauncherTests` passaram, e o launcher verificou 7.573 arquivos do pacote; ainda é necessário confirmar os frames, a sincronização e o áudio das cutscenes no fluxo do jogo.
7. **Saves:** salvar e carregar uma partida completa ainda não foi testado do começo ao fim.
8. **Gráficos e controles:** revisar fidelidade, mistura de cores e transparências; testar mais modelos de controle — falta abrir o jogo com o GameSir Nova Lite em modo XInput (LED verde) e medir qualquer controle DirectInput. Os dois controles simultâneos já têm código e teste simulado, mas **ainda não foram jogados com dois controles físicos**.
9. **Runtime AOT distribuível:** o programa principal ainda não pode ser montado do zero em um clone limpo. O pacote Windows consome um artefato de runtime confiável, vinculado ao commit e com SHA-256; a geração completa do AOT continua dependente do ambiente local.
10. **Instalador assinado:** a Release 0.5.0 não possui assinatura confiável. O atualizador continua bloqueado; uma versão futura assinada poderá habilitar a atualização automática.
11. **Requisitos e direitos:** definir requisitos mínimos por testes em outros computadores. O responsável confirmou autorização para distribuir a 0.5.0; versões futuras continuam sujeitas à revisão dos direitos de redistribuição do runtime AOT. As procedências e licenças das DLLs e ferramentas de terceiros estão registradas em `docs/third-party-runtime/`.
12. **Binários ainda sem desmontagem:** `.vutext` do `SLUS_206.07` ocupa 12.976 bytes em `0x2f63a0`, ou 811 instruções VU de 16 bytes, extraídas por `analysis/vu-extrair.py` em `analysis/vu/vutext.bin`, mas nenhum corpo AOT cai nessa faixa e o Ghidra não tem linguagem para VU0/VU1. Só existem dois microprogramas pré-compilados registrados, ambos pelo caminho VU1 em `native/original/vu/generated/disney_vu_registry.cpp` (`0xA71F9755E12AF1B2` e `0x87BD03B7FADB25F4`); não há `registerVu0CompiledProgram` no repositório, e nenhuma lista estática das imagens VU ainda não capturadas. Para reexportar o conjunto AOT é preciso `analysis/functions.csv`: `recomp/ghidra.toml:12` o declara como `ghidra_output`, e em 30/11/2026 o arquivo foi reconstruído localmente por `scripts/rebuild_functions_csv.py` a partir de `src/generated-ghidra`. O exportador `tools/PS2Recomp/ps2xRecomp/tools/ghidra/ExportPS2Functions.java` existe mas nunca foi rodado nesta sessão, então a tabela ainda espelha a última exportação do Ghidra, e não uma análise nova. Por fim, as 995 funções dos módulos do IOP ROM foram descompiladas mas ainda não foram confrontadas, rotina por rotina, com os serviços nativos que as substituem.
13. **Build das edições de 05/12/2026:** fechado em 06/12/2026 — `runtime_flow_test` compilou sem erros e o CTest passou 4/4 às 20:43, com `ps2EntryRunner` relinkado antes disso. O que o build cobriu: `scripts/Bootstrap-PS2Recomp.ps1` aplica `vendor/PS2Recomp-port.patch`, hoje com 43 seções contra 40 da versão commitada, então o patch do diretório de trabalho tem de ser commitado antes de qualquer clone limpo reproduzir a árvore; em seguida o alvo `ps2EntryRunner` e o alvo `runtime_flow_test` — as três funções de `tests/test_vif_parity.inl`, 20 `check()`, entram sob `DISNEY_TEST_ORIGINAL_AOT` — mais o CTest completo, com MSBuild serial, `TMP`/`TEMP` em `build/msbuild-temp` e saída redirecionada para log em `analysis/`. `scripts/prepare_batches.py` **não** precisa ser reexecutado pela reescrita `MOVZ`/`MOVN`: os 2.501 sítios mudaram corpos de função, não a lista de arquivos que os 328 batches de `build/guest-batches` incluem por `#include`. Depois do relink, o manifesto do launcher exige `--atualizar-manifesto` e `--verificar` porque o tamanho do executável muda. Numa sessão limitada, as linhas que ainda não têm nenhuma leitura são `[quad-align]` (qualquer contagem não nula prova que o caminho de alinhamento quadword dispara em jogo), `[vif-gs-parity]` (`mpg_wrapped`, `pmode_via_gif`), `[setup-thread]` (diz qual âncora de pilha o jogo espera, antes de portar o resto do PR #398), `[irq-register]` (resolve o PR #367 empiricamente) e `[hang-dma] modes=` (prova ou descarta a necessidade de cross-chain/MFIFO). Por fim, `runtime/DisneySkateRuntime.exe` voltou a existir: o relink de 06/12/2026 às 20:29 produziu o executável de 92.397.056 bytes que está no pacote 0.6.0.
14. **Build do interpretador EE de contingência:** fechado em 06/12/2026 — `ps2_ee_interpreter.cpp` compilou e as quatro funções de `tests/test_ee_interpreter.inl` (42 `check()`) rodam no CTest. O que o build cobriu: a transcrição unitária nova entra em `ps2_runtime` por `CMakeLists.legacy.txt:55`, então o alvo `ps2EntryRunner` e todo target que linka `ps2_runtime` (inclusive `runtime_flow_test`) recompila; a mudança em `native/original/vu/include/ps2_runtime.h` toca o header usado como PCH, o que invalida o `CMAKE_PCH.PCH` de todas as TUs do runtime — se aparecer `MSB6003 ... usado por outro processo`, são `cl.exe`/`vctip.exe` órfãos da build interrompida em 05/12. As quatro funções novas de `tests/test_ee_interpreter.inl` (42 `check()`, incluindo as 17 da paridade MMI/COP2/`LQC2`/`SQC2` de 05/12/2026) só rodam sob `DISNEY_TEST_ORIGINAL_AOT`. Depois do relink, o manifesto do launcher exige `--atualizar-manifesto` e `--verificar` porque o tamanho do executável muda. As linhas `[ee-interp]` não têm nenhuma leitura ainda, e a decisão de projeto depende delas: `entries>0` com `exits recompiled>0` significa que existe código em RAM executando e voltando para o AOT (o caminho que antes morria em `reportMissingFunction`); `entries=0` significa que o interpretador é inerte neste jogo e o item 4 pode ser arquivado; `exits unwound>0` alto com `entries=1` indica recursão sem progresso, caso em que o correto é abaixar o checkpoint ou desligar com `DISNEY_NO_EE_INTERPRETER`. O `first=` da linha de contadores é o primeiro PC interpretado — é o endereço que deve virar alvo de `FUN_*`/`patch_missing_*` no passo seguinte, não um número para celebrar. Desde 05/12/2026 essa build também cobre o bloco novo de `tests/test_quad_align.inl`: as 4 asserções da rota interpretada chamam `ps2InterpretGuestCode` e `runtime.canInterpretGuestCode` direto, então dependem da transcrição unitária de `src/host/ps2_ee_interpreter.cpp` em `ps2_runtime` e do mesmo gate `DISNEY_TEST_ORIGINAL_AOT`.
15. **Build da lib de IOP:** as duas correções de IOP de 05/12/2026 (`iop_timrman.cpp` e `iop_kernel.cpp`) alcançaram o executável: a sub-build de `native/` regenerou `build/native/native/original/iop/Release/DisneyOriginalIop.lib` em 06/12/2026 às 14:05, e `CMakeLists.original-aot.txt:57` consome esse arquivo como biblioteca pré-compilada importada — linkar o runtime sem rodar aquela sub-build produziria um executável sem as duas mudanças. O glob `CONFIGURE_DEPENDS` de `native/original/iop/CMakeLists.txt:5` pega os arquivos sozinha; `scripts/Testar-Inicializacao-Original.ps1:17` é o caminho que compila o alvo, e a mesma sub-build precisa de MSBuild serial com `TMP`/`TEMP` em `build/msbuild-temp`. Como nenhuma das duas tem teste, a única verificação disponível é a sessão de jogo com os contadores de temporizador do IOP já existentes.
16. **Itens da lista de arquitetura ainda abertos:** a entrada do Disney no `games_database` do upstream (PR #388) depende de valores conferíveis no `SLUS_206.07` — nada foi escrito com número não medido; o caminho de DMAC em modo MFIFO (PR #372) e o `GIF` em `PATH3` (PRs #419/#380) seguem presos à leitura de `[hang-dma] modes=` em sessão, que ainda não existe em nenhum log conservado em `analysis/`. Os 59 alvos de despacho sem prólogo **não existem como contagem**: o censo de alcançabilidade rodado em 06/12/2026 (seção própria abaixo) aplicou a regra `LooksLikeCallableEntry` do recompiler aos 368 alvos apontados por ponteiro no grafo e achou 366 com prólogo e 2 sem — ambos já com corpo AOT. A população real do item são 482 corpos `entry_*` que caem fora de toda função do Ghidra, 222 deles sem prólogo, e dentro deles estão os dois blocos mais quentes de todos os logs conservados. Em 06/12/2026 a conferência item por item da lista de 05/12 derrubou dois itens: "nenhum interrupt de DMAC é entregue" e "não existe modelo de TLB" — a tabela de handlers, o `D_STAT` e o despacho de causa já existiam, e `tlbRead`/`tlbWrite` são usados pelo COP0; as correções efetivas do caminho de DMA estão na entrada correspondente de 06/12/2026 acima.
17. **Build das edições de 06/12/2026 (DMAC, UNPACK do VIF0 e gate de Status):** compilado em 06/12/2026 e ainda sem sessão de jogo — `runtime_flow_test` passou no CTest com as três funções de `tests/test_vif_parity.inl` (20 `check()`). O que o build cobriu: `ps2_runtime` leva o decoder compartilhado de `tools/PS2Recomp/ps2xRuntime/src/lib/ps2_vif1_interpreter.cpp` e as duas declarações novas de `ps2xRuntime/include/runtime/ps2_memory.h` (`raiseDmacInterrupt`, `m_dmaChainParked`), então `scripts/Bootstrap-PS2Recomp.ps1` tem de reaplicar o `vendor/PS2Recomp-port.patch` regenerado — continuam 43 seções, mas as duas citadas mudaram de conteúdo, e um clone limpo com o patch commitado não tem nenhuma das correções; `native/original/graphics/native_memory.cpp`, `src/host/pc_scheduler.cpp`, `src/host/hang_diagnostics.h` e `native/original/diagnostic_flags.h` entram no mesmo alvo e em `runtime_flow_test`, cujo bloco novo `testVif0UnpackWidths` só roda sob `DISNEY_TEST_ORIGINAL_AOT`. Depois do relink, `--atualizar-manifesto` e `--verificar`. Leituras que estas edições produzem e que hoje não existem em log nenhum: `[vif0] unpack dropped ...` e `[vif0] unhandled opcode ...` (uma linha já prova que há pacote VIF0 fora do modelo, antes era silêncio), `[irq-gated] dmac=... status=...` (exige `DISNEY_IRQ_STATUS_GATE` com `DISNEY_PORT_DIAGNOSTICS`) e os campos `irqSeen`/`irqSuppDmac`/`irqSuppIntc` da linha `[hang-queue]` com `DISNEY_HANG_DIAGNOSTICS`; se `irqSeen` dominar e `irqSuppDmac`/`irqSuppIntc` ficarem perto de zero, a regra de Status não muda nada neste jogo e o gate pode ser arquivado, e se `irqStatusUnknown` for alto nenhum contexto escreveu `Status` e habilitar o gate cortaria todos os handlers. `[hang-dma] modes=` passa a contar toda gravação de `CHCR`, não apenas as que trazem `TAG`, então a leitura do MFIFO (item 16) deixa de ser enviesada. Nada disso tem medição em jogo, e a regressão de colisão existente não cobre o UNPACK do VIF0: o efeito na colisão de `ToyStory_Bedroom` continua sem prova.

## Validação offline dos pacotes 0.5.0 (27/11/2026) e 0.6.0 (06/12/2026), com hashes dos artefatos publicados

_(texto integral das linhas 114–116 do `README.md` anterior a 06/12/2026)_

Em 27/11/2026, o pacote 0.5.0 foi validado em pastas isoladas e sem Python, .NET, CMake ou Visual Studio no `PATH`: a variante de teste do instalador extraiu 107 arquivos, a instalação da ISO concluiu com código 0, converteu 272 colisões e 1.285 entradas de áudio, e `--verificar` conferiu 7.569 arquivos com código 0. O launcher abriu a tela pronta, iniciou o runtime por teclado, manteve a janela do jogo ativa por 12 segundos e foi encerrado com código 0; o ZIP portátil também foi extraído, auditado com 108 arquivos e reconhecido no modo portátil. O instalador oficial não pôde concluir a validação de registro e atalhos neste ambiente porque a escrita em `HKCU` é restrita; a variante `-TestInstall` remove somente esses dois pontos e não é um artefato de release. A Release 0.5.0 foi publicada sem assinatura Authenticode e sem atualização automática; os hashes continuam disponíveis para conferência.

Em 06/12/2026 o pacote 0.6.0 foi gerado e auditado pelo mesmo caminho, sem sessão de jogo: `runtime\DisneySkateRuntime.exe` relinkado às 20:29 com 92.397.056 bytes, `--atualizar-manifesto` e `--verificar` com código 0 sobre **7.568 arquivos**, CTest 4/4 (`runtime_flow`, `graphics_driver`, `native_load_decompress`, `DisneyLauncherTests`) às 20:43 com 33 blocos `PASS` e zero `FAIL`, e empacotamento com allowlist/PE x64/ferramentas validados (107 arquivos no estágio, 108 depois de extrair o ZIP). Os artefatos publicados são `DisneySkateSetup-0.6.0.exe` (75.036.847 bytes, SHA-256 `a73c6fb2e8da20cacda6406c1839af0ca40e522bf4cf60b50aad58abc9d73a72`) e `DisneySkate-0.6.0-portable.zip` (101.814.647 bytes, SHA-256 `8e47899fe480520756438251ae7aa4b693f6c2e80c1a24c48f2c911d6fb9a37d`). A tela **Atualizações** foi aberta por clique real no launcher deste pacote, antes e depois da publicação: com só a 0.5.0 no ar a lista tinha uma linha, e depois de publicar a 0.6.0 a mesma tela passou a mostrar duas linhas (`0.6.0 · instalada · 06/12/2026` e `0.5.0 · anterior · 28/11/2026`), cada uma com os quatro tópicos tirados da seção curada do corpo do release. A Release 0.6.0 está em https://github.com/vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure/releases/tag/0.6.0 com os três assets; os `digest` que o GitHub calculou para o instalador e para o ZIP coincidem com os SHA-256 acima. Nesta data também saíram duas correções visíveis nessa tela: o resumo dizia "a versão mais recente (0.5.0)" com 0.6.0 instalada, e `topicsFromLines` apresentava bullets de seções que não são de mudanças (`## Downloads`) como se fossem o que a versão resolveu — agora um corpo estruturado sem seção de mudanças nem verbete curado devolve lista vazia, coberto por caso novo no grupo **Histórico de versões** de `DisneyLauncherTests`.

## Receitas de diagnóstico: carregamento, áudio e o histórico do traço de colisão na redação integral

_(texto integral das linhas 122–126 do `README.md` anterior a 06/12/2026)_

Para diagnosticar o carregamento do runtime, execute-o com a variável de ambiente `PS2X_CD_LOAD_TRACE=1`; os logs `[cd-load]` separam resolução, leitura, `sceCdRead`, espera de streaming e descompressão.

Para diagnosticar o áudio, o runtime já imprime `[native-audio][stats]` a cada dois segundos sem nenhuma configuração. `DISNEY_AUDIO_STATS_SECONDS` muda o intervalo (e `0` desliga), `DISNEY_AUDIO_TRACE=1` acrescenta o traço `[audio-invoke]` com `pc`, `a0`, `a1` e os registradores `f12..f14` de cada chamada interceptada, limitado a 2.000 linhas, e `[native-audio][final]` resume inícios, quadros não nulos, pico, masters e quantas vezes cada um dos 20 endereços originais substituídos foi chamado.

Para diagnosticar os pares de colisão, o traço já existia atrás de `DISNEY_EXPERIMENT=collision` (ou `all`) e escreve `collision-events.csv` — uma linha por sonda, com `pc`, `ra`, `a0..a3`, `sp`, `v0`, objeto, espaço, descritor e os vetores `position`/`result`/`motion`/`velocity` — em `DISNEY_EXPERIMENT_OUT`, cujo padrão é `analysis/experiments` relativo à pasta de trabalho, com teto de `DISNEY_EXPERIMENT_MAX` linhas (250.000). Os nomes `DISNEY_COLLISION_TRACE` e `DISNEY_COLLISION_ENTRY`, usados nas receitas de teste anteriores, não existiam em nenhum arquivo do repositório, e nenhuma linha desse traço aparece no log da sessão: quem procurasse no `stderr` acharia zero mesmo com o traço ligado. Em 30/11/2026 os dois nomes passaram a ser apelidos que ligam o mesmo fluxo (`native/original/vu/include/ps2_collision_trace.h:52`), as sondas passaram a consultar esse gate unificado (`:198` e `:234`) e a gravação deixou de falhar em silêncio: `ensureOutputDirectory()` cria todos os níveis ausentes do caminho (`:71`), porque `Ps2Exp::outputDir()` só tentava criar o último, e uma pasta de trabalho sem `analysis` produzia CSV nenhum sem aviso; quando ainda assim o diretório ou o arquivo não puder ser aberto, `stderr` recebe uma linha única `[collision] trace directory unavailable` ou `[collision] trace output unavailable` (`:128`, `:143`). A verificação é offline: `runtime_flow_test` liga o próprio traço no `main()`, grava em `build/collision-trace-selftest` e remove a pasta ao terminar. A execução de 30/11/2026 passou com 25 blocos `PASS`, nenhum `FAIL` e código de saída zero, e o CTest passou 4/4, com `runtime_flow` registrando a mesma linha `[collision-trace] rows=62`. registrando 62 linhas de CSV vindas do pipeline do fixture do quarto — estágios `loader_block`, `loader_descriptor`, `broadphase_candidates`, `sweep_candidates`, `narrowphase_mask` e `narrowphase_return`, com `0x00411268` (o pool de candidatos do fixture) e `pc=0x0010e824`, ou seja, o corpo de retomada patcheado. O mesmo registro, com as mesmas 62 linhas, ficou em `analysis/experiments/collision-events.csv` numa execução com `DISNEY_EXPERIMENT=collision` e o diretório padrão. O bloco novo cobre a parsing do apelido (`1` liga, `0` e vazio desligam), a criação idempotente de diretórios aninhados e a conferência do CSV; `runtime\DisneySkateRuntime.exe` foi relinkado no mesmo dia (90.929.664 bytes, 20:13) e a conferência do binário encontra as duas mensagens novas e o nome do apelido; a gravação durante a gameplay ainda não foi reexecutada depois dessa mudança.

## Tabela de controles homologados com VID/PID, coleções HID e medições de 06/12/2026

_(texto integral das linhas 149–152 do `README.md` anterior a 06/12/2026)_

| **Gamepad tipo Xbox 360** (USB) | XInput | **Homologado**: usado nas sessões de jogo. Em 06/12/2026 o slot XInput 0 foi medido ativo (`type=1`, `subtype=1`, máscara `0xffc0`, nome `Controller (XBOX 360 For Windows)`), coleção `HID\VID_045E&PID_028E&IG_00` com página/uso HID `0x01/0x05` (game pad). |
| **GameSir Nova Lite** | **cabo USB-C** ou **dongle 2,4 GHz** com **LED verde** (modo XInput) | Entra pela mesma porta do Xbox 360, sem arquivo de mapeamento: o registro desta máquina já tem `USB\VID_3537&PID_1040&MI_00` como **"Controlador XBOX 360 para Windows"** com `xusb22.inf` e a coleção de jogo `HID\VID_3537&PID_1040&IG_03`. **Falta abrir o jogo com ele conectado** para virar "Homologado". |
| **GameSir Nova Lite** | conexão medida em 06/12/2026 (aparelho GameSir aceso, fora do modo XInput) | **Não é um gamepad neste modo**: presente apenas como `USB\VID_3537&PID_2106`, uma coleção de fornecedor (página `0xff7a`, nome `HID zkm`), sem coleção game pad/joystick e sem slot XInput livre. Nenhum arquivo de mapeamento resolve — é preciso trocar o modo do controle. |
| **GameSir Nova Lite** | Bluetooth (LED azul) | **Indisponível nesta máquina**: não há rádio Bluetooth (`Get-PnpDevice -Class Bluetooth` não retorna aparelhos). Além disso, em Bluetooth o controle expõe apenas DirectInput (`Wireless Controller`) e o banco de mapeamentos embutido no raylib não tem linha para ele — o gamepad apareceria "presente e mudo". |

## Atribuição por porta do PlayStation 2 — texto integral com endereços, variáveis de ambiente e estado da prova

_(texto integral das linhas 154–166 do `README.md` anterior a 06/12/2026)_

Dois controles conectados ao mesmo tempo entram como jogadores separados: o runtime
atribui por ordem, **porta 0 = primeiro gamepad, porta 1 = segundo**
(`hostPadForPort` em `src/host/pc_pad.cpp:40` e `gamepadForPort` em
`native/original/input/native_pad_services.cpp:87`). A porta de cada canal vem do próprio
binário: `FUN_00112770` usa `device+0xe4` como índice das tabelas por porta, e a
emulação da libpad abre duas portas (`scePadGetPortMax` = 2). Uma porta sem controle
devolve pacote neutro em vez de repetir o jogador 1, e o teclado só vale para o
jogador 1. O número de gamepads que o Windows entregou aparece em
`[hang-host-pad-event] pads=N` (`DISNEY_HANG_DIAGNOSTICS=1`) e a porta lida aparece em
`[native-game-input] ... port=` (`DISNEY_AOT_TRACE_PAD=1`). **Estado da prova:** a
atribuição por porta tem teste automatizado com dois gamepads simulados
(`scripts/Testar-Controles.cmd`); falta jogar com dois controles físicos ligados para
confirmar que o jogo abre o canal da porta 1.

## Build interrompido de 30/11/2026, regeneração do `vendor/PS2Recomp-port.patch`, reconstrução de `analysis/functions.csv` e ressincronização do manifesto

_(texto integral das linhas 242–256 do `README.md` anterior a 06/12/2026)_

Em 30/11/2026 esse script parou no passo 3: `Bootstrap-PS2Recomp.ps1` não reconheceu o checkout de `tools\PS2Recomp` (HEAD no commit fixado `e563698`, 35 arquivos modificados) como resultado do `vendor\PS2Recomp-port.patch` — a verificação reversa falhou em `ps2xRuntime/src/lib/Kernel/Stubs/MPEG.cpp:1608` e também em `MPEG.h`, e a verificação direta falhou igual, porque `MPEG.cpp`/`MPEG.h` divergem do patch registrado em 24/11/2026. O script preserva a pasta e não altera nada. A compilação do alvo continua possível com o checkout atual, usando a configuração já existente em `build\port` (`-DDISNEY_BUILD_ORIGINAL_AOT_CANDIDATE=ON`):

```powershell
cmake --build build\port --config Release --target ps2EntryRunner --parallel 2
```

Em 30/11/2026 esse alvo foi recompilado com a instrumentação de áudio e `runtime\DisneySkateRuntime.exe` foi relinkado (90.912.768 bytes, 18:21). A conferência do binário encontra as sondas novas (`native-audio][stats]`, `native-audio][final]`, `audio-invoke] pc=`, `SILENCIADA` e `DISNEY_AUDIO_STATS_SECONDS`). No mesmo dia `runtime_flow_test` passou pelo executável e `DisneyNativeAudioTest` passou com as quatro asserções de unidade de ganho adicionadas.

Em 30/11/2026 o patch foi regerado a partir da árvore atual de `tools\PS2Recomp` (291.730 bytes, 40 arquivos). A divergência era unilateral: a árvore tinha alterações em `ps2xRuntime/src/lib/Kernel/Stubs/CD.h`, `ps2xRuntime/src/lib/Kernel/Stubs/Helpers/Support.h`, `ps2xRuntime/src/lib/Kernel/Stubs/SIF.cpp`, `ps2xRuntime/src/lib/Kernel/Syscalls/Deci2.cpp`, `ps2xTest/src/ps2_sif_dma_tests.cpp` e conteúdo novo em `MPEG.cpp`, `MPEG.h`, `ps2_audio.cpp`, `ps2_exp_hooks.h`, `ps2_exp_trace.h`, `ps2_profile.h`, `ps2_vu1_native.h`, `ps2_vu1_native.inl` e `ps2_vu1_step.inl` que o patch de 24/11/2026 não registrava. `android/gradle/wrapper/gradle-wrapper.properties` ficou fora do patch por não ser alteração de código do compilador/runtime; a mudança continua local no checkout. Validação: o patch aplica sem erros sobre um checkout limpo de `e563698`, a verificação reversa na árvore atual passa e `.\scripts\Bootstrap-PS2Recomp.ps1` termina reconhecendo o checkout como já preparado.

Ainda em 30/11/2026, depois da correção das instruções DIV do VU0, o patch foi regerado uma segunda vez (296.682 bytes, 41 arquivos). Entraram `ps2xRecomp/src/lib/vu_translation_helpers.cpp` (VDIV/VSQRT/VRSQRT) e `ps2xRuntime/include/ps2_runtime_macros.h` (os helpers `Ps2VuDivOperand`, `Ps2VuDivOverflow`, `Ps2VuSqrt`, `Ps2VuRSqrt`), que até então não tinha nenhuma alteração registrada. A comparação entre o patch anterior e o novo não remove nenhuma linha além dos cabeçalhos `index` e do deslocamento dos contadores de contexto — a mudança é só aditiva. Os dois sentidos foram conferidos de novo: `git apply --check` sobre um clone limpo em `e563698` e `git apply --reverse --check` na árvore atual passam, e `.\scripts\Bootstrap-PS2Recomp.ps1` continua encerrando com o checkout reconhecido como já preparado.

As entradas que faltavam para `.\scripts\Recompilar.ps1 -Config ghidra -PrepareGuestEntries` voltaram a existir. `analysis\functions.csv`, declarado como `ghidra_output` em `recomp\ghidra.toml`, é lido pelo recompiler como entrada e sumiu junto com a pasta `analysis\`, ignorada pelo Git; como o Ghidra não está instalado nesta máquina (`ghidraRun.bat` fora do PATH e `GHIDRA_HOME` vazio), o CSV foi reconstruído em 30/11/2026 por `scripts\rebuild_functions_csv.py` a partir dos cabeçalhos `// Function:` e `// Address:` já gravados nos arquivos de `src\generated-ghidra`: 41.824 registros, 56 arquivos de stub sem anotação ignorados e nenhum endereço inicial duplicado. É o reflexo da última exportação, não uma exportação nova — `ExportPS2Functions.java` continua sem ter sido executado. `analysis\disjoint-initial-functions.json`, que faltava na mesma pasta e é exigido por `requireSourceFiles` em `src\launcher\install.cpp:807`, foi regerado por `scripts\find_recovered_functions.py` com 509 funções. Uma conferência somente leitura do caminho do preparador resolve os 11 pontos de entrada do convidado — 10 por dono único no CSV e 1 pela lista de recuperadas — sem ambiguidade e sem alvo sem dono. Nenhuma recompilação AOT foi executada nessa validação. Em 01/12/2026 a recompilação foi executada, e essa omissão das 56 linhas sem anotação custa os 55 despachantes de syscall na tree regenerada — o detalhe da conferência e o CSV derivado que os restaura estão no item **Reproduzibilidade da regeneração do AOT** acima.

O manifesto do launcher também foi ressincronizado. Depois do relink de `runtime\DisneySkateRuntime.exe` (90.929.664 bytes, 20:13), `--verificar` falhava com `Tamanho divergente no manifesto` nesse arquivo, porque o registro de 29/11/2026 ainda apontava 90.907.136 bytes. `--atualizar-manifesto` regravou `analysis\launcher\package-manifest.sha256` e a auditoria integral passou a conferir 7.568 arquivos com `RESULTADO: pacote pronto para jogar`.

## Conteúdo do empacotamento local na redação integral

_(texto integral das linhas 270–270 do `README.md` anterior a 06/12/2026)_

O resultado fica em `dist\DisneySkateSetup-0.6.0.exe`, `dist\DisneySkate-0.6.0-portable.zip` e `dist\SHA256SUMS.txt`. O script compila launcher, COL8 autocontido e recuperador de música, incorpora Python 3.12.10 e Neversoft Multitool CLI v1.3.4 com hashes fixados, valida allowlist/PE x64/manifesto e só então gera os dois pacotes. Não inclui ISO, dados extraídos, áudio derivado, assets gerados, saves, logs, PDBs ou capas soltas; a capa do launcher é incorporada ao executável.

## Pull request automático (07/12/2026)

`.github/workflows/auto-pull-request.yml` roda em `push` fora da `main`, com o `GITHUB_TOKEN` do próprio workflow
(`pull-requests: write`). Não abre PR se a branch não tem commits além da `main` ou se já há um PR aberto.
Depende de *Settings → Actions → General → Allow GitHub Actions to create and approve pull requests*.
O GitHub usa o arquivo presente na branch enviada, então branches antigas precisam receber a `main`.
**Não** executado ainda. PRs criados com `GITHUB_TOKEN` não disparam outros workflows automaticamente.

## Grafo offline do Ghidra em TSV e a barreira de DMA de 13 sítios (06/12/2026)

### Por que isto existe

As perguntas abertas (kick de DMA, colisão, congelamento) eram respondidas com sessão de jogo e print de tela, e cada pergunta nova ao Ghidra custava uma execução headless avulsa por endereço — o rastro está em `analysis\xref-10c0b8.txt`, `analysis\xref-197450.txt`, `analysis\decompile-270f58.txt`. A mudança foi exportar o programa inteiro **uma** vez e passar a consultar o resultado offline, sem abrir o Ghidra e sem abrir o jogo.

### Ferramenta escolhida, das três candidatas

- **Graphviz** — instalado: `winget install --id Graphviz.Graphviz`, versão 16.1.3, binário em `C:\Program Files\Graphviz\bin\dot.exe` (verificado com `dot -V` e com um SVG de teste). É o que transforma o resultado de `chain`/`dot` em PNG para leitura humana.
- **RenderDoc** — não instalado. O depurador só enxerga as chamadas de renderização do **host**; a verdade do port está no caminho GIF/VIF/VU e na memória do convidado, e capturar um frame exige exatamente a sessão de jogo que se quer abolir. Não atende nenhum item aberto, nem o de fidelidade de cor, cuja causa está antes do OpenGL.
- **Ghidra Function Graph** — nada a instalar: o Ghidra 12.1.4 já está em `C:\Users\vitor\OneDrive\Documentos\ChatGPT\REA\tools\ghidra-12.1.4\ghidra_12.1.4_PUBLIC`, com a extensão `ghidra-emotionengine-reloaded` carregada (é dela que vêm os símbolos `REG_DMAC_1_VIF1_CHCR`, `REG_VIF1_STAT`). O grafo da interface GUI serve a olho humano; para agente o que presta é a API de programa em modo headless, que é o que o export novo usa.

### Arquivos e comando

`scripts\ps2_graph_export.java` (novo) escreve três TSVs em `analysis\regraph\`:

| arquivo | bytes | conteúdo |
| --- | --- | --- |
| `ghidra-edges.tsv` | 11.024.946 | 113.075 referências, com função de origem, alvo, tipo, leitura/escrita e mnemônico |
| `ghidra-hw.tsv` | 129.047 | 1.850 acessos a registrador de hardware, com origem `REF`, `CONST`, `ADDR`, `LUI` ou `BASE` |
| `ghidra-functions.tsv` | 408.394 | entrada, nome, tipo e tamanho de cada função |

A execução medida foi `instrucoes=495210 referencias=113075 linhasHw=1850`. A linha de comando que funciona neste projeto (o `-process` **não** aceita barra no início, senão o Ghidra morre em `invalid filename specified`):

```powershell
& "$headless" "$PWD\analysis" DisneySkate -process SLUS_206.07 -noanalysis `
    -scriptPath "$PWD\scripts" -postScript ps2_graph_export.java "$PWD\analysis\regraph"
```

`scripts\re_graph.py` (novo, só biblioteca padrão do Python 3.11.9) carrega os TSVs e responde `stats`, `callers`, `callees`, `chain`, `reach --up --depth N --list`, `hw <registrador>` e `dot ... --out arquivo.png`, este último chamando o `dot` do Graphviz.

Detalhes de API que custaram três tentativas de compilação e valem ficar registrados: `Instruction` não tem `getReferences()`, o nome é `CodeUnit.getReferencesFrom()`; não existe `Reference.isReadAccess()`/`isWriteAccess()`, então leitura/escrita é deduzida do mnemônico e do `RefType`; `Memory.getAddressMap()` não existe, os intervalos vêm de `Memory.getBlocks()`; o operando dobrado de `lui`+deslocamento chega como `Address` e não como `Scalar`, e `Scalar` usa `getValue()`.

### O que o grafo respondeu no mesmo dia

1. **A cobertura de `lui`+deslocamento era o problema.** Sem a origem `BASE`, o arquivo de hardware tinha ~90 linhas e `0x10009000` (`CHCR1`) aparecia com **zero** acessos, contradizendo a medição de sessão de 322 kicks/s. Com o rastreamento de base, `CHCR1` passou a ter 2 sítios estáticos e o total de registradores distintos chegou a 311.
2. **`FUN_00161048` (`0x161048`) é o kick de VIF1 e ele é síncrono por construção.** O corpo decompilado:

```c
lVar1 = FUN_001540c8(0x362550);
if (lVar1 != 0) {
  FUN_002db008(1); FUN_002daa68(); FUN_002d3998(1); FUN_00161138(); FUN_002cd278(0);
  FlushCache(0);
  REG_DMAC_1_VIF1_QWC = 0;
  REG_DMAC_1_VIF1_TADR = *(undefined4 *)(DAT_00346b44 + 4);
  REG_DMAC_1_VIF1_CHCR = 0x145;
  FUN_002dab08(0,0);          // espera
  FUN_00162798(1,0,0,0);
}
```

3. **`FUN_002dab08` (`0x2dab08`) é a barreira.** O laço relê `REG_DMAC_1_VIF1_CHCR & 0x100`, `REG_DMAC_2_GIF_CHCR & 0x100`, `REG_VIF1_STAT & 3`, `_cfc2(in_vc13) & 0x100` e `REG_GIF_STAT & 0xc00` e só retorna quando todos zeram. Ela é chamada de **13 funções** (`0x114988`, `0x114f70`, `0x15c0d8`, `0x160d28`, `0x161048`, `0x166928`, `0x1690b8`, `0x170020`, `0x170358`, `0x170fb0`, `0x1742b0`, `0x183d18`, `0x184ac8`), com 26 sítios de chamada somados.
4. Consequência direta para o item 3 das pendências: a hipótese de trabalho de que "o jogo não consulta `VIF1_STAT`, então adiar o kick compensa" **não se sustenta**. O convidado consulta `VIF1_STAT` e os bits `STR` de `CHCR1`/`CHCR2` dentro de um laço; adiar o kick sem manter `STR` armado até o fim da transferência faz a espera retornar cedo e o jogo segue com a cadeia pela metade. O desenho do kick assíncrono tem de ser: armar `STR` no `sw` em `CHCR`, executar a cadeia fora da thread do EE e só limpar `STR`/`VIF1_STAT` quando ela terminar.
5. A cadeia completa do kick, com 57 nós, foi desenhada em `analysis\regraph\dma-vif1-kick.png` e o caminho mínimo `FUN_00115570 → FUN_00114988 → FUN_002dab08` em `analysis\regraph\cadeia-kick-espera.png`, gerados pelo `dot` do Graphviz.

### O que **não** foi medido

- Nenhuma compilação, nenhum teste e nenhuma sessão de jogo foram executados nesta entrega; as quatro edições (dois scripts novos, `README.md` e este arquivo) não passaram por build.
- A contagem de sítios estáticos de `CHCR1` (2) não bate com os 322 kicks/s medidos em sessão, e a diferença não foi explicada: o rastreamento de base é intra-função e não resolve base indexada por tabela nem base carregada de memória, então há sítios que o export não vê. Não há número para essa cota.
- `_cfc2(in_vc13)` dentro da barreira não foi interpretado: não foi confirmado qual registrador de controle do VU0 o convidado lê aí, nem se o port devolve o valor certo.
- Os 496 alvos de dados que caem dentro de função (ponteiro para função, o despachante do item 15 das pendências) foram exportados mas ainda não foram consultados.
- O `FlushCache(0)` antes do kick é visível no corpo decompilado; se o port o implementa como no-op não foi conferido aqui.

## Triagem das ferramentas de desenvolvimento em C++ e primeira varredura do Cppcheck (06/12/2026)

### O que foi medido antes de escolher

| Candidato | Evidência coletada na árvore | Decisão |
| --- | --- | --- |
| Cppcheck | 175 arquivos escritos à mão: `src/host` 13, `src/launcher` 30, `native/original` 108, `tests` 24 | instalado |
| clangd + clang-tidy | nenhum `compile_commands.json` em `build`, sem Ninja, sem `CMakePresets.json`; o fluxo é MSBuild serial e `find` conta 51.696 `.cpp/.h/.inl`, quase todos stubs AOT de `src\generated-ghidra` e `src\generated-initial` | adiado |
| Doxygen | `grep` por `///`, `//!` ou `@brief` em `src`, `native`, `runtime`: **0 arquivos** | rejeitado |
| Tracy Profiler | já existe instrumento offline: `dist\native-tools\Release\DisneyOriginalGraphicsReplay.exe` (6.257.152 bytes, 01/12) com `--profile-captured`, `--benchmark-vu` e `--qualify-gpu`, despachados em `tests\native_original_graphics_replay.cpp:68-70`, e a receita `scripts\Medir-Desempenho-Nativo-Offline.ps1` | adiado |
| Catch2 | `tests\runtime_flow_test.cpp:30` tem harness próprio (`check()` com `FAIL:` em stderr e `exit(1)`) com mais de 100 asserções de VU0, colisão, orçamento de ciclos, COL/BSP e syscall, e CTest fecha 4/4 | rejeitado |
| Ghidra + scripts de exportação | entregue no item acima (`ps2_graph_export.java` + `re_graph.py`) | já coberto |
| MCP | esta sessão já carrega REA (207 ferramentas), browser-use e node-repl | já em uso |

### Instalação e comando

`winget install --id Cppcheck.Cppcheck` levou a versão 2.22.0. A primeira tentativa terminou com código 1602 (`Você cancelou a instalação`) porque o MSI pede elevação e o prompt foi encerrado; a segunda tentativa, com o UAC aceito, instalou em `C:\Program Files\Cppcheck\cppcheck.exe`. A varredura não compila nada e não abre o jogo:

```powershell
& 'C:\Program Files\Cppcheck\cppcheck.exe' --std=c++20 --enable=warning,portability,performance `
    --inline-suppr --quiet -j 4 --suppress=missingInclude --suppress=unmatchedSuppression `
    --suppress=useStlAlgorithm `
    -i native/original/iop/generated -i native/original/vu/generated `
    src/host native/original
```

Saída em `analysis\cppcheck-2026-12-06.err.txt` (108 linhas) e `analysis\cppcheck-2026-12-06.txt` (vazia — o Cppcheck escreve os achados em stderr).

### Os 34 achados

Nenhum `error`. Por identificador: `uninitMemberVarNoCtor` 27, `invalidPointerCast` 4, `returnByReference` 1, `passedByValue` 1, `identicalConditionAfterEarlyExit` 1.

1. **O único candidato a defeito de lógica é falso positivo inofensivo.** Em `native\original\graphics\native_memory.cpp:1634` o segundo `if (chainFailed)` vem depois do mesmo teste em 1629. A variável é local (`bool chainFailed = false;` em 1424) e só recebe `true` em 1430, antes dos dois; `appendData` não a altera. O guard de 1634 é inalcançável — código redundante, não bug, e a cadeia DMAtag do VIF1 não está errada por isso.
2. **Os quatro `invalidPointerCast` são type-punning deliberado de SSE**, em `native\original\vu\ps2_vu1_impl.inl:1623`, `:2469`, `:2498` e `:2552` (`reinterpret_cast<const float *>` sobre `kDestMaskBits`, `lanes`, `mem + address`). Em C++20 o equivalente sem UB é `std::bit_cast`, que gera a mesma instrução, mas nada foi alterado nesta entrega.
3. **Os 27 membros sem inicializador** se concentram em `gs_hw_backend.cpp` (12, o `HwVertex` com `x/y/z/r/...`), `ps2_vu1_impl.inl` (10), `native_memory.cpp` (4) e `native_gpu_capture.h` (1, `ClearData::rgba`). É a classe de achado que importa aqui: se algum campo for lido antes de escrito, o sintoma é nondeterminístico.

### A triagem caso a caso dos 27 (mesma data)

**Nenhum dos 27 é leitura antes de escrita.** Os 27 foram conferidos um a um contra o producer de cada struct, lido no arquivo; a tabela diz o sítio e o motivo:

| achado | qtd | producer | por que não há leitura antes da escrita |
|---|---|---|---|
| `HwVertex::x,y,z,r,g,b,a,s,t,q,u,v` | 12 | `addVertex`, `native\original\graphics\gpu\gs_hw_backend.cpp:1321-1332` | escreve os doze campos e só então faz `pending.push_back(h)`; o consumidor OpenGL pega os campos por `offsetof(HwVertex, x/z/r/s/u/cu0)` em `:671-676`, sempre sobre vértices já empurrados. Os outros quatro campos (`cu0/cv0/cu1/cv1`) já tinham inicializador de sentinela |
| `Vu1FlagRecord::ready,mac,status,extra,clip,writes` | 6 | `statusPush` (`native\original\vu\ps2_vu1_impl.inl:1892-1904`), `clipPush` (`:1906-1918`), `loadFlags` (`:1920-1952`) | os três producers cobrem os seis campos, e toda leitura do anel está limitada por `[flagHead,flagTail)` / `[clipHead,clipTail)` — faixa que só contém registros empurrados |
| `Vu1FastCtx::flags`, `Vu1FastCtx::clips` | 2 | idem aos três acima | são vetores de `Vu1FlagRecord` (`:1267-1268`), então herdam o estado zerado do registro. `Vu1FastCtx ctx;` em `:2724` é de fato o único objeto de pilha indeterminado da lista, mas `ctx.norm` recebe a sombra (`:2727`) e o anel só é lido via head/tail |
| `Vu1NormShadow::norm` | 1 | `syncAllNorm` (`:1712-1716`) | as duas instâncias são globais `inline` (`vu1NormShadow`, `vu0NormShadow`) → inicialização estática zero; `syncAllNorm` regride as 33×4 floats sempre que `owner != &vu` ou `!valid` |
| `FmacCore::safe` | 1 | `fmacCore` retorna por agregado (`:2255-2256`) | não existe `FmacCore` construído vazio em lugar nenhum; o `return {s, t, result, product, resultZero, productZero, …}` lista os sete membros |
| `Sink::arbiter,path2DirectHl,direct,queued` | 4 | `native\original\graphics\native_memory.cpp:2130`: `} sink{m_gifArbiter, pathId, path2DirectHl, drainImmediately, false};` | único sítio de construção, já agregado e completo |
| `ClearData::rgba` | 1 | `native\original\graphics\gpu\native_gpu_worker.cpp:157`: `DisneyCapture::ClearData{c,rgba}` | única construção; o `rgba` vem do parâmetro de `ClearFramebuffer` |

Os inicializadores padrão foram adicionados **mesmo assim**, em quatro arquivos (`gs_hw_backend.cpp:435-438`, `ps2_vu1_impl.inl:1241-1246`/`:1276`/`:2195`, `native_memory.cpp:2125-2129`, `native_gpu_capture.h:16`), para que o Cppcheck vire porta de regressão limpa em vez de ruído constante. Duas coisas foram conferidas por leitura antes de editar: `ClearData` e `HwVertex` continuam trivially copyable (o `static_assert` do `record<T>` da captura exige isso, e NSDMI não remove a trivialidade de cópia), e `Vu1NormShadow::norm` é `alignas(16)`, valor que o `= {}` preserva.

A varredura foi reexecutada com o **mesmo comando** da seção anterior e o resultado está em `analysis\cppcheck-2026-12-06-pos-triage.err.txt`: código de saída 0, **zero** `uninitMemberVarNoCtor`, **7** achados no total — 4 `invalidPointerCast`, 1 `returnByReference`, 1 `passedByValue`, 1 `identicalConditionAfterEarlyExit`. São exatamente os sete que já existiam: de 34 para 7 saíram apenas os 27 triados, nenhum outro apareceu.

### O que **não** foi medido

- Nenhuma compilação, teste ou sessão: as edições desta entrega são só `README.md`, este arquivo e dois artefatos novos em `analysis\`.
- As árvores geradas ficaram fora da varredura por decisão (`-i` nos dois `generated`), então o Cppcheck não viu os stubs AOT nem o IRX do IOP gerado.
- O custo real de cada achado foi triado por leitura na subseção acima, e nenhum `inline-suppr` foi adicionado ao código — a correção é o inicializador de membro, não a supressão.
- A triagem dos 27 é estática: não houve compilação, então o `= 0` / `= {}` novo ainda não foi validado por `cl.exe`, e os quatro arquivos tocados entram em `ps2_runtime` (logo em `runtime_flow_test`, `ps2EntryRunner` e no executável do pacote).
- `clangd` continua sem caminho: o gerador Visual Studio não escreve `compile_commands.json`, e uma configuração Ninja exigiria `vcvars` mais o escopo dos 51.696 stubs. Nada foi tentado nessa direção.
- As duas workflows de CI (`windows-source-build.yml`, `windows-release.yml`) não receberam etapa nova; rodar o Cppcheck no CI é mudança de infraestrutura compartilhada e depende de aprovação.

## Censo de alcançabilidade dos alvos de despacho e o número "59" (06/12/2026)

### Por que o censo foi feito

O `README.md` (item 15) e o item 16 desta lista carregavam "os 59 alvos de despacho sem prólogo" como pendência de arquitetura, e o item 16 dizia que eles "continuam esperando o censo de alcançabilidade antes de qualquer edição". `git log -S"59 alvos"` mostra que o número entrou nos dois arquivos em 06/12/2026 (`413dc71`, `6c1574e`) e **nenhum artefato do repositório o produz**: não há script, log, CSV ou TSV de onde 59 saia de uma contagem. O censo abaixo foi rodado para decidir se o número existia e, se não, qual é a população real.

### Metodologia (dois scripts novos, tudo offline)

`scripts/fnptr_census.py` conta as arestas `kind=DATA` de `analysis/regraph/ghidra-edges.tsv` cujo alvo é uma função do grafo e cruza com os chamadores `kind=FLOW`. `scripts/fnptr_prologue_census.py` lê `original/extracted/SLUS_206.07` pelos program headers, pega as 12 primeiras palavras de cada alvo e aplica a regra de entrada do próprio recompiler — `LooksLikeCallableEntry` de `tools/PS2Recomp/ps2xRecomp/src/lib/elf_parser.cpp:502`, com `kStandardProbeWords = 8` (`:520`) e `kDelayedPrologueProbeWords = 12` (`:525`): `addiu`/`daddiu sp,sp,-N`, `sw`/`sd`/`sq ra,off(sp)`, `jr ra`, `j`. A saída textual fica em `analysis/regraph/fnptr-prologue-census.txt` e as linhas em `analysis/regraph/fnptr-prologue-census.csv`. `scripts/fnptr_hot_cross.py` faz o cruzamento final: reconstrói a população de órfãos e soma as linhas `[hang-hot-time]` de todo `.log` em `analysis\`, endereço por endereço — é a procedência da tabela abaixo.

### O que o grafo realmente tem de ponteiros

496 referências brutas, 401 pares distintos `srcFn`→`dstFn`, 368 funções-alvo distintas, 207 funções-fonte. Por tipo de referência: `PARAM` 345, `DATA` 134, `READ` 16, `WRITE` 1. Por origem: 494 `in-function`, 2 `literal`. **348 dos 368 alvos não têm nenhum chamador `FLOW`.**

A classe dominante (`PARAM`, 345) obriga a uma ressalva que os "496 ponteiros" não tinham: em `0x16114c`, dentro de `FUN_00161138`, a instrução é `addiu $a1, $a1, -0x5B40` (`0x24a5a4c0`) e o Ghidra registrou para ela uma referência `PARAM` para `0x15a4c0` — é o imediato `0xa4c0` lido como endereço, não um ponteiro. Parte dos 496 é, portanto, falso positivo de recuperação de constante, e o número nunca foi censo de tabela de despacho.

### Os 368 alvos contra a regra de prólogo

Todos os 368 caem dentro de `.text` (`0x100000`–`0x2f63a0`). Veredito: **366 aceitos** por `stack-prologue`, **2 sem prólogo reconhecido** — `0x24a618` e `0x24a760` — e ambos **já têm corpo AOT** (`src/generated-initial/sub_0024A618_0x24a618.cpp`, `sub_0024A760_0x24a760.cpp`). Zero alvos "sem prólogo e sem corpo", que é justamente a categoria que o item 15 descrevia. A população de ponteiros do grafo está coberta; o número 59 não aparece em nenhum corte dela.

### A população real por trás do item: os `entry_*` fora de toda função

Cruzando os corpos AOT com as faixas de função do Ghidra (`analysis/regraph/ghidra-functions.tsv`, 9.390 `INTERNAL`):

- **31.434** corpos `entry_*` no total;
- **30.950** dentro de uma `FUN_` do Ghidra — o `entry_<addr>` legítimo de re-entrada interna, gerado em `tools/PS2Recomp/ps2xRecomp/src/lib/ps2_recompiler.cpp:498` a partir de `externalEntryPoints`/`resumeEntryPoints` do `ControlFlowAnalyzer`;
- **482** fora de toda `FUN_` do Ghidra;
- **222** arquivos desses sem prólogo reconhecido, que são **221 endereços distintos** (um endereço tem dois arquivos, um em `generated-ghidra` e outro em `generated-initial`).

Agrupados por bloco de 4 KB: `0x1ca000` 52, `0x133000` 34, `0x2df000` 29, `0x122000` 23, `0x15a000` 14, `0x2e3000` 6, depois `0x29b000`/`0x2be000`/`0x225000`/`0x2cd000` 5, `0x2cb000` 4, `0x2f1000` 3. O cluster `0x133000` já era conhecido por outro caminho: `src/host/guest_entries.cpp:70-79` registra à mão dez entradas dele (`if (!runtime.hasFunction(0x1338xxu)) runtime.registerFunction(...)`), ou seja, alguém já esbarrou nessa faixa e resolveu caso a caso.

Nada disso é inalcançável em tempo de execução: os quatro mais quentes estão na tabela de despacho — `src/generated-ghidra/register_functions.cpp:21478` (`0x15a4ac`), `:21479` (`0x15a4c0`), `:21481` (`0x15a548`), `:21490` (`0x15a7d4`), `:21493` (`0x15a89c`). A orfandade é **lacuna da análise estática do Ghidra**, não do AOT.

### O encontro com os blocos quentes dos logs

Somando todas as linhas `[hang-hot-time]` dos `.log` conservados em `analysis\` — 195 linhas, 116 endereços distintos, acúmulo entre sessões diferentes —, **8 dos endereços quentes são órfãos sem prólogo**, e os dois maiores do corpus inteiro vêm do cluster `0x15a000`:

| endereço | ms acumulados | corpo |
|---|---|---|
| `0x15a7d4` | 42.602,1 | `entry_0015a7d4_0x15a7d4.cpp` |
| `0x15a548` | 37.418,8 | `entry_0015a548_0x15a548.cpp` |
| `0x15a760` | 2.624,8 | `entry_0015a760_0x15a760.cpp` |
| `0x15a624` | 2.581,6 | `entry_0015a624_0x15a624.cpp` |
| `0x15a844` | 1.844,2 | `entry_0015a844_0x15a844.cpp` |
| `0x15a5d0` | 1.516,3 | `entry_0015a5d0_0x15a5d0.cpp` |
| `0x274a80` | 126,3 | `entry_00274a80_0x274a80.cpp` |
| `0x274a28` | 80,7 | `entry_00274a28_0x274a28.cpp` |

Os dois primeiros só perdem entre si e ganham de todo o resto: o terceiro da lista geral é `0x2c9e10` (`RotateThreadReadyQueue`) com 11.525,7 ms.

### O que o bloco 0x15a4c0–0x15aad8 faz (desmontagem estática)

O Ghidra tem `FUN_0015a468` com corpo de 88 bytes — que termina em `0x15a4c0` exatamente — e a função seguinte só existe em `FUN_0015aad8`. **Não há nenhuma função cobrindo os 1.560 bytes (≈390 instruções) entre as duas.** A desmontagem dessa faixa, conferida contra os mnemonics que o próprio Ghidra gravou nos corpos AOT (ex.: `src/generated-ghidra/entry_0015a89c_0x15a89c.cpp:23-74`), é o caminho de submissão de DMA do jogo, repetido para cada variante:

```
lui  $v0, 0x1000 ; ori $v0, $v0, 0x9020 ; sw $zero, 0x0($v0)        // 0x10009020 = 0
ori  $a0, $a0, 0x9030 ; lw $v0, 0x0($a1) ; sw $v0, 0x0($a0)         // 0x10009030 = endereço da lista de tags
ori  $v1, $v1, 0x9000 ; addiu $a3, $zero, 0x145 ; sw $a3, 0x0($v1)  // 0x10009000 = 0x145 → kick do VIF1
ori  $v0, $v0, 0xa020 ; sw $zero, 0x0($v0)                          // idem para o GIF:
ori  $v1, $v1, 0xa030 ; sw $v0, 0x0($v1)                            // 0x1000A030 = endereço
ori  $v0, $v0, 0xa000 ; addiu $a0, $zero, 0x105 ; sw $a0, 0x0($v0)  // 0x1000A000 = 0x105 → kick do GIF
lui  $t0, 0x36 ; sw $zero, 0x2614($t0)                              // flags próprias em 0x36002610 / 0x36002614
```

`analysis/regraph/ghidra-hw.tsv` registra 17 instruções da faixa com `hwAddr = 0x10000000` e `fn = "-"` — o Ghidra viu o acesso ao bloco de I/O `0x1000_xxxx` mas nunca criou a função que o faz. No port, `0x10009000` e `0x1000A000` são as bases de CHCR de VIF1 e GIF (casos em `native/original/graphics/native_memory.cpp:1143` e `:1145`, faixa tratada a partir de `:1334`), e `0x145`/`0x105` carregam o bit 0 (`CHCR.STR` na convenção do port, comentada em `:1349-1352`) mais o bit 8 (`TAG`), então a gravação cai no caminho que **termina a transferência dentro da própria escrita** — o comentário em `:1362-1364` diz isso literalmente ("The port finishes the transfer inside this write, so STR has already self-cleared"). O endereço da lista de tags vai em `+0x30`, que é de onde `:1415` lê `tagAddr`. O kick assíncrono que a pendência pede passa, portanto, por esse bloco que o Ghidra não functionizou.

A mesma faixa ainda mexe na janela de registradores do GS: em `0x15a690`–`0x15a6dc` os mnemonics gravados no corpo AOT (`src/generated-ghidra/entry_0015a690_0x15a690.cpp:23-56`) são `lui $v0,0x1200` + `ori $v0,0x1010` + `sd $v1,0x0($v0)` com `$v1 = 0xFF00`, `ld $v1,0x0($a1)` sobre `0x12001000` e `ori $a0,0x1080` — 0x12000000 é `PS2_GS_BASE` (`tools/PS2Recomp/ps2xRuntime/include/runtime/ps2_memory.h:48`), e o port trata essa janela em `isGsPrivReg`. É, portanto, uma rotina completa de submissão gráfica: kick de VIF1, kick de GIF, poke de registrador do GS por `ld`/`sd` de 64 bits, e no fim `sync` (`0x15a67c`), `ei` (`0x15a680`) e `jr $ra` (`0x15a684`), como o próprio passe inicial decodificou em `src/generated-initial/sub_0015A4C0_0x15a4c0.cpp:473-481`. O bloco **retorna** sem esperar nada em registrador de status: a marcação de ocupado é a flag própria em `0x36002610`/`0x36002614`. Isso é compatível com a medição já registrada de que a espera existe, mas em outro sítio (`FUN_002dab08`, 13 chamadores).

### Consequência para o item 15

O item deixa de ser "59 alvos de despacho sem prólogo" (número sem procedência) e passa a ser duas coisas concretas: **(a)** functionizar no Ghidra o bloco `0x15a4c0`–`0x15aad8`, que é o kick de DMA VIF1/GIF e o maior consumidor de tempo já registrado em log; **(b)** olhar os quatro clusters grandes restantes (`0x1ca000`, `0x133000`, `0x2df000`, `0x122000`), 138 endereços, para os quais nenhum log aponta calor.

### O que **não** foi medido

- Nenhuma compilação, nenhum teste, nenhuma sessão de jogo: tudo aqui saiu de `analysis/regraph/*.tsv`, do `SLUS_206.07` e de arquivos já gerados.
- Os milissegundos de `[hang-hot-time]` são **acúmulo entre sessões diferentes** conservadas em `analysis\` — não são uma execução única nem fração de tempo de parede.
- A classificação de prólogo só vê o que o Ghidra exportou: se o grafo não registrou um ponteiro, o censo não conta. É exatamente o caso dos `entry_*` órfãos — três dos quatro alvos quentes só têm arestas `CONDITIONAL_JUMP` internas ao próprio bloco (`0x15a500`→`0x15a548`, `0x15a548`→`0x15a624`, `0x15a778`→`0x15a7d4`, `0x15a884`→`0x15a89c`).
- A leitura do bloco `0x15a4c0`+ é desmontagem estática conferida contra os corpos AOT; nada foi executado nesta entrega e nenhuma instrução do bloco foi vista em log com valor de registrador.
- Os offsets `+0x10`/`+0x20`/`+0x30` são citados pelos números que aparecem nas instruções e pelo layout que o próprio port usa (`madr` em `+0x10`, `qwc` em `+0x20`, `tagAddr` em `+0x30`); nada foi confrontado com a documentação de hardware do EE nesta sessão.


## Compilação dos inicializadores de membro, o `alignas(16)` do `Vu1NormShadow` e o manifesto de 07/12/2026

### A compilação pedida, passo a passo

Até aqui nenhuma compilação tinha coberto os quatro arquivos que receberam inicializadores de membro na triagem do Cppcheck de 06/12/2026. A compilação foi autorizada explicitamente nesta conversa e executada por `build\run-build-20261207.ps1`, com `TMP`/`TEMP` apontando para `build\msbuild-temp`, MSBuild serial (`--parallel 1 -- /nodeReuse:false`) e saída redirecionada para log — nunca em pipe:

| passo | alvo | exit | tempo |
|---|---|---|---|
| configure | `build/port` com `DISNEY_BUILD_ORIGINAL_AOT_CANDIDATE=ON` | 0 | 9 s |
| flow-test-build | `runtime_flow_test` | 0 | 147 s |
| ctest | `--test-dir build/port -C Release --output-on-failure` | 0 | 7 s |
| entry-runner-build | `ps2EntryRunner` | 0 | 52 s |

Registro em `analysis\build-nsDMI-20261207.log` e `analysis\build-nsDMI-20261207.exit` (`configure=0 flow-test-build=0 ctest=0 entry-runner-build=0`). Os quatro arquivos editados entraram na compilação: `native_memory.cpp` e `ps2_vu1_core.cpp` (que inclui `ps2_vu1_impl.inl`) no passo 2, `gs_hw_backend.cpp` e `native_gpu_worker.cpp` (que inclui `native_gpu_capture.h`) no passo 4. O CTest fechou 4/4 — `runtime_flow` 0,39 s, `graphics_driver` 0,46 s, `native_load_decompress` 0,30 s, `DisneyLauncherTests` 5,52 s.

O relink produziu `runtime\DisneySkateRuntime.exe` de **92.398.080** bytes às 00:11 (antes: 92.397.056, +1.024), gravado pelo próprio alvo `ps2EntryRunner` porque o passo 4 usou `-DDISNEY_RUNTIME_OUTPUT_DIR=runtime`. O binário anterior ficou em `build\DisneySkateRuntime-pre-nsDMI-20261207.exe`. A armadilha da `DisneyOriginalIop.lib` obsoleta não se aplicou: a biblioteca pré-compilada indicada em `DISNEY_ORIGINAL_IOP_LIBRARY` não foi recompilada e nenhum código de IOP foi editado.

Depois do relink, o manifesto do pacote foi sincronizado com o executável novo, como `docs/launcher.md` exige:

- `"Disney's Extreme Skate Adventure.exe" --atualizar-manifesto` → exit 0, `analysis\manifest-update-20261207.log` com `RESULTADO: manifesto SHA-256 atualizado para o pacote atual.`; `analysis\launcher\package-manifest.sha256` reescrito às 00:15 com 1.141.920 bytes e 7.569 linhas.
- `--verificar` → exit 0, `analysis\manifest-verify-20261207.log`: `[OK] Runtime do jogo: DisneySkateRuntime.exe, 92,4 MB, 07/12/2026` e `Manifesto SHA-256: 7568 arquivos com tamanho e SHA-256 verificados`, encerrando com `RESULTADO: pacote pronto para jogar.`

### O que a sessão de 00:15 prova e o que ela não prova

O `analysis\launcher.log` registra três aberturas do executável recém-linkado pelo launcher (00:15:07 PID 27668, 00:15:24 PID 22868, 00:15:34 PID 3776) e o launcher encerrado às 00:16:11. A última sessão conservada em `analysis\game-session.log` dura ~2,0 s de parede: 136 linhas `[gs-hw-present]` alternando `dispfb2_fbp=0/80` (flip duplo ativo), `vblank=121`, `cycle` avançando, e termina com `[run] window close requested, breaking out` — fechamento manual, não queda. Nada de gameplay: `logicEntry=0 drawEntry=0`, `[ee-interp] entries=0`, `[collision-snapshot][stats]` zerados, e o bloco `0x15a4c0`–`0x15aad8` não aparece nas linhas `[hang-hot-time]` dessa janela (o calor ali exige fase carregada). A compilação e o boot estão provados; nenhum efeito jogável das edições foi observado — nem poderia ser, já que os inicializadores só dão valor determinístico a campos que já eram escritos antes de qualquer leitura.

### O `alignas(16)` de `Vu1NormShadow::norm`

A dúvida era se `= {}` no membro aliviaria o alinhamento exigido. Não alivia: alinhamento é propriedade da **declaração** — o `alignas(16)` em `native\original\vu\ps2_vu1_impl.inl:1276` — e um inicializador por padrão não reescreve o layout do tipo. O arranjo continua `owner` (8 bytes) em 0, `valid` em 8, sete bytes de preenchimento e `norm` começando em 16; `33 × 16 = 528` bytes terminam em 544, que já é múltiplo de 16, então `sizeof(Vu1NormShadow) = 544` sem preenchimento final. Os dois usuários são objetos `inline` de armazenamento estático (`vu1NormShadow` em `:1281`, `vu0NormShadow` em `:1284`), e armazenamento estático já é zero-inicializado pela regra da linguagem — o `= {}` torna a intenção explícita para o leitor e para o Cppcheck, nada mais.

O que vale para as stores SSE empacotadas é o alinhamento do **array apontado**, porque `Vu1FastCtx::norm` é `float (*norm)[4]` (`:1269`) e recebe `normShadow.norm` (`:2726`). Para não deixar isso dependente de leitura humana, entrou a checagem de máquina na mesma entrega:

```cpp
static_assert(alignof(Vu1NormShadow) >= 16, "norm is written with packed SSE stores");
```

em `native\original\vu\ps2_vu1_impl.inl:1279`. Ela foi compilada pelo `cl.exe` do passo 2 (00:07–00:10, exit 0) com o arquivo já modificado, o que converte a conferência "por leitura" em fato de build.

### O que **não** foi medido

- Desempenho: nenhum cronômetro e nenhuma comparação de `cycle`/`logicEntry` entre o binário de 20:29 e o de 00:11. As edições são de determinismo, não de velocidade.
- Alinhamento em tempo de execução: só o `static_assert` de compilação; nenhum endereço real de `vu1NormShadow` foi inspecionado em sessão.
- As outras duas sessões de 00:15 (PIDs 27668 e 22868) sobrescreveram o log uma na outra — só a última está conservada, e ela é de boot.
- `--atualizar-manifesto`/`--verificar` conferem tamanho e SHA-256; não executam o runtime nem abrem fase.

## `0x15a4c0`–`0x15aad8` functionizado no Ghidra headless (07/12/2026)

Promessa aberta pelo item 15: transformar a faixa que o Ghidra nunca mapeou em função e conferir, contra ela, os chamadores da barreira. Rodou só contra o binário — nenhuma compilação, nenhum teste, nenhuma sessão.

### Como rodou

`scripts/ps2_block_function.java` (novo) recebe `saida inicio fim`, cria a função com `CreateFunctionCmd(nome, entrada, AddressSet, USER_DEFINED)` e despeja cobertura da listagem, arestas entrantes, saídas, desmontagem com as constantes de I/O dobradas (`lui`+`ori`/`addiu`, a mesma técnica de `scripts/ps2_graph_export.java`) e o pseudocódigo. `build/ghidra-block-15a4c0-20261207.ps1` copieia `analysis/DisneySkate.gpr` + `.rep` (61 MB) para `analysis/scratch-block/` e roda o headless contra a **cópia**, porque esta versão do `analyzeHeadless` não aceita `-no-save` e grava sozinha o programa processado — assim `analysis/DisneySkate` e os TSVs exportados dele ficam intactos. Saída: `analysis/ghidra-block-15a4c0.txt` (423 linhas, exit 0, `analysis/ghidra-block-15a4c0.exit`), log do script em `analysis/ghidra-block-15a4c0-run.log`. A primeira passada, com a dobra de constante errada, está conservada em `analysis/ghidra-block-15a4c0-pass1.txt`.

Armadilhas do Ghidra 12.1.4 encontradas no caminho, todas corrigidas em `scripts/ps2_block_function.java`: as instruções de delay slot chegam com a marca dentro do mnemonic (`_lui`, `_sw`) — precisa descartar o prefixo `^_+` ou a coluna de I/O fica vazia; o lspec do R5900 expõe o mesmo par como `V1` e `V1_QW`, e `getBaseRegister()` do operando de 128 bits não bate com o nome de 32 bits — `name()` corta no `_`; e a dobra precisa **ler a base antes de descartar o destino**, porque `ori $v0,$v0,im` edita o próprio registrador (sem isso, `lui 0x1000` + `ori 0xa020` + `sw zero,0x0($v0)` sai como "base V0 desconhecida").

### A functionização

- `funcoes antes: 9390` → `funcoes depois: 9391`; `Funcao existente contendo o inicio: null` — a faixa estava mesmo fora de toda função. (Números da primeira passada, gravados em `analysis/ghidra-block-15a4c0-pass1.txt`: o segundo relatório, gerado sobre a mesma cópia que já tinha a função, abre com `antes: 9391` e `Funcao existente contendo o inicio: block_0015a4c0` — não é contradição, é o efeito de rodar duas vezes na cópia.)
- Corpo aceito: **1.560 bytes numa única faixa** `0x15a4c0`–`0x15aad7`. Conteúdo decodificado na faixa: **272 instruções (1.088 bytes) e 472 itens de dados (472 bytes)** — o rabo do bloco é tabela/dado, não código, e os 472 bytes não foram interpretados.
- A desmontagem cobre as 272 instruções (`instrucoes montadas no bloco: 272`).

### Entradas: nenhum chamador, e a leitura anterior estava errada

Referências de todo o programa para dentro da faixa: 21 `CONDITIONAL_JUMP`/`UNCONDITIONAL_JUMP` **internas** e duas `PARAM` de `FUN_00161138` (`0x16114c`→`0x15a4c0`, `0x1611a0`→`0x15a690`). A conferência no grafo exportado (`analysis/regraph/ghidra-edges.tsv`, 113.075 arestas lidas) para os 14 endereços de entrada do bloco dá o mesmo, com nome e mnemonic:

```
alvo 0x15a7d4 <- 1   de 0x15a778  CONDITIONAL_JUMP/FLOW  mnem=bne
alvo 0x15a8e8 <- 5   de 0x15a6e4 beql / 0x15a7cc b / 0x15a838 bnel / 0x15a878 b / 0x15a894 b
```

Nenhuma `jal`/`jalr` de fora. A prova de que o método enxerga chamada quando ela existe é a função logo adiante: `0x15aad8` tem **2 chamadores reais** — `FUN_0015b1d0:0x15b1e8` e `FUN_00173af0:0x173b30`, ambos `UNCONDITIONAL_CALL`/`jal`. Sobre as duas `PARAM`: conferido no código gerado, em `src/generated-ghidra/FUN_00161138_0x161138.cpp:50` a instrução é `addiu $a1, $a1, -0x5B40` (`0x24a5a4c0`) e em `:153` é `addiu $a1, $a1, -0x5970` (`0x24a5a690`) — o imediato negativo lido como endereço. **`FUN_00161138` não é produtor nem chamador do bloco**; a nota anterior que o tratava como produtor da fila está revogada.

Também revogada: a ideia de que a entrada vem do `ctx->pc = 0x15A4C0u` no fim de `src/generated-ghidra/FUN_0015a468_0x15a468.cpp:152` — aquele arquivo termina em `jr $ra` com `return` dentro do bloco do delay slot; a atribuição é código morto de bookkeeping do gerador (mesma forma em `entry_0015a4ac:51` e `entry_0015a67c:53`). A entrada real é **dinâmica**, pela tabela de despacho: `src/generated-ghidra/register_functions.cpp:21479` (`0x15a4c0`), `:21481` (`0x15a548`), `:21490` (`0x15a7d4`), cada um registrando o `entry_*` correspondente.

### O que a desmontagem dobra: quatro sítios de VIF1, três de GIF

Cada caminho do bloco termina na mesma sequência, com a constante de I/O resolvida pela anotação `[&...]`:

| caminho | `qwc ← 0` | `tadr ← tag` | **`chcr`** | valor |
|---|---|---|---|---|
| cabeça `0x15a548` | `0x15a568` → `0x10009020` | `0x15a598` → `0x10009030` | `0x15a59c` → `0x10009000` | `li a2,0x145` em `0x15a584` |
| cabeça `0x15a624` | `0x15a63c` | `0x15a670` | `0x15a674` | `0x145` |
| cabeça `0x15a7d4` | `0x15a7e0`* | `0x15a80c` | `0x15a810` | `li a2,0x145` em `0x15a7f8` |
| cabeça `0x15a89c` | `0x15a8ac` | `0x15a8d8` | `0x15a8dc` | `li a3,0x145` em `0x15a8c4` |
| GIF | `0x15a5dc`/`0x15a78c`/`0x15a850` → `0x1000a020` | `0x15a5fc`/`0x15a7bc`/`0x15a86c` → `0x1000a030` | `0x15a600`/`0x15a7c0`/`0x15a870` → `0x1000a000` | `0x105` (`li t0,0x105` `0x15a7a4`, `li a0,0x105` `0x15a868`) |

As flags próprias aparecem como `sw`/`lw` em `0x00362610` (`0x15a604`, `0x15a618`, `0x15a7c4`, `0x15a874`) e `0x00362614` (`0x15a5a0`, `0x15a678`, `0x15a7c8`, `0x15a814`, `0x15a890`, `0x15a8e0`). Ou seja: **os dois endereços mais quentes já registrados em log, `0x15a7d4` e `0x15a548`, são cabeças de caminho que terminam num `sw 0x145 → 0x10009000`** — o tempo medido ali é o da transferência rodando dentro da gravação, não o de espera.

`*` Duas anotações da tabela são artefato da dobra linear e não são endereços novos: `0x15a7e0` sai como `[&0x12009020] <- sem conteudo no arquivo` e `0x15a880` como `[&0x12006b30]`. A causa é o `_lui $v0,0x1200` que fica em delay slot dos ramos que voltam para `0x15a8e8` — ele é vivo no caminho do ramo (casa com o `ori $v0,$v0,0x1010` de `0x15a8ec`), mas a dobra linha a linha o aplica também no caminho que entrou por `bne 0x15a778`/`beq 0x15a76c`, onde a base viva é `0x1000` (`0x10009020`) e `0x34` (`0x346b30`). O mesmo vale para `lw $v0,0x40($t0)` → `[&0x00000145]` em `0x15a818`: `$t0` é ponteiro de nó nesse caminho; o `li $t0,0x105` pertence ao caminho do GIF.

### A janela do GS, pelo nome que o próprio port dá a ela

`0x15a690` — que já é corpo AOT próprio, `src/generated-ghidra/entry_0015a690_0x15a690.cpp`, faixa `0x15a690`–`0x15a730` — abre com acessos de 64 bits à página do GS:

```
0x15a6a0  sd $v1,0x0($v0)   ; [&0x12001010]   $v1 = 0xff00
0x15a6b0  ld $v1,0x0($a1)   ; [&0x12001000]   → 0x15a6c0 and 0xfffffcf0 → 0x15a6c8 or 1 → 0x15a6d0 sd
0x15a6d4  ld $v0,0x0($a0)   ; [&0x12001080]   → 0x15a6d8 and ~2          → 0x15a6dc sd
...
0x15a8e8  ori $v1,$zero,0xfe00 ; 0x15a8f0 sd $v1,[&0x12001010] ; 0x15a8f4 sync ; 0x15a8f8 ei ; 0x15a8fc jr $ra
```

Os nomes não são suposição: `native/original/graphics/native_memory.cpp:92-97` mapeia `0x1010` → `gs.imr`, `0x1040` → `gs.busdir`, `0x1080` → `gs.siglblid`, e o comentário em `:88-91` diz que `0x1000` é o **CSR**, tratado por atômicos fora de `gsRegPtr` (`kGsCsrRegOffset` em `:103`, `writeCsrHalf` em `:111`). A leitura direta é: o bloco **mascara o registrador de interrupção do GS (`imr` ← `0xff00`), mexe em bits de `csr`/`siglblid` e restaura `imr` ← `0xfe00` no rabo, em todas as saídas**. Para o kick adiado isso é restrição, não detalhe: o jogo acredita que está com interrupção do GS mascarada enquanto arma `STR`, e o `sync` + `ei` do fim é o ponto em que ele reabre a janela.

### Reconferência dos 13 chamadores da barreira contra o bloco

No grafo exportado, as arestas com `dstFn = 0x2dab08` são **27 sítios `jal` de 13 funções distintas** (mais um `bne` que a própria função dá em si mesma): `0x114988` (3), `0x114f70` (3), `0x15c0d8` (2), `0x160d28` (2), `0x161048`, `0x166928`, `0x1690b8`, `0x170020` (2), `0x170358` (7), `0x170fb0` (2), `0x1742b0` (2), `0x183d18`, `0x184ac8` — o "13 chamadores" confirmado como 13 funções, com 27 sítios. Dessas, **nenhuma aponta para dentro de `0x15a4c0`–`0x15aad8`**, e o bloco tem **zero arestas `CALL` saindo** (as saídas são todas de dados: `0x346b30`, `0x346b34`, `0x362610`, `0x362614`, `0x36778c`). Barreira e bomba de kick são duas rotinas sem nenhuma aresta entre si, nos dois sentidos. `0x166928` continua sendo as duas coisas ao mesmo tempo: um dos 13 chamadores da barreira e endereço sondado pelo diagnóstico.

### Preço da correção, recomputado hoje

Somando as linhas `[hang-hot-time]` recursivamente em `analysis/**/*.log`: **129 linhas em 2 arquivos** (`analysis/session-20261206/game-stderr.log` com 127, `analysis/game-session.log` com 2), **110 endereços distintos**, **116.498,4 ms** acumulados. Dentro de `0x15a4c0`–`0x15aad7` caem **8 endereços = 68.478,3 ms = 58,78%** do total:

| endereço | ms | papel |
|---|---|---|
| `0x15a7d4` | 36.027,1 | cabeça do caminho que termina em `sw 0x145 → 0x10009000` (`0x15a810`) |
| `0x15a548` | 26.189,8 | cabeça do caminho que termina em `sw 0x145 → 0x10009000` (`0x15a59c`) |
| `0x15a624` | 2.581,6 | terceira cabeça de VIF1 |
| `0x15a760` | 1.170,1 | leitura de `0x362610` |
| `0x15a67c` | 970,1 | `sync` + `ei` + `jr $ra` |
| `0x15a844` | 910,8 | cabeça do GIF (`0x105 → 0x1000a000` em `0x15a870`) |
| `0x15a5d0` | 604,5 | caminho do GIF |
| `0x15a8e8` | 24,3 | restauração de `imr ← 0xfe00` |

`0x2dab08`, a barreira, tem **0,0 ms** nesse corpus inteiro. Divergência assumida: a tabela de 06/12 desta página registrava `42.602,1` e `37.418,8` ms para os dois primeiros; o corpus daquele cálculo tinha logs que não estão mais em `analysis\`, e os números acima são os reproduzíveis hoje com os dois arquivos conservados. A ordem de grandeza e a conclusão não mudam.

### O que o port já instrumenta ali, e por que não precisou acrescentar nada

- `src/host/boot_diagnostics.cpp:87-96`: `queueProbe<Address>` grava `DisneyHang::gsEvent(4/5, endereço, flags)` logo antes e logo depois do corpo original (`originalQueueBlock<Address> = rt.lookupFunction(...); rt.replaceFunction(...)`), lendo `0x362610`/`0x362614` em `queueProbeFlags` (`:89`).
- `src/host/boot_diagnostics.cpp:101-119`: `installQueueProbe` instalado em **17 endereços** da faixa — `0x15a4c0`, `0x15a518`, `0x15a548`, `0x15a5d0`, `0x15a610`, `0x15a614`, `0x15a624`, `0x15a67c`, `0x15a690`, `0x15a730`, `0x15a760`, `0x15a7d4`, `0x15a844`, `0x15a880`, `0x15a89c`, `0x15a8e4`, `0x15a8e8` — mais `0x166928`. São exatamente as cabeças de bloco que a desmontagem acima identifica.
- `src/host/pc_scheduler.cpp:321`: rastro condicionado a `pc >= 0x15a4c0 && pc < 0x15a900`, a mesma faixa.

Ou seja, o instrumento que a previsão falsificável pede já existe e está ligado ao gate `DISNEY_HANG_DIAGNOSTICS`: com o kick adiado, as linhas `[hang-hot-time]` de `0x15a7d4`/`0x15a548` têm de despencar e a taxa de `logicEntry` subir.

### O que **não** foi medido

- Nada foi compilado nem executado nesta entrega: a functionização, a dobra de I/O e o cruzamento de arestas são saída de Ghidra sobre o `SLUS_206.07` e de contagem sobre TSVs/logs já gravados.
- A previsão falsificável continua **em aberto**: precisa de build com o kick adiado + sessão com fase carregada. A sessão de 00:15 deste dia (`analysis/game-session.log`) é de boot, 2,0 s, `logicEntry=0` e o bloco não aparece nas 2 linhas `[hang-hot-time]` dela.
- Os 472 bytes de dados no rabo da faixa não foram interpretados; o corpo da função inclui código e tabela juntos.
- Nenhum valor de registrador do bloco foi visto em execução: `qwc`, `tadr` e o conteúdo de `0x346b30`/`0x346b34` continuam desconhecidos fora do que a desmontagem mostra.
- A identidade dos bits de `imr` (`0xff00`/`0xfe00`) e de `csr` (máscara `0x310` ligando bit 0) é a que o port registra em `native_memory.cpp`; não foi confrontada com a documentação de hardware do GS nesta sessão.
- O grafo usado na reconferência foi exportado **antes** da functionização, então as arestas internas do bloco aparecem com `srcFn`/`dstFn` vazios (`-`); por isso a contagem de entradas foi refeita pelo `getReferenceManager()` dentro da cópia functionizada, e as duas bateram.


## Colisão de objetos: a truncagem do snapshot era hipótese, e foi refutada (07/12/2026)

### O sintoma e a hipótese que entrou em cena

Relato do jogador no build de 07/12/2026: nas fases do Woody/Buzz o personagem **passa pelas rampas e pelos
objetos como se não existissem**; na floresta a colisão funciona melhor. A hipótese inicial veio do patch
injetado no AOT por `scripts/prepare_guest_entries.py:204-247`:

- captura antes de `0x1ada04`: `runtime->captureSpatialCandidates(ctx, rdram, 0x372318u, GPR_U32(ctx, 19), ADD32(GPR_U32(ctx, 29), 0xd0u));`,
  presente em `FUN_001ad6a0_0x1ad6a0.cpp:940` **e** em `entry_001ada04_0x1ada04.cpp:24`. Dos dois corpos com o
  marcador, o que executa é o registrado em `src/generated-ghidra/register_functions.cpp:38900`
  (`g_ps2RecompiledFunctionTable[177793] = entry_001ada04_0x1ada04; // 0x1ada04`).
- quatro `lw` do concorda substituídos por `spatialCandidateAt`: `0x109604`/`0x109640` (registrador 19,
  `FUN_001094f0_0x1094f0.cpp`) e `0x10a338`/`0x10a388` (registrador 20, `FUN_0010a038_0x10a038.cpp`).
- liberação em `0x1096f4`/`0x10a398`.

A varredura visada é o laço `0x109618`–`0x10964c`: `0x109640: lw $s0, 0x0($s3)` e
`0x109644: bnel $s0, $zero, 0x109618` — se a leitura devolve zero, o laço acaba na primeira iteração. O
raciocínio falso foi: `guestSnapshotSpan(rdram, base, 0)` não devolve nulo, `buffer.pointers.assign(entries+1u, 0u)`
vira `{0}`, o frame fica registrado sob a chave `sp+0xd0`, e como o `source` fixo `0x372318` é exatamente o
endereço da primeira leitura, o índice 0 entregaria o zero fabricado. Apoio aparentemente decisivo vinha de
`analysis/session-20261206/experiments/collision-events.csv`: a coluna `object` (que a sonda de `0x1ada04` preenche
com `GPR_U32(ctx, 19)`) vale `0x00000000` em **765/765** linhas.

Confirmou-se antes de apostar que o patch estava mesmo no binário jogado: dos 330 objetos de `ps2EntryRunner`,
quatro são mais novos que o patch (`guest_0011`, `guest_0086`, `guest_0255`, `guest_0281`, 00:10–00:11) e três deles
incluem os corpos alterados — os batches `build/guest-batches/guest_NNNN.cpp` têm mtime 01/12 porque só fazem
`#include`. O exe de 07/12 00:11:02 continha a injeção.

### A correção que chegou a ser escrita — e por que foi desfeita

Foi aplicada em `src/host/pc_runtime.cpp` uma saída antecipada em `captureSpatialCandidates` para `entries == 0`
(com `erase` do frame) e quatro `check` novos em `testSpatialCandidateSnapshot`. Build incremental de 47 s:
`pc_runtime.obj` 01:22:45, `runtime_flow_test.exe` 01:22:49, `runtime/DisneySkateRuntime.exe` 01:23:03; `ctest`
exit=0 e o binário de teste impressindo
`PASS: spatial candidate snapshots survive context relocation, nesting, overwrite, release and empty captures`.

**Tudo foi revertido.** `git diff src/host/pc_runtime.cpp tests/runtime_flow_test.cpp` está vazio contra HEAD.

### O que derrubou a hipótese

1. **`GPR 19` é o contador de preenchimento, não um registrador alheio.** Em `src/generated-ghidra/FUN_001ad6a0_0x1ad6a0.cpp`:
   linha 80 zera `$s3` (`daddu $s3, $zero, $zero`), a linha 819 guarda o ponteiro do candidato
   (`0x1ad9ac: sw $v1, 0x0($a3)`), a 827 incrementa `$s3` (`0x1ad9b4: addiu $s3, $s3, 1`) e as linhas 831-836 comparam
   `$s3` com `READ32(0x2FE4E8)` (`0x1ad9bc: lw $v0, -0x1B18($a2)` + `slt`) como limite do laço. Logo `entries` **é** o
   número de candidatos escritos; `entries == 0` quer dizer "a grade não anexou nada naquela consulta", e o slot
   extra `{0}` que o runtime acrescenta é exatamente o terminador que o convidado grava em `0x1ada34` — servir
   aquele zero é **correto**, não truncar. A guarda, além de inútil, seria pior: no ponto de captura o convidado
   ainda não escreveu o terminador, então a leitura viva poderia devolver o ponteiro da consulta anterior.
2. **A sessão medida com a guarda não exerceu o caso.** `analysis/session-guard-20261207/` (sessão desassistida,
   6500 quadros, `exit=75`, fase carregada a partir do quadro ~3000):
   `[collision-snapshot][stats] path=spatial captures=609 entries=16266 hits=16875 frame-misses=0 outside-misses=0 releases=609 buffers=1 frames-peak=1`.
   `hits = entries + captures` com exatidão (16266 + 609 = 16875) → cada varredura leu `count+1` palavras, ou seja,
   percorreu a lista inteira. No CSV da mesma sessão a coluna `object` de `spatial_candidates` vale `0x1d`=29 em 526
   linhas, `0x0f`=15 em 59, `0x07`=7 em 11 — **nunca zero**.
3. **O A/B contra o binário jogado fecha a porta.** Copiei o exe pré-guarda para
   `build/DisneySkateRuntime-pre-spatial-guard-20261207.exe`, apontei `runtime/DisneySkateRuntime-prefixguard.exe`
   para ele e rodei `build/session-prefixguard-20261207.ps1` com ambiente idêntico e os mesmos 6500 quadros:
   `path=spatial captures=801 entries=21703 hits=22504 frame-misses=0` e `path=pool captures=12423 entries=189067
   hits=195130`. O build que o usuário jogou **nunca truncou** a varredura.

### As três sessões comparadas (mesma sonda, mesmas colunas)

| etapa | guarda (07/12) | pré-guarda (07/12) | jogado (06/12) |
|---|---|---|---|
| linhas totais no CSV | 73.452 | 96.900 | 105.741 |
| `spatial_candidates` | 609 | 801 | 765 |
| `sweep_candidates` | 9.437 | 12.423 | 17.342 |
| `space_register_static` | 16.083 | 21.432 | 4.943 |
| objetos distintos anexados | 42 | 42 | 62 |
| `static_test_return` com acerto | 1.183 / 2.986 | 1.555 / 3.923 | 1.472 / 8.008 |
| `narrowphase_return` com acerto | 3.525 / 3.527 | 4.641 / 4.645 | 2.195 / 2.202 |
| `dynamic_test_return` com acerto | **0 / 353** | **0 / 375** | **0 / 4.684** |
| `forward_collision_adjust` (`0x204e20`) | 0 linhas | 0 linhas | 0 linhas |

A penúltima linha corrige a leitura desta própria seção, escrita antes da conferência: ver **A segunda leitura
errada: a coluna, não o jogo** abaixo. O invariante que atravessa os três executáveis é o da tabela inteira
`dynamic_test_return` → `forward_collision_adjust`: a fase dinâmica nunca acha nada e o bloco de resposta do
skater nunca roda.

Observação pendente de conferência: na sonda `space_register_static` (`0x109738`) a coluna `value2`
(`READ32($a0+0xFC8)`) vale 0 em todas as 16.083/21.432/4.943 linhas das três sessões — não confirmei se `+0xFC8` é
de fato o campo de contagem, ou se a contagem é o par `+0xFC0`/`+0xFC4` que `FUN_00109700` usa. Sem essa
conferência o número não sustenta conclusão nenhuma.

### A segunda leitura errada: a coluna, não o jogo

A tabela acima já circulou esta seção uma vez com a afirmação contrária ("a fase estreita devolve zero em todas
as chamadas"). Ela era falsa, e o motivo é de ferramenta, não do convidado:

- `native/original/vu/include/ps2_collision_trace.h:192-196` — a assinatura é
  `(..., stage, object, space, descriptor, value0, value1, value2, position, result, motion, caller, velocity)`.
  As linhas 204-209 preenchem `a0`…`a3`, `sp` e `v0` **vivos** do contexto (`row.v0 = GPR_U32(ctx, 2)`), e só
  `object`/`space`/`descriptor`/`value0`/`value1`/`value2` vêm dos argumentos da sonda. Ler a coluna `v0` como se
  fosse "o que a sonda quis medir" está errado em toda sonda que não passe `$v0`.
- A sonda de `0x109f0c` (`scripts/prepare_guest_entries.py:346`) passa `GPR_U32(ctx, 23)` na quarta posição
  posicional → o valor de retorno cai em **`value0`**, não em `v0`.
- `src/generated-ghidra/FUN_00109c10_0x109c10.cpp:1256-1289`: `0x109f04: beqz $s6, 0x109f10` tem como delay slot
  `0x109f08: daddu $v0, $zero, $zero`, e só a instrução seguinte (`0x109f0c: daddu $v0, $s7, $zero`) escreve o
  resultado. A sonda é inserida **antes** dessa instrução, então `v0 = 0` em 100% das linhas por construção — o
  número não carregava informação nenhuma.
- Relido pela coluna certa, `$v0` devolvido (`$s7`) vale `0x00000001` em 3.525/3.527, 4.641/4.645 e 2.195/2.202.
  **A fase estreita acerta**, nas três builds.
- A mesma correção vale para `grid_gate_exit` (`0x109650`), que tinha "nenhuma linha" e passou a ter 588/774: a
  coluna `value0` é `READ32($a1+0xFC0)` e vale 29 em 709/774 linhas e 62 em 62 — é a contagem do espaço, o par
  `+0xFC0`/`+0xFC4` que `FUN_00109700` usa. `+0xFC8` segue sem função confirmada.

### Onde a resposta do skater realmente morre

Só a sessão humana de 06/12 exerce o sintoma. Nas duas de 07/12 a coluna `position_x` de `forward_collision_delta`
fica congelada em `-683.47, 32.44, -64.00` da linha 8.016 à 96.146 e `$f0` (coluna `value0` da mesma etapa) vale
`0.0f` em 771/775: **o personagem não andou**, a varredura direta não tinha deslocamento a testar. Os quatro
números não-zero das sessões de 07/12 são os mesmos quatro das linhas 122/148/243/269 da sessão humana — material
de menu. Cadeia medida no CSV de 06/12 (105.741 linhas):

1. `FUN_00204ab8` chama `FUN_00203e68` em `0x204d58` (retorno `0x204d60`) e testa `$v0` no `beqz` de `0x204d60`:
   **786 de 787** saltam para `0x204ee0`, pulando `0x204e20` — a sonda `forward_collision_adjust`, o passo que
   empurraria o skater para fora do obstáculo — e `0x204e38` (`forward_collision_result`, **1** linha).
2. Na sonda `collision_query_raw` (`0x203ec4`) a coluna `value0` é o `$v0` devolvido por `FUN_001ab918`: zero em
   3.240/4.683. `beqz $s4` em `0x203ec8` leva essas chamadas ao epílogo de `0x203fd0`, que devolve `$v0 = $s4 = 0`.
3. `FUN_001ab918` (`src/generated-ghidra/FUN_001ab918_0x1ab918.cpp`) chama, nesta ordem, `0x10A3C8` (`0x1aba08`),
   `0x10A038` (`0x1aba28`, o teste estático que acha 1.472), `0x10A820` (`0x1aba48`) e `0x10A3F8` (`0x1aba88`, o
   teste dinâmico), com os predicados `0x12EB50`/`0x12EB30` entre eles.
4. `dynamic_test_return` (`0x10a7f4`, `FUN_0010a3f8`) devolve `$s5` — a sonda passa `GPR_U32(ctx, 21)` → coluna
   `value0` — igual a **zero em 4.684/4.684**, e também em 353/353 e 375/375 nas outras duas builds. `$s5` vem do
   `jalr $v0` de `0x10a7c8`, com `$v0 = READ32(READ32($s0+0xC)+0x5C)` e `$a0 = $s0 + lh(READ32($s0+0xC)+0x58)`:
   mesmo formato de despacho virtual do gate `*(*(obj+0xC)+0x74)` da grade.

O que isso muda no diagnóstico: o acerto existe na fase estreita (2.195) e existe no teste estático (1.472), mas a
consulta que o skater usa devolve zero em 786/787 — falta dizer **qual** salto dentro de `FUN_001ab918` descarta o
acerto, ou se o caminho do skater só consulta a lista dinâmica. Próximo passo é sonda, não suposição: gravar o
`$v0` na saída de cada `jal` de `FUN_001ab918` (`0x1aba08`, `0x1aba28`, `0x1aba48`, `0x1aba88`) e o alvo resolvido
do `jalr` de `0x10a7c8`, e rodar isso numa **sessão humana** — as desassistidas não andam o personagem.

### As sondas novas rodaram: o teste dinâmico nunca chega ao método de teste

Build das sondas: `analysis/build-probes-20261207.log` com `configure=0 flow-test-build=0 ctest=0
entry-runner-build=0`, exe 92.399.104 às 08:17; manifesto re-sincronizado e verificado em
`analysis/manifest-probes-20261207.log` (7.568 arquivos, `RESULTADO: pacote pronto para jogar`). As cinco
sondas entraram no binário e emitiram linhas.

Sessão `analysis/session-human-20261207/experiments/collision-events.csv` — 140.564 linhas. A janela do nível
começa perto de seq 85.000: antes disso o personagem está congelado em (-683, 45, -64) com 29 estáticos
(`READ32(0x2FE4E8)=0x1D`); depois o registro sobe para 180 e 260 e a posição anda de (-1111, 433, 1139) até
(1514, 7, 2319). A sessão terminou por **fechamento da janela** (`window close requested`, ~66 s,
`game exit=0`), não pelo teto de 20.000 quadros — houve trânsito, mas pouco contato com rampas.

- `sweep_gate` (`0x1ab9e8`): 6.000 linhas com `$s5 = 0` em **6.000/6.000** → nenhum varredimento toma o ramo
  `func_10A3C8`/`func_10A820`; todos chamam o teste estático **e** o dinâmico.
- `sweep_static_v0` (`0x1aba28`): `$v0 ≠ 0` em 1.899/6.000. `sweep_dynamic_v0` (`0x1aba88`): **0/6.000**.
- Pares `static_test_input` → `static_test_return` por sequência, apenas na janela do nível: `0x202b7c`
  450/450, `0x204d60` (frontal do skater) **1/450**, `0x2069d4` 26/658, `0x21033c` 262/1.327.
- A taxa acompanha o comprimento do segmento: 213 → 450/450; 4808 → 259/259; 10–30 → 24/484; 30–60 → 1/223;
  60–150 → 1/280; 150–400 → 2/174. O segmento frontal mediana 30,13, máximo 68,56 — nunca degenerado.
- `$a3` de `FUN_0010a038` é o ponteiro do espaço (`0x008b2290`), não uma contagem: a coluna que a tabela do
  script tratava como `n` está sempre em `0x008b2290`. `$a0` é o frame de pilha do varredimento e `$a1`,
  `struct+0x30` — que contém um float4 `(0.0, 1.0, 0.0, 0.0)`, não ponteiros de candidatos.
- **`dynamic_test_jalr` (`0x10a7c8`): 0 linhas.** `dynamic_test_return` (`0x10a7f4`): 2.858. O corpo AOT de
  `FUN_0010a3f8` tem um único `jr $ra` (`0x10a818`), então toda saída registrada passa por `0x10a7f4`; as
  6.000 chamadas contra 2.858 saídas ainda não batem e isso fica como pendência, não como conclusão.
- O que os zero registros de `dynamic_test_jalr` dizem com certeza: entre `0x10a798` e `0x10a7c8` existe um
  **primeiro** `jalr $v0` em `0x10a7ac`, com `$v0 = *(*(obj+0xC)+0x7C)` e `$a0 = obj + lh(*(obj+0xC)+0x78)`, e o
  `beql $v0,$zero` de `0x10a7b4` salta todo o bloco `0x10a7bc..0x10a7c8` quando ele devolve 0. Como o segundo
  `jalr` nunca rodou, o método `+0x7C` devolveu zero (ou a chamada não resolveu alvo) em todas as visitas —
  é o slot vizinho do gate já sondado na coleta, `*(*(obj+0xC)+0x74)`. Sonda pronta para o próximo build:
  `dynamic_test_vmethod` em `0x10a7ac` gravando `$s0`, `$v1` (a vtable), `$v0` (o alvo) e `lh($v1+0x78)`.
- Perda irreversível nesta rodada: `analysis/session-20261207/experiments/collision-events.csv` foi apagado
  junto com o diretório de execução, então os números 4.641/4.645 daquela sessão não são mais remensuráveis.

### A segunda sessão e o descompilado: os candidatos existem, os triângulos testados é que negam

Exe 92.399.104 de 08:27 (`runtime/DisneySkateRuntime.exe`); as seis strings de etapa (`sweep_gate`,
`sweep_static_v0`, `sweep_dynamic_v0`, `static_test_input`, `dynamic_test_jalr`, `dynamic_test_vmethod`)
foram contadas uma a uma no binário, então a ausência de linhas não é falta de compilação.
Sessão `analysis/session-human-20261207b/experiments/collision-events.csv` — **174.328 linhas**, de novo
encerrada por fechamento de janela (não pelo teto de 20.000 quadros). A janela de nível usada aqui é
`seq ≥ 95.000`; com `seq < 95.000` o personagem ainda está no objeto parado em (-683, ·, -64).

Pares `static_test_input` → `static_test_return` por índice dentro de cada chamador (o `$ra` dessas sondas
já está sobrescrito pelo `jal` interno, então o chamador vem de `collision_query_entry` /
`forward_collision_query` por ordem de sequência):

| chamador | menu | nível |
|---|---|---|
| `0x202b7c` (consulta do chão) | 651/651 | **561/561** |
| `0x21033c` | 651/669 | 385/1.543 |
| `0x2069d4` | 0/1.949 | 20/994 |
| `0x204d60` (frontal do skater) | 1/4 | **1/494** |
| `0x206544` / `0x206048` | — | 0/124 e 0/84 |

- **O espaço não está vazio neste build.** `sweep_candidates` (`0x10c294`) gravou a contagem devolvida por
  `FUN_0010e7d8` com média **18,46** e moda 16 para a consulta frontal — a mesma ordem da consulta do chão
  (15,19) — e só 8% de listas vazias. A nota antiga de "espaço com 62 estáticos" não se aplica à sessão.
- O caminho que roda é sempre o de **triângulos**: todas as 22.202 linhas de `sweep_candidates` têm
  `pc = 0x0010c294` (`FUN_0010c228`); o coletor alternativo `FUN_0010c908`, sondado em `0x10c9d8`, nunca
  executou.
- `vu0_collision_result` (`0x109f60`) separa o total de testes: `$vi[2] = 1` em **6.875** linhas (essas
  viram `narrowphase_mask`) e 1.470 linhas de erro, que o emissor amostra 1/256 → **≈377 mil testes
  segmento-triângulo na sessão, 1,8% de passes**. A consulta frontal contribui com ~1.384 coletas × ~17
  candidatos ≈ 23 mil testes e **1** passe.
- `dynamic_test_vmethod` (`0x10a7ac`) também não produziu **nenhuma** linha. Portanto o teste dinâmico não
  morre no `beql` de `0x10a7b4`: ele não chega ao primeiro `jalr`. Permanece em aberto por que 7.167
  entradas em `FUN_0010a3f8` geram só 3.596 `dynamic_test_return` se há um único epílogo (`0x10a818`).
- Descompilado headless offline (07/12, `analysis/ghidra-candidate-loop-decompile.txt`, projeto
  `analysis/DisneySkate`): `FUN_0010c228` monta a caixa a partir de `param_2`, chama
  `FUN_0010e7d8` (que devolve `&DAT_00411268` + contagem em `DAT_00346b08`) e, para cada candidato, lê o
  **triângulo** como `pool = *(geom+0x30)` + `indice*16`, com `indice` vindo de `*(geom+0xc) + tri*passo`
  onde o **passo e a largura dependem de `*(u8*)(geom+0x0A)`** (`== 0` → `u16` com passo `0xC`, senão `u8`
  com passo `8`). O veredito vem de `FUN_00109f48` (`jal` em `0x10c34c`, retoma em `0x10c354`); só então
  `FUN_00109c10` aplica o filtro de camadas `(tipo & *(u16*)(res+0x38)) == 0 && (~tipo & *(u16*)(res+0x3A)) == 0`
  — lido nas sondas como máscara `0x10` e aceita `0x0000`, **idêntico** para o chão e para a frontal, ou
  seja, o filtro não é o discriminante.
- Sonda escrita para o próximo build em `scripts/prepare_guest_entries.py`: `triangle_test` em `0x10c354`,
  gravando `geom`, o coletor, `*(u8*)(geom+0x0A)`, o cursor e o índice do candidato, `*(u32*)(geom+0x30)`
  e os três vértices (`$s0/$s1/$s2`, callee-saved no ponto) mais a caixa `$s4`. Amostra 1/32 dos erros
  porque o laço roda ~377 mil vezes por sessão. Com essa linha dá para conferir
  `(vertice - pool)/16 == indice` e decidir entre "índice lido no formato errado" e "triângulo longe do
  esquiador".

### A sonda passou a gravar os cinco `float4` (07/12, exe 09:27, smoke 09:29)

- `FUN_00109f48` não faz conta nenhuma em C++: são cinco `lqc2` + `vcallms 0x7E8` + `cfc2.ni $v0,$vi2`
  ([`FUN_00109f48_0x109f48.cpp:24-48`](../src/generated-ghidra/FUN_00109f48_0x109f48.cpp)). O mapeamento,
  lido na fonte e conferido no chamador: `$a2→$vf6`=vértice A, `$a3→$vf7`=B, `$t0→$vf8`=C,
  `$a0→$vf4`=**origem P**, `$a1→$vf5`=**direção d**. Como `FUN_0010c228` faz `daddu $s5,$a1` na entrada
  ([`FUN_0010c228_0x10c228.cpp:44-49`](../src/generated-ghidra/FUN_0010c228_0x10c228.cpp#L44-L49)) e
  `sw $a2,0x88($sp)` ([linha 62](../src/generated-ghidra/FUN_0010c228_0x10c228.cpp#L62)), a **origem vem do
  `$a1` do chamador e a direção do `$a2` dele** — o `$a0` do chamador é o descritor (`$s7`), não o raio.
- O microprograma é Möller–Trumbore: `vf10=vf8-vf6`, `vf9=vf7-vf6`, `vf13=vf4-vf6`
  ([`vu1_a71f9755e12af1b2_0.cpp:5109,5120,5132`](../native/original/vu/generated/vu0/vu1_a71f9755e12af1b2_0.cpp)),
  cruzamentos com `vf5` logo no superbloco seguinte (`_1.cpp:634` e `:641`), `vi13=16`/`vi14=128`
  (`_1.cpp:657`/`:649`), `vi2 = 0+0` no topo (`_1.cpp:665`), gate `vi15 = mac & vi14` (`_1.cpp:747`) e a
  escrita de veredito `vi[2] = vi[0] + 1` no caminho aceito (`_1.cpp:560-561`). Constantes `i` = `1.0000100135803223`
  (`0x3F800054`, `_1.cpp:627`) e `9.9999997e-06` (`0x3727C5AC`, `_1.cpp:703`).
- **Retratação de leitura de coluna.** `query_x` **não** é ponteiro: o emissor desempacota o `float4` apontado,
  então `query_x` é o componente x da direção. O valor citado como "ponteiro `0x0038a468`" é o padrão de bits
  de um float denormal (`≈4,69e-38`), não um endereço. Consequência: a inferência "100% dos testes têm origem
  nula porque os ponteiros apontam para `DAT_00000000`" não se sustenta — endereço nenhum foi gravado.
- Smoke real (`analysis/smoke-triangle-20261207d`, 400.000 linhas = teto `DISNEY_EXPERIMENT_MAX` atingido,
  `exit=75`): **38.160 `triangle_test`, 19.816 hits (51,9%)**, e `narrowphase_mask` tem exatamente 19.816 linhas
  — todo hit do teste passa pelo filtro de camadas. Origem finita em 38.160/38.160 com `|P|` entre 7,81 e 811,32;
  direção finita em 38.160/38.160, **nenhuma zerada**, `|d|` mediano **213,0 tanto em hits quanto em misses**
  (hits 51,56..4808,00; misses 1,31..4808,00). A hipótese de "direção degenerada" está morta nesta amostra.
- Mas **todos os raios gravados são verticais**: `d=(0,-213,0)`, `(0,-4808,001,0)`, `(0,-51,5623,-0,2959)`.
  Um smoke desassistado não anda o boneco, então ele só exercita o chão — que é justamente o caso que funciona.
- `analysis/session-human-20261207b` (a sessão jogada) tem **0 linhas de `triangle_test`**: rodou às 08:29, antes
  de a sonda existir (primeira leitura 08:58). Somando os dois pontos: **nunca existiu uma gravação de raio
  frontal**, nem antes nem depois da sonda. Todo o raciocínio sobre "377 mil testes quase todos negados" veio de
  raios verticais.
- **Pendencia de registro:** a pasta `analysis/session-human-20261207c` citada em totais anteriores **não existe
  no disco** (só o script `build/session-human-20261207c.ps1` existe), e os estágios atribuídos a ela — `funnel`
  4.385, `object_test` 4.419, `sweep_static` 143.392, `triangle_test` 53.424 com 0 hits — não aparecem na
  contagem de `session-human-20261207b`, que tem 174.327 linhas em 42 estágios diferentes. Esses números não são
  reproduzíveis e não devem ser usados como base.

### Hipóteses que a mesma base de dados já tinha derrubado

- **Orçamento do VU0:** `budget_hit=0` em 382.412/382.412 linhas de `exp2-collision-7e8.csv`, `ended=1` em todas,
  ciclos entre 27 e 50 → nenhum microprograma de colisão foi cortado.
- **Matemática do teste ray/triangle:** o veredito do VU0 bate com o cálculo exato em 99,95% dos 382.412 testes.
- **Margem do AABB:** `DAT_00307440` = `0.5f` confirmado no despejo `runtime/hang-reports/session-final.ram`.
- **`native/native_collision.h`:** `EXCLUDE_FROM_ALL` em `native/native-target.cmake:20`, consumido só por
  `native/native_skate.cpp` → fora do caminho entregue.
- **Frame de coordenadas:** origem do raio cobrindo ±105,000, mas só 608 de 382.412 linhas acima de 50000,
  espelhadas em `vf5_x`.
- **`value0` do descritor como tamanho da lista:** `READ32($s2+0x28)` (linhas 378 e 496 de `FUN_001ad6a0`) é usado
  como limite de índice (`addiu -1` + `slt` + `movz`), e `READ32($s2+0x2c)` vale `0x372318` em 765/765 — o par
  `{contagem, base}` existe, mas **não** é o que o patch captura; o que ele captura é o `$s3` da linha 827.

### O que **não** foi medido

- **Nenhum raio frontal com humano.** A coluna `query_*` (direção) só existe a partir do exe de 09:27 e nunca foi
  gravada durante uma partida. O `$a1`/`$a2` de quem chama `FUN_0010c228` também não foi resolvido estático:
  `FUN_0010a038` chega até ele por `jalr $v0` indireto (linhas 1502, 1646 e 1723 do corpo gerado, alvo em
  `lw 0x7C($v1)` / `lw 0x74($v1)` com `$v1 = lw 0xC($s0)`), e a vtable correspondente não foi despejada. O que se
  sabe é que `FUN_0010a038` monta o float4 em `$sp+0x30` por subtração direta de dois campos de estado
  (`sub.s` nas linhas 1066, 1074, 1090, 1098) **sem normalizar**, e o passa como `$a2` nas linhas 1482 e 1708.
- Nada em jogo real: as duas sessões de 07/12 são desassistidas (`DISNEY_DIAG_MENU_INPUT=1`, `DISNEY_SESSION_FRAMES=6500`,
  `exit=75`), entram em fase por volta do quadro 3000 e **não andam o personagem** — a posição fica congelada e
  `$f0` de `forward_collision_delta` vale 0 em 771/775. Elas provam os invariantes da cadeia de coleta, e **não**
  exercem o sintoma de atravessar rampa; a única leitura que exerce é a sessão humana de 06/12. O número de
  objetos distintos muda entre elas (42 vs 62), então a comparação não vale para "a fase do Woody está consertada".
- Nenhum humano confirmou o sintoma depois de qualquer dessas mudanças — e nenhuma mudança foi entregue: a guarda
  do snapshot foi desfeita e o relink de 01:31 produziu um executável **idêntico** ao jogado, com 4 bytes
  diferentes (`0x118` e `0x574e914`, dois carimbos de tempo do link) num SHA-256 que muda por causa disso.
- `FUN_00109c10` foi lido, mas as colunas `value1`/`value2` da sonda (`$s1` e `READ16($s0+58)`) não foram cruzadas
  com o corpo: a máscara `+0x38`/`+0x3A` do candidato continua sem leitura interpretada.
- O campo `+0xFC8` do espaço de colisão não foi confrontado com os offsets `+0xFC0`/`+0xFC4` de `FUN_00109700`.
- Dentro de `FUN_001ab918` nenhum `$v0` de cada `jal` foi medido: sabe-se que a função devolve 0 em 3.240/4.683,
  não se sabe em qual chamada intermediária o acerto estático se perde. O alvo do `jalr` de `0x10a7c8` também não
  foi resolvido — não há leitura de que vtable/offset o convidado usou ali.
- Manifesto: `--atualizar-manifesto` + `--verificar` rodaram às 01:35 sobre 7.568 arquivos com
  `RESULTADO: pacote pronto para jogar` e código 0.

## Sonda `triangle_test_oblique`: o primeiro raio que não é de chão (07/12/2026, compilada, sem sessão de jogo)

### Por que existe

Todos os `triangle_test` gravados até aqui são verticais (`d = (0, -213, 0)` e parentes), porque o smoke desassistido
não anda o personagem e a sessão humana de 06/12 é anterior à sonda. A consulta frontal do skater (`0x204d60`) acertou
1 de 494 testes estáticos na sessão humana, contra 561 de 561 do chão; sem uma linha de raio frontal não há como dizer
se o VU0 nega o acerto, se o triângulo certo nem entra na lista, ou se o filtro de camadas o descarta.

### O que mudou (`native/original/vu/include/ps2_collision_trace.h`, só `ps2TraceTriangleTest`)

- A direção do raio (float4 em `queryPtr`) decide a etapa. Componente horizontal `dx²+dz²` acima de 0,25% do
  comprimento ao quadrado (ângulo maior que ~2,9° com a vertical), comprimento nulo ou NaN → **obliquo**.
- `triangle_test` (vertical): só 1/256 das linhas, com as colunas de antes (`value0` = pool, `value2` = índices
  truncados em 8 bits). Os scripts `triangle_stats.py` e `ray_probe_stats.py` continuam lendo esse formato.
- `triangle_test_oblique`: todos os acertos e erros, com as colunas reinterpretadas (pool e índices saem da RAM):
  `descriptor` = flag de formato do índice, `value0` = máscara de exclusão u16 (`res+0x38`) | máscara de exigência
  u16 (`res+0x3A`) << 16, `value1` = índice do candidato, `value2` = tipo u16 (`registro+0`, método virtual
  `0x10BF28`) | atributo u16 (`registro+2`, `0x10BF60`) << 16. O veredito do VU0 é a coluna `v0`. `res` é o `$a3` de
  `FUN_0010c228`, guardado em `0x8C($sp)` no prólogo (`0x10c274`) e relido em `0x10c480`.
- O ponto de injeção (`0x10c354`) e a assinatura não mudaram: a árvore AOT gerada não precisa ser regenerada, só o
  `ps2_collision_trace.h` entra na recompilação.

### Como ler o resultado (offline, sem jogar de novo)

1. Filtrar `stage == triangle_test_oblique` e separar por `v0`.
2. Para cada linha, o filtro de camadas prevê `(tipo & excl) == 0 && (~tipo & req) == 0`; comparar com o veredito.
3. Os vértices vêm nas colunas `position`/`result`/`motion`, a origem em `velocity` e a direção em `query`; o
   comprimento do raio frontal e o ponto de contato com a rampa saem daí.
4. Verificar na RAM (`session-final.ram`) se o triângulo da rampa (tipo `0x2080`, atributo `0x1e` no smoke) aparece na
   lista de candidatos dos raios frontais.

### O que **não** foi medido

- Compilação (`build\run-build-20261207g.ps1`, log `analysis\build-oblique-20261207.log`): `configure=0 flow-test-build=0 ctest=0
  entry-runner-build=0`; `runtime\DisneySkateRuntime.exe` de 92.392.448 bytes às 10:54:56 (236 s no último passo) e a string
  `triangle_test_oblique` presente no binário. Nenhuma sessão rodou com ele; o manifesto do pacote **não** foi
  ressincronizado (`--atualizar-manifesto`), então `--verificar` acusa divergência até isso ser feito.
- Nenhuma linha oblíqua existe ainda; o teto `DISNEY_EXPERIMENT_MAX` (400.000) continua valendo, mas agora os raios de
  chão quase não consomem linhas.
- Não se sabe quantas linhas oblíquas outros chamadores (câmera, `0x2069d4`, `0x21033c`) vão gerar numa sessão humana.

## Primeira sessão humana com `triangle_test_oblique`: a consulta frontal nunca vê os objetos pequenos (07/12/2026)

Sessão `analysis/session-human-20261207e` (exe de 10:54, `build/session-human-20261207e.ps1`, saída normal `exit=0`):
840.255 linhas, das quais 484.491 `triangle_test_oblique`. O jogador passou por rampas e objetos que não colidem e,
no fim, por uma rampa que colide. Scripts de análise em `analysis/session-human-20261207e/scripts/` (`b1`…`b11`;
leem `collision-events.csv` e `session-final.ram` do smoke `smoke-triangle-20261207d` para o layout da geometria).

### Medido

- **Geometria em RAM sã** (smoke de 09:29, 20.000/20.000 linhas conferidas): `+0x06` contagem de vértices, `+0x08`
  de triângulos, `+0x0A` formato do índice, `+0x0C` base, `+0x10`/`+0x20` caixa, `+0x30` pool de 16 bytes. Sem
  degenerados nem não-finitos, vértices dentro da caixa. Só o formato `u8` (stride 8) foi exercitado; `u16` (stride 12) não.
- **Tipo do triângulo** = u16 em `registro+0` (`sub_0010BF28`, `vtable+0x1C`), atributo u16 em `+2` (`sub_0010BF60`,
  `+0x24`). Vtable do objeto estático `0x307510` (ctor `FUN_0010bf00`): `+0x74` = `sub_0010C180` (porteiro por caixa:
  só `c.lt.s` entre a caixa da geometria e a caixa da consulta), `+0x7C` = `FUN_0010c228`. A caixa da consulta é o
  AABB de P e Q (`FUN_00100670` inicia com P, `FUN_00100760` estende com Q): nenhum objeto presente ficou fora dela.
- **Veredito do VU0 x conta exata** (Möller–Trumbore em dupla precisão, segmento t em [0,1]) nas 484.491 linhas:
  759 acertos do VU0, 902 exatos, **0** acertos do VU0 sem acerto exato. Os 143 acertos exatos que o VU0 nega
  concentram-se em raios de comprimento ~437.000 (|a| entre 1e9 e 1e13), tipo `0x2480`; não analisados.
- **Filtro de camadas** (`(tipo & excl) == 0 && (~tipo & req) == 0`): descarta 50 dos 759 acertos. Máscaras vistas:
  (excl 0x10, req 0), (0, 0x80), (0, 0x50), (0, 0x8). A classe (0, 0x50) tem 26 acertos do VU0 e nenhum passa o filtro.
- **Laço de candidatos íntegro:** contagem do broadphase = testes executados em 20.724 chamadas; as 2.334 "diferentes"
  são execuções cortadas por linhas `vu0_collision_result`/`narrowphase_*` (ex.: 17+1+23+1+11 = 53).
- **Consulta frontal do skater** (a que termina em `forward_collision_query`, `0x204d60`): **1.482 consultas, 66.971
  testes, 37 candidatos por consulta, 0 acertos do VU0 e 0 pela conta exata**; todas com máscara (0x10, 0).
- **Atravessamento real:** em 9 pares de posições frontais consecutivas o caminho do skater cruzou um triângulo
  não-chão (tipos `0x2480` x5, `0x2180` x2, `0x20c0`, `0x3080`); em **0 dos 9** o triângulo estava na lista de
  candidatos. Objetos: `0x1e930d0`, `0x1e984d0`, `0x1e93a10`, `0x1e93fd0`, `0x1e94350`.
- **Só 5 de 267 objetos distintos aparecem em alguma consulta frontal** (os grandes, com dezenas de milhares de
  testes). Os 262 restantes aparecem só em consultas não frontais, e os 9 objetos atravessados estão entre eles.
- **A grade espacial não roda na consulta frontal:** `spatial_candidates` (`0x1ada04`) em 0 de 1.482 janelas
  frontais, contra 2.115 de 14.988 não frontais.
- **Teste dinâmico:** 11.107 `dynamic_test_return`, todos com resultado 0; só 9 chegaram a `dynamic_test_vmethod`
  (`0x10a7ac`), com alvos `0x10c908` (vtable `0x307478`) e `0x10b300` (vtable `0x307790`).

### Hipótese descartada nesta rodada

"O objeto está ausente da consulta mesmo com a caixa sobrepondo": 364 pares (janela, objeto) no total, mas só 49
dentro do tempo de vida do objeto, todos do objeto `0x1e93810`, e 0 com o objeto presente antes **e** depois. A
leitura inicial confundia objeto ainda não carregado com objeto descartado e não vale como regra.

### O que **não** foi medido

- Se o original também pula a grade espacial na consulta frontal (e os objetos pequenos entram por outro caminho) ou
  se é o port que a deixa de fora; nem quem chama `FUN_001ad6a0` e sob qual condição.
- O conteúdo da lista de objetos (ponteiros) em RAM x snapshot do host: nenhuma sonda grava os ponteiros.
- O resultado dos predicados `0x12EB50`/`0x12EB30` de `FUN_001ab918` por consulta.
- Os 9 atravessamentos são limite inferior: só triângulos já vistos por outra consulta entram na conta.
- Essa sessão não gravou RAM no fim (`exit=0`, sem `session-final.ram`); a geometria foi conferida no smoke anterior.
- Nada sobre os polígonos tortos do menu e da seleção de personagem; nada sobre a rampa que funciona.


## Sondas do caminho sem grade da consulta estática (07/12/2026, aplicadas e compiladas, sem sessão de jogo)

### Lido no código gerado (`src/generated-ghidra`)

- `FUN_0010a038`: `$s5` = (caixa do espaço `$a3` não nula **e** caixa do segmento contida nela). Em `0x10a114`,
  `$s5 != 0` pula `FUN_001ad6a0`; em `0x10a244` o mesmo `$s5` escolhe a lista de pares `{objeto, caixa}` em
  `espaço+0x20` (contagem em `+0xFC4`). `$s5 == 0` usa a grade (`jal` em `0x10a134`).
- Chamadores de `FUN_001ad6a0` no grafo: `FUN_001094f0` (`0x109554`), `FUN_0010a038` (`0x10a134`) e
  `FUN_001986c8` (`0x198904`).
- **Correção de registro anterior:** `0x12EB50` e `0x12EB30` não são predicados. São remoção e inserção em lista
  encadeada (campos `+4`/`+8`), usadas sobre o nó em `consulta+0xC0`. Não há resultado deles a gravar.
- Inferência ainda não medida: a consulta frontal ver só 5 de 267 objetos é compatível com ela seguir o caminho
  sem grade e a lista do espaço conter só esses 5.

### O que entrou (`ps2_collision_trace.h` e `prepare_guest_entries.py`)

- `static_grid_gate` (`0x10a114`): `object` = consulta, `descriptor` = espaço, `value0` = `$s5`, `value1` =
  contagem `+0xFC4`, `ra` = chamador, `position`/`result` = caixa do segmento, `motion`/`velocity` = caixa do espaço.
- `spatial_candidates` (`0x1ada04`): a coluna `ra` passa a trazer o chamador real, lido de `0x40($sp)`.
- `space_list` (`0x10a258`) e `grid_list` (`0x10a338`): resumo por consulta (`value0` contagem, `value1` hash,
  `value2` diferenças RAM x host) e `*_entry` com os ponteiros na primeira ocorrência de cada hash.
- `sweep_all_v0` (`0x1aba48`): retorno de `FUN_0010a820`, o único dos três testes dinâmicos de `FUN_001ab918`
  sem sonda; substitui o pedido dos "predicados".

### O que **não** foi medido

- Gerador aplicado (`--patch-collision-only`, código 0) e build `build/run-build-20261207h.ps1` (log
  `analysis/build-gridgate-20261207.log`): `configure=0 flow-test-build=0 ctest=0 entry-runner-build=0`, CTest 4/4,
  `runtime\DisneySkateRuntime.exe` de 92.399.616 bytes às 11:55:06 com as strings das sondas novas.
- Nenhuma sessão rodou com este binário; o manifesto do pacote **não** foi ressincronizado.
- `grid_list` chama `spatialCandidateAt`, que soma nos contadores `[collision-snapshot]` com o trace ligado.

## Diagnóstico: `cvt.w.s` arredondando tira células da grade de colisão (07/12/2026, corrigido e compilado, sem sessão de jogo)

Sessão `analysis/session-human-20261207f` (`exit=0`).

- Todas as consultas estáticas frontais usam o cache `0x8b2290` (caixa de ±180 em volta do personagem), alimentado por
  `FUN_001094f0` a partir da grade. A grade não rodar dentro da consulta é o desenho do jogo, não defeito.
- Atravessamentos em que o raio da consulta cruza o triângulo e o objeto está fora do cache: geometrias `0x1e98710`
  (objeto `0x1373770`) e `0x1e98690` (`0x1373690`), faces verticais de 48 unidades. Os dois só são registrados em
  `seq` 335877, depois dos atravessamentos em 330225, 330864 e 334697.
- Causa: `FPU_CVT_W_S` (`tools/PS2Recomp/ps2xRuntime/include/ps2_runtime_macros.h:898`) usa `nearbyintf`; no R5900
  `cvt.w.s` trunca. Em `FUN_001ad6a0` o índice de célula `z` 7,55 vira 8 em vez de 7.
- Reprodução offline com a grade `0x137c770` da RAM de `analysis/smoke-triangle-20261207` (outra execução, mesmos
  endereços): os dois objetos estão na linha de células `z=7`; truncando, as três posições os encontram; arredondando,
  nenhuma. No ponto em que o log os registra, o índice arredondado passa a incluir 7.

### O que **não** foi medido

- A correção não foi jogada. Aplicada em `ps2_runtime_macros.h` (`ps2_cvt_w_s`, truncando e saturando) e em
  `vendor/PS2Recomp-port.patch`. Build `analysis/build-cvtws-20261207.log`: `entry-runner-build=0` (1.596 s;
  `DisneySkateRuntime.exe` de 92.407.296 bytes às 12:34:06). Nesse log `flow-test-build=1` (erro de string no teste
  novo) e o `ctest=0` usou o binário antigo; refeito em `analysis/build-cvtws-test-20261207.log` com tudo em 0, CTest 4/4
  e o `PASS` de `cvt.w.s` em `analysis/ctest-cvtws-20261207.log`. Manifesto não ressincronizado.
- Um quarto cruzamento (`0x1e98690`, triângulo 19) tinha o objeto no cache e testado; não foi analisado.
- Não se confirmou visualmente que essas faces são a rampa que o jogador empurrou.

## Pacote de fidelidade ao R5900 trazido de outros ports (07/12/2026, compilado, sem sessão de jogo)

Referência: [KIexster/god-of-war-recomp#12](https://github.com/KIexster/god-of-war-recomp/pull/12) (GPL-3.0), que lista
as mesmas correções; o código aqui foi escrito do zero.

- **Desvios `blez`/`bgtz`/`bltz`/`bgez` em 64 bits:** o recompilado comparava `GPR_S32`; o interpretador já usava 64.
  Corrigido no emissor (`ps2xRecomp/src/lib/control_flow_emitter.cpp`) e na árvore já gerada, por substituição direta em
  3.518 desvios de 2.576 arquivos (sem regenerar o AOT).
- **`c.cond.s`:** `ps2_fcmp_operand` trata expoente zero como zero e expoente máximo como ±maior finito.
- **Cadeia DMA:** limite de 4.096 para 65.536 tags. Nenhum log em `analysis/` registra o limite antigo estourando.
- Testes novos no `runtime_flow_test` para `c.cond.s` e para uma cadeia de 5.000 tags. Os desvios não têm teste de
  unidade.

### O que **não** foi medido

- Build `analysis/build-r5900-20261207.log`: `configure=0 flow-test-build=0 ctest=0 entry-runner-build=0`, CTest 4/4
  (`analysis/ctest-r5900-20261207.log` com os `PASS` novos), exe de 92.507.136 bytes às 13:24:38.
- Execução sem controle de 4.000 frames (`analysis/smoke-r5900-20261207`) chegou ao limite (`exit=75`). Não é
  comparável em FPS com as sessões humanas anteriores. Manifesto não ressincronizado.
- Relato do jogador (sem log desta partida em `analysis/`): nenhum bug novo; colisão segue boa; travadas e quedas de FPS continuam. Não há bug de gameplay observado que se saiba depender destes três pontos.

## Espera pela thread de vídeo: idas e voltas síncronas redundantes (07/12/2026, só leitura; nada alterado)

- `GSHwBackend::Flush`, `Sync` (exceto `DebugReadback`, que também faz `glFinish`) e o começo de `Present` fazem a
  mesma coisa: `flushPending()`. No worker, `Flush` e `Sync` bloqueiam o chamador até a fila esvaziar.
- Escrita em `GS_REG_FINISH` (thread do EE): `Flush()` + `Sync(Finish)`, duas esperas.
- `latchHostPresentationFrame` (thread da janela, uma vez por vsync): `Flush()` + `Sync(Presentation)` + `Present()`.
- `gpu_wait_pct`, `flush_pct` e `sync_op_pct` somam as duas threads; não isolam o tempo perdido pelo EE.
- `analysis/smoke-direct-20261207` (`PS2X_GS_DIRECT_PRESENT=1`) contra `smoke-r5900-20261207`: 37,3 x 34,4 flips/s,
  uma execução cada; não conclusivo.
- Proposta: `Flush` e `Sync(Finish/Presentation)` passam a ser enfileirados sem espera em `native_gpu_worker.cpp`
  (`Sync(Reset/DebugReadback)` continua síncrono; leituras de VRAM já são síncronas e ordenadas).

### Aplicado: `Flush` e `Sync` sem espera (07/12/2026)

`native_gpu_worker.cpp`: `Flush` e `Sync` (exceto `Reset`/`DebugReadback`) passam a ser enfileirados. Build
`analysis/build-async-20261207.log` com tudo em 0, CTest 4/4. Médias do frame 2700 ao 4000 em execuções sem controle:

| | flips/s | `gpu_wait_pct` | `vif1_pct` | worker ocupado | bloqueios de fila |
| --- | --- | --- | --- | --- | --- |
| antes (3 execuções) | 34,4 / 39,2 / 45,3 | 34–40 | 27,7–34,8 | 74% | 3.227–6.113 |
| depois (3 execuções) | 48,0 / 48,1 / 48,2 | 15–16 | 13,7 | 58–61% | 41–110 |

Não jogado: não há leitura visual (piscadas, atraso, partes faltando) nem efeito sobre as travadas.

## VIF1: caminho rápido para UNPACK com salto (07/12/2026, escrito, **não** compilado)

- Medido offline com `scripts/vif1_chain_stats.py` sobre `analysis/smoke-triangle-20261207d/session-final.ram`
  (TADR de `*(0x346b34)+0x18`, bloco `0x15a4c0`): 154.800 bytes, 36 tags, 102 `MSCAL`, 99 `FLUSH`, nenhum `DIRECT`.
  Vetores: V3-32 7.096, V2-16 3.548, V4-8 3.548, V4-16 com `STMOD 1` 3.548, todos sem máscara e com `CL > WL`.
- O caminho rápido de `ps2_vif1_interpreter.cpp` exigia `CL == WL` e `STMOD 0`; esses vetores caíam em
  `unpackGeneral`. Agora aceita `CL >= WL` e `STMOD 1` com quatro componentes.
- Teste no `runtime_flow_test`: compara byte a byte com o mesmo UNPACK mascarado (`STMASK` zero, caminho genérico) e
  imprime ns/vetor dos dois.
- REA não analisa este ELF no Windows (Ghidra do REA aceita só PE); usado o Ghidra dos scripts do projeto.
- **Não** medido: compilação, ganho em ns/vetor e efeito no FPS.

## Kid Skater parado no início da fase (relato de 07/12/2026, causa **não** identificada)

Com o Kid Skater (o relato inicial dizia Edit Skater) a fase aparece, mas o personagem não se move. Segundo o usuário,
nunca funcionou. Captura em `analysis/session-editskater-20261207/` (log, CSV e RAM; 10800 quadros, ~60 fps).

Observado offline:

- Os logs não têm linha de erro ou aviso. O volume é diagnóstico (`[irq-delivery]`: 178.110 de 180.072 linhas).
- Skater em `0x8ada60` (tabela `0x31E7B8` em `+8`): posição (4270.0, 386.1, 8197.2), velocidade zero, vetor vertical
  (0, 1, 0), `+14916 = 0`. Dumps anteriores com outro personagem parado têm os mesmos valores, exceto a posição.
- O único script com o skater como dono é `BlinkEyes`, igual ao dump de referência.
- Atributos (`ollie`, `spin`, `rail_balance`, ...) presentes e não nulos nas estruturas amostradas.

Segunda captura (`analysis/session-kidskater-20261207/`, `build/session-kidskater-20261207.ps1`), na fase em que outro
personagem anda (relato do usuário):

- O controle chega ao jogo: `[hang-game-pad]` mostra o pacote `bfff` (X) e o canal `0x00a82e68` registra `current=0040`.
- `0x211600` roda continuamente (2864 chamadas, `+14916 = 0`), com `forward_collision` e `ground_snap` a cada chamada.
- A posição fica fixa em (4269.99, 386.14, 8197.16); a velocidade na RAM final é zero.
- Diferenças no objeto contra 9 dumps de outro personagem (outras posições, portanto não conclusivas): `+0x194 = 2`
  (nos outros 0), `+0x3748 = 1750.0`, `+0x3754 = -2520.0`, `+0x3758 = 1`, `+0x3784 = 30.0` (nos outros 0).

**Não** identificado: a rotina que deveria acelerar o skater e por que não o faz.

Leitura no Ghidra (`analysis/ghidra-skater-ground.txt`, `ghidra-skater-stat*.txt`), sem causa identificada:

- A física de chão é `0x207820`. O impulso é `0x201d08` (frente `estado+0x70` × aceleração × `estado+0xf0`), liberado por
  `0x2014f8`/`0x201c28` quando `+0x3d58 != 0`, `+0x3d6c == 0`, `+0x8ac == 0`, `+0x2af0 == 0` e velocidade ≤ máxima.
- Na RAM final do Kid Skater esses campos liberam o impulso; atributos em `+0x39c0` são não nulos e
  `estado+0xf0 = 0.058`. O desvio `WalkTest` (corta a velocidade) não tem variável global correspondente na RAM.
- Portanto, ou o impulso não é alcançado, ou a velocidade é anulada depois no mesmo quadro. A RAM final não distingue;
  falta registrar `estado+0x40` entre as chamadas de `0x207820` (exige sonda nova e compilação).

## README de 07/12/2026 antes da reorganização por prioridade — redação integral

_(texto integral das linhas 39–84 do `README.md` antes da reorganização de 07/12/2026: a lista de corrigidos virou tabela com a validação de cada item e as pendências foram reordenadas da mais crítica para a mais leve em gameplay, FPS e travadas. A colisão com objetos passou a constar como concluída por decisão do responsável, com base na validação em jogo de 07/12/2026; os pontos residuais continuam na seção do `cvt.w.s` acima.)_

### O que já foi corrigido ou funciona nos testes locais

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
- **Desempenho:** `Flush`/`Sync` da thread de vídeo deixaram de bloquear; em execuções sem controle os flips foram de 34–45 para 48/s. Ainda não jogado. Caminho rápido no VIF1 para o UNPACK com salto (o formato dos vértices do jogo), escrito e ainda sem compilação.
- **Observabilidade:** entraram as sondas `[quad-align]`, `[vif-gs-parity]`, `[ee-interp]`, `[dispatch-yield]`, `[setup-thread]`, `[hang-dma] modes=` e `[collision-snapshot][stats]` — a de snapshot já tem leitura em fase carregada (`path=spatial captures=801 entries=21.703 hits=22.504 frame-misses=0`); as demais seguem sem leitura registrada. Em 07/12/2026 entrou `triangle_test_oblique`, que grava só raios não verticais com o tipo e as máscaras de cada triângulo; compilada em 07/12/2026 (exe de 10:54, CTest 4/4), ainda **sem sessão de jogo**.
- **Análise estática do grafo:** `scripts/ps2_graph_export.java` exporta o programa do Ghidra uma vez (79.845 arestas de chamada, 1.850 acessos de registrador de EE) e `scripts/re_graph.py` responde cadeia, chamadores e quem toca cada registrador offline, com desenho em Graphviz. Nenhuma sessão de jogo é necessária.
- **Análise estática do C++ do port:** Cppcheck 2.22.0 varre `src/host` e `native/original` sem compilar nem jogar (34 achados, nenhum erro). Os 27 membros de estrutura sem inicializador foram triados caso a caso em 06/12/2026 — nenhum é lido antes de receber valor — e os inicializadores foram adicionados mesmo assim: a varredura reexecutada fecha com 7 achados e o alinhamento de 16 bytes do `Vu1NormShadow` virou `static_assert` compilado no build de 07/12/2026. Detalhe em [docs/historico-tecnico.md](docs/historico-tecnico.md).

O detalhamento técnico de cada item — arquivos e linhas, números medidos, como foi validado e **o que não foi medido** — está em [docs/historico-tecnico.md](docs/historico-tecnico.md).

### O que ainda precisa melhorar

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

## Limpeza do projeto antes da 0.7.0 (07/12/2026, branch `chore/limpeza-0.7.0`)

Critério: arquivo versionado sem nenhuma referência por nome em build (CMake), launcher (`src/`), workflows,
scripts ou documentação, fora este histórico. Recuperáveis pelo histórico do git.

- **Cadeia de `.diff` sem consumidor:** `scripts/prepare_runtime_fix.py`, `prepare_scheduler_fix.py` e
  `prepare_service_memory.py` só escreviam `docs/runtime-checkpoint-fix.diff`, `runtime-gs-interrupt-fix.diff` e
  `runtime-service-memory-fix.diff`; nenhum script aplicava esses arquivos. O patch aplicado pelo bootstrap é
  `vendor/PS2Recomp-port.patch`. Os seis foram removidos.
- **Relatórios do Ghidra sem chamador:** `ps2_audio_report`, `ps2_heap_report`, `ps2_initial_report`,
  `ps2_main_report`, `ps2_xref_report` e `ps2_multi_decompile` (`.java`).
- **Mantidos de propósito**, apesar de zero ou poucas referências: os `.ps1` `Analisar-ELF`, `Compilar-Nativo`,
  `Compilar-Port`, `Instalar-DisneySkate` e `Medir-Desempenho-Nativo-Offline`, e os scripts da análise de colisão
  (`ray_caller_split`, `ray_probe_stats`, `sweep_cross`, `triangle_stats`, `patch_movz_movn_64bit`) — decisão do
  responsável.
- **Fora do git (Lixeira do Windows, restauráveis até esvaziar):** `publicacao-candidata/` (cópia antiga do
  repositório), as pastas vazias `x/` e `launcher-tests-work/` e `analysis/experiments/` (4,6 GB, rodadas de
  colisão de 28–30/11/2026). As seções deste histórico que citam caminhos em `analysis/experiments/` perderam os
  arquivos de evidência; o texto foi mantido. O runtime recria a pasta ao gravar `collision-events.csv`.
- **README:** removido um cabeçalho de tabela vazio duplicado em "Controles de jogo homologados". A frase
  substituída na seção "Runtime e instalador local" era: "O patch do diretório de trabalho tem 43 seções contra 40
  da versão commitada, então precisa ser commitado antes de um clone limpo reproduzir a árvore." — o patch foi
  commitado em 07/12/2026.
- Nada foi compilado nesta limpeza.

## Versão 0.7.0 (07/12/2026, branch `release/0.7.0`)

- **Versão:** `src/launcher/version.h` (`0.7.0`, `MINOR 7`), `launcher.rc` (`FILEVERSION`/`PRODUCTVERSION 0,7,0,0`
  e as strings `0.7.0.0`), `launcher.manifest` (`0.7.0.0`) e `installer/DisneySkateLauncher.iss` (`MyAppVersion`
  e `VersionInfoVersion`, que o empacotador também passa por `/D`). `Empacotar-Instalador.ps1`,
  `Empacotar-Runtime.ps1` e `Testar-Pacote-Distribuicao.ps1` leem a versão de `version.h`
  (`Get-DisneyPackageVersion`, `scripts/Package.Common.psm1:18`), então não precisaram de edição.
- **Documentação de pacote:** nomes `0.6.0` → `0.7.0` em `installer/LEIA-ME.md`, `docs/BUILDING.md`,
  `docs/DISTRIBUTION.md`, `docs/launcher.md` e nos passos de instalação do `README.md`. `dist/SHA256SUMS.txt`
  continua com os hashes da 0.6.0 até o empacotamento regravá-lo.
- **Histórico no launcher:** `historyTopics` (`src/launcher/update.cpp`) usa a seção `## Histórico de versões` de
  qualquer release, mas a primeira ocorrência de cada versão vence e a lista vem da mais nova para a mais antiga.
  O corpo da 0.7.0 em `docs/releases/0.7.0.md` repete `### 0.6.0` e `### 0.5.0` copiados literalmente dos corpos
  publicados (lidos da API pública de releases em 07/12/2026) e acrescenta `### 0.7.0` com quatro tópicos — o
  launcher mostra no máximo quatro por versão (`kHistoryTopicsPerRelease`). Os campos de hash e de validação do
  corpo foram preenchidos depois do build abaixo.
- **README:** a linha "Limpeza para a 0.7.0" da tabela Concluído foi fundida em "Preparação da 0.7.0". Texto
  integral da linha substituída: "Removidos 3 scripts que geravam `.diff` sem uso, os 3 `.diff` e 6 relatórios do
  Ghidra que nada chamava." — Validação: "Nenhuma referência restante no build, launcher ou docs".

### Build, testes e pacote (07/12/2026, depois do merge da `main` com a limpeza)

Script `build/run-build-release070.ps1` (mesmo padrão dos anteriores: `TMP`/`TEMP` em `build/msbuild-temp`,
MSBuild `-m:1 /nodeReuse:false`), log `analysis/build-release070-20261207.log`, códigos em `.exit`:
`configure=0 flow-test-build=0 launcher-tests-build=0 entry-runner-build=0 ctest=0 package=0 update-manifest=0
verify=0 version=0`.

- `ps2EntryRunner` em 249 s; `runtime\DisneySkateRuntime.exe` com 92.505.088 bytes às 14:51:47.
- CTest 4/4 em 7,13 s. `runtime_flow_test` executado à parte (`analysis/flowtest-release070-20261207.log`):
  36 `PASS`, 0 `FAIL`, código 0. Primeira compilação do caminho rápido do `UNPACK` do VIF1: o teste byte a byte
  passou, e a linha `[vif1-unpack]` mediu, por vetor, V4-32 1,79–1,80 ns contra 23,3–23,4 ns do genérico, V3-32
  2,04–2,46 contra 23,7–25,6, V2-16 6,46–6,64 contra 24,0–25,9, V4-8 6,93–7,34 contra 23,6–25,1 e V4-16 com
  `STMOD 1` 8,06–8,84 contra 24,1–24,9.
- `Empacotar-Instalador.ps1` em 106 s: estágio com 107 arquivos e ZIP extraído com 108, ambos `PASS`;
  `BUILD-INFO.txt` com `source_commit=432948b`. Artefatos: `DisneySkateSetup-0.7.0.exe` (75.068.923 bytes,
  SHA-256 `c4ef74ca32cf1bd19d58ff1cb59590fdf668a32c5cb52f50e7820379cd281e08`) e
  `DisneySkate-0.7.0-portable.zip` (101.868.242 bytes, SHA-256
  `0e2519203f161c9d59c1c11b2d5d2d3f2465d37e9ca31c9d444c8eb667315123`).
- `--atualizar-manifesto` 0 e `--verificar` 0 com 7.568 arquivos; `--versao` devolve `0.7.0`.

### O que **não** foi medido

- Nenhuma sessão de jogo com este executável; o efeito do caminho rápido do VIF1 no FPS não foi medido.
- O instalador oficial não foi executado (escrita em `HKCU` restrita neste ambiente).
- A autorização de redistribuição registrada em `docs/DISTRIBUTION.md` cobre a 0.5.0; a publicação da 0.7.0 foi
  pedida pelo responsável em 07/12/2026.
### Republicação da 0.7.0 com memory card e mod de idiomas (07/12/2026, noite)

A release `0.7.0` publicada às 15:01 (horário local) saiu do commit `432948b`, antes dos PRs #5 (memory card) e #6
(mod de idiomas). A `main` foi mergeada na `release/0.7.0` (commit `485c50b`); conflitos só em documentação:

- **README:** mantidas as linhas "Versão 0.7.0" e "Mod de idiomas". A linha "Limpeza para a 0.7.0" que voltou da
  `main` foi descartada porque já estava fundida (texto integral registrado acima). A linha "Versão 0.7.0" dizia:
  "Launcher, instalador e ZIP 0.7.0; as notas da release repetem o histórico 0.5.0–0.6.0 para a tela Atualizações."
- **Notas (`docs/releases/0.7.0.md`):** novas seções Memory card, Mod de idiomas e Launcher — botões "Abrir". O
  `### 0.7.0` do histórico (máximo de 4 tópicos, `kHistoryTopicsPerRelease`) passou a ser: memory card, mod de
  idiomas, colisão com objetos e uma linha que junta `Flush`/`Sync`, `UNPACK` do VIF1 e desvios R5900. Os quatro
  tópicos anteriores eram: colisão (`cvt.w.s`); thread de vídeo sem espera em `Flush`/`Sync` (34–45 → 48 flips/s);
  fidelidade ao R5900 (desvios em 64 bits, `c.cond.s` sem denormais/NaN, cadeias DMA até 65.536 tags); VIF1 com
  caminho rápido do `UNPACK` (`CL >= WL`, `STMOD 1`).
- **Allowlist do pacote:** o empacotamento falhou com `Arquivo fora da allowlist: mods/idiomas/textos/nao-traduzir.txt`.
  O arquivo é lido por `src/host/mod_idiomas.cpp` (`loadBlocklist`) para não traduzir textos que o jogo grava no
  save; `scripts/Testar-Pacote-Distribuicao.ps1` passou a aceitar `.txt` dentro de `mods/<mod>/`.

Build pedido nesta conversa. `build/run-build-release070b.ps1` (log `analysis/build-release070b-20261207.log`):
`configure=0 flow-test-build=0 launcher-tests-build=0 entry-runner-build=0 ctest=0 package=1` (a falha da allowlist).
Depois da correção, `build/run-build-release070c.ps1` (`analysis/build-release070c-20261207.log`) refez só o pacote:
`package=0 update-manifest=0 verify=0 version=0`.

- CTest 4/4; `runtime\DisneySkateRuntime.exe` 92.584.448 bytes e launcher 1.452.544 bytes, ambos às 21:50.
- Estágio com 124 arquivos e ZIP extraído com 125, ambos `PASS`; 17 arquivos em `mods/idiomas`.
  `BUILD-INFO.txt`: `source_commit=485c50b`, `source_dirty=true` (só a edição da allowlist, ainda não commitada).
- `DisneySkateSetup-0.7.0.exe` 75.160.538 bytes, SHA-256
  `594e86f21e85feb7b7b4ad0f8d1489f7a3734a897ac5c815870616fbcb9f3647`; `DisneySkate-0.7.0-portable.zip`
  101.988.172 bytes, SHA-256 `c24473ba389c214681f57d4485d7538d7abd2c56d4f5c6d34554d4852a29a43d`. Os hashes da
  primeira publicação (`c4ef74ca…`, `0e251920…`) ficam registrados na seção acima.
- `--verificar` 0 com 7.568 arquivos e catálogo de áudio com 1.285 entradas; `--versao` devolve `0.7.0`.

O que **não** foi medido: nenhuma sessão de jogo com este executável; o instalador oficial não foi executado.

## Memory card: libmc inteiro no caminho nativo e saves em integridade baixa (07/12/2026, branch `fix/memory-card-save`, jogado)

### Sintoma relatado

Na tela "SAVE GAME" aparecia uma entrada "DAMAGED FILE!" (Files 1/50) e, ao apagá-la com Quadrado, o jogo
mostrava "Delete failed! Please check memory card (8MB) ... in MEMORY CARD slot 1". O jogo não salvava.

### O que o disco e o log mostraram

- A pasta de saves do runtime (linha `[native-save] Windows files:` de `analysis/game-session.log`) é
  `%LOCALAPPDATA%\HighSky\DisneysExtremeSkateAdventure\Saves\profile-1`. Ela contém só
  `BASLUS-20607rpbnvzla\icon.sys` (964 bytes, 25/10/2026 15:44): um save interrompido depois do primeiro arquivo.
  É essa pasta que o jogo lista como "DAMAGED FILE!".
- No log da sessão de 07/12/2026: `[MC] GetDir port=0 '*' maxent=32 -> result=3` (".", ".." e a pasta acima), e em
  seguida `[MC] Sync cmd=2 result=-4` — o `sceMcOpen` de um arquivo de dados que não existe dentro da pasta.
- Nenhuma linha de `Delete` aparece no log, e as pastas `mc0/` do repositório (`mc0`, `build/port/mc0`,
  `original/extracted/mc0`, `runtime/mc0`) estão vazias.

### Causa

`registerDisneyNativeSaves` (`src/host/guest_entries.cpp`) trocava por `ps2_stubs::sceMc*` do PS2Recomp só 14 das
21 entradas do libmc listadas em `recomp/initial.toml`, entre elas `sceMcSync` (`0x2bf198`). As sete restantes
continuavam como código EE original:

| Função | Endereço | Corpo original |
| --- | --- | --- |
| `sceMcMkdir` | `0x2bec40` | chama `sceMcOpen` com `$a3 = 0x40` e, se retornar 0, grava `0xB` em `0x301178` (palavra de comando do libmc) |
| `sceMcDelete` | `0x2bf8a0` | RPC SIF (`FUN_002bf8a0_0x2bf8a0.cpp`, 0x2bf8a0–0x2bf9b8) |
| `sceMcFlush` | `0x2bf9b8` | RPC SIF |
| `sceMcSetFileInfo` | `0x2bfa70` | RPC SIF |
| `sceMcRename` | `0x2bfc38` | RPC SIF |
| `sceMcUnformat` | `0x2bfd90` | RPC SIF |
| `sceMcGetEntSpace` | `0x2bfe60` | RPC SIF |

O `sceMcSync` nativo só conhece os comandos registrados no estado do próprio `MemoryCard.cpp`
(`g_mcCommandPending`). Um `Delete`, `SetFileInfo` ou `Flush` feito pelo RPC original não marca esse estado, então o
`Sync` responde `-1` ("nenhum comando em execução"), e o jogo trata isso como falha. Isso explica o "Delete failed!"
e é a explicação mais provável para o save que parou em `icon.sys` — mas o save de 25/10/2026 foi gravado por uma
versão anterior do runtime e o trajeto exato daquele save **não** foi reconstruído.

O `sceMcMkdir` original funcionava (o `sceMcOpen` nativo trata a flag `0x40`), mas o `Sync` nativo informava o
comando `2` (Open) em vez do `0xB` que o libmc original gravaria.

### Como o PS2Recomp resolve

`tools/PS2Recomp/ps2xRuntime/src/lib/Kernel/Stubs/MemoryCard.cpp` não emula o cartão de 8 MB nem o sistema de
arquivos do MCMAN: cada `sceMc*` age direto numa pasta do Windows (`IoPaths::mcRoot`, `mc0/` para a porta 0 e
`mc1/` para a 1), com caminhos presos à raiz, e grava `(comando, resultado)` num estado único que o `sceMcSync`
devolve no modelo "termina na hora" (`1` = concluído, `-1` = nada pendente). Por isso todas as entradas do libmc
precisam passar por ele.

### Alteração

`src/host/guest_entries.cpp`, `registerDisneyNativeSaves`: registradas também `sceMcMkdir`, `sceMcDelete`,
`sceMcFlush`, `sceMcSetFileInfo`, `sceMcRename`, `sceMcUnformat` e `sceMcGetEntSpace`, pelo mesmo
`nativeMcSdk<>` das demais. Endereços conferidos com `recomp/initial.toml` e com o intervalo dos arquivos em
`src/generated-ghidra`. A serialização, os checksums e as telas do jogo continuam sendo o código original.

### Build

Pedido explicitamente nesta conversa e executado por `build\run-build-memcard-20261207.ps1` (`TMP`/`TEMP` em
`build\msbuild-temp`, MSBuild `-m:1 /nodeReuse:false`), log em `analysis\build-memcard-20261207.log` e códigos em
`analysis\build-memcard-20261207.exit`: `configure=0 entry-runner-build=0`. Só `guest_entries.cpp` foi recompilado;
`runtime\DisneySkateRuntime.exe` relinkado às 15:23:34 (92.507.136 bytes), 32 s de build.

### Primeira sessão com o runtime de 15:23 (07/12/2026): ainda falha

O jogador abriu a tela de saves, tentou apagar o "DAMAGED FILE!" e criar um save novo; as duas operações
falharam ("Delete failed!"). O `analysis/game-session.log` mostra que agora os comandos chegam ao `Sync` nativo:

- **Apagar:** quatro `sceMcDelete` (cmd 15) com resultados `-4`, `-5`, `-4`, `-6`. Um arquivo existente recusou a
  remoção (`-5`) e por isso a pasta ficou não vazia (`-6`). A pasta continua só com `icon.sys` (964 bytes, sem
  atributo somente leitura).
- **Criar:** `sceMcOpen` `-4` três vezes, um `Open` que devolveu o fd `1`, `Flush` `0`, `Close` `0` e mais um
  `Open` `-4`. Nenhum `Mkdir` (cmd 11) nem `Write` (cmd 6) aparece.
- Strings do ELF usadas para montar os caminhos: `/%s/%s` (`0x229780`), `%s/icon.sys` (`0x2298c8`), os ícones
  `DESA.ico`, `net.ico`, `cas.ico`, `parked.ico`, `replay.ico`, `/%s%s/%s%s` (`0x229a60`), `mc0:` (`0x22b248`) e
  `BASLUS-20607` (`0x230b38`).

Os caminhos pedidos não aparecem no log (o `MemoryCard.cpp` do PS2Recomp só registra `GetInfo`, `GetDir`, `Chdir`
e `Sync`). Para a próxima sessão, `nativeMcSdk` em `src/host/guest_entries.cpp` passou a imprimir uma linha
`[mc-req]` por requisição (caminho e flags para `Open`/`Mkdir`/`Delete`/`GetDir`/`Chdir`/`SetFileInfo`/`Rename`/
`GetEntSpace`, fd e tamanho para `Read`/`Write`/`Seek`/`Close`/`Flush`); a linha `[MC] Sync` seguinte traz o
resultado. Hipótese principal para o `-5`, **não** confirmada: o `remove` do Windows falha com o arquivo ainda
aberto por um `FILE*` sem `FILE_SHARE_DELETE`.

Build do traço `[mc-req]`, pedido nesta conversa: a primeira tentativa (`analysis\build-memcard2-20261207.*`)
compilou `guest_entries.cpp`, mas o link falhou com `LNK1104` ao abrir `runtime\DisneySkateRuntime.exe`, que segundos
depois já estava livre (bloqueio passageiro; nenhum processo do jogo aberto; um `vctip.exe` órfão foi encerrado antes).
A repetição (`analysis\build-memcard3-20261207.*`) fechou com `configure=0 entry-runner-build=0`, exe relinkado às
15:44:38 (92.510.208 bytes). `--atualizar-manifesto` e `--verificar` passaram: 7.568 arquivos, "pacote pronto para
jogar".

### Sessão com o traço `[mc-req]` (`scripts/Testar-Save.ps1`, 07/12/2026)

`analysis/save-test-mc.txt` deu os caminhos exatos:

- **Apagar** (rotina `0x23ed98`, wrapper `0x273618` que aceita `0` e `-4`): `Delete '/BASLUS-20607rpbnvzla/BASLUS-20607rpbnvzla'`
  `-4`, `'/BASLUS-20607rpbnvzla/icon.sys'` **`-5`**, `'/BASLUS-20607rpbnvzla/DESA.ico'` `-4`, `'/BASLUS-20607rpbnvzla'` `-6`.
- **Salvar:** `Open` do `icon.sys` com `flags=0x1` devolve o fd 1, `Flush` e `Close` dão `0`; em seguida
  `Open '/BASLUS-20607rpbnvzla/BASLUS-20607rpbnvzla' flags=0x202` (escrita + `O_CREAT`, constantes conferidas em
  `ps2xRuntime/include/runtime/ps2_memory.h`) devolve `-4`, ou seja, o `fopen(..., "wb")` de `MemoryCard.cpp` falhou.

Descartado, com medição:

- ACLs da pasta e do `icon.sys`: controle total para o usuário; o PowerShell (integridade média) cria e apaga um
  arquivo de teste na mesma pasta e abre o `icon.sys` com acesso `DELETE`.
- Acesso controlado a pastas do Defender desligado (`EnableControlledFolderAccess=0`); nenhum evento do Defender cita
  o runtime; só o Defender está instalado.
- O código da STL: um programa de prova compilado com o mesmo MSVC
  (`weakly_canonical` + `std::filesystem::remove` + `fopen "wb"`) funcionou numa cópia da pasta.
- As pastas `mc0` do repositório estão vazias (inclusive itens ocultos); a raiz em uso é a de `%LOCALAPPDATA%`.
- O build compila o `tools/PS2Recomp/ps2xRuntime/src/lib/Kernel/Stubs/MemoryCard.cpp` lido.

Logo a escrita falha só dentro do processo do jogo. Para a próxima sessão, `src/host/mc_diagnostics.cpp` (novo,
fora do PCH por causa de `<windows.h>`) imprime linhas `[mc-diag]` quando um `Delete` ou um `Open` de escrita falha:
atributos do alvo, `GetLastError` de uma abertura com `DELETE` (exclusão) ou de uma criação `CREATE_NEW` com
`FILE_FLAG_DELETE_ON_CLOSE` (escrita), e a lista de processos que seguram o arquivo pela Restart Manager. Nenhuma das
sondas altera arquivo.

Build pedido nesta conversa (`analysis\build-memcard4-20261207.*`): `configure=0 entry-runner-build=0`, compilou
`guest_entries.cpp` e `mc_diagnostics.cpp`, exe relinkado às 16:17:27 (92.515.328 bytes) em 35 s.
`--atualizar-manifesto` e `--verificar` passaram (7.568 arquivos).

### Causa encontrada: o runtime roda com integridade baixa (07/12/2026, 16:35)

A sessão com `[mc-diag]` mostrou `DELETE-access probe: FAILED err=5` (`ERROR_ACCESS_DENIED`) para o `icon.sys` e
para a pasta, e `RmStartSession failed` — dentro do processo do jogo, enquanto o mesmo acesso funciona do shell.
Medição dos tokens com um programa de prova (`OpenProcessToken`/`TokenIntegrityLevel`, fora do repositório):

- Shells do usuário, terminal do app e `explorer.exe`: integridade média (`0x2000`), token sem restrição.
- `DisneySkateRuntime.exe` aberto de um shell de integridade média: **integridade baixa (`0x1000`)** desde os
  primeiros segundos, sem nenhum thread personificando outro token.
- `icacls`: a raiz do repositório tem o rótulo **explícito** "Nível Obrigatório Baixo" `(OI)(CI)(NW)`, além de ACEs
  `HighSkyPC\CodexSandboxUsers` (RX), `S-1-4-407727506-132999102` (W,D,DC) e `Todos: (DENY)(DC)` — aplicados pelo sandbox
  do Codex. Tudo abaixo herda, inclusive `runtime\DisneySkateRuntime.exe` e o launcher. As pastas acima do repositório
  não têm o rótulo.

Um executável com rótulo baixo inicia como processo de integridade baixa, e o Windows impede esse processo de criar
ou apagar arquivos em `%LOCALAPPDATA%` (integridade média) — leitura continua permitida. Isso explica todo o padrão
observado (`fopen "wb"` → `-4`, `remove` → `-5`). O código do memory card não tem defeito; uma instalação fora desta
pasta não herda o rótulo. O save de 25/10/2026 provavelmente foi gravado antes do rótulo ser aplicado (**não**
verificado).

### Correção aplicada (escolha do responsável: rotular só a pasta de saves)

- Ambiente: `icacls "%LOCALAPPDATA%\HighSky\DisneysExtremeSkateAdventure\Saves" /setintegritylevel (OI)(CI)L /T`
  (5 itens processados). A pasta do projeto e as ACEs do Codex ficaram intactas. Prova: um executável copiado para
  `build\msbuild-temp` (herda o rótulo baixo) rodou com `IL=0x1000` e conseguiu `fopen "wb"`, `remove`,
  `create_directory` e remoção da pasta em `profile-1`, com arquivos de teste próprios.
- Código: `disneyMcReportIntegrity` em `src/host/mc_diagnostics.cpp`, chamado por `registerDisneyNativeSaves`, testa
  na abertura se o runtime está abaixo da integridade média e se consegue criar um arquivo `DELETE_ON_CLOSE` na raiz
  dos saves; se não conseguir, imprime `[native-save]` com o comando `icacls` acima. **Não** compilado ainda.
- O diagnóstico `[mc-diag]` e o traço `[mc-req]` continuam no runtime; avaliar remover ou reduzir agora que o save
  foi confirmado em jogo.

### Validação em jogo (07/12/2026, runtime de 16:17, `scripts/Testar-Save.ps1`)

Relato do jogador: fez um goal, salvou, fechou e reabriu o jogo; o progresso estava salvo (Andy's Room 1/18).
`analysis/save-test-mc.txt` da mesma sessão:

- Exclusão do save danificado `BASLUS-20607rpbnvzla`: `-4` (dados ausentes), `0` (`icon.sys`), `-4` (`DESA.ico`
  ausente), `0` (pasta). Nenhuma linha `[mc-diag]`.
- Save novo: `Mkdir` (cmd 11) `0` e `Write` (cmd 6) de 964, 46.648, 23.174 e 37.242 bytes.
- Ao salvar de novo, o jogo apaga os três arquivos e a pasta (`0` em todos) e recria.
- Pasta resultante: `BASLUS-20607wltwuona\` com `BASLUS-20607wltwuona` (60.416 bytes = 23.174 + 37.242), `DESA.ico`
  (46.648) e `icon.sys` (964), todos de 16:43:20.

Build do aviso de integridade, pedido nesta conversa: a primeira tentativa (`analysis\build-memcard5-20261207.*`)
compilou `guest_entries.cpp` e `mc_diagnostics.cpp`, mas o link deu `LNK1104` porque o jogo estava aberto; a repetição
com o jogo fechado (`analysis\build-memcard6-20261207.*`) fechou com `configure=0 entry-runner-build=0`, exe relinkado
às 16:55:28 (92.516.864 bytes). `--atualizar-manifesto` e `--verificar` passaram (7.568 arquivos).

O que **não** foi medido: partida longa com vários saves, o slot 2 (`profile-1_slot1`), e a saída real do aviso de
integridade baixa em jogo (compilado, ainda não visto no log; com a pasta de saves já rotulada ele deve imprimir
`save folder writable: yes`).

### O que **não** foi medido

- Salvar e apagar continuam falhando no jogo. `runtime_flow_test`, CTest, pacote e manifesto (`--atualizar-manifesto`/`--verificar`) não foram
  rodados neste build; o SHA-256 do runtime no manifesto ficou desatualizado.
- Se o jogo apaga a pasta inteira pela tela (arquivos e depois a pasta) com o `sceMcDelete` nativo, que devolve
  `-6` para pasta não vazia e `-4` para arquivo ausente, como o MCMAN.
- O `sceMcSetFileInfo` do PS2Recomp só confere se o arquivo existe; atributos e datas pedidos pelo jogo não são
  gravados no Windows.
- Salvar, sair e carregar uma partida do começo ao fim.

## Botões "Abrir" do launcher e relatos de qualidade 2x/3x e Pizza Planet (07/12/2026)

### Botões "Abrir" do launcher

Relato do jogador: os botões de **Pastas** (Dados do jogo, Saves, Logs), **Abrir guia de controles** e **Abrir página
da versão** não fazem nada.

Reprodução com o launcher 0.7.0 da raiz (`Disney's Extreme Skate Adventure.exe`), cliques enviados por
`PostMessage` à janela `HighSkyDisneySkateLauncher`:

- Os pills de Configurações (1x/2x) respondem, então o hit-test e o `onAction` funcionam.
- "Abrir" de Dados do jogo e de Saves deixou dois diálogos `#32770` do próprio launcher com "Não foi possível
  abrir:" e os caminhos `...\original\extracted` e `...\original\extracted\mc0`: o `ShellExecuteW(hwnd_, L"open",
  ...)` de `App::Impl::openPath` devolveu `<= 32`. Os diálogos ficaram atrás de outras janelas.
- "Abrir guia de controles" (`docs\controles.md` existe) não abriu nenhum processo novo.
- O mesmo `ShellExecuteW(NULL, "open", <original\extracted>)` chamado de um PowerShell devolveu `42` e abriu a pasta.
  A causa exata dentro do launcher **não** foi identificada; o código de erro não era registrado.

Correção em `src/launcher/app.cpp`, `App::Impl::openPath`: `ShellExecuteExW` com verbo padrão,
`SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI`; se falhar, registra `windowsErrorMessage` no `launcher.log` e tenta
`%WINDIR%\explorer.exe "<alvo>"` por `CreateProcessW` (abre pastas, URLs e arquivos pela associação). Só se os dois
falharem aparece o diálogo, agora com o erro do Windows e `MB_SETFOREGROUND`. O mesmo `openPath` é usado para
executar o instalador baixado.

Build pedido em 07/12/2026: `analysis/build-launcher-abrir-20261207.log` com `configure=0 build=0 tests=0`
(MSBuild serial, `DisneySkateLauncher` + `DisneyLauncherTests`), exe de 1.441.280 bytes às 15:38:43.

O que **não** foi medido: os cliques no launcher novo. Ao abri-lo com `Start-Process` a partir do agente, o Windows
mostrou "Abrir Arquivo - Aviso de Segurança" (o exe não tem `Zone.Identifier`); o aviso não foi aprovado pelo agente
e o teste ficou para o jogador. O código de erro original do `ShellExecuteW` continua desconhecido e só aparecerá no
`launcher.log` se o `ShellExecuteExW` também falhar.

#### Causa medida: integridade baixa herdada da pasta do repositório (sessão seguinte, 07/12/2026)

A raiz do repositório tem o rótulo explícito `Nível Obrigatório Baixo:(OI)(CI)(NW)` (sandbox do Codex), herdado
pelo `Disney's Extreme Skate Adventure.exe` (`(I)(NW)`). O Windows cria o processo com o menor nível entre o
usuário e o arquivo, então o launcher da raiz roda em `0x1000`.

Sondas com `ShellExecuteExW` (verbo padrão, `SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI`) a partir de uma cópia do
`powershell.exe` rotulada como baixa no scratchpad, comparadas com o `powershell.exe` normal:

| Alvo | Integridade baixa (`0x1000`) | Integridade média (`0x2000`) |
| --- | --- | --- |
| `%LOCALAPPDATA%\HighSky` | erro 5 (acesso negado) | abriu (janela do Explorer listada em `Shell.Application.Windows()`) |
| `<repo>\original\extracted` | erro 5 | abriu |
| URL de releases do GitHub | `TRUE` | não medido |
| `docs\controles.md` | `TRUE` | não medido |

Também com integridade baixa: o `explorer.exe` filho do recurso do WIP termina com `0xC0000142`
(`STATUS_DLL_INIT_FAILED`), mas o `CreateProcessW` devolve sucesso, então o launcher do WIP acusava "aberto" sem abrir
nada; `Shell.Application.Windows()` dá acesso negado (o atalho via shell da área de trabalho fica bloqueado) e
`Shell.Application.Open` não abre janela. Não existe recurso que funcione dentro do processo de integridade baixa.

Correção em `src/launcher/app.cpp`:

- `processIntegrityRid()` / `integrityName()`: lêem `TokenIntegrityLevel`; a abertura do launcher registra
  `Integridade do processo: <nível> (0x....)` e, abaixo de média, um aviso de que os botões de pasta serão
  bloqueados.
- `App::Impl::openPath`: o recurso ao `explorer.exe` saiu. Se o `ShellExecuteExW` falhar, registra `[ERRO]` com o erro
  e a integridade, copia o caminho para a área de transferência e mostra o erro; em integridade baixa a mensagem
  explica o rótulo da pasta.
- `copyToClipboard()`: extraído de `copyDiagnostics`, que agora avisa quando a cópia falha.

Build pedido: `build/run-build-launcher-botoes-20261207.ps1` →
`analysis/build-launcher-botoes-20261207.log` com `configure=0 launcher-build=0` (MSBuild serial,
`DisneySkateLauncher` + `DisneyLauncherTests`), exe de 1.444.352 bytes. `DisneyLauncherTests` foi compilado mas
**não** executado.

Cliques do jogador:

- Cópia do launcher no scratchpad, sem rótulo, com junções para `original`, `runtime`, `assets` e `docs` do repositório
  (modo portátil): log `Integridade do processo: média (0x2000)`. Pasta do jogo, Abrir de Dados do jogo, Saves e
  Logs, guia de controles, Pasta e Copiar diagnóstico em Logs, Verificar e página da versão em Atualizações:
  todos funcionaram, sem `[ERRO]` no log.
- Launcher da raiz: log `[AVISO] Integridade do processo: baixa (0x1000)` e, no botão de pasta clicado (o alvo registrado é a pasta do jogo),
  `[ERRO] ShellExecuteEx falhou ao abrir ...\original\extracted: Acesso negado. (integridade baixa)`; o caminho
  ficou na área de transferência. O jogador relatou ver "acesso negado".

O que **não** foi conferido: Jogar, Instalar, Desinstalar e a execução do instalador baixado (também passa por
`openPath`) não foram clicados nesta sessão; com integridade baixa, abrir pastas continua impossível dentro do
repositório enquanto a raiz mantiver o rótulo baixo.

### Qualidade de renderização 2x/3x (só leitura; nada alterado)

- O launcher grava `render_scale` em `analysis\launcher\config.ini` e passa `PS2X_GS_HW_SCALE`; o backend lê a
  variável em `native/original/graphics/gpu/gs_hw_backend.cpp:719` e cria render targets `pxW*scale × pxH*scale`
  (`:806`). A última sessão registrada (`analysis/game-session.log`) rodou com `scale 1.00`.
- Na apresentação o quadro de saída (`outW = w*scale`, `:2781`) volta à CPU por `glReadPixels` a cada vsync e é
  reenviado à janela (`src/host/pc_runtime.cpp`, `UpdateTexture`), porque o launcher fixa
  `PS2X_GS_DIRECT_PRESENT=0`. Em 2x são ~4,6 MB e em 3x ~10 MB por quadro.
- Não há sessão em 2x ou 3x em `analysis/`: se a imagem fica igual, quebrada ou só mais lenta não foi observado.

### Lentidão progressiva no Pizza Planet (só leitura; nada alterado)

Relato: no Pizza Planet o jogo fica cada vez mais travado conforme os brinquedos são ativados. O
`analysis/game-session.log` atual (~70 s) não chega a essa fase. Pontos do backend do GS que crescem com a
quantidade de texturas, candidatos **não** confirmados:

- `textures` (`unordered_map`) só é podado acima de 6.000 entradas e só remove as que ficaram 3.000 usos sem
  acesso (`evictOld`); `invalidateBlocks` percorre o mapa inteiro a cada transferência para a VRAM.
- `palettes` e `clutCache` limpam tudo de uma vez ao passar de 4.096 entradas.

Próximo passo: sessão no Pizza Planet com o diagnóstico de travamentos ligado, comparando `[hang-progress]`
(`logicEntry` por segundo) e `[hang-hot-time]` antes e depois de ativar os brinquedos.

## Mod de idiomas (07/12/2026)

Formato dos textos, evidência do Ghidra e formato das fontes em [docs/mod-traducao.md](mod-traducao.md).

- **Mod**: `mods/idiomas/` com `mod.json` (idiomas `pt-BR`, motor 8, e `fr`, motor 3), `textos/pt-BR.tsv` e
  `textos/fr.tsv` (158 textos de menu cada, gerados com ajuda de IA: pausa, opções, som, controles, modos, recordes,
  progresso, mensagens de memory card) e 11 receitas `fontes/<fnv64>.receita`, uma por fonte distinta dos pacotes
  `hubpanel`, `lionking`, `tarzan` e `toystory`. As receitas guardam só códigos, coordenadas, máscaras de 1 bit e
  índices de paleta; a ferramenta `ferramentas/idiomas.py glifos` as gera a partir da ISO do usuário.
- **Glifos**: o diacrítico vem de um glifo doador da própria fonte (til de `ñ`/`Ñ`, circunflexo de `ê`/`Ê`,
  cedilha de `ç`), por diferença entre o glifo acentuado e a letra base alinhada, ou pelos componentes do
  preenchimento claro; sem doador separável, o agudo é a crase espelhada (e vice-versa), o til é sintetizado com as
  cores do circunflexo e a cedilha usa a vírgula. Caractere sem doador vira "apelido" da letra base (títulos das
  fases, que só têm A–Z, e o til do `helper` de Lion King). `small` e `title` do HUB não tinham espaço no atlas e
  passam para 256×512; o carregador `FUN_0014e678` lê `w,h` do cabeçalho, aloca a VRAM pelo tamanho real e calcula
  `TH = log2(h)`.
- **Runtime**: `src/host/mod_idiomas.{h,cpp}`, ligado a `CMakeLists.legacy.txt`. As pontes `sceOpen`/`sceRead`/
  `sceClose` (`FUN_002c61f8`, `FUN_002c6838`, `FUN_002c6480`) reconhecem a leitura do `SKATE4.HED` e trocam offset e
  tamanho de `\pre\qb.pre` e dos `.pre` de fonte por uma área virtual que começa 3,5 GiB depois do início do WAD; a
  ponte `sceCdSearchFile` (`FUN_002cdc88`) guarda o LSN do `SKATE4.WAD` e a ponte `sceCdRead` (`FUN_002ce9e0`) atende
  essa área com os bytes reconstruídos. O `qb.pre` é refeito em memória: cada QB com string traduzida é reescrito
  com os saltos `0x2E` e `Random` recalculados e recomprimido em LZSS (com conferência por descompressão; sem ganho,
  vai sem compressão, caminho que `LoadPre` aceita). Na primeira leitura do `qb.pre`, depois de `FUN_0023c850` já ter
  escolhido o pacote, o runtime grava o idioma do motor em `0x300be0`, e os scripts passam a usar os layouts
  `if not English`.
- **Launcher**: `src/launcher/mods.{h,cpp}` lê `mods/idiomas/mod.json`; Configurações ganhou a linha **Idioma**
  (Inglês nativo + idiomas do mod), gravada como `language=` no `config.ini` e passada como `DISNEY_IDIOMA` com
  `DISNEY_MODS_DIR=<pasta do launcher>\mods`. Para caber a sexta opção, as linhas passaram de 66 para 62 px, o botão
  de desinstalar desceu para o rodapé e a altura mínima da janela subiu de 660 para 720. O teste de configuração
  cobre `language`. O instalador copia `mods/` e `Testar-Pacote-Distribuicao.ps1` aceita `.json/.tsv/.receita/.md/.py`
  dentro de `mods/<mod>/`.
- **Validação offline**: `idiomas.py conferir` (todos os 158 originais existem no `qb.pre`, só caracteres cp1252,
  mesmos `%s/%d/%i`) e `idiomas.py simular` (344 ocorrências trocadas em 26 scripts, saltos caindo em início de
  token, LZSS ida e volta) passaram para os dois idiomas. Todo caractere usado nas traduções existe, original ou por
  receita, em `dialog`, `helper`, `small` e `title` dos quatro temas. Prévias dos glifos conferidas visualmente.

- **Build de 07/12/2026 (pedido nesta conversa, worktree `mod-traducao-8de871`)**:
  - Launcher: `DisneySkateLauncher` e `DisneyLauncherTests` compilados sem erros nem avisos
    (`analysis/build-launcher-idiomas-20261207.*`, `configure=0 launcher-build=0`); `DisneyLauncherTests.exe`
    saiu com código 0 (o texto da saída fica truncado no primeiro acento quando redirecionado).
  - Runtime: o build completo depende do checkout principal (PS2Recomp, `src/generated-ghidra`, lotes AOT), então
    `mod_idiomas.cpp`, `platform_bridges.cpp` e `sdk_bridges.cpp` foram compilados com `cl /c` usando as includes,
    definições e o `cmake_pch.hxx` do `ps2EntryRunner` de `build/port` (`analysis/build-runtime-tus-idiomas-20261207.*`,
    `cl=0`). Restam só os avisos C4996 de `getenv`/`_wgetenv`, iguais aos que o código existente já tem.
  - Teste offline do C++: `tests/mod_idiomas_offline_test.cpp` (compila sozinho, inclui `mod_idiomas.cpp`) simula
    sceOpen/sceRead do HED, sceCdSearchFile do WAD e sceCdRead da área virtual com o padrão de `FUN_0026e460` (setores
    inteiros e a sobra) sobre uma RAM falsa. Para `pt-BR` e `fr`: 344 strings em 26 scripts, 5 entradas do HED
    redirecionadas (`qb.pre` com 975.392/975.432 bytes contra 974.728 do original; `hubpanel`, `lionking`, `tarzan`,
    `toystory`), 326 glifos/apelidos em 16 fontes, leitura fora da área virtual recusada e `0x300be0` = 8/3.
    `idiomas.py comparar` confirmou que os 188 scripts e os pixels, posições e bases de todos os glifos novos são
    idênticos à simulação em Python (`analysis/mod-offline-comparar-20261207.log`).
  - O LZSS nativo do jogo (`native/original/load/ps2_load_decompress.cpp`) usa o mesmo formato do codificador; o
    dicionário inicial de espaços não interfere porque o codificador nunca referencia posições anteriores ao início.

  - Runtime religado no checkout principal (pedido nesta conversa), com o checkout em *detached HEAD* no commit
    `7083999` e devolvido depois à branch `fix/launcher-botoes-abrir`: `analysis/build-idiomas-20261207.*` com
    `configure=0 flow-test-build=0 ctest=0 entry-runner-build=0`, CTest 4/4, `mod_idiomas.cpp` compilado no
    `ps2EntryRunner` e `runtime/DisneySkateRuntime.exe` com 92.576.256 bytes às 20:33:28. Cópia anterior em
    `build/DisneySkateRuntime-pre-idiomas-20261207.exe`.

  - Para testar pelo launcher da raiz, o checkout principal passou para a branch local `teste/idiomas-launcher`
    (`fix/launcher-botoes-abrir` + esta branch; único conflito no fim deste histórico, resolvido mantendo as duas
    seções). Build pedido nesta conversa, `analysis/build-teste-idiomas-20261207.*`: `launcher-configure=0
    launcher-build=0 launcher-tests=0 configure=0 flow-test-build=0 ctest=0 entry-runner-build=0
    atualizar-manifesto=0 verificar=0`; CTest 4/4; launcher 1.452.544 bytes (20:40:12), runtime 92.576.256 bytes
    (20:41:02). Launcher anterior em `build/Launcher-pre-teste-idiomas-20261207.exe`.

### O que **não** foi medido

- Nenhuma sessão de jogo com o mod ligado.
- Nenhuma sessão de jogo com o mod: não se sabe se o texto traduzido cabe nas caixas, se os glifos ficam alinhados
  na linha de base, nem o efeito da VRAM extra das duas fontes de 256×512.
- O idioma do motor gravado em `0x300be0` depende de `FUN_0023c850` rodar uma vez só (há um único chamador estático).
- `title` do HUB: til e agudo saíram pequenos; o `helper` tem til sintetizado. Revisar no jogo.
- Scripts das fases (`Levels\<fase>\*_scripts.qb`), metas, dicas e Create-A-Skater continuam em inglês.
- O pacote portátil (`Empacotar-Runtime.ps1`) não foi revisado para copiar `mods/`.

### Correções depois do primeiro teste em jogo (07/12/2026)

- **Menu principal sem tradução**: o menu principal (`strings.qb`: "Play Game", "Load Game", "Options", "Continue
  Career"...) e as mensagens de memory card (`MEMCARDMESSAGES.qb`) são strings `0x1C` ("string local"), e o mod só
  trocava `0x1B`. Runtime (`translateQb`) e ferramenta passaram a tratar os dois tokens. Confirmado por uma sessão
  automática (`DISNEY_DIAG_MENU_INPUT`, capturas `DISNEY_SESSION_FRAMES`/`DISNEY_CAPTURE_INTERVAL`) com uma cópia do
  save do jogador: com o build anterior, "Load successful", "Adventure Mode: 4/173 goals complete" e "ESCOLHER FASE"
  já traduzido, mas o menu principal em inglês.
- **Preferências e comparações**: `gamemenu.qb` grava o texto escolhido nas preferências
  (`set_preferences_from_ui ... string = "On"`) e `DIALOGBOX.qb` compara `if (<text> = "No")`. Traduzir esses textos
  faria o jogo gravar/comparar texto traduzido. `idiomas.py bloqueio` gera `textos/nao-traduzir.txt` (474 textos:
  valores de `ui_string`/`string`/`pref_string`/`default_string`, strings em linhas `if`/`elseif` e as listas de
  `gameoptions`/rede) e o runtime ignora qualquer tradução desses originais. 46 traduções antigas saíram do TSV.
- **Idioma do motor desligado** (`motor: 0` no `mod.json`): sem medição de efeito no save, o motor fica em English
  e os scripts mantêm o layout original.
- **Falas e metas**: os TSV passaram de 158 para 725 linhas por idioma: falas dos personagens
  (`GOAL_DESCRIPTIONS.qb`, 93), objetivos e HUD de metas (`strings.qb`/`disneygoals.qb`), mensagens e dicas
  (`GOAL_UTILITIES`, `GOAL_TIPS`, `GOAL_SCORE_SCRIPTS`, `GOAL_COMPETITION`, `GOAL_COMBO_SCRIPTS`, `SK4_SCRIPTS`),
  menu principal, Create-A-Skater e memory card. As novas entradas são restritas ao arquivo de origem (3ª coluna).
  `idiomas.py conferir` e `simular`: ok, 925 strings trocadas em 25 scripts, saltos e LZSS conferidos.
- **Pacotes das fases**: o runtime agora reconstrói qualquer `.pre` com QB próprio que tenha string traduzida (não só
  o `qb.pre`), lendo antes só os cabeçalhos (`preHasQb`). Hoje nenhuma tradução cai nos QB das fases.
- **Diagnóstico**: `DISNEY_DIAG_INPUT="frame:botões,..."` (`src/host/pc_pad.cpp`) programa a entrada de uma sessão sem
  jogador, para testar salvar/carregar. Desligado por padrão.

Build pedido depois (07/12/2026, branch local `teste/idiomas-launcher` no checkout principal, `analysis/build-teste-idiomas-20261207.*`):
`launcher-configure=0 launcher-build=0 launcher-tests=0 configure=0 flow-test-build=0 ctest=0 entry-runner-build=0
atualizar-manifesto=0 verificar=0`, com `pc_pad.cpp` e `mod_idiomas.cpp` recompilados, CTest 4/4 e runtime de
92.584.448 bytes (21:25:20). O teste offline novo (`analysis/mod-offline-test-20261207c.log`) trocou 925 strings em 25
scripts nos dois idiomas, com o `qb.pre` idêntico à simulação e o idioma do motor intocado (0).

Sessão automática com uma cópia do save do jogador (`build/sessao-idiomas.ps1`, capturas fora do repositório): menu
principal "Jogar / Carregar Jogo / Salvar Jogo / Skate Livre / 2 Jogadores / Opções" (com `ç` e `õ` compostos), tela
de atributos "Velocidade / Giro / Manobra / Equilíbrio", ajuda "ESCOLHER / ACEITAR", "Carregando..." e
"Verificando..." do memory card em português; o save carregou e a fase abriu.

O que **não** foi medido: gravar um save com o mod. A tentativa automática com `DISNEY_DIAG_INPUT` entrou em
"Salvar Jogo", mas o cursor estava em "Create new" e a sequência caiu no teclado de nome; na segunda, o tempo de boot
mudou e a sequência entrou na fase. O arquivo de save da cópia ficou idêntico ao original nas duas. Continuam em
inglês: cabeçalhos "SAVE GAME"/"Create new", a ajuda "SELECT / BACK / ACCEPT" da escolha de fase, nomes de fases e de
personagens, opções de partida e de rede (bloqueadas) e os nomes de gaps das fases.

## Kick assíncrono de VIF1/GIF (08/12/2026, branch `perf/vif1-kick-travadas`, compilado, CTest 4/4, smoke sem ganho mensurável)

Pedido: atacar juntos os itens 3 a 7 das pendências (câmera lenta, ganhos já escritos, travadas com aceleração, FPS
fora de `ToyStory_Bedroom`, carregamento), suspeitos de ter causa comum.

### O que a leitura do código mostrou antes de editar

- O `sw` em `CHCR1`/`CHCR2` cai em `PS2Memory::writeIORegister` (`native/original/graphics/native_memory.cpp`), que
  percorre a cadeia de tags, copia os dados para `chainData` e chama `processPendingTransfers()` na mesma gravação:
  `processVIF1Data` → callback `MSCAL`/`MSCNT` (`src/host/pc_runtime.cpp`) → `m_vu1.execute` → XGKICK → árbitro do GIF → GS.
  Logo depois, `PS2Runtime::Store32` chama `drainCompletedDmacHandlers`, então o handler de DMAC que rearma o próximo
  pacote (bloco `0x15a4c0`, flag própria em `0x36002610`/`0x36002614`) também entra na fila antes de o EE seguir.
- A leitura de `CHCR` sempre devolve o bit `0x100` limpo (`readIORegister`), e `VIF1_STAT` vem de `m_ioRegisters`:
  no port a barreira `0x2dab08` nunca espera, porque tudo já terminou dentro do `sw`.
- O código que roda o jogo é local: `pc_scheduler.cpp` substitui `EeScheduler.cpp`, `pc_runtime.cpp` substitui
  `ps2_runtime.cpp` e `native_memory.cpp` substitui `ps2_memory.cpp` (`CMakeLists.legacy.txt`,
  `CMakeLists.original-aot.txt`). O header `ps2_memory.h` vem de `tools/PS2Recomp` (fora do repositório, via
  `vendor/PS2Recomp-port.patch`) e tem todos os membros públicos; por isso a mudança não mexe em header do PS2Recomp.
- O caso `EeEventType::Dmac` de `EeScheduler::processEvent` existia e não fazia nada.
- O vblank (`processDueDeadlines`, `pc_scheduler.cpp`) só dispara quando o prazo em ciclos do EE **e** o prazo do host
  passaram (fora o modo `disneyNativeVblank`). Um kick síncrono gasta tempo de parede dentro de um único `sw`, com
  poucos ciclos contabilizados, e por isso também segura a entrega do vblank. Com o kick assíncrono os ciclos do EE
  continuam andando durante a cadeia. Isso é leitura de código; não há medição ligando esse ponto à aceleração do item 5.

### O que foi escrito

- `native/original/graphics/async_gfx.{h,cpp}` (novos): uma thread de trabalho com fila FIFO. `submit(work, complete)`:
  `work` roda na thread de trabalho e `complete` roda depois, na thread do EE, dentro de `barrier()` (espera a fila
  esvaziar) ou `poll()` (só o que já terminou), na ordem do submit. `DISNEY_ASYNC_GFX=1` liga; sem a variável, nada muda.
- `native_memory.cpp`:
  - `submitAsyncChannelKick`: no `sw` com STR em VIF1, ou em GIF com árbitro, atualiza `GIF_STAT.FQC`, copia para
    `chainData` também as transferências em modo normal (a thread de trabalho não lê RAM que o EE continua escrevendo)
    e entrega GIF PATH3 → VIF1 → `drain` do árbitro, o mesmo trabalho de `processPendingTransfers()`. A conclusão faz o
    que o fim de `processPendingTransfers()` e do caminho de STR faziam: bit em `D_STAT`, causa de IRQ, `TAG` limpo,
    `QWC = 0`, e, para tag com IRQ e TIE, `TAG` de volta e `raiseDmacInterrupt`. `m_dmaChainParked` continua sendo
    atualizado no próprio `sw`. VIF0 e o GIF por callback continuam síncronos.
  - A thread de trabalho nunca toca `m_ioRegisters`. O EE chama `barrier()` antes de: ler qualquer registrador em
    `0x10003000–0x1000A0FF`, `0x1000E000–0x1000E0FF` ou `0x1000F520` (inclui `CHCR1`, `CHCR2`, `VIF1_STAT`, `GIF_STAT`
    e `D_STAT`, o que a barreira `0x2dab08` relê); escrever em registradores/FIFOs de GIF e VIF, no canal do VIF0, em
    `D_CTRL` e `D_ENABLEW`; acessar a memória do VU1; acessar registradores privilegiados do GS, exceto escrita em `IMR`;
    entrar em `processPendingTransfers()` e nos caminhos nativos de GIF que processam o GS na thread do EE. Escrita nos
    canais do VIF1/GIF e no resto do bloco `D_*` só chama `poll()`: o kick de GIF logo depois do de VIF1 no bloco
    `0x15a4c0` entra na fila atrás dele, sem esperar.
  - `IMR` fica fora porque o bloco `0x15a4c0` mascara o GS (`imr ← 0xff00`) antes dos kicks e restaura `0xfe00` depois
    deles; esperar ali anularia a sobreposição.
  - `~PS2Memory` e `initialize` chamam `async_gfx::shutdown()` antes de liberar a memória.
- `pc_runtime.cpp`: na thread de trabalho os callbacks `MSCAL`/`MSCNT` usam o `FBRST` fotografado no `Store32` do kick
  (`0x10009000`) e devolvem os bits D/T de `VPU_STAT` por `publishVuStopBits`; `drainCompletedDmacHandlers` os aplica no
  contexto corrente do EE. O notificador posta `EeEventType::Dmac` a cada job terminado.
- `pc_scheduler.cpp`: o caso `Dmac` chama `async_gfx::poll()` e `drainCompletedDmacHandlers`, então o handler de DMAC
  roda num checkpoint do EE, também quando o executor estava parado em `waitForEvent`.
- `CMakeLists.original-aot.txt`: `async_gfx.cpp` junto de `native_memory.cpp`.

### Item 4 relido

`unpackSequential` e a chamada do VIF1 em `tools/PS2Recomp/ps2xRuntime/src/lib/ps2_vif1_interpreter.cpp`: com
`CL >= WL` são consumidos `NUM` vetores de origem; o salto de `CL - WL` destinos depois de cada `WL` escritas, o
contador de ciclo reiniciado a cada `UNPACK`, a soma de `ROW` só em V4 com `STMOD 1` e a volta no tamanho da memória
do VU estão coerentes com o caminho genérico. Nenhum defeito encontrado por leitura; continua sem compilação.

### O que **não** foi medido

- Nenhuma compilação, teste ou sessão: as edições foram conferidas só por leitura (includes, símbolos públicos de
  `PS2Memory`, `EeScheduler::postEvent`, `drainCompletedDmacHandlers` público em `native/original/vu/include/ps2_runtime.h`).
- Quanto a sobreposição rende depende de quanto código do jogo roda entre o kick e a próxima leitura de registrador
  gráfico; não há número. Se o jogo ler `D_STAT`/`CHCR` logo depois de cada kick, o ganho é perto de zero.
- Exceção dentro da cadeia: antes virava `EXCEPTION_ADDRESS_ERROR_STORE` no `Store32`; no modo assíncrono é registrada
  como `[async-gfx] job failed` e a conclusão acontece mesmo assim.
- Só a thread que faz os submits (o executor do EE) espera e aplica conclusões. O diagnóstico `[hang-queue]`
  (`src/host/hang_diagnostics.h`) lê `D_STAT` e `VIF1_STAT` de outra thread; para ela `barrier()`/`poll()` não fazem
  nada e a leitura sai como está. Os stubs `sceGs*`/`sceGifPk*`/`sceVif1Pk*` de `Stubs/GS.cpp`, que escrevem direto
  no GS, não têm nenhuma referência em `src/generated-ghidra` nem em `build/guest-batches`.
- `shutdown()` descarta os jobs ainda na fila e espera o job em curso por até 2 s; depois disso a thread é solta com
  `[async-gfx] worker still busy at shutdown; detaching`, para um job preso no GS não travar o fechamento.
- Os diagnósticos de VU (`captureVuBefore`, `[native-vu-job]`) passam a rodar na thread de trabalho; `diagnoseLastVu`
  lê o estado do VU1 a partir do EE sem trava, como antes, só sob `DISNEY_HANG_DIAGNOSTICS`.
- Itens 5, 6 e 7 continuam dependendo de sessão: travadas e aceleração (Pizza Planet), FPS no HUB e nas demais fases
  e tempo de entrada em fase. O carregamento (CD e LZSS) não passa pelo kick e não deve mudar com esta edição.

### Build pedido e bloqueado (08/12/2026)

O usuário pediu para continuar até o jogo parar de travar e cair de FPS. O roteiro `build/run-build-asyncgfx-20261208.ps1`
(configure, `runtime_flow_test`, CTest e `ps2EntryRunner`, MSBuild serial, log em `analysis/build-asyncgfx-20261208.log`)
foi escrito, mas a execução foi negada pela política de permissões do ambiente, que leu a regra 6 do `AGENTS.md`
(build só com pedido explícito). Nada foi compilado. O runtime de 07/12 (92.584.448 bytes, 21:50) foi copiado para
`build/baseline-20261207/` para o A/B.

Roteiro de medição pronto (pasta `build/`, fora do Git):

- `build/smoke-asyncgfx-off-20261208.ps1` e `build/smoke-asyncgfx-on-20261208.ps1`: 4.000 quadros sem controle, no
  mesmo ambiente de `smoke-async-after*` (`DISNEY_RENDERER=gpu`, `DISNEY_NATIVE_VBLANK=1`, escala 1), mudando só
  `DISNEY_ASYNC_GFX`. Saída em `analysis/smoke-asyncgfx-{off,on}-20261208/`.
- `build/resumir-smoke-20261208.py`: média dos quadros 2700–4000. Nas três sessões de referência de 07/12 ele
  devolve 48,0 / 48,1 / 48,2 flips/s, `gpu_wait_pct` 14,7–16,3, `vif1_pct` 13,7 e worker de vídeo 57,7–60,5%, os
  mesmos números da tabela de `Flush`/`Sync` sem espera.

### Build e A/B executados (08/12/2026, pedido do usuário)

Build pelo roteiro acima: `analysis/build-asyncgfx-20261208.exit` = `configure=0 flow-test-build=0 ctest=0
entry-runner-build=0`. O log mostra `pc_runtime.cpp`, `pc_scheduler.cpp`, `native_memory.cpp` e `async_gfx.cpp`
compilados, sem `error`/`warning C`. CTest: 4 de 4 testes passaram. Runtime novo: 92.601.344 bytes, 06:42:59.

Smokes de 4.000 quadros, sem controle, mesmo ambiente; amostras em regime (quadros 3300–4000, depois do carregamento):

| Sessão | Hora | flip_fps (3300–4000) | game_fps | vif1_pct | worker_busy_pct |
| --- | --- | --- | --- | --- | --- |
| `smoke-asyncgfx-off` (logo após o build) | 06:44 | 41,2–52,2 | 45,5–54,8 | 10–13 | 55–64 |
| `smoke-asyncgfx-on` (logo após o build) | 06:45 | 36,6–40,7 | 38,6–46,4 | 11–12 | 53–57 |
| `smoke-baseline` (runtime de 07/12) | 06:47 | 59,0–59,7 | 59,9–60,1 | 14–16 | 72–81 |
| `smoke-asyncgfx-off2` | 06:49 | 59,6–60,2 | 59,7–60,1 | 14–15 | 73–77 |
| `smoke-baseline2` (runtime de 07/12) | 06:50 | 59,7–60,0 | 60,0–60,3 | 14–15 | 69–71 |
| `smoke-asyncgfx-on2` | 06:51 | 59,0–59,9 | 59,9–60,1 | 15–17 | 70–75 |

- As duas primeiras sessões rodaram logo depois do build e ficaram 15–20 flips/s abaixo das demais, inclusive
  sem a flag; a repetição sem a flag (`off2`) bate com o runtime antigo. A queda foi atribuída à máquina ainda
  ocupada, não ao código. A primeira sessão do runtime antigo falhou com `0xC0000135` (DLLs ausentes na cópia) e
  foi repetida depois de copiar as DLLs de `runtime/`.
- O resumidor `resumir-smoke-20261208.py` dá ~32 flips/s nessas sessões porque a janela 2700–4000 inclui as
  amostras de carregamento (2700 e 3000); os 48 das sessões de 07/12 têm a mesma diluição.
- Em regime as três variantes batem no teto de 60 do vsync: este smoke (fase sem controle, sem carga) **não**
  consegue mostrar ganho do kick assíncrono. Ele mostra só que, ligado, o caminho roda 4.000 quadros sem erro
  `[async-gfx]` e sem queda; e que, desligado, não custa nada medível.
- **Não medido:** quanto tempo as barreiras esperaram por kick (não há contador), piscadas/partes faltando na
  imagem (ninguém olhou a janela), HUB, Pizza Planet e travadas em jogo controlado. Próximo passo: sessão humana
  no HUB/Pizza Planet com `DISNEY_HANG_DIAGNOSTICS=1`, com e sem `DISNEY_ASYNC_GFX=1`, e um contador de espera
  na barreira se a diferença não aparecer.

### Caminho assíncrono retirado (08/12/2026)

Sem ganho mensurável e só ativo por variável de ambiente, o kick assíncrono foi removido por pedido do usuário
(correções entram ligadas por padrão, sem flag de teste): `async_gfx.cpp`/`async_gfx.h` apagados e
`native_memory.cpp`, `pc_runtime.cpp`, `pc_scheduler.cpp` e `CMakeLists.original-aot.txt` voltaram ao `HEAD`. O
desenho e as medições acima ficam como registro.

## Cache de texturas do GS: varredura por upload e redecodificação (08/12/2026, branch `fix/gs-cache-texturas`)

### Causa, pela leitura de `native/original/graphics/gpu/gs_hw_backend.cpp`

- `BeginTransfer` (cada upload para a VRAM, na thread de vídeo) chamava `invalidateBlocks`, que percorria o
  `unordered_map` `textures` inteiro. O mapa só é podado acima de 6.000 entradas (`evictOld` volta a ~3.000), então o
  custo por upload cresce com o número de texturas distintas vistas na fase e cai de uma vez na poda: lentidão
  progressiva conforme a fase mostra mais objetos (Pizza Planet a cada brinquedo) e alívio súbito depois, o mesmo
  desenho das travadas seguidas de aceleração. Multiplicado pelos uploads de cada quadro (o jogo reenvia texturas para
  a VRAM de 4 MB a cada quadro), são milhões de nós visitados por quadro com o mapa cheio.
- Toda textura atingida por um upload era decodificada de novo (swizzle + TEXA na CPU) e reenviada com
  `glTexImage2D` no próximo uso, mesmo quando o jogo reenviava os mesmos bytes ao mesmo endereço.
- `paletteFor` apagava as 4.097 paletas de uma vez ao lotar o cache (CLUT animada cria uma chave por quadro).
- `uploadedSinceDraw` lia o `uploadLog` inteiro (até 4.096 registros) por draw que procura alvo de reinterpretação.

### Correção

- Índice por página de 8 KB (32 blocos, 512 páginas + um balde para faixas que passam do fim da VRAM): só texturas
  válidas ficam nos baldes; `invalidateBlocks` visita apenas as páginas do upload, com o mesmo teste de sobreposição
  de antes. `evictOld` e `Reset` mantêm os baldes coerentes.
- Hash de 64 bits dos blocos que a decodificação lê (faixa de invalidação alargada à largura da textura, sem hash se
  passar do fim da VRAM). Textura invalidada cujo hash não mudou volta a ser válida sem decodificar nem enviar ao GL;
  a decodificação é função só desses bytes e da chave (TBP0, TBW, PSM, tamanho, TEXA, CLUT), então o resultado é o
  mesmo que a redecodificação daria.
- Paletas: cache cheio reaproveita a textura GL da paleta mais antiga (`glTexSubImage2D`) em vez de apagar todas.
- `uploadedSinceDraw` anda do upload mais novo para trás e para no último draw do alvo (o log está em ordem de seq).

### Build

`analysis/build-gscache-20261208.exit` = `configure=0 flow-test-build=0 ctest=0 entry-runner-build=0`; `gs_hw_backend.cpp`
recompilado sem `error`/`warning C`; CTest 4 de 4; runtime 92.589.056 bytes, 07:06:51 (sem o kick assíncrono).

### O que **não** foi medido

Nenhuma sessão de jogo: ganho no HUB e no Pizza Planet, travadas e conferência visual ficam para quando o usuário
jogar. Risco conhecido: colisão de hash de 64 bits manteria uma textura antiga (probabilidade desprezível).

## Runtime aberto direto sem som (08/12/2026, branch `fix/gs-cache-texturas`)

- Causa, pela leitura do código: `native/original/audio/native_audio.cpp:75` abre `assets/native/audio/catalog.tsv`
  relativo ao diretório de trabalho, e o catálogo lista os `.wav` também por caminho relativo. O launcher sempre inicia
  o runtime com o diretório de trabalho na raiz do pacote (`src/launcher/app.cpp`, `CreateProcessW` com
  `layout_.dataRoot`); aberto com duplo clique em `runtime\DisneySkateRuntime.exe` ou de um terminal em outra pasta,
  o catálogo não era encontrado e o jogo rodava mudo.
- Correção em `src/host/main.cpp` (`applyLauncherDefaults`): quando o diretório atual não tem o catálogo, o runtime
  sobe até cinco níveis a partir do próprio executável, muda para a primeira pasta que o tem e, só nesse caso, troca o
  argumento do ELF pelo caminho absoluto (resolvido contra o diretório inicial). Também aplica os padrões do launcher
  que estiverem ausentes: `PS2X_GS_DIRECT_PRESENT=0` e `DISNEY_MODS_DIR=<raiz>\mods`. Pelo launcher nada muda: o
  diretório já tem o catálogo e as variáveis já vêm definidas.
- Primeira versão (build `analysis/build-som-runtime-20261208.exit` tudo em 0, CTest 4/4, 07:24:01) não lia o
  idioma do launcher. Pedido do usuário: o runtime aberto direto tem de se comportar exatamente como pelo launcher.
- Segunda versão (`applyLauncherSettings` em `src/host/main.cpp`): o runtime refaz o `applyGameEnvironment` do
  launcher a partir do mesmo `config.ini` e do mesmo layout de `src/launcher/layout.cpp` (`DISNEY_DATA_ROOT`,
  pacote portátil com `analysis\launcher\config.ini`, ou cópia instalada em `%LOCALAPPDATA%\HighSky\DisneySkate`):
  `DISNEY_RENDERER`, `DISNEY_NATIVE_VBLANK`, `PS2X_GS_HW_SCALE`, `PS2X_GS_DIRECT_PRESENT=0`, `DISNEY_MODS_DIR` (pasta
  acima de `runtime\`), `DISNEY_IDIOMA`, `DISNEY_SAVE_ROOT` (só caminho ASCII, como o launcher) e, com
  `hang_diagnostics=1`, `DISNEY_HANG_DIAGNOSTICS`/`DISNEY_HANG_OUTPUT` em `<logs>\hang-reports`. Variável já definida
  por quem abriu o runtime prevalece (os scripts de smoke continuam escolhendo seus valores). Na cópia instalada, sem
  catálogo acima do executável, o diretório vai para `%LOCALAPPDATA%\HighSky\DisneySkate`.
- Diferença que resta: o launcher grava a saída em `game-session.log` e esconde o console; aberto direto, a saída vai
  para o console. O jogo em si recebe o mesmo ambiente.
- Build: `analysis/build-runtime-launcher-20261208.exit` com tudo em 0, `main.cpp` recompilado sem erro, CTest 4 de 4,
  runtime 92.604.928 bytes às 07:33:34 (inclui a correção do cache de texturas). Não jogado.
- Verificação sem jogador (08/12/2026, runtime de 07:33:34): aberto como duplo clique (diretório `runtime\`, sem
  argumento, só `DISNEY_SESSION_FRAMES`), o runtime registra `[startup] working directory moved to the package root`,
  `[startup] launcher settings loaded from config.ini` e `[mod-idiomas] idioma pt-BR`; o catálogo carrega (1.285
  recursos) e em 70 s toca `music/woody` (`naoZero=974255`, pico 0,4375). Um medidor das sessões de áudio do Windows
  (Core Audio, `IAudioMeterInformation`, ferramenta temporária fora do repositório) viu a sessão do runtime no
  dispositivo padrão "Alto-falantes (AudioBox USB 96)", volume 1,00, sem mudo, pico 0,28 aos 15 s (vídeo de abertura)
  e 0,25 aos 60 s (música do título). Saídas em `analysis/som-duploclique-20261208/`.

### Câmera travando com tremida no personagem (08/12/2026, só leitura; nada alterado)

Relato: depois do cache de texturas e da abertura direta com o ambiente do launcher, o lag melhorou muito, mas a
câmera às vezes trava e o personagem treme. Sem sessão nem log desta partida.

- Descartado por leitura: o cache de texturas e o de paletas. `textureFor`, `indexTextureFor` e `paletteFor` rodam
  dentro de `draw()`, no momento em que o desenho vai para o GL, então reaproveitar a textura GL da paleta mais antiga
  não altera desenho já enviado (o GL executa na ordem). A revalidação por hash só reaproveita textura cujos bytes
  lidos pela decodificação são idênticos.
- Descartado: controle. `src/host/pc_pad.cpp:202-209` aplica zona morta 0,18 nos dois analógicos; isso mexe na
  direção, não trava a câmera.
- Mudança que de fato alterou a entrega de quadros para quem abria o runtime direto: `applyLauncherSettings`
  (`src/host/main.cpp`) passou a fixar `PS2X_GS_DIRECT_PRESENT=0`, como o launcher. Antes, aberto direto, valia o
  padrão de `gs_gl.cpp:60` (apresentação compartida ligada); agora cada quadro volta à RAM por `glReadPixels` e é
  reenviado à janela uma vez por vsync do host, o que pode repetir ou pular quadros.
- Causa antiga que combina com o sintoma: o jogo avança a lógica por vblanks contados (`vblank` 55/s contra
  `logicEntry` ~32/s no log de 06/12); com o lag menor a lógica oscila entre 1 e 2 vblanks por quadro, e a
  reancoragem do vblank (`processDueDeadlines`) e o polling de 4 ms (`kVBlankDuration`) deixam o intervalo irregular.
- O que **não** foi medido: nenhuma das duas hipóteses. Teste que separa a primeira: abrir com
  `PS2X_GS_DIRECT_PRESENT=1` e ver se a tremida some.

### Resultado do teste e correções (08/12/2026)

Relato do jogador com `PS2X_GS_DIRECT_PRESENT=1`: o jogo ficou bem mais liso, sem travamentos e sem problema novo
(nada de tela preta, piscadas ou lentidão); a tremida de câmera e personagem continuou. Conclusões e edições:

- **Apresentação direta ligada por padrão.** `src/launcher/app.cpp` (`applyGameEnvironment`) e `src/host/main.cpp`
  (`applyLauncherSettings`) passam `PS2X_GS_DIRECT_PRESENT=1`; `tests/launcher_probe.cpp` passa a exigir `1`. O
  quadro sai como textura compartilhada entre o contexto do GS e o da janela (`gs_gl.cpp`), sem `glReadPixels` e
  reenvio a cada vsync (em 2x são ~4,6 MB e em 3x ~10 MB por quadro). O histórico não registra por que o launcher fixava
  `0` desde o assistente de instalação (`53c45da`); risco conhecido: placa/driver sem contexto GL compartilhado não foi
  testado. Scripts de medição que fixam `0` (`scripts/Testar-Save.ps1`, `scripts/Medir-Desempenho-Nativo-Offline.ps1`)
  não mudaram, para manter a comparação com as medições antigas.
- **Zona morta dos analógicos contínua** (`src/host/pc_pad.cpp`, `PSPadBackend::readState`). Antes cada eixo era
  cortado sozinho em 0,18 e, passado o corte, o valor bruto ia ao jogo: o byte saltava de 128 para 151 (ou 105) na
  borda. Com o analógico perto do limite, ou na diagonal (um eixo cruza o corte e o outro não), a direção ligava e
  desligava entre leituras, o skater virava aos trancos e a câmera, que o segue, tremia junto. Agora a zona morta é
  radial (módulo do vetor < 0,18 = centro) e o restante é reescalado para começar do zero: `(m − 0,18)/(1 − 0,18)`,
  saturado em 1, arredondado com `lround` e limitado a 1..255. Teclado e botões não mudaram.
- Build (pedido do usuário, roteiro `build/run-build-pad-present-20261208.ps1`): `analysis/build-pad-present-20261208.exit` =
  `configure=0 flow-test-build=0 ctest=0 entry-runner-build=0 launcher-configure=0 launcher-build=0 launcher-tests=0`;
  `pc_pad.cpp`, `main.cpp` e `app.cpp` recompilados sem `error C`/`warning C`; CTest 4 de 4; `DisneyLauncherTests`
  passou; runtime 92.604.928 bytes às 07:54:42. `DisneyLauncherProbe` (`EXCLUDE_FROM_ALL`) não foi compilado nem rodado.
- O que **não** foi medido: nenhuma sessão com as duas edições; não há prova de que a zona morta seja a causa da
  tremida. Se a tremida continuar com o controle parado (sem tocar no analógico), a causa não é o controle e o
  próximo alvo é a cadência do vblank (seção anterior).

### Vídeo da tremida e campo entrelaçado (08/12/2026)

Com o build das 07:54 (zona morta nova e apresentação direta) o jogador relatou a tremida igual e mandou um vídeo de
celular (`WhatsApp Video 2026-12-08 at 08.08.31.mp4`, 1024×576 em retrato, 30 fps, 11 s; fora do repositório): Buzz
em Toy Story, a câmera treme quando ele começa a andar, nos últimos ~3 s.

- O vídeo a 30 fps não resolve a tremida quadro a quadro (correlação de fase entre quadros: deslocamentos abaixo de
  ~1,5 px); o que aparece são quadros com contornos duplicados (cartaz "SALOON"), sinal de duas imagens diferentes na
  mesma exposição do celular, ou seja, a imagem alternando a 60 Hz. Por isso a zona morta não era a causa.
- Logs existentes em `analysis/` (`[gs-hw-present]`, `[gs-hw-field]`) mostram a gameplay com `pmode=66` (só o circuito
  2), `smode2=3` (entrelaçado, FFMD=frame) e `DISPFB2` alternando entre os buffers `fbp=0` e `fbp=0x50`, cada um com
  240 linhas, mostrados ampliados 2× (`magnify=2`). Os dois buffers terminam em alturas diferentes: `curRows=240` no
  `0x0` e `239` no `0x50`. O jogo faz renderização por campo: cada buffer é um campo, e o campo das linhas de baixo é
  desenhado meia linha acima. O port mostrava os dois campos nas mesmas linhas, então a imagem subia e descia uma
  linha de saída a cada troca de campo; com o jogo abaixo de 60 quadros e a cena em movimento, a alternância fica
  irregular e aparece como câmera tremendo.
- Correção em `native/original/graphics/gpu/gs_hw_backend.cpp`: `RenderTarget` ganhou `frameMaxY` (borda inferior
  desenhada desde o último present, sem arredondar, limitada ao scissor) e `lowerField`. No `Present`, em modo de
  campo, se a borda mais funda do buffer cai em meia linha (fração entre 0,25 e 0,75) e foi ela que definiu `frameHi`,
  o buffer é o campo de baixo; o shader de apresentação (`uFieldShift`) o desloca uma linha de saída para baixo
  (`lround(scale)` pixels). A paridade fica guardada no buffer enquanto o jogo o repete; uma cópia para o buffer não
  muda a leitura. Fora do modo de campo nada muda; se a borda cair em linha inteira nos dois buffers, também não.
- Build (pedido do usuário, `build/run-build-campo-20261208.ps1`): `analysis/build-campo-20261208.exit` =
  `configure=0 flow-test-build=0 ctest=0 entry-runner-build=0`; `gs_hw_backend.cpp` recompilado sem `error C`/`warning C`;
  CTest 4 de 4; runtime 92.604.928 bytes às 08:17:03. O shader só é compilado pelo driver ao abrir o jogo.
- O que **não** foi medido: nada foi jogado. A fração 0,5 da borda do `0x50` é dedução do `curRows=239`
  contra `240` (o log grava a borda já truncada); se a borda for 239,0, a correção não atua e a tremida fica igual.
  A direção (descer o campo desenhado meia linha acima) vem da geometria; se a tremida piorar, a direção está trocada.

## Qualidade 2x/3x embaralhava a imagem (08/12/2026, branch `fix/gs-cache-texturas`)

Relato de 07/12/2026: 2x/3x "sem efeito". Investigação por leitura (nenhuma sessão em 2x/3x existe em `analysis/`;
as três últimas de `analysis/som-duploclique-20261208/` registram `scale 1.00`).

### Causa

- O caminho da escala até o GS está coerente: o launcher grava `render_scale` e passa `PS2X_GS_HW_SCALE`
  (`src/launcher/app.cpp`, `applyGameEnvironment`; `src/host/main.cpp`, `applyLauncherSettings`), e no backend
  render targets, depth, scissor, viewport, shuffle, apresentação e deslocamento de campo multiplicam pela escala.
- O defeito está na cópia do quadro final para a janela. `GSHwBackend::Present`
  (`native/original/graphics/gpu/gs_hw_backend.cpp:3103-3104`) só reempacota as linhas em passo de 640 pixels
  quando o quadro tem **menos** de 640 de largura; em 2x (1280) ou 3x (1920) as linhas ficam com a própria
  largura. `GS::copyLatchedHostPresentationFrame` (`tools/PS2Recomp/ps2xRuntime/src/lib/gs/gs_frontend.cpp`)
  lia sempre com passo `kHostFrameWidth` (640) e copiava `outWidth` pixels por linha. Em 2x as linhas pares da
  janela eram as linhas 0, 1, 2… do quadro (só a metade de cima, esticada 2× na vertical) e as ímpares misturavam
  metade de uma linha com metade da seguinte; em 3x o deslocamento muda a cada linha. Em 1x (640) os dois passos
  coincidem. É o "mosaico" do comentário em `gs_hw_backend.cpp:503`, motivo de o padrão ter ficado em 1x.

### Correção

- `gs_frontend.cpp`, `copyLatchedHostPresentationFrame`: `sourceRowBytes = max(kHostFrameWidth, outWidth) * 4`.
  Quadros menores que 640 continuam no passo de 640 que o backend gera; 1x não muda.
- `vendor/PS2Recomp-port.patch`: seção de `ps2xRuntime/src/lib/gs/gs_frontend.cpp` regenerada a partir do checkout
  (antes da edição ela era idêntica ao `git diff` do checkout); `git apply --reverse --check` do patch inteiro
  contra `tools/PS2Recomp` passou.

### Achado à parte: apresentação direta inativa

- `GSSharedPresent::CaptureHostContext()` e `GSSharedPresent::Acquire()` (`native/original/graphics/gpu/gs_gl.cpp`)
  não têm chamador no repositório nem no PS2Recomp. Sem `CaptureHostContext` o contexto do GS não é criado
  compartilhado (`Context::Create` exige `s_hostWindow`), `UsesSharedPresentation()` fica falso e todo quadro
  volta à RAM por `glReadPixels` (em 2x ~4,6 MB por quadro). Nas três sessões citadas não aparece
  `[gs-present] shared GPU textures active`.
- Logo `PS2X_GS_DIRECT_PRESENT=1` (08/12/2026) não muda a entrega de quadros; a melhora relatada naquele teste
  veio de outra causa, não identificada. Nada foi alterado aqui.
- Texto substituído no README (linha "Thread de vídeo"): "`Flush`/`Sync` deixaram de bloquear o jogo
  (34–45 → 48 flips/s); desde 08/12/2026 o quadro vai da GPU à janela sem passar pela RAM
  (`PS2X_GS_DIRECT_PRESENT=1`)." — validação "Jogado em 08/12/2026: imagem mais lisa, sem problema novo (relato)".
- Texto substituído no README (item 8): "qualidade 2x/3x relatada sem efeito em 07/12/2026 (a escala chega ao GS;
  a volta à CPU por `glReadPixels` a cada vsync saiu com a apresentação direta de 08/12/2026, sem nova conferência
  em 2x/3x)".

### Build

- Pedido do usuário, roteiro `build/run-build-escala-20261208.ps1` (cópia do de 08/12 do campo entrelaçado; um
  `vctip.exe` órfão foi encerrado antes): `analysis/build-escala-20261208.exit` =
  `configure=0 flow-test-build=0 ctest=0 entry-runner-build=0`; `gs_frontend.cpp` recompilado sem
  `error C`/`warning C`; CTest 4 de 4; runtime 92.605.440 bytes às 08:31:18.

### O que **não** foi medido

- Nenhuma sessão em 2x/3x. Depois da correção podem aparecer defeitos próprios da escala (bordas de sprite,
  pós-efeitos, deslocamento de campo com `lround(scale)`), além do custo do `glReadPixels` maior.

## Campo entrelaçado desenhado com as linhas da imagem inteira (08/12/2026, branch `fix/gs-cache-texturas`)

Motivo: comparação com um vídeo da versão GameCube (1080p, 60 fps, provavelmente Dolphin com RetroAchievements;
arquivo do usuário, fora do repositório; quadros lado a lado em `analysis/comparacao-ps2-gc-20261208.png`). Modelos,
texturas e HUD são os mesmos nos trechos comparados; a diferença está na imagem: o GameCube desenha o quadro inteiro
(480 linhas) e o Dolphin o leva a 1080, enquanto a versão PS2 desenha na gameplay um campo de 240 linhas por buffer
(`[gs-hw-field]`: `smode2=3`, `magnify=2`, seção "Vídeo da tremida e campo entrelaçado"), que o port mostrava com
cada linha duplicada.

### Correção (`native/original/graphics/gpu/gs_hw_backend.cpp`)

- `Impl` passa a ter escala por eixo: `scale` (horizontal, `PS2X_GS_HW_SCALE`) e `scaleY = scale * kVerticalLines`
  (`kVerticalLines = 2`). Os vértices continuam em coordenadas do GS (precisão de 1/16 de pixel) e o GL rasteriza
  cada buffer com o dobro de linhas: um campo de 240 linhas passa a ter 480 linhas reais de geometria e textura.
- Usos verticais trocados para `scaleY`: altura do render target (`createTarget`, que a profundidade herda em
  `attachDepth`), scissor da limpeza de página de profundidade (`attachDepth`), `mirrorDepthClearToColor`, `draw`,
  `ClearFramebuffer` e a sonda `GOW_GS_HW_VOLTRACE`. O shuffle recebe `uScale` como `vec2` (`Uniform2f`).
- Apresentação: `uFieldScale` virou `uRowStep`. Buffer de campo (`fieldBuffer`) é lido 1:1 (antes cada linha valia
  duas na saída); buffer com a imagem inteira, inclusive os dois circuitos, tem duas linhas por linha de saída e as
  duas são somadas pela média. `uSrcEdge` virou `ivec4` (coluna `2*scale`, linha `2*scaleY`, as mesmas duas linhas
  de buffer de antes) e o `DBY` é multiplicado por `scaleY`. O deslocamento do campo de baixo continua
  `lround(scale)` linhas de saída: meia linha de campo vale `scaleY/2 = scale` linhas do buffer, uma linha de saída.
- O tamanho de saída (`outW`, `outH`) e a detecção de campo (`frameHi`, `frameMaxY`, em pixels do PS2) não mudaram.
- Texto substituído no README (item 8): "2x/3x embaralhava a imagem (a cópia para a janela supunha linhas de 640
  pixels); corrigido em 08/12/2026, compilado com CTest 4/4, sem sessão em 2x/3x".

### Custo

Cada render target e cada superfície de profundidade dobram de altura (`pxH = 512` → 1024 linhas em 1x, 3072 em
3x) e o preenchimento dobra. Em 3x um alvo de 640 pixels de largura ocupa ~24 MB de cor e ~24 MB de profundidade.

### O que **não** foi medido

- Build rodado pelo usuário no terminal (`build/run-build-campo480-20261208.ps1`):
  `analysis/build-campo480-20261208.exit` = `configure=0 flow-test-build=0 ctest=0 entry-runner-build=0`;
  `gs_hw_backend.cpp` recompilado sem `error C`/`warning C`; CTest 4 de 4; runtime 92.605.952 bytes às 08:56:01.
  Os shaders só são compilados pelo driver ao abrir o jogo: um erro de GLSL aparece no log do runtime, não no build.
- Nada jogado. Riscos: primitivas de linha e pontos ficam com a metade da espessura vertical relativa; um efeito
  que leia o buffer com deslocamento em pixels de host (não há outro no arquivo além do shuffle) apareceria
  desalinhado; se a detecção de campo errar, um buffer de campo seria lido com passo 2 e mostraria só a metade de
  cima, como antes mostraria a imagem duplicada.

## Histórico de atualizações vazio com "HTTP 403" (07/12/2026)

### Sintoma e causa

A tela **Atualizações** da 0.7.0 mostrava "Não foi possível verificar atualizações: O GitHub respondeu com
HTTP 403." e a lista vazia. Medido às 22:02 de 07/12/2026 na máquina do responsável:

- A mesma consulta do launcher (`GET api.github.com/repos/vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure/releases?per_page=60`,
  mesmo `User-Agent` e mesmos headers) respondeu **403**.
- `GET /rate_limit` respondeu `core: limit 60, remaining 0, used 60`, reset em 1796693907 (22:38 local).
- O repositório é público (`gh repo view`) e o `User-Agent` já era enviado (`kUserAgent` em
  `src/launcher/update.cpp`). A causa é a cota anônima de 60 consultas/h por IP esgotada, não a 0.7.0.
- O launcher só consulta na inicialização (`checkUpdatesOnStart`), ao abrir a tela com o histórico vazio e no
  botão "Verificar novamente"; não há laço. A cota foi gasta por aberturas repetidas e/ou outros clientes
  anônimos no mesmo IP (o `gh` autenticado não conta). A sondagem desta análise gastou mais uma.

### Primeira correção (descartada pelo responsável)

Mensagem de limite com horário mais cache em disco (`releases-cache.json` em `stateDir`) da última resposta do
GitHub, usado quando a consulta falhasse. Compilou (`analysis/build-launcher-ratelimit-20261207.*`:
`configure=0 build=0 ctest=0`, `DisneyLauncherTests` 1/1; a primeira tentativa deu `MSB1031` porque o PowerShell
5.1 parte `-m:1` sem aspas, resolvido com `'-m:1' '-nodeReuse:false'`). O responsável apontou que o histórico não
deve vir do GitHub, e sim do próprio projeto, já que cada launcher novo sai com a versão nova; o cache foi
removido antes de qualquer commit e só a mensagem de limite ficou.

### Alteração final

Antes, a tela montava a lista com a resposta de `api.github.com/.../releases` (até 12 versões, tópicos da seção
curada do corpo mais novo ou dos bullets de mudanças de cada corpo) e ficava vazia sem essa resposta.

- `src/launcher/launcher.rc` / `resource.h`: `IDR_RELEASE_NOTES RCDATA "../../docs/releases/0.7.0.md"` (103),
  com aviso para trocar junto com `FILEVERSION`.
- `src/launcher/update.cpp` / `update.h`: `localHistory(notes, releases, topics)` usa `parseCuratedHistory`
  (só a seção `## Histórico de versões`), ordena por versão, descarta repetidas, monta `htmlUrl` como
  `https://github.com/<dono>/<repo>/releases/tag/<versão>` (tags publicadas sem `v`, conferido com
  `gh release list`) e lê a data `dd/mm/aaaa` do cabeçalho (`headingDate`) para `publishedAt`. Nenhuma rede.
- `src/launcher/app.cpp`: `loadLocalHistory()` na inicialização preenche `history_`/`historyTopics_` com o
  recurso; `handleUpdateDone` só guarda `release_` (mais nova publicada, para o download) e o status, sem tocar
  na lista; abrir a tela não dispara mais consulta; textos de lista vazia e rodapé ajustados;
  `UpdateOutcome::topics` saiu.
- `src/launcher/update.cpp`: `rateLimitMessage` (403 com `X-RateLimit-Remaining: 0`, ou 403/429 com
  `Retry-After`) continua para a verificação de versão nova: "O GitHub limitou as consultas desta conexão (60 por
  hora sem login). Tente novamente após as HH:MM."
- `docs/releases/0.7.0.md`: cabeçalhos `### 0.7.0 (07/12/2026)`, `### 0.6.0 (06/12/2026)` e
  `### 0.5.0 (27/11/2026)` (datas locais das releases publicadas) e comentário explicando o embutimento.
- `src/launcher/tests/launcher_tests.cpp`: `testLocalHistory` (ordem, data, link, limpeza de markdown, seção
  ausente).
- `docs/launcher.md`, seção **Atualizações**, reescrita.

### O que **não** foi medido

- Build pedido depois (07/12/2026, `analysis/build-launcher-historico-local-20261207.*`): `configure=0 build=0
  ctest=0`, `DisneyLauncherTests` 1/1 com `testLocalHistory`. Antes, duas tentativas falharam: `LNK1104` com o
  launcher aberto pelo responsável (fechado por ele) e `C2001` numa string do teste novo com `\n` virado
  quebra de linha real, corrigido.
- Tela não conferida: lista com as três versões e datas, e a mensagem de limite com o horário local
  (`SystemTimeToTzSpecificLocalTime`).

## Telas de loading ausentes: imagem enviada à VRAM nunca chegava à janela (08/12/2026, branch `fix/loading-e-falas`)

Relato: no PS2 cada fase tem a sua tela de loading; no port ela não aparece.

### Como o jogo mostra a tela (Ghidra 12.1.4 headless, `-readOnly`, sem reanálise)

Exportações: `analysis/voz-loading-20261208.txt`, `analysis/loading-20261208.txt` e `analysis/loading2-20261208.txt`
(`scripts/ps2_audio_abi_report.java`; logs `analysis/ghidra-*-20261208.log`). A tabela de funções de script do motor
em `0x2ff400` liga `DisplayLoadingScreen` a `0x238160` e `HideLoadingScreen` a `0x238210`.

- `0x238160` lê o nome da imagem (padrão `"images\xxxxx"`) e chama `0x196d28` → `0x1742b0`.
- `0x1742b0` monta o caminho (`"PALimages/%s"` em `0x30f468` quando `[0x300c00] != 1`), carrega a imagem e a copia para
  a memória do GS com `sceGsSetDefLoadImage` (`0x2d64b0`) + `sceGsExecLoadImage` (`0x2d5a48`) em duas metades:
  `dbp = 0x280 * 7 = 0x1180` (fbp 140), `dbw = 10` (640 px), `dpsm = 0x0A` (CT16S) com `[0x300c00] == 1` (valor da
  imagem do ELF). **Nenhum desenho**: a imagem entra por transferência host→local.
- `0x196d78` → `0x174540` → `0x15c900` registra `0x15c0d8` como handler de interrupção de vblank
  (`AddIntcHandler(2, …)`); o handler desenha só a barra, com `FRAME_1` = fbp `0x8c`, FBW 10, CT16S — o mesmo buffer da
  imagem. `0x238210` → `0x196dc0` → `0x15c960` remove o handler.

### Causa

`native/original/graphics/gpu/gs_hw_backend.cpp`: `Present()` compõe a tela só a partir dos render targets (`rt->color`,
o que foi rasterizado). Uma transferência host→local (`BeginTransfer`/`UploadImage`) gravava os bytes no
`GSTextureStore` e só invalidava texturas; o render target do buffer nunca recebia a imagem. Resultado: a janela
mostrava o buffer 140 só com a barra sobre preto, ou mantinha o último quadro (a troca para um buffer sem desenho é
recusada pela lógica anti-flicker de `Present()`).

### Correção

- `BeginTransfer` abre um registro para transferências host→local em CT32/CT24/CT16/CT16S cuja base é início de página
  (`dbp % 32 == 0`) e cabe na largura do buffer; `UploadImage` conta os bytes e, quando chega o último
  (`rrw * rrh * bytes por pixel`), a imagem é lida do store e convertida para o formato dos render targets (8 bits por
  canal, CT16 como `canal << 3`, alfa 0x80 pelo bit 15 — o inverso da leitura do shader de reinterpretação).
- Se já existe render target nesse fbp com a mesma largura, o retângulo é escrito nele (`TexSubImage2D`, vizinho mais
  próximo para 2x/3x). Se não existe e a imagem tem tamanho de tela (≥ 320×64), ela espera (até 4) e é aplicada quando
  o primeiro desenho cria o render target daquele fbp ou quando `Present()` encontra esse fbp em `DISPFB` sem render
  target. O render target passa a contar a imagem como conteúdo (`usedW/usedH/frameHi`, `lastDrawSeq`).
- Um alvo já usado em outro formato (16 vs 32 bits) não recebe a imagem, pela mesma regra de `submit()`. `Reset()`
  descarta as imagens pendentes.

### O que **não** foi medido

Build (pedido do usuário, `build/run-build-loading-20261208.ps1`): `analysis/build-loading-20261208.exit` =
`configure=0 flow-test-build=0 ctest=0 entry-runner-build=0`; `gs_hw_backend.cpp` recompilado sem `error C`/`warning C`;
CTest 4 de 4; runtime 92.612.096 bytes às 13:03:10, rótulo de integridade médio. Jogado em 08/12/2026: as telas
de loading aparecem (relato do jogador). Não foi confirmado em execução que o jogo troca
`DISPFB` para o fbp 140 durante o loading (o handler desenha a barra nesse buffer, o que indica que sim), nem quanto
tempo a tela fica visível com o carregamento rápido do PC. Custo: a conversão lê o store pixel a pixel (~290 mil
leituras por tela de 640×448), só em transferências que caem exatamente num buffer de tela.

## Falas dos personagens de missão: mudas e depois aceleradas (08/12/2026, branch `fix/loading-e-falas`)

Relato: nas missões os personagens não falam; no PS2 cada um tem sua fala.

- Script `PlayStream` (`0x2325f8`, tabela em `0x2fee18`) → `0x11b510` → `0x11af98` → `0x11a8c8` (canal livre) →
  `0x11a398` (bridge do mixer, voz por CRC). Só há este caminho até `0x11a398` (`analysis/regraph/ghidra-edges.tsv`).
- Portão comum `0x11ad78`: desliga se `[0x300be8] == 2` ou `[0x2fcff8] == 0`. Nas sessões de menu de 07/12 e 08/12 o
  bridge recebeu 90 chamadas de `0x11a728`, que só é alcançado com o portão aberto; logo o sistema de streams está
  ligado. `\STREAMS\STREAMS.WAD;1` é achado pelo `sceCdSearchFile` (lsn `0x1fc73d`).
- `0x11b510` procura o stream pelo CRC em `0x11ad30`, que exige o header de streams carregado (`[0x2fcff0]`, escrito
  pelo script `LoadStreamHeader` `0x231c60` → `0x11c878`).
- O catálogo tem 855 vozes (`goalpeds` 616, `pros` 239) sem nome-base repetido; `0x11a398` com CRC desconhecido devolve
  0 **sem log**, e nenhum log conservado é de missão: `0x11a398`, `0x11a8c8`, `0x11a168` e `0x11a998` aparecem como
  "nunca chamados" só porque as sessões não chegaram a uma fala.
- Próximo passo: uma sessão com `DISNEY_AUDIO_TRACE=1` falando com um personagem de missão responde se `PlayStream`
  chega a `0x11a398` e com qual CRC; se não chegar, descompilar `0x11c878` e `0x26db48` (carga e busca do header).

### Sessão do jogador e causa (08/12/2026, runtime de 13:03:10)

Resultado relatado: telas de loading aparecem (correção acima confirmada em jogo); falas de missão continuam mudas;
travadas e queda de FPS continuam. Log gravado com `DISNEY_AUDIO_TRACE=1` em `analysis/voz-missao.log` (UTF-16):
`0x11a8c8` chamado 4 vezes, em pares `a0=0` e `a0=0xffffffff`; `0x11a398` nunca chamado.

- `0x11b278` (fala de um objeto/personagem) com canal `-1` chama `0x11c900` (algum canal livre? laço sobre
  `0x11a8c8(0..1)`) e depois `0x11c8c0(-1)`, que devolve `0x11a8c8(-1) == 1`. Só então chega a `0x11b510` → `0x11a398`.
- O original `0x11a8c8` usa `slti a1,a0,2` (com sinal): `-1` passa, as máscaras `0x2000 << a0` e `0x200 << a0` usam só
  os 5 bits baixos (deslocamento 31) e dão zero, então a resposta é 1 (livre). O bridge comparava `a0` sem sinal
  (`a < 2`) e devolvia 0 para `-1`: toda fala de missão era descartada antes de pedir o áudio.
- Correção em `native/original/audio/native_audio.cpp`: canal negativo responde 1, canal ≥ 2 responde 0, canais 0 e 1
  seguem o estado da voz. `tests/native_audio_test.cpp` ganhou a verificação `0x11a8c8(-1) == 1` e `0x11a8c8(2) == 0`.
- Build (pedido do usuário, `build/run-build-falas-20261208.ps1`): `analysis/build-falas-20261208.exit` =
  `configure=0 flow-test-build=0 ctest=0 entry-runner-build=0`; `native_audio.cpp` recompilado sem `error C`/`warning C`;
  CTest 4 de 4; runtime às 13:11:46. `DisneyNativeAudioTest` pertence a `CMakeLists.original-aot.txt` e não rodou neste
  build. Fala de missão não jogada.

### Falas tocando aceleradas: streams são 22.050 Hz (08/12/2026)

Relato do jogador com o runtime de 13:11:46: as falas de missão tocam, mas "não é a voz real de cada personagem". O log
`analysis/voz-missao2.log` mostra o mapeamento certo (`a0e1f54b` → `stream/goalpeds/henchbob_treehouse_goal_skate`,
106.680 quadros, tocado a 48.000 Hz).

- `scripts/Instalar-Audios-Originais.py` gravava os 855 streams de `STREAMS.WAD` como WAV de 48.000 Hz sem evidência
  da taxa (o HED só traz deslocamento, tamanho e nome).
- `EZPCM.IRX` descompilado (Ghidra headless, `analysis/ezpcm/out/EZPCM.elf.c`): ao iniciar um stream (`FUN_000002f0`)
  e no comando de pitch `0xd0`, o driver grava como pitch do SPU `pitchDoEE * 0x5622 / 48000`; `0x5622` = 22.050. Com o
  pitch 100 % do EE (`0x11a398`: `40,96 * 100` = 4.096) a voz toca a 22.050 Hz. A 48.000 Hz cada fala saía 2,18× mais
  rápida e aguda (frequência fundamental estimada de 600–1.300 Hz em Buzz e no capanga).
- A tentativa de comparar com os pacotes do spriters-resource não foi feita: o site exige verificação anti-robô da
  Cloudflare (HTTP 403) para o agente e o navegador embutido, e a verificação não é contornada.
- Correção: `native/original/audio/native_audio.cpp` força 22.050 Hz para chaves `stream/` na carga (os WAVs já
  instalados continuam com cabeçalho de 48.000 Hz); o instalador passa a gravar 22.050 Hz. Música (`MUSIC.WAD`) não
  muda: o driver toca as vozes de música com pitch `0x1000` (48.000 Hz).
- Build (pedido do usuário, `build/run-build-voz22k-20261208.ps1`): `configure=0 flow-test-build=0 ctest=0
  entry-runner-build=0`; `native_audio.cpp` sem `error C`/`warning C`; CTest 4 de 4; runtime às 13:22:13. Jogado em
  08/12/2026: as falas de missão saem na voz certa de cada personagem (relato do jogador).

## Leitura assíncrona do quadro apresentado (08/12/2026, branch `perf/present-async-readback`)

Pedido: atacar travadas e queda de FPS com muitos objetos (Pizza Planet com os brinquedos ligados), dentro dos itens
de EE, VU0, VU1, VIF e GIF/GS da tabela "Progresso da recompilação".

### Medição antes da edição

Smoke de 4.000 quadros sem controle com o runtime de 13:22:13 (`build/smoke-gsstats-20261208.ps1`, mesmo ambiente de
`smoke-baseline2`, mais `GOW_GS_HW_STATS=1`; saída em `analysis/smoke-gsstats-20261208/`, `exit=75`, cap do smoke):

| Trecho | Desenhos/s | Lotes GL por 5 s | `worker` | `presentUs` | VIF1 / GIF / VU1 na thread do EE |
| --- | --- | --- | --- | --- | --- |
| Abertura (quadros 1500–1800) | 115–117 | 83–594 | 34–37% | 3.876–4.140 | 0 / 1 / 0% |
| Quarto do Toy Story (3600–4000) | 277.008–280.291 | 38.472–38.856 | 62–66% | 3.874–3.946 | 15–16 / 6–7 / 13–14% |

- Em jogo são ~130 chamadas de desenho GL e ~4.700 primitivas por quadro (3 vértices cada); `texDecodes` 1.119–1.121
  e `texHits` 36.462–36.834 por 5 s, 120 texturas no cache.
- `presentUs` (tempo que quem chama `Present` espera) fica em ~3,9 ms **com 2 desenhos por quadro ou com 130**: o custo
  não vem dos desenhos. O fim de `GSHwBackend::Present` (`native/original/graphics/gpu/gs_hw_backend.cpp`) fazia
  `glReadPixels` para memória do processo, que espera a GPU terminar todo o trabalho enfileirado do quadro e copia a
  imagem. Durante a espera a thread de vídeo não processa os desenhos seguintes, e a janela do host, que chama
  `Present` por `call()` síncrono (`native_gpu_worker.cpp`), fica parada junto. Com mais objetos em cena o tempo de GPU
  do quadro cresce e essa espera cresce com ele.
- No mesmo smoke o kick de VIF1 custa 15–16% da thread do EE no quarto (era ~29,8% no log de 06/12/2026); VU1 roda a
  ~720 ciclos por job, 12,2–12,7 ns por ciclo, ~15.400 jobs/s. Não houve edição nesse caminho.

### Correção

- `gs_hw_backend.cpp`, `Impl::readPresented`: o quadro composto vai para um de dois `GL_PIXEL_PACK_BUFFER` (PBO) com
  `glReadPixels` sem destino na memória do processo, seguido de `glFenceSync` e `glFlush`. O `Present` devolve a imagem
  do PBO do `Present` anterior (`collectReadback`: `glClientWaitSync` com até 100 ms, `glMapBufferRange` só leitura,
  cópia, `glUnmapBuffer`). A janela passa a mostrar o jogo um `Present` depois, e nenhuma thread espera a GPU.
- Primeiro `Present`, troca de tamanho da imagem ou primeiro depois de um `Present` sem imagem: lê o próprio PBO
  esperando e o mantém cheio, então o `Present` seguinte repete essa imagem uma vez e a partir daí segue assíncrono.
  `Present` sem circuito de leitura ativo e `Reset` descartam os PBOs pendentes (`dropReadbacks`), para não mostrar uma
  imagem de antes do intervalo. Se a espera estourar ou o mapeamento falhar, cai na leitura síncrona antiga.
- `displayFbp`/`sourceFbp` do `PresentationFrame` vêm do PBO devolvido, coerentes com a imagem.
- `native_gpu_worker.cpp`, `flushStagedLocked`: depois do `swap` que entrega o bloco de 256 primitivas, o vetor de
  preparo reserva 256 de novo. Antes ele recomeçava vazio e realocava 1, 2, 4 … 256, copiando cada lote (três vértices
  e o estado de desenho inteiro) cerca de duas vezes a mais.
- Sem flag: as duas mudanças valem sempre que o renderizador `gpu` está em uso.

### O que **não** foi medido

- Nenhuma compilação: as edições foram conferidas por leitura (constantes `kSyncFlushCommandsBit`, `kAlreadySignaled`,
  `kConditionSatisfied`, `kStreamRead` e `kMapReadBit` em `gs_gl.h`; `MapBufferRange`, `FenceSync`, `ClientWaitSync`,
  `DeleteSync` e `Flush` carregados no contexto do GS em `gs_gl.cpp`; `kPixelPackBuffer = 0x88EB` acrescentado).
- Quanto a espera some de fato: a previsão é `presentUs` cair de ~3,9 ms para o tempo de esvaziar a fila mais a cópia
  do PBO mapeado, e `worker` cair perto de 20 pontos no quarto. Sem build não há número.
- Pizza Planet com os brinquedos ligados, HUB e travadas em jogo controlado: dependem de sessão do jogador.
- O atraso de um quadro na janela não foi visto em jogo; repetição da primeira imagem e quadros fora de ordem só
  aparecem numa sessão.
- Itens da tabela "Progresso da recompilação" sem avanço nesta entrega: os 55 stubs do EE, o build AOT em clone limpo,
  o inventário de imagens do VU0, as variantes de microprograma do VU1 e a cobertura de opcodes do VIF.

### Build e smoke (08/12/2026, pedido do usuário)

Build por `build/run-build-pbo-20261208.ps1` (fluxo da regra 6): `analysis/build-pbo-20261208.exit` =
`configure=0 flow-test-build=0 ctest=0 entry-runner-build=0`; `gs_hw_backend.cpp` e `native_gpu_worker.cpp`
recompilados, nenhum `error C`/`warning C` no log; CTest 4 de 4; runtime 92.613.632 bytes, 13:48:14.

Smoke `build/smoke-pbo-20261208.ps1` (o mesmo de antes, só a pasta de saída muda), `exit=75`:

| Amostra | Antes (13:22) `worker` | Depois `worker` | Antes `presentUs` | Depois `presentUs` | flip_fps antes / depois |
| --- | --- | --- | --- | --- | --- |
| Abertura, quadros 1500–2400 | 34–37% | 19% | 3.876–4.140 | 2.188–2.237 | 0 / 0 |
| Quarto, quadro 3300 | — | 61% | — | 2.082 | — / 59,22 |
| Quarto, quadro 3600 | 65% | 57% | 3.946 | 2.092 | 59,60 / 57,46 |

- `presentUs` é a média acumulada desde o início da sessão (`presentWaitNs / presentCalls`), então a queda de ~3,9 ms
  para ~2,1 ms vale para a sessão inteira; o tempo de um `Present` isolado em gameplay não sai dessa coluna.
- VIF1 ficou em 14–15% da thread do EE e VU1 em 13%, como antes: a mudança não atua na thread do EE.
- Nenhum `[gs-hw]` de erro, nenhuma tela magenta registrada; os contadores de lotes (39.294 por 5 s) e de texturas
  batem com o smoke anterior.
- Quadros 3900–4000 descartados da comparação: entre as amostras 3600 e 3900 chegaram 15 eventos de botão do controle
  (`[hang-game-pad] packet=bfff/ffdf/ffbf`; o smoke anterior teve 0), e a lógica caiu para 12–19 FPS com os desenhos
  caindo junto. É mudança de estado do jogo por entrada, não lentidão comprovada; a confirmação fica para a sessão do
  jogador.
- O smoke continua no teto de 60 do vsync no quarto: ele não mede ganho de FPS. Pizza Planet, atraso de um quadro na
  janela e imagem (piscadas, repetição) seguem sem medição.

## Scripts QB e tabela de funções de script (08/12/2026, branch `perf/present-async-readback`)

Origem: a [comparação com o projeto em Rust](comparacao-desa-rust.md) (versão de GameCube) apontou que o formato QB e
a tabela de comandos do motor são comuns às duas versões. Nada foi copiado do projeto; o formato foi conferido no disco
do PS2.

### Decompilador (`scripts/qb_tool.py`)

- `extract` lê `SKATE4.HED`/`SKATE4.WAD`, abre cada `.pre` (LZSS 4096/18, o mesmo de `detail::lzssDecode` em
  `src/host/mod_idiomas.cpp`) e grava os `.qb`; `decompile` gera `.q` legíveis e `names.tsv`; `names` só a tabela.
- Resultado no disco: **348 scripts** extraídos (em `analysis/qb/raw`, fora do Git por serem dados do jogo), todos
  tokenizados até o fim com os tamanhos de `tokenizeQb`; **40.995 nomes** nos tokens `0x2B`, e **todos** conferem com
  CRC-32 do nome em minúsculas sem a inversão final. 4 checksums usados ficam sem nome.
- Significados dos tokens: os da família THPS. Os 52 tokens `0x30` que sobravam aparecem em `Wait <0x30> (1, 8) frames`
  e `size = <0x30> (8, 15)`, e foram nomeados `RandomRange`. Saltos `0x2E` não são escritos na saída.
- O que não foi conferido: a sintaxe gerada não foi recompilada para comparar byte a byte com o original; `$` (`0x2D`)
  é o marcador de parâmetro local da família THPS, não confirmado em execução.

### Tabela de funções C (`scripts/qb_cfuncs.py`)

- Em `.data`, `0x2fe6b8`–`0x3002c8`: **898 pares** {ponteiro para o nome em `.rodata`, ponteiro para a função em
  `.text`}, começando por `Wait → 0x22fc58`; 892 funções distintas; 653 nomes aparecem nos scripts do disco.
  Exemplos: `IsCareerMode → 0x2469f0`, `GoalManager_HasWonGoal → 0x1bde88`, `PlaySound → 0x232790`,
  `WibbleVC → 0x2344e0`. Saída em `analysis/qb/cfuncs.tsv`.
- Contra `analysis/regraph/ghidra-functions.tsv`: 766 endereços são início de função no Ghidra, todos ainda `FUN_`;
  126 não têm função criada (ex.: `HackFlagIsSet 0x233300`, `SetWorldSize 0x235380`).
- Os comandos `Obj_*` (`Obj_MoveToPos`, `Obj_Rotate`, `Obj_ReplaceTexture`) não estão nessa tabela: aparecem numa lista
  só de nomes em `0x3006ec`–`0x3007d4`, de funções membro que o motor despacha por checksum.
- `scripts/ps2_apply_cfunc_names.java` cria rótulos secundários `CFunc_<Nome>` e comentários de cabeçalho sem trocar o
  nome primário. **Não foi rodado**: pela convenção dos scripts que escrevem no projeto, a aplicação no
  `analysis/DisneySkate` fica para decisão do usuário.

### Pizza Planet: o que ligar os brinquedos acrescenta

Leitura de `pizza/Levels/pizza/pizza_scripts.q`:

- Brinquedos (`Anim_mesh_rocket_ride_01/02`, `Anim_mesh_rocket_support_01/02`, `AutoGen_Anim_mesh_claw_axis`,
  `AutoGen_Anim_mesh_clawarm_01/02/03`, `AutoGen_Anim_mesh_robot_arm_01/02`, `pizza_activate_pkiller`,
  `Anim_mesh_center_ring`, `Anim_mesh_saturn_*`): laços `begin … repeat` que a cada 1/15 s (0,0667 s) chamam
  `Obj_MoveToPos` e `Obj_Rotate` no modelo, para sempre.
- Fliperamas: `screen_fight_texture_animation` troca textura com `Obj_ReplaceTexture` a cada 4–6 quadros, sorteando
  entre três imagens; `screen_*_sounds` tocam sons em laço.
- Aliens (`aliens_activate`, `pizza_activate_alien_01/02/03`) criam objetos que seguem waypoints.
- Hipótese a medir, não comprovada: se as trocas de textura reenviam imagens diferentes para o mesmo endereço da VRAM,
  o cache do backend (uma versão por endereço, `textureFor`/`revalidate` em `gs_hw_backend.cpp`) decodifica de novo a
  cada troca. A contagem `texDecodes` de `GOW_GS_HW_STATS` numa sessão no Pizza Planet com os brinquedos ligados
  responde.

## Versões anteriores de cada textura no cache do GS (08/12/2026, branch `perf/present-async-readback`)

### Causa

`revalidate()` (`native/original/graphics/gpu/gs_hw_backend.cpp`, correção do cache de texturas de 08/12/2026) só
reconhece os bytes da **última** decodificação de cada chave (TBP0, TBW, PSM, tamanho, TEXA, CLUT). Um endereço da VRAM
que alterna entre imagens era decodificado e reenviado ao GL a cada troca. Caso concreto lido nos scripts:
`screen_fight_texture_animation` (`pizza_scripts.qb`) troca a tela dos fliperamas entre três imagens a cada 4–6
quadros, e o jogo reenvia texturas para a VRAM de 4 MB a cada quadro.

### Correção

- `swapTextureVersion` (chamado em `textureFor` e `indexTextureFor` depois de `revalidate` falhar, antes de decodificar):
  a textura GL atual da chave vai para `textureVersions` sob (chave, hash do conteúdo antigo), e se já existe uma versão
  para (chave, hash do conteúdo de agora), com o mesmo tamanho, ela volta a ser a textura da chave sem decodificar. O
  hash é o mesmo de `markDecoded` (mesma faixa de blocos), então vale a mesma premissa de `revalidate`: a decodificação
  depende só da chave e desses bytes.
- FIFO de 512 versões; a mais antiga tem a textura GL apagada. A fila é reconstruída quando passa de 4×512 entradas
  (versões retomadas deixam entradas velhas).
- Contador `texVersions` na linha `[gs-hw]` (com `GOW_GS_HW_STATS`).
- Sem flag.

### Build e smoke

`build/run-build-texversoes-20261208.ps1`: `configure=0 flow-test-build=0 ctest=0 entry-runner-build=0`;
`gs_hw_backend.cpp` sem `error C`/`warning C`; CTest 4 de 4; runtime 92.619.776 bytes, 14:11:23 (inclui a leitura
assíncrona do quadro).

Smoke `build/smoke-texversoes-20261208.ps1` (`exit=75`), linhas `[gs-hw]` a cada 5 s depois de carregar a fase:

| Janela | texDecodes | texHits | texVersions | texturas no cache |
| --- | --- | --- | --- | --- |
| 1ª–3ª em jogo | 1.223 / 710 / 27 | 39.385 / 46.897 / 44.302 | 101 / 927 / 930 | — |
| últimas três | 344 / 48 / 73 | 18.080 / 60.570 / 19.818 | 933 / 3.194 / 947 | 414 / 423 / 435 |

- Referência sem a correção (smoke de 13:41, quarto do Toy Story): 1.119–1.121 decodificações a cada 5 s, 120 texturas.
- **Não é A/B**: nesta sessão chegaram 27 eventos de botão do controle (`[hang-game-pad]`), a cena teve 2–3 vezes mais
  desenhos (até 570.062/s) e 3,5 vezes mais texturas que o quarto, e a fase carregada não aparece no log. Os números
  mostram que trocas de conteúdo no mesmo endereço são frequentes em jogo e que o cache as absorve, não o ganho de FPS.
- Nenhum erro ou exceção no log. Não medido: Pizza Planet com os brinquedos ligados, imagem (textura errada por
  colisão de hash de 64 bits teria probabilidade desprezível, a mesma premissa da correção anterior).

## Novo layout do launcher: barra lateral, página Jogar e rodapé (08/12/2026, branch `feat/launcher-layout`)

Pedido: reorganizar a interface do launcher com a organização de launchers de recompilação mais recentes (barra lateral
de navegação, imagem grande com cartão de novidades, rodapé com o botão de jogar), sem copiar código, imagens ou ícones de
outro projeto e sem perder nenhuma função. Tudo em `src/launcher/app.cpp`; `ui.cpp`, `launcher.rc` e os recursos não
mudaram.

- **Moldura.** O cabeçalho com título e selo de versão saiu. `paint` desenha o fundo, a página na coluna de conteúdo
  (`contentLeft()` = 236 + 24; largura = janela − coluna − 24), o aviso (`drawNotice`, agora no topo da coluna, com
  `contentTop()` 24 sem aviso e 72 com aviso), a barra lateral (`drawSidebar`) e o modal de atualização. As páginas
  recebem `x`/`w` da coluna em vez de calcular a partir de 26. Janela inicial 1120×720 lógicos e mínimo de 1040×740
  (antes 1040×700 e 980×720).
- **Barra lateral.** `drawSidebar`, `drawNavItem` e `drawNavIcon`. O logo é o `IDI_APP` (o `app.ico` traz 16 a 256 px),
  carregado em 56 px lógicos por `loadLogoIcon` (também no `WM_DPICHANGED`) e desenhado com `DrawIconEx` sobre o HDC do
  GDI+; o título é texto. Os ícones dos cinco itens são linhas e polígonos GDI+ (triângulo, folha, seta com bandeja,
  três controles deslizantes, terminal), sem fonte de ícones. Itens: **JOGAR** (`ActNavPlay`: página pronta, instalação
  ou progresso), **ATUALIZAÇÕES** (`ActUpdates`, selo **NOVA** com `updateHasNew_`), **INSTALAÇÃO** (`ActNavInstall`:
  progresso enquanto instala ou depois de falha, senão a antiga tela inicial), **CONFIGURAÇÕES** (`ActSettings`, que já
  zera o rascunho e confere o processo do jogo) e **LOGS** (`ActLogs`). O item ativo não é alvo de clique, para que
  reentrar em Configurações não descarte o rascunho. Com `installing_` só Instalação fica clicável; com `uninstalling_`
  nenhum (o `onAction` já ignorava tudo). O link do rodapé (`ActOpenRepository`) abre
  `https://github.com/<dono>/<repo>` com `openPath`, as mesmas macros de `version.h` usadas pelo updater.
- **Página Jogar** (`drawReady`, `drawNewsCard`, `drawPlayFooter`). Fundo: a capa recortada na proporção da área,
  desenhada num bitmap de 96 px de largura e ampliada com bilinear (`WrapModeTileFlipXY` para não escurecer as bordas),
  coberta por um degradê horizontal escuro e um esmaecimento de 140 px sobre o rodapé. A capa nítida (até 360 px de
  altura) vai à direita quando sobra coluna de 360 px. O cartão de novidades usa `history_.front()` e
  `historyTopics_.front()` (o histórico embutido; `localHistory` não preenche `title`, por isso o título é "O que mudou
  na versão x") ou, com `updateHasNew_`, `release_`. Abaixo: o checklist de quatro componentes, o aviso de mídia, **Abrir
  pasta do jogo** e o texto dos saves com o aviso de que ISO e dados não acompanham o launcher. Rodapé de 92 px: atalhos
  **Vídeo** (`GPU/Software · Nx`) e **Idioma** (nome do mod ou "Inglês (nativo)"), ambos `ActSettings`; botão
  **JOGAR** em estilo novo 4 (verde, fonte de 21 px) ou **TRAZER PARA FRENTE** (`ActBringGame`) com o jogo aberto;
  versão e estado da verificação (o clique abre Atualizações quando há versão nova), estado do pacote e
  `report_.runtimeStamp`.
- **Mudanças de comportamento pequenas.** `canInstall()` passou a exigir `!report_.ready`, porque a tela de instalação
  agora é alcançável com o jogo instalado (antes só aparecia com pacote incompleto); Enter na página também respeita
  isso. `refreshPackage` só leva da Instalação para Jogar quando o pacote acabou de ficar pronto (`wasReady`), para que
  **Verificar pacote** não tire o jogador da página. A mensagem de ISO validada explica a desinstalação quando o jogo já
  está instalado. `setNotice` reposiciona o campo de logs, que antes ficava na altura antiga quando o aviso aparecia
  ou sumia com a tela de logs aberta. Configurações, Atualizações e Logs perderam o botão **Voltar** (barra lateral e Esc
  substituem; `ActBack` continua no Esc).
- **Sem recurso novo.** Nenhuma imagem, fonte ou ícone foi adicionado; o `launcher.rc` é o mesmo.

### O que **não** foi medido

Nada foi compilado nem aberto (regra 6 do `AGENTS.md`: build só a pedido). Não foram conferidos: compilação do
`app.cpp` com MSVC, `DisneyLauncherTests` (o alvo não compila `app.cpp`, então não deve mudar), a aparência em 100 %,
125 % e 150 % de escala, a legibilidade de "ATUALIZAÇÕES" e "CONFIGURAÇÕES" na largura de 236 px, a nitidez do fundo
feito a partir de uma capa de 315×451 px, a transparência do ícone via `DrawIconEx` no bitmap compatível e o campo de
logs com aviso visível.

### Configurações em abas, aba Mods e "fechar ao abrir o jogo" (mesma branch, 08/12/2026)

**Pesquisa no launcher de referência** (`FrosttysBots/Disney-Extreme-Skaters-Recomp`, lido pela API do GitHub em
08/12/2026, só para comparar; nada copiado). A tela de configurações do launcher dele (`crates/launcher/src/ui.rs`,
`settings_page`) tem só: imagem do disco, pasta de instalação, "fechar o launcher quando o jogo abrir", verificar
atualizações, criar atalhos e desinstalar. Os ajustes de vídeo ficam dentro do jogo dele
(`crates/viewer/src/bin/map_viewer/settings.rs`): modo de janela (janela, sem borda, tela cheia), tamanho da janela,
V-Sync, limite de FPS (0, 30, 60, 120, 144, 240), proporção com faixas laterais e um "look" de pós-processamento
(névoa, exposição, saturação, céu, chuva...) que existe porque aquele projeto é um motor reescrito, não uma
recompilação. Nenhum dos dois tem opção de textura ou sombra.

**O que o nosso runtime aceita hoje** (busca por `getenv` em `src/`, `native/` e `runtime/`): `PS2X_GS_HW_SCALE`,
`DISNEY_RENDERER`, `DISNEY_NATIVE_VBLANK`, `DISNEY_IDIOMA`, os diagnósticos e variáveis de depuração `GOW_GS_HW_*`.
A janela é criada por raylib em `PS2Runtime::initialize` (`src/host/pc_runtime.cpp`) com `FLAG_WINDOW_RESIZABLE` e
`SetTargetFPS(60)` fixo; não há tela cheia, sem borda, limite de FPS nem filtro configurável. Por isso a única opção
nova é a que depende só do launcher; modo de janela e limite de FPS exigem mudança no runtime e ficaram de fora
(feitos depois, na seção "Modo de janela e limite de FPS" logo abaixo).

**Mudanças.**
- `Settings::closeLauncherOnPlay` (`config.h`), chave `close_on_play` em `config.cpp`, padrão desligado;
  `testConfig` em `tests/launcher_tests.cpp` confere ida e volta e o padrão.
- `drawSettings` reescrito em abas (`SettingsTab`, `ActSettingsTab`): Vídeo (escala, renderizador, V-Sync e o aviso
  de que tela cheia, limite de FPS, textura e sombra não existem no runtime; o aviso passou a citar só textura e
  sombra com a seção seguinte), Launcher (atualizações, "Ao abrir o
  jogo", diagnóstico), Mods (idioma e pasta `mods`, `ActOpenMods`) e Pastas e dados (pastas, arquivo de
  configuração, guia de controles, desinstalação). Cada opção é uma linha com nome e dica à esquerda e controles numa
  coluna à direita (`min(300, 42 % da largura)`).
- Idioma virou seletor: campo com o nome atual (`languageName`) e lista suspensa (`languageMenuOpen_`,
  `ActLanguageMenu`) desenhada por último para cobrir as linhas e os alvos de clique abaixo dela. Fecha ao escolher,
  ao clicar fora (`onMouseUp` sem alvo), com Esc, com qualquer outra ação e ao trocar de página. O valor do idioma no
  alvo de clique continua limitado a 4 bits (até 15 mods de idioma), como já era.
- `ActSettings` com valor 2 (atalho Idioma do rodapé) abre a aba Mods; os demais abrem Vídeo.
- Fechar ao abrir: a thread que espera o jogo posta `WM_APP_GAME_WINDOW` depois de `nameGameWindow`; o handler fecha o
  launcher se a opção estiver ligada e o jogo ainda estiver aberto. Assim o título da janela do jogo continua sendo
  aplicado (quem o aplica é o launcher). Se a janela não aparecer em 15 s, o launcher fecha mesmo assim.
- `draftChanged()` substitui a comparação inline e inclui a opção nova.

**O que não foi medido:** nada compilado, CTest não rodado, telas não abertas. Não conferidos: a lista suspensa com
vários idiomas na altura da janela, o fechamento do launcher com o jogo aberto (o jogo herda o handle do log e deve
continuar gravando `game-session.log`) e a legibilidade das abas a 125 % e 150 %.

### Modo de janela e limite de FPS (branch `feat/window-mode-fps-limit`, 08/12/2026)

**Por que o limite de FPS não muda o ritmo do jogo** (leitura do código, nada medido):
- O jogo roda em `gameThread` (`PS2Runtime::run`, `src/host/pc_runtime.cpp`); a janela raylib roda na thread
  principal. `VBlankStart` é agendado por `EeScheduler` com `hostDeadline = steady_clock::now() + kVBlankPeriod`
  (16.667 µs, `src/host/pc_scheduler.cpp`). Com `DISNEY_NATIVE_VBLANK` ligado, `processDueDeadlines` dispara o vblank só
  pelo relógio do host; desligado, exige também o prazo em ciclos do EE e o `hostDeadline`. Nos dois casos nada
  depende do laço da janela nem de `SetTargetFPS`.
- `UploadFrame` só pega quadro novo (`latchHostPresentationFrame` + cópia) quando `currentVSyncTick()` mudou; nos
  outros quadros da janela redesenha a textura antiga. Acima de 60 FPS a janela só repete quadros; abaixo, pula
  vblanks na tela e faz menos cópias do quadro (menos trabalho para a thread de vídeo, `Present` é um `call()` na
  fila do `DisneyGpuWorker`).
- Efeitos colaterais de um limite menor: `PollInputEvents` (no `EndDrawing`) e `disneyCaptureHostPadEvents` rodam
  por quadro da janela, então o controle é amostrado a 30 Hz com limite 30 (teclas apertadas ficam em
  `latchedKeyboard` até o jogo ler, não se perdem). `DISNEY_DIAG_INPUT`, `DISNEY_DIAG_MENU_INPUT` e
  `DISNEY_SESSION_FRAMES`/`DISNEY_CAPTURE_INTERVAL` contam quadros da janela e mudam de duração com o limite (só
  diagnóstico).

**Mudanças.**
- Runtime (`src/host/pc_runtime.cpp`): `hostWindowModeFromEnv` lê `DISNEY_WINDOW_MODE` (`windowed` padrão,
  `borderless`, `fullscreen`, sem diferenciar maiúsculas; outro valor = janela). Em `PS2Runtime::initialize`, depois do
  `InitWindow` (raylib 5.5): sem borda chama `ToggleBorderlessWindowed()`; tela cheia faz
  `SetWindowSize(GetMonitorWidth, GetMonitorHeight)` do monitor atual e `ToggleFullscreen()`, porque o
  `ToggleFullscreen` troca o modo do monitor para o tamanho da janela e, sem isso, cairia para 640x448.
  `hostFpsLimitFromEnv` lê `DISNEY_FPS_LIMIT` (inteiro, limitado a 15–60; ausente ou inválido = 60) e substitui o
  `SetTargetFPS(60)` fixo. A apresentação já usa `GetScreenWidth/Height` com proporção preservada, então a imagem
  acompanha o tamanho da tela.
- Launcher: `Settings::windowMode` (0/1/2) e `Settings::fpsLimit` (30/60) em `config.h`; chaves `window_mode`
  (`windowed`/`borderless`/`fullscreen`) e `fps_limit` (outro valor = 60) em `config.cpp`; `windowModeEnvValue`;
  `applyGameEnvironment` define `DISNEY_WINDOW_MODE` e `DISNEY_FPS_LIMIT`; `draftChanged()` compara as duas; aba Vídeo
  com as linhas "Modo de janela" (`ActWindowed`, `ActBorderless`, `ActFullscreen`) e "Limite de FPS" (`ActFps30`,
  `ActFps60`); o aviso no fim da aba cita só textura e sombra. `testConfig` confere ida e volta, padrões e
  `windowModeEnvValue(1)`.
- O launcher só oferece 30 e 60: acima de 60 não há quadro novo para mostrar.

**O que não foi medido:** nada compilado, CTest não rodado, jogo e launcher não abertos. Não conferidos: os três modos
de janela numa sessão (incluindo monitor com escala de DPI, Alt+Tab em tela cheia e segundo monitor), `game_fps` do
`session-performance.csv` com `DISNEY_FPS_LIMIT=30` (deve continuar ~60) e a aba Vídeo com cinco linhas a 125 % e
150 %. Não há atalho para alternar a tela cheia durante o jogo (Enter já é START).

**Build de 08/12/2026 (pedido pelo usuário).** `Compilar-Candidato-Original.ps1 -SomenteRuntime` fechou com código 0
(`analysis/build-runtime-20261208-janela-fps.log`). O primeiro `Empacotar-Instalador.ps1` falhou no launcher:
`app.cpp` (capa da página Jogar, vinda de `feat/launcher-layout`) usava uma variável `Gdiplus::Graphics small`, e
`small` é macro de `char` em `rpcndr.h` (C2628). Renomeada para `thumb`. O segundo
(`analysis/build-instalador-20261208-janela-fps-2.log`) compilou launcher e testes, passou `DisneyLauncherTests`
(incluindo `[Configuração]`; o teste de link foi ignorado por falta de privilégio, como antes) e gerou instalador e ZIP
portátil 0.7.0 em `dist/teste-janela-fps/`. O launcher raiz recebeu de novo `icacls /setintegritylevel M`. Jogo e
launcher ainda não abertos.

## Anel de fotos do menu torto: `sqrt.s` recompilado lendo o registrador errado (08/12/2026)

Relato com dois prints (Jessie selecionada, tela "Escolher fase"): o anel de fotos em volta do pedestal para com a
emenda Woody|Jessie na frente, e o painel do menu parece torto. Os dois prints mostram o anel exatamente na mesma
posição: defeito determinístico.

### Caminho até a causa

- Descartados por leitura: perspectiva da textura no backend (`vSTQ` `noperspective`, S/Q por fragmento) e Q no parser
  GIF (`gs_frontend.cpp`), ambos iguais ao GS.
- Descartados com o exe já compilado: `PS2X_VU1_VERIFY=1`/`PS2X_VU0_VERIFY=1` até o menu (~15.600 jobs de VU1/s) sem
  divergência; captura `DISNEY_GPU_CAPTURE` do menu mostra cada foto do anel como um quad de 2 triângulos com
  perspectiva coerente (posição e Q de três vértices preveem o quarto com erro < 0,2 px).
- Com o Buzz, a sessão automática mostra o anel com a foto dele de frente; o erro aparece quando o anel gira.
- Scripts QB do jogo decompilados offline (`qb.pre` e `SkateShop.pre`, com o leitor de `mods/idiomas/ferramentas/idiomas.py`;
  saída fora do repositório). Em `Levels\SkateShop\SkateShop_scripts.qb` o anel (`movie_strip`, 14 fotos, Woody no índice 6) gira com
  `angle = ((360 * (disney_skater - 6)) / array_size)` e `movie_strip : Obj_Rotate axis_angle = angle absolute = (0,0,-1) time = ... FLAG_MAX_COORDS`.
- `Obj_Rotate` é `0x1e8100` (checksums `axis_angle` `0x4074e01a`, `absolute` `0x592089a9`, `time` `0x906b67ba`): monta a
  matriz de destino e chama `0x1e8000`, que cria um interpolador (`+0x370`), guarda `time` em `+0x374` e chama
  `0x103d98`. Esta calcula a rotação delta e passa por `0x1035c0` (matriz → eixo e ângulo, ângulo em `+0x90`).
- Em `0x1035c0`, a palavra `0x46010504` em `0x103658` é `sqrt.s $f20, $f1` (`ft = 1`, `fs = 0`, `fd = 20`); o
  desmontador do gerador a lista como `c1 0x10504`. `$f1` é a soma dos quadrados do vetor antissimétrico (2·sen θ ao
  quadrado) e `$f0` é o traço da matriz. O código gerado fazia `ctx->f[20] = FPU_SQRT_S(ctx->f[0])`: o seno saía como
  √traço e `atan2(√traço, traço − 1)` (`0x2d5510`) dava ~42,9° para um passo de 25,7°. O anel girava além do alvo.
  As rotações com `time = 0` não passam por esse caminho, por isso a posição inicial sai certa.

### Causa

`fpu_translator.cpp` emitia `SQRT.S` com o campo `fs`. No R5900, `SQRT.S fd, ft` lê `ft` (bits 20..16) e `fs` vale
zero; o interpretador de contingência (`src/host/ps2_ee_interpreter.cpp:308`) já usava `ft`.

### Correção

- `tools/PS2Recomp/ps2xRecomp/src/lib/fpu_translator.cpp`, `COP1_S_SQRT`: operando `ft`. Seção nova no fim de
  `vendor/PS2Recomp-port.patch`; `git apply --reverse --check` do patch inteiro contra `tools/PS2Recomp` passou.
- Árvore já gerada, sem regenerar o AOT: `scripts/patch_sqrt_ft.py` (`--apply`) lê a palavra da instrução no comentário que precede
  cada `FPU_SQRT_S` e reescreve o operando. 439 sítios em 293 arquivos (273 em `src/generated-ghidra`, 166 em `src/generated-initial` e
  `src/recovered`); 186 corrigidos em 157 arquivos (100, 56 e 1; por exemplo `0x101b64`, `0x103658`, `0x10567c`,
  `0x10bce8`), 253 já certos por terem `ft = $f0`. Segunda passada: 439 certos.

### Hipótese descartada na mesma data: relógio do jogo

O Timer 0 do EE, que é o relógio do jogo (`0x274ab0`, handler `0x274a28`, leituras `0x275010`/`0x274f78`), avança com os
ciclos estimados do EE, e o vblank nativo segue o host. No log `[hang-progress]` da sessão automática foram medidos
~0,45–0,65 milhão de ciclos por vblank nos menus (9–13% dos 4.915.200 do PS2) e 7–8,5 milhões nos carregamentos. Uma
correção que lia o relógio do host nas duas leituras foi compilada (`analysis/build-relogio-20261208.exit` com tudo em
0, CTest 4/4, runtime de 92.615.168 bytes às 18:00:05). O jogador relatou o mesmo comportamento, e a alteração foi
desfeita em `src/host/guest_entries.cpp`. O descasamento dos relógios continua real e não foi corrigido.

### O que **não** foi medido

- Build feito em 08/12/2026 (`build/run-build-sqrt-20261208.ps1`, log `analysis/build-sqrt-20261208.log`): configure,
  `runtime_flow_test`, CTest 4/4 e `ps2EntryRunner` com código 0; runtime de 92.614.656 bytes às 21:42:43. O jogo
  **não** foi aberto: o anel do menu ainda não foi conferido com esse exe.
- As outras 185 raízes corrigidas (física, câmera, normalizações) mudam de valor; o efeito em gameplay não foi conferido.
- O painel "Escolher fase" não dependia do `sqrt.s`: o jogador confirmou o anel certo e o painel ainda torto. A causa
  é da arte; ver a seção seguinte.
- As três árvores geradas são ignoradas pelo git: a correção delas vive no build local e no emissor; um AOT regenerado
  com o patch já sai certo.
- As capturas da sessão automática sobrescreveram `session-*.png` na raiz (ignorados pelo `.gitignore`).

### Retorno em jogo (08/12/2026)

- O jogador confirmou o anel de fotos centralizado com o runtime de 21:42:43 ("perfeito agora resolveu").
- Os dois builds (21:42:43 e 22:20:34) saíram da branch `feat/window-mode-fps-limit`, que ainda tinha código de
  janela/FPS fora da `main`; estas correções foram separadas depois para `fix/menu-ring-and-panel-frame`, a partir da
  `main`, sem novo build nessa base.

## Moldura do menu "Escolher fase" torta: arte original alinhada pelo runtime (08/12/2026)

Melhoria sobre o PS2, não correção de emulação: o jogador pediu que o port melhore o original.

### Caminho até a causa

- O painel é montado por `create_level_select_menu` / `level_select_create_top_bar` / `level_select_create_menu_block`
  (`scripts_gamemenu.qb`): `mainbar` em escala `menu_scale` (1,1 em inglês), depois `level_top_piece`, uma
  `level_repeat_mid` por item, `level_lower_piece` e `level_bottom_piece`, todas com `bg_x_scale` (1,1), `just = [left top]`
  e empilhadas por `GetStackedScreenElementPos`. No shop as texturas vêm de `\pre\hubpanel.pre`
  (`images\PanelSprites\SkateSprites\hub\`).
- Descartados: o emissor de FPU inteiro foi conferido contra o R5900 (operandos e funções `ps2_*` de
  `ps2_runtime_macros.h`), sem outro desvio; o layout "not English" (escala 1,25) não vale, porque o mod de idiomas usa
  `"motor": 0` para pt-BR e o motor continua em inglês; a CLUT CT16 da peça do meio tem todas as cores com o bit de alfa.
- Referência: miniatura do vídeo do YouTube `etoHmIxhQ6Q` (LEVEL SELECT do Xbox, 480×360) comparada lado a lado com o
  print do jogador (`analysis/comparacao-escolher-fase.png`, ignorado pelo git): mesma montagem e o mesmo degrau de ~4–5 px
  entre a caixa do título e a da lista, ou seja, o desenho é o do original.
- Recorte do jogador na borda direita, medido coluna a coluna: o contorno amarelo é reto em toda a caixa da lista, mas
  a borda interna (azul → moldura cinza) entra ~4 px do recorte (≈ 2 texels a 1,1×) nas linhas das peças
  `level_repeat_mid` em relação a `level_top_piece` e `level_lower_piece`.

### Causa

`hub\level_repeat_mid.img.ps2` (8.736 bytes; cabeçalho 0x20, CLUT CT16 de 256 cores, 256×32 índices PSMT8 lineares,
tamanho original 256×20) tem a moldura direita com 18 colunas (238..255: linha avermelhada, claro, 2 escuras, relevo,
4 colunas lisas iguais 249..252, contorno). A moldura esquerda tem 17 colunas, e as peças de cima e de baixo têm a borda
interna ~2 texels mais à direita.

### Correção

- `src/host/mod_idiomas.cpp` / `.h`: `detail::alignPanelMidFrame` remove 2 das 4 colunas lisas (251 e 252) e repete a
  última coluna azul (237) em 238 e 239, em todas as 32 linhas. A borda interna vai para 240 e as colunas 253..255
  (contorno) ficam onde estavam. Só é aplicada se o arquivo bate com FNV-1a 64 `0xF083E7DA4398EB6F` e com o cabeçalho
  esperado (log2 256×32, PSMT8).
- A área virtual do WAD, que era só do mod de idiomas, passa a atender também as correções de arte do port
  (`State::artFixes`, sempre ligado; `active()` nas pontes). Sem o mod, só `hubpanel.pre` é reconstruído e redirecionado
  no `SKATE4.HED`; o carregamento de textos e receitas de fonte continua exigindo o mod.
- `mods/idiomas/ferramentas/idiomas.py`: `align_panel_mid` espelha a correção e `comparar` confere a textura servida
  pelo teste offline.
- Conferido em Python sobre a textura extraída do WAD: hash igual, tamanho preservado, colunas 238/239 azuis, moldura a
  partir de 240, colunas 253..255 inalteradas.

### O que **não** foi medido

- Build em 08/12/2026 (`build/run-build-moldura-20261208.ps1`, log `analysis/build-moldura-20261208.log`): configure,
  `runtime_flow_test`, CTest 4/4 e `ps2EntryRunner` com código 0 (`mod_idiomas.cpp` recompilado); runtime de 92.615.168
  bytes às 22:20:34. `tests/mod_idiomas_offline_test.cpp` não rodado e jogo não aberto: o painel corrigido não foi visto.
- A largura de 2 texels saiu do recorte do jogador (≈ 1,7–2,1 texels); 1 px de diferença residual é possível.
- Só a borda direita foi medida. A esquerda não mostrou degrau nos prints, mas não foi medida coluna a coluna.
- Os painéis de `tarzan.pre`, `lionking.pre` e `toystory.pre` (menu de fases aberto dentro dessas fases) têm peças de
  outras larguras (`level_repeat_mid` de 247 px, `level_top_piece` de 254 px) e não foram corrigidos nem vistos.
- Com o runtime sempre redirecionando `hubpanel.pre`, um `SKATE4.HED` diferente do disco original apenas deixa a
  correção de fora (hash não bate).

### Retorno em jogo (08/12/2026)

- Jogado com o runtime de 22:20:34: "ainda não está perfeito, mas já melhorou muito" (relato). O resíduo não foi
  medido; candidatos: a largura de 2 texels (o recorte indicava 1,7–2,1), a borda esquerda e os degraus entre a caixa
  do título e a da lista, que vêm da própria arte (`level_lower_piece` termina na coluna ~250).


## Plano de desempenho para as fases pesadas (09/12/2026)

Relato do jogador em 09/12/2026: depois das correções de 08/12 o jogo roda liso, "melhor que no PS2", mas o Mundo do
Zurg e as fases com mais objetos em movimento voltam a ter lag e falhas. A lista "Alto" do `README.md` foi refeita
nesta data **só por leitura do código** (branch `docs/performance-priority-list`); nada foi compilado nem medido.

### Achados por leitura

1. **EE em `/O1 /Ob1`.** `CMakeLists.original-aot.txt:104`: `target_compile_options(ps2EntryRunner PRIVATE /O1 /Ob1)`,
   com o comentário "Favor smaller original EE blocks during integration; VU/IOP remain optimized". Os builds usam
   `--config Release` (`scripts/Compilar-*.ps1`), então o resto do runtime fica no `/O2` padrão do CMake/MSVC e o IOP
   tem `/O2` explícito (`native/original/iop/CMakeLists.txt:15`). `/Ob1` só expande funções marcadas `inline`; os
   lambdas de `READ32`/`READ128` e os `Ps2FastRead*`/`Ps2FastWrite*` de
   `tools/PS2Recomp/ps2xRuntime/include/ps2_runtime_macros.h:585–693` dependem do inlining. Custos a medir: tempo de
   build e tamanho do executável (hoje ~92,6 MB). Hipótese, não medida: é o ganho mais barato da lista.
2. **Sem números nas fases pesadas.** Todos os contadores de 08/12 são do quarto do Toy Story ou da abertura
   (`analysis/smoke-gsstats-20261208/`, `analysis/smoke-pbo-20261208/`, `analysis/smoke-texversoes-20261208/`). Uma
   sessão no Mundo do Zurg e no Pizza Planet com `GOW_GS_HW_STATS=1` e `DISNEY_HANG_DIAGNOSTICS=1` separa thread do EE
   (`vif1_pct`, VU1, GIF) de thread de vídeo (`worker_busy_pct`, `presentUs`, `texDecodes`).
3. **VU1 AOT.** `native/original/vu/generated/vu1/vu1_87bd03b7fadb25f4_*.cpp` (7 partes, ~2,7 MB de fonte): cada
   instrução começa com `if (cyc >= budget)`, calcula a espera com `rmax` sobre `vu.m_vfReady[reg][lane]` e grava de
   novo `m_vfReady`/`m_accReady`/`m_viReady` e `m_viBranchBackup*` na estrutura do VU. Medido em 08/12 (quarto):
   ~720 ciclos por job, 12,2–12,7 ns por ciclo, ~15.400 jobs/s, 13–14% da thread do EE. Dentro de um bloco sem
   desvio as latências são constantes; calcular as esperas no gerador e conferir o orçamento uma vez por bloco tira
   a maior parte desse trabalho, desde que a retomada pelo orçamento (`exit_budget`) continue exata.
4. **Kick de VIF1/GIF síncrono:** itens 3 e 4 da lista anterior (texto abaixo); 15–16% da thread do EE no quarto.
5. **Despachante de chamadas.** O código gerado chama `runtime->dispatchGuestBranch(...)` em todo `jal`
   (`src/generated-ghidra/FUN_00207820_0x207820.cpp`, por exemplo). Em `src/host/pc_runtime.cpp`
   (`PS2Runtime::dispatchGuestBranch`): `eeCheckpointDue`, `canRunGuestCode` → `hasFunction`, `lookupFunction`
   (teste de `DisneyHang::enabled()`, `DisneyHang::dispatch`, `pushDispatchPc`, consulta à tabela), teste de
   `Ps2Exp::on(kMacro)`, guarda de profundidade `thread_local` e três comparações de `ctx->pc` na volta. Para alvos
   conhecidos no build, uma chamada direta com o checkpoint mantido preservaria o comportamento; não foi escrito.
6. **`ctx->pc` por instrução.** O gerador escreve `ctx->pc = 0x...u;` antes de cada instrução; como `ctx` é memória
   visível às funções chamadas, o compilador não elimina essas gravações. Mudança no gerador do PS2Recomp + regeneração
   do AOT (que ainda não é reproduzível em clone limpo: 91 arquivos com patches).
7. **OpenGL por lote.** `native/original/graphics/gpu/gs_hw_backend.cpp:2480–2610`: por lote, ~25 chamadas `Uniform*`,
   até 6 `TexParameteri`, `BindVertexArray`/`BindBuffer` e `BufferData` com `kStreamDraw`; o caminho de volume de sombra
   (`COLCLAMP=0`) faz `DrawArrays` de 3 vértices com `TextureBarrier` entre cada triângulo. No quarto: ~130 lotes por
   quadro (38.472–39.294 por 5 s); a sessão de `texversoes` teve até 570.062 desenhos/s, 2–3 vezes o quarto. Candidatos:
   bloco de uniformes, objetos de sampler, buffer de vértices persistente. Ganho depende do item 2 mostrar a thread de
   vídeo saturada.

### Item 1 aplicado (09/12/2026, pedido do usuário)

`CMakeLists.original-aot.txt:102–107`: `target_compile_options(ps2EntryRunner PRIVATE /O1 /Ob1)` virou
`/O2 /Ob2 /bigobj`, com o comentário atualizado. `/bigobj` é preventivo: o `ps2EntryRunner` usa unity build em lotes de
32 arquivos (`PS2X_RUNNER_UNITY_BUILD_BATCH_SIZE`, `tools/PS2Recomp/ps2xRuntime/CMakeLists.txt:9`) e o inlining maior
pode passar do limite de seções do COFF (erro C1128); não se sabe se passaria sem ele. Sem compilação: não medidos o
tempo de build, o tamanho do executável, a memória do `cl.exe` por lote, o FPS nem diferenças de comportamento (o
código do EE não usa `/fp:fast`; `/O2` não muda a semântica de ponto flutuante do MSVC em relação a `/O1`).

### Build e smoke do item 1 (09/12/2026, pedido do usuário)

Build por `build/run-build-ee-o2-20261209.ps1` (cópia do roteiro de `texversoes`, fluxo da regra 6):
`analysis/build-ee-o2-20261209.exit` = `configure=0 flow-test-build=0 ctest=0 entry-runner-build=0`. Nenhum
`error C`, `fatal error`, `error LNK` nem `warning C` no log; CTest 4 de 4 (roda antes do `ps2EntryRunner` e não
exercita o código do EE). O `ps2EntryRunner` recompilou tudo: **1.856 s** (~31 min; os builds incrementais de 08/12
levavam 11–13 s), com o `cl.exe` chegando a ~1,3 GB no último lote. Runtime: **98.231.296 bytes** (era 92.825.088,
+5,8%), 01:03:04. O runtime anterior ficou em `build/baseline-20261209/` para A/B.

Smoke `build/smoke-ee-o2-20261209.ps1` (o mesmo de `smoke-pbo`, só a pasta muda), `exit=75` (teto do smoke, não
queda); nenhuma exceção no `game-stderr.log`; 20 eventos `[hang-game-pad]` (o smoke de referência `pbo` teve 15).

| Quadros 3000–4000 | `smoke-pbo` (08/12, `/O1`) | `smoke-ee-o2` (09/12, `/O2`) |
| --- | --- | --- |
| game_fps | 58,78–60,04 | 59,81–60,11 |
| flip_fps | 15,26–91,35 (instável por entrada do controle) | 58,45–59,74 |
| `game_cpu_pct` | 85–96 | 86–91 |
| vif1 / gif / vu1 (% da thread do EE) | 14–15 / 6 / 13 (3300–3600) | 14–15 / 6 / 12–13 |
| `worker_busy_pct` | 57–61 (3300–3600) | 60–67 |
| `present_us` (média da sessão) | ~2.000–2.090 | ~1.810–1.850 |

- `game_cpu_pct` é o tempo de CPU da thread do jogo (`GetThreadTimes`, `src/host/hang_diagnostics.h:120`) e fica
  perto de 90% também no teto de 60 FPS: a thread não dorme o tempo que sobra, então essa coluna não mede folga.
- VIF1, GIF e VU1 não mudaram: são código do runtime e do VU1, já compilados em `/O2` antes desta troca.
- **Não medido:** ganho de FPS (o smoke fica no teto do vsync), Mundo do Zurg, Pizza Planet, HUB e sessão humana.
  O teste que responde é jogar o Zurg com o runtime novo e, se preciso, com `build/baseline-20261209/` para comparar.

### Retorno em jogo e build com RetroAchievements (09/12/2026)

- Jogado com o runtime de 01:03:04: "teve melhorias pequenas" (relato). Sem contadores da sessão e sem dizer a fase.
- A branch `docs/performance-priority-list` recebeu `feat/retroachievements-launcher` (merge `704fc6f`; único conflito
  foi o fim deste arquivo, as duas seções mantidas). Build por `build/run-build-retro-o2-20261209.ps1`: `configure=0`
  (baixou o rcheevos `v12.5.0`), `flow-test-build=0` (258 s, inclui `rc_client.c`, `retroachievements.cpp` e
  `retroachievements_overlay.cpp`), `test-targets-build=1`: `LNK1104` ao gravar `Disney's Extreme Skate Adventure.exe`,
  aberto pelo usuário (PID 34188). O resto foi refeito sem o launcher por `build/run-build-retro-o2b-20261209.ps1`:
  `test-targets-build=0 ctest=0 entry-runner-build=0`, CTest 4 de 4, nenhum `error`/`warning C`. Runtime
  98.434.048 bytes, 01:35:53 (o `/O2` do EE não foi recompilado: só 6 s no `ps2EntryRunner`).
- Com o launcher fechado pelo usuário, `build/run-build-retro-launcher-20261209.ps1`: `launcher-build=0
  launcher-tests=0`, sem `error`/`warning C`; launcher 1.530.880 bytes, 01:38:12, com o texto "RetroAchievements".
- Não testado: conquistas com conta logada no jogo e o launcher novo aberto.

### Referências externas consultadas

- `ran-j/PS2Recomp` (projeto de origem): o README diz que o desempenho "é muito ruim para VU e GS" e não descreve
  flags, inlining nem ligação direta de chamadas. Títulos de PRs de desempenho, sem leitura do conteúdo: #285 "GS
  performance patch 1" (rascunho), #278 "reduce VU1 interpreter overhead", #250 "reduce FMAC flag packing and
  initialization work" e #245 "occupancy masks for VU pipeline queues" (fechados sem merge). Servem de ideia para o
  item 3; o VU1 deste projeto é AOT, não interpretado.
- ISO de GameCube (site de ROMs) não foi baixado: dados de jogo não podem entrar no repositório e o código é PowerPC,
  sem uso direto para o EE. O formato QB comum às duas versões já foi aproveitado
  ([comparação com o projeto em Rust](comparacao-desa-rust.md)).
- Posts do Reddit sobre emulação (Dolphin, 2015) e do r/360hacks: não lidos nesta data.

### Texto integral dos itens 3–7 substituídos no README

3. **Câmera lenta e quedas de FPS na gameplay:** o kick de VIF1/GIF segue síncrono (~298 ms por segundo na thread do EE); o caminho assíncrono de 08/12/2026 foi compilado, não mostrou ganho e foi retirado; no smoke de 08/12/2026 o VIF1 ocupa 15% da thread do EE no quarto do Toy Story.
4. **Ganhos de FPS já escritos:** compilar o caminho rápido do VIF1 para `UNPACK` com salto (formato dos vértices do jogo; relido em 08/12/2026 sem defeito encontrado) e jogar com `Flush`/`Sync` sem espera, conferindo piscadas e partes faltando.
5. **Travadas seguidas de aceleração e lentidão progressiva no Pizza Planet:** três correções na thread de vídeo em 08/12/2026: cache de texturas indexado por página da VRAM (jogado: lag bem menor, mas trava com os brinquedos ligados), leitura do quadro assíncrona (~3,9 → ~2,1 ms de espera por quadro) e versões anteriores de cada textura guardadas (~930 decodificações evitadas a cada 5 s em jogo). Compiladas, CTest 4/4 e smoke; Pizza Planet não jogado com as duas últimas.
6. **FPS fora de `ToyStory_Bedroom`:** o HUB registrou 18–27 FPS em 06/11/2026; a correção do cache de texturas (item 5) atua no mesmo gargalo da thread de vídeo, sem medição no HUB.
7. **Tempo de carregamento:** medir em jogo a entrada em fase com o descompressor nativo.

### O que **não** foi medido

Nada desta seção foi compilado ou executado. A ordem é estimativa por leitura (custo por instrução × frequência); a
ordem real sai do item 2. Ghidra não foi usado: nenhum endereço novo do ELF foi consultado.

## RetroAchievements no runtime (08/12/2026)

Integração da biblioteca oficial rcheevos (`rc_client`, tag `v12.5.0`) ao runtime AOT. Guia de uso em
[docs/retroachievements.md](retroachievements.md).

### Arquivos

- `src/host/retroachievements.h`/`.cpp`: cliente `rc_client`, fila HTTP em WinHTTP numa thread própria, leitura de
  memória (RDRAM `0x00000000`–`0x01FFFFFF`, scratchpad `0x02000000`–`0x02003FFF`), hash de PS2 por BCrypt MD5 e
  credenciais em `%LOCALAPPDATA%\HighSky\DisneysExtremeSkateAdventure\retroachievements.ini` (UTF-16, APIs
  `*PrivateProfileStringW`). Compila sem o PCH do runtime por incluir `<windows.h>`.
- `src/host/retroachievements_overlay.cpp`: cartões em raylib (Segoe UI com Latin-1, fonte padrão como reserva),
  até três visíveis, desenhados depois da UI de depuração e antes de `EndDrawing()`.
- `src/host/pc_runtime.cpp` (`PS2Runtime::run`): `initialize` antes da thread do jogo, `hostTick` + `drawOverlay` a cada
  quadro do host, `shutdown` depois do `join` da thread do jogo.
- `src/host/pc_scheduler.cpp` (`EeScheduler::processEvent`, `VBlankStart`): `rc_client_do_frame` depois de publicar
  o tick e a flag de vsync, antes de `completeVSync` e do callback de vsync do GS.
- `CMakeLists.legacy.txt`: biblioteca `DisneyRcheevos` com os `.c` de `src/`, `src/rapi/`, `src/rcheevos/` e
  `src/rhash/` (sem `rc_libretro.c` e `rc_client_raintegration.c`), via `FetchContent` ou `DISNEY_RCHEEVOS_DIR`;
  `ps2_runtime` passa a linkar `DisneyRcheevos`, `winhttp` e `bcrypt`.

### Decisões

- **Onde avaliar:** o `VBlankStart` é processado pela thread executora do EE, que é cooperativa: enquanto
  `processEvent` roda, nenhum código do guest roda, então as leituras do `rc_client_do_frame` veem um estado
  consistente. O vblank segue o relógio do host (reancorado), então o ritmo de avaliação é o de 60 Hz do console.
- **Hash:** o algoritmo da documentação da RetroAchievements para PS2 (nome do executável do `BOOT2` + conteúdo do
  executável). O fonte `rc_hash_ps2` não pôde ser lido (caminhos `src/rhash/hash.c` e `hash_disc.c` da branch
  `develop` deram 404 ao buscador); o detalhe "sem `cdrom0:\` e sem `;1`" vem da implementação de PS1/PS2 do rcheevos
  conhecida, não de leitura do fonte nesta sessão. `SYSTEM.CNF` extraído: `BOOT2 = cdrom0:\SLUS_206.07;1`.
  MD5 de `"SLUS_206.07"` + `original/extracted/SLUS_206.07` (2.390.920 bytes): `43468a2ace2d3c817945244499d8f94a`.
- **Credenciais:** login por senha só na primeira vez; o token volta para o `.ini` e a chave `password` é removida.
  `RC_INVALID_CREDENTIALS`/`RC_EXPIRED_TOKEN` limpam o token.
- **Hardcore desligado por padrão** (`hardcore=0`): o modo é fixado antes do login, então o evento
  `RC_CLIENT_EVENT_RESET` não é esperado e só é registrado no log.
- **Launcher sem tela de login:** a reforma do launcher em abas (`feat/launcher-layout`,
  `feat/window-mode-fps-limit`) ainda não está na `main`; uma aba nova aqui conflitaria com ela.
- Assinaturas da API conferidas em `include/rc_client.h` da tag `v12.5.0` (campos `score_softcore`,
  `num_core_achievements`, `points_core`, `rc_client_get_user_agent_clause`, `rc_client_server_error_t`).

### Build (08/12/2026)

Build do zero num diretório só do worktree `feat/retroachievements` (`build/port` do worktree), para não sobrescrever o
runtime do checkout principal, que estava em outra frente. As pastas geradas e não versionadas
(`src/generated-ghidra`, `src/generated-initial`, `src/recovered`, `native/original/{vu,iop}/generated`,
`tools/PS2Recomp`) entraram por junção apontando para o checkout principal; `build/guest-batches` e a
`DisneyOriginalIop.lib` do checkout principal por variável de cache; dependências já baixadas por
`FETCHCONTENT_SOURCE_DIR_*`. O rcheevos foi baixado pelo `FetchContent` (CHANGELOG no topo: `v12.5.0`).

`build/run-build-retroachievements-20261208.ps1`, log `analysis/build-retroachievements-20261208.log`:
`configure=0 flow-test-build=0 test-targets-build=0 ctest=0 entry-runner-build=0`; CTest 4 de 4;
`ps2EntryRunner` em 1.588 s (MSBuild serial); runtime `DisneySkateRuntime.exe` de 92.824.064 bytes, 18:43:17.
Nenhum `error C`/`error LNK` e nenhum aviso apontando os arquivos novos.

Duas falhas do CTest nas rodadas anteriores eram do diretório novo, não do código: os executáveis de
`graphics_driver`, `native_load_decompress` e `DisneyLauncherTests` ainda não tinham sido compilados (alvo
acrescentado ao script), e `DisneyNativeLoadDecompressTest.exe` saiu com `0xc0000135` por falta das DLLs do FFmpeg em
`dist/native-tools/Release` (no checkout principal elas já estavam lá; copiadas de
`build/port/ThirdParty/ffmpeg-prefix/src/ffmpeg_external/bin`).

### O que **não** foi medido

- `runtime_flow_test` passa a linkar o rcheevos (depende de `ps2_runtime`), mas nenhum teste exercita o módulo.
- Nenhuma sessão: login, identificação do jogo, desbloqueio, overlay e encerramento com requisição em andamento
  (o `shutdown` descarta a fila e espera a requisição corrente, com timeouts de 10–15 s do WinHTTP).
- A página `retroachievements.org/game/20532/hashes` respondeu 403 com verificação anti-bot. O hash foi conferido
  pelo endpoint público que os emuladores usam, `dorequest.php?r=hashlibrary&c=21` (biblioteca de hashes de PS2):
  `"43468a2ace2d3c817945244499d8f94a":20532`, o jogo do port. Isso confirma também o algoritmo de hash usado.
- O comportamento do servidor com o user agent `DisneysExtremeSkateAdventurePort/0.7.0` no hardcore.

### Teste de ponta a ponta e branch paralela (08/12/2026)

- A `fix/menu-ring-and-panel-frame` (`sqrt.s` e moldura do menu) foi juntada na `feat/retroachievements`; o único
  conflito foi neste arquivo (as duas seções novas no fim), resolvido mantendo as duas. `python scripts/patch_sqrt_ft.py`
  sem `--apply` sobre a árvore gerada: `{'ok': 439}`, nenhum arquivo a corrigir.
- O histórico embutido do launcher (`docs/releases/0.7.0.md`, `## Histórico de versões`) ganhou a conquista como
  primeiro tópico da 0.7.0, sem mudar a versão; primeiro porque a tela Atualizações mostra só 4 tópicos por versão
  (`kHistoryTopicsPerRelease`).
- Build `build/run-build-e2e-20261208.ps1` (o mesmo script, com `DisneySkateLauncher` no passo de testes), log
  `analysis/build-e2e-20261208.log`: tudo `=0`, CTest 4/4, runtime de 92.824.576 bytes e launcher de 1.475.072 bytes.
  Launcher e runtime copiados para o checkout principal (`Disney's Extreme Skate Adventure.exe` e
  `runtime\DisneySkateRuntime.exe`, integridade média reaplicada); os anteriores ficaram em
  `build\backup-pre-retroachievements-20261208\`.

### Login pelo launcher (08/12/2026)

Substitui a edição manual do `.ini`: a conta passa a ser conectada pelo launcher, de forma opcional.

- `src/launcher/retroachievements.{h,cpp}` (em `DisneyLauncherCore`): caminho do `.ini` (o mesmo do runtime, ou
  `DISNEY_RA_CONFIG`), leitura/gravação de `username`, `token`, `hardcore` e `enabled` em UTF-16 (o arquivo é criado
  com BOM para as APIs `*PrivateProfileStringW` não gravarem ANSI), remoção da chave antiga `password`, e o login:
  `POST https://retroachievements.org/dorequest.php` com `r=login2&u=…&p=…` (mesmo pedido de
  `rc_api_init_login_request` do rcheevos `v12.5.0`), TLS 1.2 ou mais novo, resposta lida mesmo com HTTP 401 porque a senha errada vem como JSON
  (`"Code":"invalid_credentials"`). O corpo com a senha é zerado com `SecureZeroMemory` depois do envio.
- `src/launcher/retroachievements_dialog.{h,cpp}` (no executável): janela modal escura com usuário, senha, modo
  hardcore, "Criar conta no site" (abre `https://retroachievements.org/`), e no estado conectado "Sair da conta" e
  "Ver conquistas no site" (`/game/20532`). O login roda numa thread e devolve o resultado por mensagem; a janela não
  fecha enquanto ele está em andamento (timeouts de 8–15 s). O checkbox perde o tema visual (`SetWindowTheme`) para
  aceitar a cor do texto.
- `src/launcher/app.cpp`: quadro **Conquistas · RetroAchievements** na tela Pronto para jogar, preso logo acima dos
  quatro botões de baixo (o texto legal sobe quando falta espaço com aviso no topo), com o estado da conta e o botão
  **Entrar / criar conta** ou **Gerenciar conta**; `applyGameEnvironment` passa `DISNEY_RA_CONFIG` ao runtime.
- `src/host/retroachievements.cpp`: o runtime não cria mais o `.ini` nem aceita senha; sem arquivo ou sem token só
  registra no log e segue sem conquistas. Token recusado (`RC_INVALID_CREDENTIALS`/`RC_EXPIRED_TOKEN`) é apagado e o
  aviso na tela pede o login de novo pelo launcher.
- Testes (`src/launcher/tests/launcher_tests.cpp`, `testRetroAchievements`): corpo do pedido com percent-encoding
  UTF-8, resposta de sucesso, senha errada, HTML e resposta sem token, gravação/leitura do `.ini` e remoção da chave
  `password`.

**Build (08/12/2026):** commit `b03ba46`, mesmo script `build/run-build-e2e-20261208.ps1`: tudo `=0`, CTest 4/4;
`DisneyLauncherTests` rodado de novo à parte em `build/port` com saída 0 (inclui `testRetroAchievements`). Launcher de
1.510.912 bytes e runtime de 92.822.528 bytes copiados para o checkout principal, integridade média reaplicada.
Rodado em `%TEMP%`, o mesmo teste falha nas pastas temporárias: o executável herda a integridade baixa do worktree e
não grava lá; não é defeito do código.

**Primeiro uso (relato com print, 08/12/2026):** login real funcionou ("Conectado como" com a conta do jogador). Dois
defeitos na janela conectada: "Fechar" ficava por cima de "Ver conquistas no site" (a posição era a do estado
desconectado, com "Entrar" ao lado) e a dica do modo hardcore era cortada em uma linha. `refresh()` agora move
"Fechar" para a borda direita quando conectado, a dica ganhou duas linhas e a janela 12 px a mais; não compilado.

**Não medido:** o layout do quadro na tela antiga; o jogo com a conta conectada (a resposta do `login2` foi tirada do
parser do rcheevos, `rc_api_process_login_response`, não de uma chamada feita nesta sessão); o endereço de cadastro
aponta para a página inicial do site porque o caminho exato da página de criação de conta não foi conferido.

### Quadro Conquistas no launcher novo (08/12/2026, branch `feat/retroachievements-launcher`)

Com o layout novo do launcher na `main` (PR #13), o trabalho de `feat/retroachievements` foi trazido para a branch
nova `feat/retroachievements-launcher`, criada da `main` atualizada. Conflitos: este arquivo (a seção das conquistas foi
para o fim, depois do layout, do anel de fotos e da moldura) e `src/launcher/app.cpp` (enum de ações com os dois lados;
`drawReady` ficou o do layout novo).

- `drawReady`: o quadro virou um cartão de 104 px lógicos (título, conta ou aviso de que é opcional, botão de largura
  inteira **Entrar / criar conta** ou **Gerenciar conta**) desenhado sob a capa nítida da direita, com a largura dela,
  quando cabe até 12 px acima do rodapé; senão entra na coluna da esquerda, abaixo do checklist, e empurra **Abrir pasta
  do jogo**. Na janela mínima (1040×740) com e sem aviso no topo a conta dá o lugar sob a capa.
- A janela de login já tinha a correção dos botões (`8b90609`).

**Build (08/12/2026):** commit `df1f20d`, `build/run-build-e2e-20261208.ps1`: tudo `=0`, CTest 4/4; launcher de
1.530.880 bytes e runtime de 92.825.088 bytes copiados para o checkout principal (integridade média reaplicada);
anteriores em `build\backup-pre-retroachievements-launcher-20261208\`.

**Não medido:** a aparência do cartão na tela, a quebra do texto na largura da capa (cerca de 250 px) e o caso da coluna
da esquerda.

**Histórico do launcher (pedido do jogador, 08/12/2026):** o tópico das conquistas saiu da 0.7.0 e virou a primeira
entrada de uma subseção `### 0.8.0` (sem data) em `docs/releases/0.7.0.md`. A versão do launcher continua 0.7.0; a troca
para 0.8.0 fica para uma branch própria. Efeitos esperados até lá, não conferidos na tela: a linha 0.8.0 aparece em
Atualizações marcada "nova" (`compareVersions` com 0.7.0) com link para uma release que ainda não existe, e o cartão de
novidades da página Jogar (`history_.front()`) passa a mostrar a 0.8.0.

### Som de conquista (10/12/2026)

Branch `feat/achievement-sound`. Relato do jogador: a primeira conquista foi desbloqueada em jogo, com o cartão na tela,
mas sem nenhum som.

- `Notification` ganhou o campo `sound` (`NotificationSound`: `None`, `AchievementUnlocked`, `GameCompleted`). Só
  `RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED` e `RC_CLIENT_EVENT_GAME_COMPLETED` pedem som; login, placares e conexão
  continuam silenciosos.
- `src/host/retroachievements_overlay.cpp` sintetiza os dois sons (PCM de 16 bits, mono, 44,1 kHz; notas com dois
  harmônicos e decaimento exponencial) no primeiro uso e toca com `PlaySound` do raylib quando o cartão entra na tela,
  mixado com o áudio do jogo, a 60% do volume. Nenhum arquivo de áudio é distribuído.
- `releaseOverlaySounds()` é chamado em `PS2Runtime::run()` depois de `DisneyCheevos::shutdown()`, antes de
  `CloseAudioDevice()`.
- Prévia em WAV gerada por um script Python com as mesmas notas e fórmulas, fora do repositório.

**Build (10/12/2026):** `build/run-build-achievement-sound.ps1`, log em
`analysis/build-achievement-sound-20261210.log`: tudo `=0`, CTest 5/5, manifesto atualizado e verificado; runtime de
98.873.856 bytes, com o anterior em `build\backup-pre-achievement-sound-20261210\`. A primeira tentativa parou no link
(`LNK1104`) porque o jogo estava aberto.

**Em jogo (10/12/2026):** o jogador relatou que o som funcionou.

**Notas da versão:** o som entrou no verbete 0.9.0 de `docs/releases/0.9.0.md`, sem mudar o número da versão; o
launcher embute esse arquivo. Launcher recompilado (`build/run-build-achievement-sound-launcher.ps1`): testes do
launcher, manifesto atualizado e verificado, todos `=0`; o texto novo está dentro do executável (1.602.048 bytes).
A aparência na tela Atualizações não foi conferida.

**Não medido:** o volume em relação à música e aos efeitos (sem relato específico) e a fanfarra de jogo concluído.

## Widescreen 16:9 e texturas HD (09/12/2026)

Branch `feat/widescreen-hd-textures`. Compilado em 09/12/2026 (runtime e launcher, CTest 4/4,
`analysis/build-widescreen-20261209.log`). **Não jogado:** nenhum dos dois recursos rodou em jogo.
A troca das texturas HD descrita abaixo foi compilada em seguida (CTest 4/4,
`analysis/build-hdfilter-20261209.log`) e rodou 1.500 quadros em escala 2x com 16:9 e HD ligados
(`analysis/smoke-hdfilter-20261209`): o renderizador GPU iniciou sem erro de shader e o log do widescreen apareceu.
A imagem **não foi conferida**.

### Widescreen

- O jogo já tem o modo: `scripts\camera.qb` define `screen_setup_standard` (`SetScreen Aspect = 1.3333 angle =
  camera_fov`, 72°) e `screen_setup_widescreen` (`Aspect = 1.7778 angle = widescreen_camera_fov`, 88,18°). O menu
  de opções oferece os dois (`gamemenu.q:3370`), e `career_post_load` reaplica a escolha ao carregar um save.
- A janela mostrava o quadro na proporção do framebuffer, então o 16:9 do jogo aparecia espremido.
- `DISNEY_WIDESCREEN=1` agora faz duas coisas:
  - `src/host/mod_idiomas.cpp` reconstrói o `qb.pre` (com ou sem mod de idioma): `widenStandardCamera` troca a
    instrução de `screen_setup_standard` pela 16:9, no mesmo tamanho; `applyWidescreenOnLevelStart` insere a mesma
    instrução no começo de `GameFlow_Startup` (`scripts\GAMEFLOW.qb`), sem mexer nos flags gravados no save.
  - `src/host/pc_runtime.cpp` exibe o quadro em 16:9 e abre a janela em 854×480.
- Conferido offline nos bytes do disco: a sequência 4:3 está em `camera.qb`, a 16:9 de `screen_setup_widescreen` é
  idêntica à constante usada, e o cabeçalho de `GameFlow_Startup` (checksum `d8a99b78`) é seguido de fim de linha.
- Launcher: **Vídeo → Proporção da tela**, 16:9 por padrão (`widescreen=` no ini).
- Log esperado: `[widescreen] 16:9 aplicado aos scripts de camera`.
- **Não medido:** se a câmera abre em todas as fases e no menu; HUD, menus 2D, vídeos e telas de loading são
  esticados para 16:9 (o jogo não os corrige); custo de desenhar um campo de visão maior nas fases pesadas.

### Texturas HD

- Primeira versão (compilada, descartada no mesmo dia): pacote de PNGs numa pasta `texturas`, com opção de exportar
  as originais. O responsável recusou: HD tem que funcionar sozinho, sem arquivos, exportação ou pasta.
- Versão atual, em `gs_hw_backend.cpp`: com `DISNEY_TEXTURES=1`, o fragment shader troca o filtro bilinear do GS por
  `hdTexel`: Catmull-Rom 4×4 mais realce leve (0,5 × a diferença para o bilinear), limitado entre os quatro texels
  vizinhos para não criar halos. Vale para texturas diretas e com paleta.
- Só entra em desenhos que o jogo já filtra (`linearFilter`) e que leem imagem da VRAM; alvos de render, leitura de
  profundidade e amostragem por ponto ficam como no PS2. Respeita a faixa de texels dos sprites (`vUVClamp`).
- Opção nativa: **Vídeo → Texturas** (Originais / HD), HD por padrão, `textures=hd|original` no ini; um
  `textures=export` antigo vale como HD. Só com o renderizador GPU.
- Não cria detalhe que não existe na arte do PS2: o ganho é de nitidez nas texturas ampliadas.
- **Não medido:** o visual e o desempenho. Conferir bordas de sprites e fontes, emendas de
  texturas ladrilhadas, transparências e o custo de 16 amostras por pixel nas fases pesadas (Pizza Planet, Zurg).

### Retorno do responsável (09/12/2026)

- Widescreen: funcionou.
- Texturas HD: nenhuma diferença visível. O filtro está ativo no que o jogo desenha com bilinear
  (`gs_frontend.cpp` liga `linearFilter` pelo `MMAG`/`MMIN`), mas um Catmull-Rom limitado aos texels vizinhos fica
  muito próximo do bilinear e não cria detalhe. Um ganho visível pede texturas ampliadas por IA; não implementado.

## Tela cheia com faixas pretas (09/12/2026)

- Relato com print (1920×1080): faixas pretas de cerca de 16 px à esquerda e 20 px embaixo; imagem 16:9 calculada
  para uma tela de ~1060 linhas.
- Causa, por leitura: `pc_runtime.cpp` chamava `SetWindowSize(monitor)` com a janela ainda decorada. O Windows limita
  a altura de uma janela com moldura, o `WindowSizeCallback` da raylib gravava essa altura menor em
  `CORE.Window.screen`, e `ToggleFullscreen` a mantinha (em tela cheia o callback não atualiza mais o tamanho).
- Correção: `SetWindowState(FLAG_WINDOW_UNDECORATED)` antes do `SetWindowSize`.
- Compilado em 09/12/2026 (CTest 4/4, `analysis/build-icon-20261209.log`). **Não jogado.**

## Ícone do runtime (09/12/2026)

- O runtime não tinha recurso de ícone, então a barra de tarefas mostrava o ícone genérico.
- Novos `src/host/game.ico` (16 a 256 px, no estilo do logo da barra lateral do launcher: quatro linhas nos tamanhos
  grandes, "EXTREME SKATE" nos médios e "ES" nos pequenos) e `src/host/game.rc`, com o recurso `GLFW_ICON`, que o
  GLFW usa na janela; `CMakeLists.original-aot.txt` adiciona o `.rc` ao `ps2EntryRunner`.
- A pedido do responsável, o launcher (janela, barra de tarefas, `.exe` e instalador) usa o mesmo ícone:
  `src/launcher/app.ico` é cópia de `game.ico`. A arte antiga virou `logo.ico` e continua só na barra lateral, ao
  lado do nome do jogo.
- Compilado em 09/12/2026 (CTest 4/4); os bytes do ícone estão nos dois executáveis. O visual na barra de tarefas
  **não foi conferido**.

## Prioridade de desempenho (09/12/2026)

Pedido: dizer qual item do plano de desempenho rende mais. Só leitura do repositório; nada foi compilado nem
medido em jogo. O EE, o VIF1, o VU1 e o GIF dividem uma thread só.

Ordem:

1. **Medir o Mundo do Zurg** (item 4 do `README.md`). Não rende FPS, mas decide o resto: se a thread de vídeo
   (`worker_busy_pct`) saturar antes da thread do EE, o item 9 (OpenGL por lote) passa à frente.
2. **VIF1/VU1 em outro núcleo** (item 6). Maior aposta enquanto a thread do EE for o gargalo. No quarto do Toy Story
   `vif1_pct` é 14–15 e `vu1_pct` 12–13; quanto essas parcelas se sobrepõem não foi conferido, e a fração no Zurg é
   desconhecida.
3. **VU1 com contabilidade por bloco** (item 5).
4. **Chamadas diretas e `ctx->pc`** (itens 7 e 8).

Sobre o kick assíncrono de 08/12/2026
([registro](#kick-assíncrono-de-vif1gif-08122026-branch-perfvif1-kick-travadas-compilado-ctest-44-smoke-sem-ganho-mensurável)):
ele já levava a cadeia VIF1 → VU1 → GIF para uma thread de trabalho, e o smoke usado para compará-lo ficou no teto
de 60 FPS nas três variantes. O resultado é inconclusivo, não uma prova de que a divisão não rende. Uma nova
tentativa precisa de uma cena abaixo de 60 FPS e de um contador do tempo de espera nas barreiras.

Texto anterior do item 6 no `README.md`: "**Kick de VIF1/GIF síncrono:** 15% da thread do EE no quarto do Toy Story;
o caminho assíncrono foi retirado sem ganho e o caminho rápido de `UNPACK` com salto continua sem compilar."

## VIF1/VU1 em thread própria e chamadas diretas (09/12/2026)

Pedido: seguir a ordem da seção "Prioridade de desempenho" sem medir o Zurg nem abrir o jogo, e compilar no fim.

### Thread de gráficos (`native/original/graphics/async_gfx.{h,cpp}`)

Reescrita a partir do registro do kick assíncrono de 08/12/2026 (o código daquela tentativa não foi commitado). Diferenças:

- Ligada por padrão: `PS2Runtime::run` chama `async_gfx::start` e `shutdown`. Sem `start` (testes, replay) tudo é
  síncrono. Não há variável de ambiente.
- Um kick em um canal que ainda tem job pendente espera esse job antes de tocar nos registradores, para a conclusão
  antiga não sobrescrever `QWC`/`CHCR` do envio novo. Fila, portanto, limitada a um job por canal.
- A thread recebe o `MXCSR` da thread do EE em cada job.
- O estado fica alocado sem destrutor, para um `std::exit` sem `shutdown` não terminar em `std::terminate`.

Barreiras em `native_memory.cpp`: leitura de `0x10003000–0x1000A0FF`, `0x1000E000–0x1000E0FF`, `0x1000F520` e
`0x1000F590`; escrita nos registradores e FIFOs de GIF/VIF, no canal do VIF0, em `D_CTRL` e `D_ENABLEW`; memória do
VU1; registradores privilegiados do GS (exceto escrita em `IMR`); `processPendingTransfers`, `submitGifPacket` e os
dois caminhos nativos de GIF. Os callbacks `MSCAL`/`MSCNT` (`pc_runtime.cpp`) recebem o `FBRST` junto com o job e
devolvem os bits D/T na conclusão. O evento `EeEventType::Dmac` (`pc_scheduler.cpp`) aplica a conclusão e chama os
handlers de DMAC.

Ao fechar o jogo o `stderr` recebe `[async-gfx] jobs=N worker_ms=N ee_wait_ms=N`. `worker_ms` bem maior que
`ee_wait_ms` indica sobreposição real; valores próximos indicam que o jogo espera o 3D logo depois de cada envio.

### VU1 e chamadas de função

- `CMakeLists.original-aot.txt`: os fontes gerados do VU compilam com `/Ob3` em Release (o aviso `D9025` sobre
  `/Ob2` é esperado). Precisa de `TARGET_DIRECTORY ps2_runtime`; sem ele o CMake ignora a propriedade. A
  contabilidade por bloco não foi feita.
- `PS2Runtime::dispatchGuestBranch`: quando o alvo está na tabela recompilada e o diagnóstico de travamentos está
  desligado, uma única leitura substitui `canRunGuestCode` + `lookupFunction`.

### Vazamento de memória (só leitura)

Conferidos em `gs_hw_backend.cpp`: texturas (poda acima de 6.000), versões de textura (limite com descarte em FIFO),
paletas e cache de CLUT (com limite), alvos de desenho (um por `FBP`, destruído antes de recriar), buffers de leitura e
fences, listas de upload (cortadas) e uploads órfãos (4). Filas do agendador, causas de DMAC e a fila do worker de
vídeo são esvaziadas ou limitadas. Nenhum vazamento encontrado. O consumo de memória em uma partida não foi medido.

### Validação

`build/run-build-vuthread-20261209.ps1`: `configure=0 test-targets-build=0 ctest=0 entry-runner-build=0`, CTest 5 de 5.
Teste novo `tests/native_async_gfx_test.cpp`: 20 envios DMA do VIF1 sem a thread e 2.000 com ela, comparando memória
do VU1, `D_STAT`, `CHCR` e a causa de DMAC, com o buffer de origem sobrescrito logo após o envio. O runtime anterior
está em `build/baseline-pre-async/`.

### Relato de jogo (10/12/2026)

Com o runtime recompilado: "melhorou um pouco". Sem contadores, sem FPS e sem lista de fases testadas.

### O que **não** foi medido

Na implementação o jogo não foi aberto. FPS, imagem, áudio, travamentos e o ganho em qualquer fase são desconhecidos. O teste não
cobre `MSCAL`, XGKICK, o GS nem cadeias com tag de IRQ.

Texto anterior dos itens 5–7 do `README.md`:

5. **VU1 recompilado com contabilidade por instrução:** cada instrução confere o orçamento e grava a prontidão de cada componente na memória (~12,5 ns por ciclo do VU, 13% da thread do EE). Próximo passo: calcular as esperas do pipeline na recompilação e conferir o orçamento por bloco.
6. **Kick de VIF1/GIF síncrono (maior aposta de ganho):** 15% da thread do EE no quarto; levar VIF1/VU1 a outro núcleo, após o item 4. O teste assíncrono ficou no teto de 60 FPS, sem conclusão ([detalhe](docs/historico-tecnico.md#prioridade-de-desempenho-09122026)). `UNPACK` com salto segue sem compilar.
7. **Toda chamada de função passa pelo despachante:** cada `jal` faz checkpoint, duas consultas à tabela, anel de diagnóstico e guarda de profundidade; chamadas diretas a funções conhecidas podem ir direto ao alvo.

## Versão 0.8.0 do launcher (10/12/2026)

- Versão em `src/launcher/version.h`, `launcher.rc`, `launcher.manifest` e `installer/DisneySkateLauncher.iss`; nomes
  de pacote atualizados em `installer/LEIA-ME.md`, `docs/BUILDING.md`, `docs/DISTRIBUTION.md` e `docs/launcher.md`.
- `IDR_RELEASE_NOTES` passa a embutir `docs/releases/0.8.0.md`; a subseção `### 0.8.0` saiu de
  `docs/releases/0.7.0.md`. Os cinco tópicos anteriores viraram quatro (a tela mostra no máximo quatro por versão), com
  o desempenho em primeiro.
- Não compilado, não empacotado e sem Release publicada: os passos de download do `README.md` continuam na 0.7.0.

## Vídeos da Disney e da Toys for Bob piscando (10/12/2026)

Relato: `DI_LOGO.PSS` e `TFBLOGO.PSS` piscam; `ATVI.PSS` não.

**Reprodução:** `DISNEY_PRESENT_DEBUG=1 DISNEY_PRESENT_DUMP=3` (grava em `run26/`). Do present ~1090 ao ~2530, um
quadro sim e outro não sai preto, igual no runtime anterior à thread de gráficos.

**Observado** (`GOW_GS_HW_DUMP=1500 GOW_GS_HW_DUMPALL=1`): a cada vblank o jogo limpa um dos buffers (`fbp` 0 ou 80,
scissor 640×240) e desenha o sprite do vídeo com textura em `TBP 0x1400`, enviada por transferências de 16×16.

**Causa (por leitura do código):** `0x1400` fica na linha 256 de `fbp 80`. Se esse render target já desenhou mais de
256 linhas, `findReinterpretSource` considera que a textura está dentro dele; `uploadedSinceDraw` deixa de barrar assim
que o alvo recebe outro desenho (de só 240 linhas), e o sprite amostra a sobra preta. A altura do alvo não foi lida em
execução.

**Correção** (`native/original/graphics/gpu/gs_hw_backend.cpp`): `noteUploadInsideTargets` guarda em cada render target o
intervalo de blocos que uma transferência escreveu depois do primeiro bloco dele; `findReinterpretSource` ignora o alvo
nesse intervalo até um desenho alcançar essas linhas de novo.

**Validação (10/12/2026):** `ps2EntryRunner` Release sem erros (`analysis/build-intro-flicker-20261210.log`); nova
captura de 70 s com os mesmos parâmetros sem a alternância (restam os intervalos pretos entre vídeos e dois quadros
isolados perto do present 1773); relato do jogador: "resolvido".

**Não validado:** filmes de fase e as passagens que leem render targets como textura (sombras, neblina). A tela
Atualizações da 0.8.0 passou a ter o tópico das aberturas como segundo; widescreen, Texturas HD, tela cheia e ícone
foram fundidos no quarto.

Launcher 0.8.0 compilado em 10/12/2026 com os testes do launcher sem falhas (`analysis/build-launcher-080-20261210.log`);
um teste de link foi ignorado por falta de privilégio. Sem pacote nem Release publicada.

## Mod de idiomas: telas do memory card em inglês (10/12/2026)

Relato: ao salvar, carregar e gerenciar saves, as mensagens de sucesso apareciam em inglês.

Causa: as traduções são restritas por arquivo QB, e `Delete successful.` e outras mensagens também existem em
`scripts\MEMCARD.qb`, para o qual só havia entradas em `MEMCARDMESSAGES.qb`. Os títulos `SAVE GAME`, `LOAD GAME` e
`Create new` não tinham entrada.

Correção: 51 entradas novas em `mods/idiomas/textos/pt-BR.tsv` e em `fr.tsv` (títulos, confirmações, resultados,
botões e espaço livre). `Yes` e `No` continuam em inglês por estarem em `nao-traduzir.txt` (o jogo os compara).

Validação: `idiomas.py conferir` ok e `simular` com 1.043 strings trocadas em 25 arquivos, 0 problemas, nos dois
idiomas. O runtime lê os `.tsv` ao abrir; nada foi compilado. Não conferido em jogo (inclusive se os textos mais
longos cabem nas caixas). O tópico no histórico da 0.8.0 só aparece no launcher depois de recompilá-lo.

## Opção Sair do Jogo no menu principal (10/12/2026)

Pedido: o disco de PS2 não tem como sair do jogo; no PC, em tela cheia, faltava uma opção no menu.

Menu: `create_main_menu`, em `Levels\SkateShop\SkateShop_scripts.qb` (`\pre\SkateShop.pre`).
`detail::addQuitGameOption` (`src/host/mod_idiomas.cpp`) altera o QB em memória, com ou sem o mod de idiomas:

- `create_menu_bg ... num_items = <num_items>` vira `num_items = 7` (mesmo tamanho), para a moldura ter uma linha a mais;
- um `main_menu_add_item` "Quit Game" entra depois de "Options" (282 bytes). Ele abre `create_error_box` com título
  `QUIT?`, texto `Quit the game?` e os botões `Cancel` (primeiro, volta a `create_main_menu`) e `Quit`
  (`go_to_xbox_dashboard`, de `NET.qb`). Não usa `menu_confirm_quit` porque os botões dele são `Yes`/`No`,
  que ficam sem tradução (`nao-traduzir.txt`).

Saída: `go_to_xbox_dashboard` chama a função de script `GotoXboxDashboard`, que no ELF de PS2 é um `return 1` vazio
em `0x23a188`; a única referência a esse endereço é a tabela de funções de script (`0x2ffff4`, sem `jal`/`j`).
`src/host/guest_entries.cpp` registra ali `disneyQuitGame`, que chama `requestStop()`, o mesmo encerramento de fechar
a janela. Não há gravação automática: progresso não salvo se perde.

Textos: a inserção acontece antes da tradução; `pt-BR.tsv` e `fr.tsv` ganharam 5 entradas cada, restritas a esse QB.
`idiomas.py` ganhou `add_quit_game`, espelho da função C++, usado por `comparar`; `conferir` aceita os textos novos.

Validação offline: `add_quit_game` aplicado ao QB extraído do disco, retokenizado sem erro, saltos conferidos,
5 strings traduzidas em cada idioma, decompilado com `qb_tool.py` mostrando o item no lugar esperado; `conferir` ok
nos dois idiomas.

Build de 10/12/2026: `ps2EntryRunner` e `runtime_flow_test` compilados (código 0,
`analysis/build-quit-game-20261210.log`); `--atualizar-manifesto` e `--verificar` sobre 7.569 arquivos, pacote
pronto. Executável anterior guardado em `build/backup-pre-quit-game-20261210/`.

O que **não** foi feito: rodar o CTest, `mod_idiomas_offline_test`/`comparar` e jogar
(aparência do menu com 7 linhas, caixa de confirmação, voltar com Cancelar e o fechamento).

## Custo por chamada do VU0 (10/12/2026)

Relato: quedas de FPS ao deslizar por rampas. Branch `perf/vu0-call-overhead`.

### Medição que motivou

Log de uma sessão de 32 minutos de 10/12 com o diagnóstico de travamentos ligado (que distorce os tempos), 1.803
amostras de 1 s com o jogo ativo: abaixo de 50 FPS em 73% e abaixo de 30 em 17%. A fração `vu0=` de
`[hang-progress]` sobe quando o FPS cai: 7% (57–60 FPS), 13% (40–45), 22% (25–30), 27% (15–25), com 33–60 mil
chamadas por segundo. O log não marca quando o personagem está numa rampa.

### Causa (leitura do código)

`VU1Interpreter::run` (`native/original/vu/ps2_vu1_core.cpp`), em cada chamada do VU0, zerava dois buffers de 16 KB
na pilha, copiava 4 KB de código e 4 KB de dados para eles e copiava os dados de volta. Além disso,
`lookupCompiledVu0Program` usa o ponteiro do código como parte da chave do cache e recebia o endereço da cópia na
pilha: quando a profundidade da pilha mudava, o hash FNV-1a dos 16 KB era recalculado.

### Correção

- O código do VU0 não é mais copiado: o cache recebe o ponteiro da própria memória de código, estável, e a imagem de
  16 KB só é montada quando o hash precisa ser calculado (mudança de geração do microcódigo).
- Os dados usam uma janela de 16 KB `thread_local`; só os 4 KB reais são copiados na ida e na volta. Os 12 KB de cima
  continuam zero porque todos os acessos da imagem VU0 gerada passam por `qaddrV0`, que mascara em `0xFFF`.
- O VU1 não muda de comportamento; deixa de reservar os 32 KB de pilha que não usava.

### Pendente

Compilado em 10/12 junto com a seção seguinte (CTest 5/5, que inclui `testVu0CollisionKernel`,
`testVu0BudgetSlices` e `testVu0DataMemory`). Falta uma sessão na mesma rampa com o diagnóstico ligado e desligado.
O ganho não foi medido.

## Teste de visibilidade sem o VU0 (10/12/2026)

`FUN_001624c0` diz se uma esfera (centro em `$a0`, raio em `$f12`) está escondida por um dos oclusores ativos e soma
`$a1` ao contador do primeiro que a esconde. No log de 10/12 chegava a ~25% do tempo nas amostras de 15–25 FPS.

### Os dois caminhos do jogo (leitura do código gerado)

- `0x2FD40C != 0`: microprograma VU0 `0x458`. `0x2FD408` é a contagem. `FUN_001616f8` monta os registros em
  `0x365CC0` (0x70 bytes, cinco planos em `+0x10`, contador em `+0x60`), copia os planos para a memória do VU0 e roda
  o programa `0x30`, que grava um registro sentinela no fim e transpõe os dados em grupos de quatro.
- `0x2FD40C == 0`: laço escalar na FPU (`0x16254c`–`0x1625f8`), lendo do scratchpad se `0x2FD410 != 0`.

O programa `0x458` devolve o primeiro registro em que, nos cinco planos, `(((d + r) + nx*x) + ny*y) + nz*z` tem o bit
de sinal ligado, e o EE credita o contador em RDRAM.

### Correção

`src/host/native_visibility.cpp`, registrado em `0x1624c0`: com `0x2FD40C != 0`, faz a conta acima em C++, na mesma
ordem e com arredondamento para zero, lendo e escrevendo os registros em RDRAM; com a flag zerada, chama o corpo
original. A montagem dos oclusores (incluindo o programa `0x30`) continua igual. `native/original/occlusion.cpp`
não foi usado: ele porta o caminho escalar, cuja ordem das somas é outra.

### Teste

`testNativeOccluderMatchesVu0` (`tests/runtime_flow_test.cpp`) prepara oclusores com o programa `0x30`, roda o
`FUN_001624c0` original e o nativo com as mesmas esferas e exige o mesmo retorno e os mesmos contadores, com 0, 1, 3,
4 e 7 oclusores.

### Pendente

Build de 10/12/2026 (`analysis/build-vu0-20261210.log`, já com o commit do Sair do Jogo na branch): alvos de teste,
CTest 5/5 (inclusive `PASS: native occluder test matches the VU0 path`) e `ps2EntryRunner`, todos com código 0.
`--atualizar-manifesto` e `--verificar` passaram sobre 7.569 arquivos. Executável anterior guardado em
`build/backup-pre-vu0-20261210/`.

O jogo não foi aberto (pedido do responsável): nada conferido em jogo e o ganho não foi medido.

## Envio em bloco para a GPU e LTCG (10/12/2026)

Pedido depois de um teste sem ganho de FPS com as mudanças do VU0: itens 1 e 5 de uma análise da arquitetura.

### Envio dos primitivos (`native/original/graphics/gpu/native_gpu_worker.cpp`)

Cada primitivo atravessava a fila como um `GSPrimitiveBatch` completo (três vértices mais todo o `GSDrawState`),
cerca de 31 mil por quadro. Agora cada bloco de até 256 guarda cada estado distinto uma vez (comparado byte a byte,
como o backend já faz) e cada primitivo guarda só os vértices e o índice do estado. A thread de vídeo remonta o
`GSPrimitiveBatch`, copiando o estado só quando ele muda; ordem, backend e formato de captura não mudam.

As chamadas de desenho do OpenGL **não** diminuem: o backend já juntava primitivos de mesmo estado. O ganho esperado
é só o de copiar menos memória entre as threads, menor do que a análise inicial supunha.

### LTCG e PGO (`CMakeLists.original-aot.txt`)

- `DISNEY_LTCG` (ligado): otimização entre arquivos em `ps2_runtime` e `DisneyNativeGpu`. O código EE recompilado
  fica de fora para o link não crescer demais.
- `DISNEY_PGO` (`off` por padrão): `instrument` gera um executável que grava `DisneySkateRuntime-session!N.pgc` em
  `runtime/` ao ser fechado (`main.cpp` chama `PogoAutoSweepA`, porque a saída por `std::_Exit` não gravaria nada);
  depois de jogar, juntar com `pgomgr /merge DisneySkateRuntime-session!*.pgc DisneySkateRuntime.pgd` e relinkar com
  `optimize`.

### Pendente

Build de 10/12/2026 com LTCG (`analysis/build-ltcg-20261210.log`): alvos de teste (299 s), CTest 5/5 (inclusive os
testes de arredondamento do VU0) e `ps2EntryRunner` (97 s), todos com código 0. `--atualizar-manifesto` e
`--verificar` passaram sobre 7.569 arquivos. Executável anterior em `build/backup-pre-ltcg-20261210/`.

Não conferido em jogo (visual e FPS). O PGO não foi usado.

## Esperas menores pela thread de gráficos (10/12/2026)

Depois do build com LTCG o responsável relatou que "melhorou bem" e pediu para seguir corrigindo.

### Causa (leitura do código)

- Escrever num canal DMA ocupado (VIF1 ou GIF) chamava `async_gfx::barrier()`, que espera **todos** os jobs,
  inclusive o do outro canal, ao contrário do que o comentário em `native_memory.cpp` descrevia.
- O handler de interrupção do GS do jogo (`0x15a690`) lê e escreve `CSR` e `SIGLBLID` antes de enviar o próximo
  pedaço do quadro, e qualquer acesso a registrador privilegiado do GS (menos escrever `IMR`) esperava tudo.

### Correção

- `async_gfx::waitChannel(canal)`: espera só até os jobs daquele canal rodarem.
- `CSR` e `SIGLBLID` deixaram de esperar. `CSR` é atômico; uma escrita pedindo flush ou reset do GS (bits `0x300`)
  continua esperando. O handler lê `SIGLBLID` apenas para limpar o bit 0, sem usar o valor.

### Teste

`tests/native_async_gfx_test.cpp` mantém um job longo no canal GIF e exige que `waitChannel(1)` e os acessos a
`CSR`/`SIGLBLID` voltem antes dele terminar, e que o reset do GS espere.

### Pendente

Esta mudança nunca terminou de compilar: os builds de gravação do PGO e o final de 10/12 foram interrompidos (o
último porque a pasta de trabalho trocou de branch no meio). Nada testado nem jogado. O ganho não foi medido. Risco: a interrupção do GS passa a rodar com a thread de
gráficos ainda trabalhando; se algo depender da ordem antiga, o sintoma esperado é a tela congelar ou falhas
visuais. Nesse caso, reverter `native_memory.cpp` e `async_gfx.{h,cpp}`.

## Versão 0.8.1 do launcher (10/12/2026)

Versão de correção sobre a 0.8.0 (publicada em 10/12/2026), com o que entrou na `main` depois da tag `0.8.0`:
PRs 19 (Sair do Jogo), 20 (custo do VU0, envio para a GPU, LTCG e esperas pela thread de gráficos) e 21
(idiomas nativos). O PR 18 só mudou documentação.

- Número da versão em `src/launcher/version.h`, `launcher.rc`, `launcher.manifest` e
  `installer/DisneySkateLauncher.iss`; exemplos de comando em `docs/BUILDING.md`, `docs/DISTRIBUTION.md`,
  `docs/launcher.md` e `installer/LEIA-ME.md`.
- `IDR_RELEASE_NOTES` passa a embutir `docs/releases/0.8.1.md`, que repete os verbetes das versões anteriores.
- A linha da versão 0.8.0 no `README.md` dizia "Teste: launcher compilado e testado; não publicada"; a release
  foi publicada em 10/12/2026.

**Build (10/12/2026):** código da `main` (`4029a23`, igual ao desta branch fora número de versão e documentação):
alvos de teste (334 s), CTest 5/5, `ps2EntryRunner` (124 s), `--atualizar-manifesto` e `--verificar`, todos com
código 0 (`analysis/build-release081.log`). Isso inclui a mudança de esperas pela thread de gráficos do PR 20, que
até então nunca tinha terminado de compilar.

A pasta de trabalho trocou de branch durante esse build, e o pacote daquela rodada saiu como 0.8.0 (sobrescreveu
os arquivos 0.8.0 locais em `dist/`; os publicados no GitHub não mudaram). O pacote 0.8.1 foi gerado depois, num
worktree separado em `18f082f`, com o launcher compilado e testado ali e o runtime do build acima
(`analysis/package-release081.log`); os SHA-256 conferem com `dist/SHA256SUMS.txt`.

**Publicação (10/12/2026):** o responsável relatou ter testado a versão, sem detalhar o que foi conferido, e fez o
merge do PR 22. A release `0.8.1` foi publicada no commit `483451f` com o instalador, o ZIP portátil e o
`SHA256SUMS.txt`; os digests no GitHub conferem com os arquivos locais.

**Não verificado:** FPS não medido.

## Espanhol, árabe, japonês e chinês (10/12/2026)

Pedido: o máximo de idiomas, criando os caracteres que faltam e traduzindo com IA, começando por
espanhol, árabe, japonês e chinês. **Nada foi jogado.**

### Textos

`idiomas/textos/{es,ar,ja,zh-CN}.tsv`, 780 linhas cada, traduzidos por IA a partir do inglês, com as
mesmas chaves do `pt-BR.tsv`. Japonês só em kana, com espaços entre as palavras (público infantil e
menos caracteres); árabe sem sinais vocálicos. Nenhuma foi revisada por falante nativo.

### Espanhol

Só faltavam `ñ` e `Ñ`: entraram em `TARGETS` de `idiomas/ferramentas/idiomas.py` e as receitas foram
regeneradas. A fonte `helper` do Rei Leão não tem letra doadora para o til, então nela o `ñ` aparece
como `n` (o mesmo já valia para `ã`/`õ`).

### Árabe, japonês e chinês

O motor desenha um byte por letra, com no máximo 255 glifos por fonte (detalhe em
[mod-traducao.md](mod-traducao.md)).

- `src/host/mod_idiomas_escrita.inl`: codificação, formas ligadas do árabe, ordem visual e
  reconstrução das fontes (mantém o ASCII e os botões, tira o Latin-1).
- `src/host/idiomas_glifos.cpp`: desenha as letras pela GDI com as fontes do Windows, pintadas com
  as cores da própria fonte do jogo.
- `src/host/idiomas_texto.cpp`: ganchos em `FUN_0014ee40` e `FUN_0014f288`, que reescrevem a string
  antes e restauram depois (o `$ra` é trocado porque a função recompilada pode ceder no meio).
- Árabe: cada forma ligada é um byte de `0x80` a `0xFF`; o texto fica em ordem lógica e é invertido
  só ao desenhar. O contorno é omitido nos lados em que a letra se liga, senão sobra uma fresta.
- Japonês e chinês: dois bytes por caractere. A fonte tem 96 glifos vagos, preenchidos a cada texto.

### VRAM

Um atlas com todos os 816 caracteres do chinês teria perto de 1024 linhas por fonte (256 KB cada,
com quatro fontes de texto carregadas juntas), e a área das texturas permanentes é de 648 KB. Por
isso japonês e chinês usam um cache: o atlas tem células para 128 caracteres, e cada um é copiado
para o pacote DMA da fonte quando aparece. Como `FUN_00166638` reenvia esse pacote a cada quadro, a
VRAM recebe a letra no mesmo quadro, sem acesso direto ao GS.

Estimativa offline da soma das fontes carregadas juntas (empacotamento refeito em Python com PIL e
as fontes do Windows; o runtime usa a GDI, então os valores exatos podem diferir):

| Pacote | Original | Árabe | Japonês | Chinês |
| --- | --- | --- | --- | --- |
| `hubpanel` | 336 KB | 344 KB | 384 KB | 368 KB |
| `lionking`, `tarzan` | 304 KB | 328 KB | 360 KB | 344 KB |
| `toystory` | 304 KB | 320 KB | 352 KB | 336 KB |

### Verificado (offline)

- `idiomas.py conferir` e `simular` nos seis idiomas: 1043 strings trocadas em 25 arquivos, 0 problemas.
- Árabe: 123 de 128 códigos usados; a tabela de formas confere com a decomposição do Unicode.
- Japonês: 155 caracteres, no máximo 55 diferentes num texto. Chinês: 816 e 51 (limite 96).
- Maior string: 178 bytes (árabe), 219 (japonês), 134 (chinês); o francês já chegava a 288.

### Build e teste (10/12/2026)

- `ps2EntryRunner`, alvos de teste e CTest 5/5 com código 0, com `DISNEY_PGO=off`
  (`analysis/build-languages-20261210.log`). Executável anterior em `build/backup-pre-languages-20261210/`.
- `mod_idiomas_offline_test` em pt-BR, fr, inglês, es, ar, ja e zh-CN: código 0, nenhuma linha com
  problema e nenhum caractere sem desenho nas fontes do Windows
  (`analysis/idiomas-offline-languages-20261210.log`). Os atlas ficaram entre 192 e 352 linhas.
- `idiomas.py comparar`: textos do C++ idênticos à simulação em Python; fontes latinas também.
- Um programa descartável montou o `SFont` numa RAM falsa, chamou `prepareText` com frases dos
  arquivos de textos e desenhou o resultado em imagem: cache de caracteres, ordem do árabe e
  restauração da string funcionaram. A imagem mostrou dois defeitos, corrigidos: a aspa `"` não
  existe nas fontes do jogo (trocada por `'` em `ar` e `zh-CN`) e as letras árabes não se emendavam.
- Launcher recompilado, testes do launcher, `--atualizar-manifesto` e `--verificar` (7.569 arquivos)
  com código 0 (`analysis/build-languages-launcher-20261210.log`). A lista de idiomas na tela não foi
  conferida.

### O que **não** foi medido

- Os ganchos de `idiomas_texto.cpp` nunca rodaram dentro do jogo.
- Nada foi visto no jogo: tamanho e leitura das letras, quebra de linha, alinhamento do árabe (o
  jogo continua alinhando como no inglês), texto que ultrapasse a moldura.
- O cache supõe menos de 128 caracteres diferentes por fonte num mesmo quadro; acima disso, letras
  trocadas.
- Quanto sobra da área de 648 KB depois das outras texturas permanentes. Se faltar, o sintoma
  esperado é imagem de menu ou HUD sumindo nesses idiomas.
- `idiomas.py comparar` não confere as fontes desses três idiomas, só os textos.

## Versão 0.9.0 do launcher (10/12/2026)

Pedido: levar os idiomas novos para a 0.9.0 e registrá-los na tela Atualizações. A release será criada
depois, em outra tarefa, porque a versão ainda vai receber ajustes.

- Número da versão nos mesmos arquivos da 0.8.1: `src/launcher/version.h`, `launcher.rc`,
  `launcher.manifest`, `installer/DisneySkateLauncher.iss`, `docs/BUILDING.md`, `docs/DISTRIBUTION.md`,
  `docs/launcher.md` e `installer/LEIA-ME.md`.
- `IDR_RELEASE_NOTES` passa a embutir `docs/releases/0.9.0.md`. O verbete `### 0.9.0` está sem data até a
  publicação.

**Build (10/12/2026), sobre a `main` com a 0.8.1 (`483451f`):** `ps2EntryRunner`, alvos de teste, CTest 5/5, launcher
0.9.0.0, testes do launcher, `--atualizar-manifesto` e `--verificar`, todos com código 0
(`analysis/build-languages-20261210.log` e `analysis/build-languages-launcher-20261210.log`).

Nenhum pacote ou instalador 0.9.0 foi gerado, e a tela Atualizações não foi conferida visualmente.

**Histórico revisto para a release (23/12/2026):** o verbete `### 0.9.0` passou a ter um tópico por atualização
(os três do mod do CJ e os três de idiomas viraram um cada) e ganhou o que já estava na `main` e faltava: os
cinco idiomas do PR 28, os ganhos de desempenho dos PRs 27 e 29 (sem FPS medido), a opção Relatório de
desempenho e o cursor oculto. A tela Atualizações passou de 4 para 8 tópicos por versão
(`kHistoryTopicsPerRelease` em `src/launcher/app.cpp`), o mesmo teto do leitor (`kMaxHistoryTopics`); com isso
as versões 0.6.0 e 0.5.0 também mostram todos os seus tópicos.

**CJ no pacote (23/12/2026):** por decisão do responsável, o instalador e o ZIP passam a levar os arquivos do mod
(`Get-DisneyModFileNames` em `scripts/Package.Common.psm1`: corpo, prancha, `foto.bin`, música, vídeo e 11 vozes),
com a mesma lista exigida e liberada por `Testar-Pacote-Distribuicao.ps1`. Ferramentas, fontes e backups ficam fora.

## Medição no Mundo do Zurg e o que ela mudou (12/12/2026)

Sessão jogada pelo responsável com o save de `Saves\profile-1` (a primeira tentativa apontou `DISNEY_SAVE_ROOT` para
`Saves` e começou sem save), `GOW_GS_HW_STATS=1` e `DISNEY_HANG_DIAGNOSTICS=1`, ~212 s, script
`build/play-zurg-20261212.ps1`, saída em `analysis/session-zurg-20261212b/`. Branch `perf/vu1-block-waits`.

### Números (de 91 s a 212 s, depois do carregamento)

| Medida | Valor |
|---|---|
| `game_cpu_pct` (CPU kernel+usuário da thread do jogo) | 98% |
| `vu1_pct` (relógio de parede dentro do VU1, thread do `async_gfx`) | 80–82% |
| `worker_ms` / `ee_wait_ms` do `async_gfx` | 164.798 ms / 626 ms (~78% de ocupação; o jogo quase não espera) |
| `worker_busy_pct` (thread de vídeo) | 53–58% |
| `gpu_wait_pct` | 4% |
| FPS de lógica e de desenho | 45–52 (60 de vsync) |
| VU1 | ~50 mil jobs/s, ~1.300 ciclos por job, 12–13 ns por ciclo |

### Correção da leitura inicial

A primeira conclusão ("o gargalo é o VU1 dentro da thread do EE") estava errada: `vu1_pct` é relógio de parede na
thread do `async_gfx`, não fatia da thread do EE. O VU1 ocupa ~78% da própria thread e o jogo não espera por ela. A
thread do EE (98%) é a que mais chega perto do limite. **Limite da medição:** com `DISNEY_HANG_DIAGNOSTICS=1` cada
chamada de função do jogo toma o caminho completo de `lookupFunction`, que lê `steady_clock` em `DisneyHang::dispatch`,
e o VU1 grava a captura por job; os 98% incluem esse custo e não é possível dizer quanto. Sessão sem diagnóstico: não
feita.

### O VU1 já está compilado em blocos

Lendo os arquivos de `native/original/vu/generated/vu1/` até o fim (a primeira leitura parou nos rótulos `pc_`):
449 pontos de entrada `seg_XXXX` nos 7 arquivos fazem uma só checagem de orçamento por bloco (`cyc + N > budget`), copiam
VF/VI para variáveis locais, resolvem as esperas internas contra os ciclos do próprio bloco (`s11E8_1 + 4u`), gravam as
prontidões só no fim (`setReady4`) e acumulam os flags do FMAC (`fAccZ`, `fAccS`). O caminho `pc_XXXX` por instrução
(1.313 pares, 1.737 checagens de orçamento, 2.270 cálculos de espera) só roda quando o orçamento acaba no meio de um
bloco. O transformador de esperas proposto não foi escrito, porque repetiria o que o gerador já fez.

Esses arquivos, como todo `src/generated-*/`, não estão no git (`.gitignore`, linha 103) e o gerador do VU1 não está no
repositório; qualquer edição neles não entraria em um PR.

### Busca no `ran-j/ps2recomp`

PR 278 (interpretador do VU1 mais rápido, fechado sem merge), PR 306 (`m_nextCommitCycle`, que já temos) e PR 254
(draft de fork de DQ8, +22.921 linhas, 100 commits, CI vermelho, conflita em 20 arquivos: interpretador com regiões
planejadas de 4 a 16 pares). Nenhum resolve esperas em código AOT. Nada foi aproveitado.

### Esperas pela thread de gráficos

Relidas as chamadas a `async_gfx::barrier()` em `native_memory.cpp`: o que ainda espera tudo é mapeamento da memória do
VU1, leitura/escrita dos demais registradores privilegiados do GS, `processPendingTransfers`, `submitGifPacket` e as
cadeias nativas de GIF. Todos protegem dados que a thread de gráficos ainda pode estar escrevendo; nenhum corte foi
feito sem medição.

### Única mudança de código

`src/host/pc_runtime.cpp`, `dispatchGuestBranch`: o experimento de macro do VU0 (`Ps2Exp::kMacro`) declarava no corpo da
função `float expIn[5][4]{}`, `float expOut[5][4]{}` e dois `uint8_t[16]{}`, zerados em toda chamada de função do
jogo mesmo com o experimento desligado. Foram movidos para `runMacroExperimentCall`, chamada só quando o alvo é
`0x2D2B90` ou `0x2D2E20` e o experimento está ligado; a comparação do endereço passou a vir antes de `Ps2Exp::on`. O
comportamento com o experimento ligado é o mesmo. **Não compilado, ganho não medido.**

### Não feito

- PGO: o `DISNEY_PGO=instrument` já existe; falta compilar, jogar uma partida gravando e relinkar com `optimize`.
- Chamadas diretas e remoção das gravações de `ctx->pc`: exigem alterar `src/generated-ghidra/` (41.864 arquivos fora
  do git, AOT não reproduzível) ou o gerador; sem medição por função do EE não há como saber onde está o custo.

### Resultado da sessão sem diagnóstico e amostrador do EE (12/12/2026, mesma branch)

Build de 12/12/2026 com a mudança do `dispatchGuestBranch` (`analysis/build-dispatch-experiment-20261212.log`: configure,
`ps2EntryRunner` (121 s), alvos de teste, CTest 5/5, manifesto, todos com código 0). Jogado pelo responsável no Zurg com
as configurações do launcher e sem diagnóstico (`build/play-normal-20261212.ps1`): **"mesma queda de FPS, nada mudou no
desempenho"**. O custo que a mudança tirava era pequeno perto da thread do EE; não foi medido.

Para parar de chutar, foi escrito um amostrador da thread do EE, **sem compilar**:

- `src/host/ee_sampler.{h,cpp}`: com `DISNEY_EE_PROFILE=<arquivo>`, a cada 2 ms suspende a thread do jogo, lê `Rip`,
  retoma e conta por (módulo, deslocamento/16). Ao fechar grava `samples=`, a lista de módulos e as linhas `host`. Sem a
  variável não faz nada. Fica em um `.cpp` à parte, sem o PCH, porque `<windows.h>` colide com o raylib do
  `pc_runtime.cpp` (mesmo motivo de `idiomas_glifos.cpp`). A amostragem de PC guest está prevista no código mas não
  ligada: o escalonador copia o contexto, então `m_cpuContext.pc` não é o PC vivo.
- `CMakeLists.original-aot.txt`: `/MAP:build/port/DisneySkateRuntime.map` no link (fora de `runtime/`, não é empacotado).
- `scripts/Resolver-Perfil-EE.py <perfil> <mapa> [n]`: ranking por módulo e por função do executável.
- `build/play-profile-20261212.ps1`: abre o jogo com o amostrador e sem diagnóstico; saída em
  `analysis/session-ee-profile-20261212/ee-profile.txt`.

Não compilado, não testado. A suspensão por amostra perturba um pouco a thread (500 amostras/s); o ranking vale pela
proporção, não pelo FPS da sessão.

### Amostrador compilado e ligado por padrão no checkout (12/12/2026)

Build `analysis/build-profiler2-20261212.log`: configure, `ps2EntryRunner`, alvos de teste, CTest 5/5, manifesto, todos com
código 0. Correções em relação ao parágrafo anterior: `ee_sampler.cpp` entrou em `ps2_runtime` (e não em `ps2EntryRunner`),
porque `pc_runtime.cpp` está nessa biblioteca e os testes ligam com ela; o perfil também é gravado no caminho de saída por
`DISNEY_SESSION_FRAMES` (`std::_Exit(75)`), que pula o desligamento normal; período de 4 ms (250 amostras/s).

Uma execução automática de teste (`build/smoke-profile.ps1`) mostrou que o resolvedor funciona de ponta a ponta com o mapa de
link (`build/port/DisneySkateRuntime.map`, 21,8 MB), mas **não serve de medida**: a janela foi fechada em ~3 s, na
abertura (44% das amostras em `ntdll`, esperas do carregamento). Essa execução foi feita contra o pedido do responsável de
não abrir o jogo para testar; o resultado não foi usado para nenhuma decisão.

`src/host/main.cpp`: no checkout do repositório (`original\extracted` presente) `DISNEY_EE_PROFILE` assume por padrão
`analysis\ee-profile-last.txt` (relativo, porque o runtime lê a variável em ANSI e o caminho tem acentos). Pacotes instalados
não gravam. Assim uma sessão normal de jogo, sem flag, já deixa o perfil.

**O problema de FPS do Zurg não foi resolvido.** Sem uma sessão real no Zurg não há medida da thread do EE, e as três
mudanças às cegas anteriores (envio em bloco, esperas por canal, `dispatchGuestBranch`) não moveram o FPS.

### Tempo por função do jogo no Zurg e o `publishSnapshot` (12/12/2026)

A sessão do Zurg com diagnóstico (`analysis/session-zurg-20261212b/game-stderr.log`) já tinha dados que eu não tinha lido: a
linha `[hang-hot-time]` de cada janela de ~1 s dá o tempo entre despachos por função do jogo. Média das últimas 120 janelas
(jogo estável, com `DISNEY_HANG_DIAGNOSTICS=1`, então o tempo por chamada inclui o relógio do diagnóstico): soma 1.009 ms por
segundo; `schedMs` (entre o fim de uma função e o próximo despacho) 302 ms (30%); `0x109f48` (wrapper de colisão, VU0
`0x7E8`) 134 ms (13,3%); `SignalSema` (`0x2c9f80`) 98 ms (9,7%); `0x15ca40` (getter de 2 instruções, lê `0x346b34`) 93 ms
(9,2%); `0x13b280` 34 ms; `0x15a760` 21 ms; `0x112770` 20 ms.

`SignalSema` em si é trivial (`signalSemaphore` incrementa um contador ou acorda um waiter). O custo estava no
`publishSnapshot()` que quase toda chamada de sistema do escalonador executa (cerca de 30 pontos em `pc_scheduler.cpp`): ele
aloca e ordena as listas de threads, semáforos e flags de evento e troca o snapshot sob mutex, para um painel de depuração, os
relatórios de travamento e o amostrador de sessão. Mudança: `publishSnapshot()` agora reconstrói no máximo uma vez por 295.000
ciclos do EE (~1 ms de tempo de jogo); o laço `run()` força um snapshot exato (`publishSnapshotExact`, em `pc_scheduler.cpp`) no início, quando fica ocioso, a cada 4.096 despachos, com thread dormente, em exceção e no fim. Só `src/host/pc_scheduler.cpp` mudou: o estado do limitador é estático do arquivo, porque `tools/` não é rastreado pelo git e o cabeçalho `ee_scheduler.h` não pode ser alterado no PR. Efeito esperado:
o custo de `SignalSema` e das outras chamadas de semáforo/evento/thread cai para o de uma comparação; **o ganho em FPS não foi
medido**, porque o jogo não foi aberto depois.

Compilado: `analysis/build-snapshot-throttle-20261212.log`, configure, `ps2EntryRunner`, alvos de teste, CTest 5/5 e
manifesto com código 0.

O que o mesmo ranking mostra e não foi tocado: `0x109f48` e `0x15ca40` (getter chamado milhões de vezes por segundo; o custo é
a chamada via `dispatchGuestBranch`, não a conta) apontam para o custo por chamada de função (item 7 do README) e para o
teste de colisão do VU0.


## Texto de controles removido do README (12/12/2026)

A tabela de controles do README foi simplificada (Xbox 360 e GameSir Nova Lite validados em XInput; teclado como alternativa). O texto abaixo saiu do README e fica aqui integralmente.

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

Parágrafo de dois controles removido do README: porta 0 = primeiro gamepad, porta 1 = segundo, seguindo o índice de porta `device+0xe4` que o binário usa (`hostPadForPort` em `src/host/pc_pad.cpp:40`, `gamepadForPort` em `native/original/input/native_pad_services.cpp:87`). Uma porta sem controle devolve pacote neutro e o teclado pertence ao jogador 1. Testado com dois gamepads simulados; falta jogar com dois físicos para confirmar que o jogo abre o canal da porta 1.

## Texto removido do README sobre o repositório-fonte (12/12/2026)

Parágrafo removido do README, integral:

> **O repositório-fonte não inclui o executável pronto, o programa principal que executa o jogo nem os dados do jogo.** O pacote Windows é gerado por `scripts\Empacotar-Instalador.ps1` e pode ser baixado na página [Releases](https://github.com/vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure/releases). As versões 0.5.0, 0.6.0 e 0.7.0 são distribuídas sem assinatura Authenticode; por isso, a atualização automática do launcher fica indisponível e a troca de versão deve ser manual.

Situação das dependências externas verificada por leitura (nada foi executado):

- `tools/` já é ignorada pelo git. O PS2Recomp é clonado por `scripts/Bootstrap-PS2Recomp.ps1` (commit `e5636981…` + `vendor/PS2Recomp-port.patch`).
- `scripts/Analisar-ELF.ps1` e `scripts/Decompilar-IOPROM.ps1` apontavam para `C:\Users\...\REA\tools\ghidra-12.1.4` e `C:\Program Files\Java\jdk-23` da máquina do autor. Agora usam `scripts/Ghidra.Common.ps1`, que chama o novo `scripts/Bootstrap-Ghidra.ps1`: JDK Temurin 21.0.13.1+2 (SHA-256 `bbebea14…fbf2`) e Ghidra 12.1.4 de 21/09/2026 (SHA-256 `ddac49f9…d4db`), ambos de releases oficiais, em `tools/jdk-21` e `tools/ghidra-12.1.4`. Os hashes vieram da API do GitHub e da API da Adoptium.
- O rcheevos é baixado pelo CMake (`FetchContent`, tag `v12.5.0`) para `build/_deps`, não para `tools/`.
- **Não resolvido:** `src/generated-*/`, `native/original/vu/generated/` e `native/original/iop/generated/` são ignorados pelo git e vêm da ISO do jogador. `Instalar-DisneySkate.ps1` exige esse código já gerado; um clone limpo ainda não o reproduz sozinho (README, linha do EE: "tornar o build AOT reproduzível em clone limpo"). O empacotamento ainda exige `ISCC.exe`, `dotnet`, `7z.exe` e, para assinar, `signtool.exe` instalados.

## README reorganizado para leigos (12/12/2026)

O README ficou só com o que um jogador precisa (como jogar, controles, requisitos, desempenho, problemas, contribuir e aviso legal). As seções "Progresso da recompilação", "Evolução de FPS" (agora com 10/12 e 12/12), "Concluído", "Precisa concluir" e os detalhes técnicos de instalação, build e pacote foram movidos sem alteração para `docs/progresso-do-projeto.md` e `docs/CONTRIBUINDO.md`. O passo a passo de instalação no README não cita versão fixa; o texto antigo, com os pacotes 0.5.0–0.7.0, está em `docs/CONTRIBUINDO.md`. Não compilado nem executado: só documentação.

## FPS por fase, sem diagnóstico (12/12/2026)

Sessão jogada pelo responsável com o save de `Saves\profile-1` e as configurações do launcher; sem `DISNEY_HANG_DIAGNOSTICS` nem `GOW_GS_HW_STATS`, só `DISNEY_SESSION_FRAMES` e `DISNEY_CAPTURE_INTERVAL=600` (uma amostra e uma captura a cada 10 s), script `build/play-zurg-nodiag-20261212.ps1`, saída em `analysis/session-zurg-nodiag-20261212/` (`session-performance.csv` e 27 capturas). Branch `docs/simplify-controller-table`, runtime já compilado em 12/12/2026 10:25.

- Sem diagnóstico, `logic_fps` e `draw_fps` saem zerados (dependem de `DisneyHang`), e `game_fps` é o relógio de vsync (sempre ~60). A medida usada é `flip_fps`: na sessão `session-zurg-20261212b` ela coincidiu com `logic_fps` e `draw_fps` (47,99 / 47,95 / 47,92 no mesmo ponto).
- Fases identificadas por captura: Mundo do Zurg (frames 4200–8400, loading em 3600), menu (9000), selva do Rei Leão (9600–12000), menu de personagem (12600) e uma fase de cidade com a Mallie Ann (13200–15600). Os nomes das duas últimas fases são pelo que se vê na tela, não por log; o runtime não escreve o nome da fase.
- Fora das médias: a primeira amostra depois de cada carregamento (4200, 9600, 13200), os menus e as aberturas.
- `flip_fps` por amostra: Zurg 37,00 / 36,79 / 35,18 / 69,18 / 44,20 / 49,76 / 47,53; Rei Leão 28,13 / 37,58 / 50,03 / 56,45; cidade 32,91 / 32,95 / 34,20 / 43,06.
- **Não medido:** uso de CPU e de VU1 (colunas zeradas sem diagnóstico), qualquer comparação com a versão anterior ao VU0/thread de vídeo, e as demais fases. Duas tentativas anteriores de abrir o jogo no mesmo dia fecharam logo e não geraram dados.

Mosaico do topo do README (`docs/mosaico-fases.png`, 1950×1038, 4×4): 16 das 27 capturas de `analysis/session-zurg-nodiag-20261212/` (Zurg 6, selva do Rei Leão 5, cidade 5, intercaladas), reduzidas de 1920×1009 sem distorção. A capa antiga continua em `docs/capa-jogo.png` (usada também pelo launcher). `.gitignore` ganhou a exceção `!/docs/mosaico-fases.png`.

### Sessão jogada pelo launcher: o gargalo está no worker de gráficos, não no escalonador (12/12/2026)

O responsável jogou o Zurg pelo launcher com o build que limita o `publishSnapshot` e relatou **nenhum ganho**, com
engasgos nas cenas pesadas ("roda bem e, na hora do combate, dá umas travadinhas"). A leitura certa do que já estava gravado
(`analysis/session-zurg-nodiag-20261212/session-performance.csv`, sessão anterior sem diagnóstico, 28 amostras de ~10 s):

- `game_fps` (batida de VBlank) fica em 60 o tempo todo; quem cai é `flip_fps` (quadros novos de verdade): 21 a 37 nas
  amostras pesadas e 68 a 73 nas leves.
- A queda acompanha o worker de gráficos (`async_gfx`): com `worker_busy_pct` de 94 a 99 e `vu1_pct` de 85 a 91 o
  `flip_fps` fica em 21 a 37; com `vu1_pct` de 27 a 30 ele passa de 68. Nas pesadas são 30.000 a 49.000 trabalhos de VU1 por
  segundo (~1.000 por quadro) e `queue_blocks` sobe sem parar (72.456 ao fim), isto é, o EE espera a fila andar.
- Conclusão: o `publishSnapshot` era custo real da thread do EE (9,7% em `SignalSema` na medição com diagnóstico), mas essa
  thread não é o limite; o limite é o worker, que roda cada transferência DMA do VIF1 (descompactar, executar o microprograma
  do VU1, enviar pacotes ao GIF) em série, ~15–20 µs por trabalho. A afirmação anterior de que o EE era o gargalo vinha de
  medir com diagnóstico ligado, que o infla.

O amostrador passou a olhar **todas as threads** que gastaram CPU desde a passada anterior (contador de ciclos por thread;
dorme sem custo), grava uma seção por thread e `scripts/Resolver-Perfil-EE.py` lista as threads por CPU gasta, com módulo e
função. Ele continua desligado por padrão; `build/play-threads-20261212.ps1` abre o jogo com ele e grava
`analysis/session-threads-20261212/ee-profile.txt`. **Não foi executado:** sem esse perfil não se sabe se o tempo do worker
vai em execução do VU1, desempacotamento do VIF, tradução de vértices do GS ou na troca de trabalhos (mutex/`std::function`).


### Cursor do mouse some quando parado (12/12/2026)

Em `src/host/pc_runtime.cpp`, no laço de apresentação logo antes de `BeginDrawing()`: se a posição do mouse, a roda e os
botões ficam sem uso por 3 s, `HideCursor()`; qualquer movimento, roda ou botão chama `ShowCursor()`. Não compilado nem testado
(o build só roda a pedido); o ponto a conferir é se o cursor reaparece ao mexer e some de novo em tela cheia e em janela.

### O limite é a thread de OpenGL (CPU), não a placa de vídeo; filtro de estado redundante (12/12/2026)

Releitura do `session-performance.csv` do Zurg com o significado certo das colunas (`pc_runtime.cpp`): `worker_busy_pct` é
`DisneyGpuStats::workerBusyNs`, isto é, a **thread do worker de GPU (OpenGL)**, não o `async_gfx`. Nas amostras pesadas ela
fica em 94–99% ocupada, `queue_blocks` sobe sem parar (a fila de 8.192 primitivas enche e quem produz espera) e o tempo de
`vu1_pct` inclui essa espera, porque o `XGKICK` entrega as primitivas dentro da execução do VU1. O comentário em
`native_gpu_worker.cpp` já registra ~31.000 primitivas GS por quadro de jogo. Ou seja, a placa de vídeo está ociosa e a thread que
emite os comandos de OpenGL, que é uma só, é o gargalo: cada lote (`GSHwBackend::draw`) refaz ~60 chamadas (enables,
máscaras, blend, viewport, scissor e cerca de 30 uniforms), a maior parte repetindo o valor do lote anterior.

Mudança (`native/original/graphics/gpu/gs_gl.cpp`, `StateFilter`): os ponteiros de `Enable`, `Disable`, `DepthFunc`,
`DepthMask`, `ColorMask`, `BlendEquationSeparate`, `BlendFuncSeparate`, `BlendColor`, `Viewport`, `Scissor` e `Uniform1i/1f/
2f/4f/4i` passam por um filtro que lembra o último valor por thread (uniforms por programa) e não chama o driver quando o
valor é o mesmo. `UseProgram` não é filtrado e só registra o programa; `LinkProgram`, `ProgramBinary`, `DeleteProgram` e os
uniforms `unsigned` descartam o que foi lembrado; criar o contexto ou torná-lo corrente em outra thread zera tudo (época).
**Não** se filtra `TexParameteri`, `BindTexture` nem `BindFramebuffer`: texturas são compartilhadas com o contexto da janela,
que pode alterá-las por fora. `DISNEY_GL_STATE_FILTER=0` desliga o filtro. Não compilado nem medido; o ganho esperado é a
fração do tempo da thread de GL gasta nessas chamadas, que só o perfil de threads (`build/play-threads-20261212.ps1`) mostra.
Se algo ficar visualmente errado (blend, sombras, texturas), desligar o filtro confirma ou descarta a causa.


### Relatório de ritmo de quadros (12/12/2026; passou a ser opt-in em 22/12/2026)

Antes só havia dados de desempenho com `DISNEY_SESSION_FRAMES` ou diagnóstico ligado. Agora toda sessão grava no log do jogo
(`analysis/game-session.log` ou o log da instalação) uma linha `[frame-pacing]` a cada 10 s:

`[frame-pacing] 10s frames=… fps=… avg=…ms p50 p95 p99 max over20ms=… over33ms=… | glThread=…% vu1=…% queueBlocks=+… | perFrame: drawCalls=… prims=… texDecodes=…`

- Tempo de cada quadro do **jogo** (não do loop de vídeo): `DisneyHang::dispatch` já contava a função de virada de quadro
  (`0x166b28`); agora também guarda o instante dela num anel de 1.024 entradas (`flipNs`, `hang_diagnostics.h`), um relógio por
  quadro. O relatório está em `pc_runtime.cpp`, antes do bloco do cursor.
- `glThread` é a ocupação da thread de OpenGL (`workerBusyNs`), `vu1` o tempo dentro do VU1 e `queueBlocks` quantas vezes a fila
  de primitivas encheu. `drawCalls`, `prims` e `texDecodes` por quadro vêm de contadores novos em `native_gpu_stats.h`
  (`glDrawCalls`, `glPrimitives`, `glTexDecodes`), publicados por `GSHwBackend::draw`. `prims / drawCalls` mostra quão bem as
  primitivas já são agrupadas, e é o dado que decide se vale mexer no agrupamento de lotes.
- Custo: um relógio por quadro do jogo, três `store` relaxados por lote de desenho e um relatório a cada 10 s.

O agrupamento de lotes **não foi alterado**: `sameState` compara o estado inteiro com `memcmp` e, sem a razão `prims/drawCalls`
medida, qualquer mudança ali seria um palpite. Não compilado nem testado.


### Diagnóstico fora do jogo normal (22/12/2026)

O relatório `[frame-pacing]` acima foi entregue "sempre ligado" e a jogabilidade ficou mais pesada. Regra a partir daqui: o jogo
aberto pelo launcher não liga ferramenta de desenvolvimento nem captura; só vale o que o usuário escolhe nas opções do launcher.

- `[frame-pacing]` só roda com `DISNEY_FRAME_PACING` definido (`DisneyHang::framePacing()`, `hang_diagnostics.h`). Sem a variável,
  `dispatch` só incrementa `flip` (como antes do PR 27): não lê o relógio por quadro, não preenche `flipNs` e o relatório em
  `pc_runtime.cpp` não executa.
- `glDrawCalls`/`glPrimitives`/`glTexDecodes` (`gs_hw_backend.cpp`) só são publicados quando `DisneyGpuStats::enabled()`.
- `DisneyGpuStats::enabled()` (`native_gpu_stats.h`) vale para `DISNEY_FRAME_PACING`, `DISNEY_HANG_DIAGNOSTICS`,
  `DISNEY_DIAG_MENU_INPUT` ou `DISNEY_SESSION_FRAMES`. Sem nenhuma delas, `DisneyGpuStats::Timer` não lê o relógio nem soma nada.
  Os temporizadores que já existiam antes do PR 27 e rodavam sempre passaram a usar esse `Timer`: `vu1Timer` (dois pontos em
  `pc_runtime.cpp`, a cada job de VU1), `gifTimer` (`native_memory.cpp`, a cada pacote GIF) e os cronômetros da fila/worker de GPU
  (`native_gpu_worker.cpp`). `ps2_profile.h` fica em `tools/`, que o git ignora; por isso o `Timer` trocado é o de
  `DisneyGpuStats`.
- Não mexi: amostrador `DISNEY_EE_PROFILE` (já opt-in), capturas de `DISNEY_SESSION_FRAMES`/`DISNEY_DIAG_MENU_INPUT` (já
  opt-in), filtro de estado do GL (otimização, não diagnóstico; `DISNEY_GL_STATE_FILTER=0` continua desligando) e o cursor ocioso.
- Não compilado nem medido. Falta uma sessão normal para confirmar o ganho; o launcher atual não define nenhuma dessas variáveis.
- Segunda varredura (22/12/2026): o loop de vídeo imprimia a cada 2 s, sem configuração, `[native-audio][stats]`,
  `collisionSnapshotStatsLine`, `printQuadAlignStats` e `logEeInterpreterStats` com `fflush`, pegando o mutex do áudio. Agora o
  padrão de `DISNEY_AUDIO_STATS_SECONDS` é `0` (desligado); definir um valor liga de novo. Os registros finais de encerramento
  não mudaram. Já estavam desligados por padrão (conferido): `RUNTIME_LOG`/`AGRESSIVE_LOGS` (`PS2_RUNTIME_LOGS=0`, `PS2X_ENABLE_AGRESSIVE_LOGS OFF`),
  `GOW_GS_HW_STATS`, `DISNEY_PRESENT_DEBUG`, `DISNEY_GPU_VERIFY_SECONDS` e tudo sob `DisneyHang::enabled()`. Sobraram, sem
  mexer por custo desprezível: dois relógios por job do worker gráfico em `async_gfx.cpp` e um `fetch_add` por entrada do
  interpretador. Não compilado nem medido.
- Launcher (22/12/2026, `src/launcher/app.cpp`): a única opção de log é "Diagnóstico de travamentos" (`hang_diagnostics`, padrão
  desligado), que define `DISNEY_HANG_DIAGNOSTICS` e agora também liga os cronômetros de `DisneyGpuStats::Timer`; a descrição
  avisa que pesa na jogabilidade. `applyGameEnvironment` já limpava as variáveis de diagnóstico herdadas; a lista ganhou
  `DISNEY_FRAME_PACING`, `DISNEY_EE_PROFILE`, `DISNEY_SESSION_FRAMES`, `DISNEY_CAPTURE_INTERVAL`, `DISNEY_AUDIO_STATS_SECONDS`,
  `DISNEY_PRESENT_DEBUG`, `DISNEY_VU_CAPTURE`, `GOW_GS_HW_STATS` e `DISNEY_DIAG_INPUT`, para que uma variável esquecida no
  ambiente do usuário não ligue ferramenta nenhuma no jogo aberto pelo launcher. Não compilado.
- Opção "Relatório de desempenho" (22/12/2026): `Settings::performanceReport` (`performance_report=` em `config.cpp`, padrão
  desligado) na aba Launcher, ao lado de "Diagnóstico de travamentos". `applyGameEnvironment` define `DISNEY_FRAME_PACING=1`
  só quando ela está ligada, depois de limpar a variável herdada; é independente do diagnóstico de travamentos (leve: um relógio
  por quadro do jogo). Teste de ida e volta e de padrão em `src/launcher/tests/launcher_tests.cpp`. Não compilado nem rodado.

## Idiomas: manobras em inglês e atlas das fontes limitado ao original (12/12/2026)

Relato: em árabe as manobras apareciam ilegíveis e, nas missões, os botões do controle não
apareciam (suspeita: também em outros idiomas); o português serve de referência.

- Comparação dos seis `.tsv` com o `pt-BR.tsv`: mesmas 780 chaves, mesmos arquivos QB e exatamente os
  mesmos códigos `\bX`/`\cN` em cada texto. Nenhuma diferença de texto explica os botões.
- Leitura de `FUN_0014f288` (desenho): `\b` usa a fonte global de botões (`*(0x30D34C)`, mapa em `+0x10C`);
  `\s` usa o mapa da própria fonte; `\c` troca a cor; `\m` e `\k` são ignorados. Os botões não dependem das
  fontes de texto reconstruídas, então a causa mais provável é a VRAM: `docs/historico-tecnico.md`
  (seção Espanhol, árabe, japonês e chinês) estimava `lionking`/`tarzan` com 328 KB contra 304 KB
  originais, e a área permanente é fixa; o que carrega depois das fontes (botões, molduras do HUD)
  pode ficar fora. Os atlas do árabe iam de 192 a 288 linhas, acima das 256 (ou 128 no `title` do Rei Leão) do disco.
- `buildScriptFont` (`src/host/mod_idiomas_escrita.inl`) agora diminui o tamanho das letras novas,
  uma por vez, até o atlas caber na altura original da fonte (mínimo de 9 px) e a altura é sempre potência de dois (64, 128, 256, 512), como as fontes do disco; se mesmo assim não
  couber, registra "fonte maior que o original" no log.
- Manobras: os nomes (`Kickflip`, ...) não estão nos `.tsv` e já ficavam em inglês. Foram removidas dos seis `.tsv`
  as linhas `TOTAL TRICKS:`, `SPECIAL TRICKS`, `VIEW TRICKS`, `Trick Name`, `Edit Tricks`, `New Trick`, `%i tricks`
  e `Trick`; sem linha, o texto fica em inglês. Frases de missão que citam "manobra" continuam traduzidas.

### O que **não** foi medido

- Nada foi visto no jogo: a causa dos botões é hipótese (VRAM), não foi reproduzida. Se os botões
  continuarem sumindo, a pista seguinte é o log `[idiomas] fonte reconstruida` e a ordem de carga de
  `FUN_00169540`.
- A legibilidade das letras menores do árabe.

### Nome de fase (12/12/2026)

- Pedido: nomes de fase não são traduzidos (o português traduzia `Andy's Room` para `Quarto do Andy`). Única linha de nome de fase nos `.tsv`; removida dos seis idiomas, então fica em inglês. `Pizza Planet` e `Zurg's World` não estão nos `.tsv`. Atualizado o manifesto do launcher (os `.tsv` fazem parte do pacote); sem recompilação.
- Fotos do usuário mostraram letras quebradas no seletor de fases (`Pi..a Pla.et`) e num texto de chão: sintoma compatível com um atlas de fonte maior que o original sobrescrevendo texturas vizinhas na VRAM (a hipótese da seção acima). Não foi confirmado em qual build a foto foi tirada nem o idioma.

### Legibilidade do árabe e rótulos de atributo (12/12/2026)

- Removidos dos seis `.tsv` os rótulos `Speed`, `Spin` e `Balance` (ficam em inglês como `Ollie` e `Trick`).
- Árabe: fonte do Windows em peso normal (antes negrito), tamanho inicial +1 (`capHeight + 2`, 16 a 20) e cor de preenchimento
  das letras novas passa a ser a mais clara entre as frequentes da fonte (antes a mais comum, um cinza escuro: o texto árabe
  saía mais escuro que o ASCII). A folha de letras foi conferida em imagem offline; **não foi visto no jogo**.
- Não tratado: as listras horizontais no texto árabe da foto (o ASCII original usa degradê por linha da paleta, as letras novas usam cor única).

### Rótulos de menu com "tricks" voltam a ser traduzidos (12/12/2026)

- A tela mostrou `VIEW TRICKS` em inglês no meio do menu em árabe. A regra "manobras não traduzem" vale para nomes de manobra e atributos, não para comandos de menu: `TOTAL TRICKS:`, `SPECIAL TRICKS`, `VIEW TRICKS`, `Trick Name`, `Edit Tricks`, `New Trick` e `%i tricks` voltaram aos seis `.tsv`. Seguem em inglês `Andy's Room`, `Speed`, `Spin`, `Balance` e `Trick`.
- Outras frases em inglês no menu: só `VIEW TRICKS` foi identificada na foto; pedir a tela das demais.

### Sim/Não nas caixas de diálogo (12/12/2026)

- Foto: `Yes`/`No` em inglês na caixa de saída em árabe. `Yes` e `No` estão em `nao-traduzir.txt` (aparecem em `if` ou em listas de opção). Conferido no QB: em `gamemenu`, `GOAL_UTILITIES`, `SKUTILS`, `BOARDSHOP`, `secrets_menu`, `strings`, `MEMCARD` e `MEMCARDMESSAGES` só aparecem como texto de exibição; `DIALOGBOX` também tem um uso em `if` e `NETOPTIONS` é arquivo de opções, então ficaram de fora.
- `loadTranslations` (`src/host/mod_idiomas.cpp`) e `translation_tables` (`idiomas.py`) agora aplicam a lista só às entradas globais, como o cabeçalho de `nao-traduzir.txt` já dizia; entradas por arquivo valem. Os seis `.tsv` ganharam `Yes`/`No` por arquivo nesses oito QBs. `idiomas.py conferir` ok nos seis.
- Não visto no jogo. Se a caixa de saída vier de `DIALOGBOX.qb`, ela continua em inglês.

## Novos idiomas: alemão, italiano, holandês, português de Portugal e catalão (22/12/2026)

- **O que entrou:** `idiomas/textos/{de,it,nl,pt-PT,ca}.tsv`, 791 entradas cada (as mesmas chaves e
  colunas de QB do `pt-BR.tsv`), gerados com ajuda de IA a partir do inglês. Os códigos de controle
  (`%i`, `%s`, `\\n`, `\\m5`, `\\c7`...) foram conferidos por script contra a chave original e os
  espaços iniciais e finais foram preservados. Nomes de manobra, de fase e os cinco atributos seguem
  em inglês, como nos outros idiomas.
- **Registro:** `src/launcher/languages.cpp` (11 idiomas; o seletor guarda o índice em 4 bits, máximo 15),
  `scripts/Testar-Pacote-Distribuicao.ps1` (lista de arquivos obrigatórios) e `idiomas/README.md`.
- **Fontes, sem receita nova:** o levantamento das fontes de texto do HUB (`helper`, `dialog`, `small`,
  `title`) mostrou que `ä ö ü ß Ä Ö Ü ì ò` já existem no disco e que os acentos de `pt-BR`/`es`/`fr`
  já têm receita. Faltam em todas o ponto médio `·` (U+00B7) e `Ò`/`Ì`; para não mudar o atlas dos outros
  idiomas, o catalão escreve `l.l` no lugar de `l·l` e `ALEATÒRIES` virou `A L'AZAR`. `º`/`ª` faltam na
  fonte `title`, então o italiano e o português de Portugal escrevem `Primo posto`/`Primeiro lugar`.
- **Seletor do launcher:** com 12 linhas a lista aberta de idiomas passa de 390 px e pode sair da janela
  de 720 px; `drawSettings` (`src/launcher/app.cpp`) agora sobe a lista para caber, em vez de cortá-la.
- **Validação offline:** `idiomas.py conferir` e `simular` sobre `original/extracted`: os cinco passam
  (`1072 strings trocadas em 25 arquivos, 0 problema(s)`). Nenhum caractere acima de U+00FF nos cinco.
- **Não medido:** nenhum dos cinco foi visto no jogo. Estouro de texto em menus (alemão e holandês
  costumam ficar mais longos que o inglês) e o ajuste do seletor com 12 linhas não foram vistos em tela.
  Polonês, tcheco, turco e russo (letras fora do cp1252) e coreano (sílabas demais) ficaram de fora:
  precisam de glifos novos ou de um modo de escrita novo no runtime.

## Mod do CJ: primeira etapa (22/12/2026)

- **Branch:** `feat/cj-character-mod`, num worktree separado a partir de `origin/main`, para não misturar com as
  alterações sem commit de `perf/gl-draw-batching`.
- **Levantamento (Ghidra não usado; só os QB já extraídos em `analysis/qb`):** a tela de seleção é a cena 3D da
  `skateshop`: `skater_select_array` (`SkateShop_scripts.q`, 14 entradas: 2 CAK, 12 personagens) liga cada
  personagem a um ped (`TRG_Ped_*`), um vídeo (`movies\*`) e uma música; a barra de pontos é uma `HMenu` com um
  sprite por entrada (`select_skater_create_top_bar`), então uma entrada nova aparece sozinha. A "foto" é uma
  faixa 3D girada de `360 * (disney_skater - 6) / array_size` graus (`skateshop_Setup`, `change_disney_skater`,
  `manifest_cur_skater`). Os perfis vêm de `master_skater_list` (`disneytricks.q`, 13 elementos); corpo e prancha
  são `desc_id` de `skaterparts.pre`.
- **Código:** `src/host/mod_idiomas.cpp` (`addCjSkaterProfile`, `addCjSelectEntry`, `modEnabled`; chamadas em
  `build`, antes da tradução), `src/host/mod_idiomas.h`; launcher: `Settings::mods` (`mods=` no `config.ini`),
  página `PageMods` em `src/launcher/app.cpp` (ícone, `drawMods`, `ActMods`/`ActModOn`/`ActModOff`) e
  `DISNEY_MODS_ATIVOS` em `applyGameEnvironment`.
- **Formato QB usado:** elementos de array são `{ ... }` (tokens `0x03`/`0x04`); a chave `Name` tem checksum
  `0xA1DC81F9`; as contas de ângulo têm os bytes `0F 0F 0C 2D 16 <checksum de array_size>` (3 ocorrências). A
  troca por `cj_strip_size` tem o mesmo tamanho, então nenhum salto relativo (`0x2E`/`Random`) se move; a
  definição `cj_strip_size = 14` entra antes do token final `0x00` e os elementos novos antes do `]` do array.
- **Validação offline:** `tests/mod_idiomas_offline_test.cpp` compilado com `cl` (include de `ps2xRuntime`,
  `native/original/iop/runtime` e `native/original/vu`) e rodado com `DISNEY_MODS_ATIVOS=cj` sobre
  `original/extracted`: `qb.pre` 975.048 bytes e `skateshop.pre` 956.072 bytes, as duas linhas
  `[mod-cj] personagem CJ cadastrado nos scripts`. Reabertos com um tokenizador em Python: `master_skater_list`
  com 14 elementos, o último com `"CJ"`, `"cj"`, `"Grove Street"`, `Name = cj` e `is_locked = 0`;
  `skater_select_array` com 15 elementos, o último com `Name = cj`; 0 contas de ângulo sobrando com
  `array_size` e `cj_strip_size` com 4 usos (1 definição + 3 contas).
- **Não medido:** nada foi visto no jogo (o jogo não foi aberto). Não se sabe se o jogo aceita o 14º perfil
  (saves, `switch $Name` do menu de fases sem caso `cj`), se o ped do Woody compartilhado com a entrada dele
  se comporta, nem como a posição 14 da faixa de fotos aparece (ela repete a foto do "custom girl").
  O runtime completo (`DisneySkateRuntime.exe`) não foi recompilado nesta etapa.

### Mod do CJ: modelo e foto, levantamento (22/12/2026)

- **Fonte do modelo:** `C:\Users\vitor\Downloads\cj_3d_model.rar`, entregue pelo usuário (nada baixado pelo agente).
  Conteúdo: `cj.obj` (1.721 vértices, 2.332 faces, 1.138 UVs, grupos `head`/`torso`/`legs`/`shoes`), `cj.smd`
  (um único osso `root`, sem pesos), `cj.3ds`, `cj.mtl`, `cj.JPG` (prévia com frente, costas e perfil) e 4 texturas
  (`head`, `torso`, `jeans`, `sneaker`) em BMP, PNG e TGA. Extraído em `$scratchpad\cj_src` e **não** copiado para o
  repositório (conteúdo da Rockstar).
- **Ferramentas em Low IL:** `7z.exe` e `NeversoftMultitool.exe` de `tools\` falham com "Acesso negado" ao gravar
  fora do repositório. Contorno: copiar o multitool para o scratchpad (`nmt\`) e rodar a cópia; `.rar` extraído com
  `System32\tar.exe`. Ver a nota em memória sobre a pasta de integridade baixa.
- **Pacotes dos personagens:** `skateshopped.pre` (2,7 MB) guarda, por personagem, `models\<nome>\<nome>.skin.ps2`,
  `.tex.ps2` e `.cas.ps2` (12 bytes: `02 00 00 00` + zeros) e o mesmo para `<nome>board.*`; `skateshop.pre` guarda
  `anims\<nome>\Stage_Idle`, `Stage_FidgetA/B`, `StandIdle` e `default`. `skaterparts.pre` tem as peças do
  personagem criado pelo jogador (`models\boy\*`, `girl\*`).
- **Formato `.skin.ps2` (THPS4, versão `3,4,1`):** as docs do multitool (`NeversoftMultitool.xml`) citam o formato
  do código do THUG (`scene.cpp`/`mesh.cpp`/`material.cpp`): posições `float` nos THPS4, tiras de triângulos com bit
  ADC, até 3 influências de osso. Em `woody.skin.ps2` (220.940 bytes): cabeçalho `3, 4, 1`, `u32` = 14 materiais;
  cada material tem 84 bytes (0x54) a partir de `0x10` — checksum do material, o checksum da textura (`0x5D02D18B`,
  o mesmo que abre `woody.tex.ps2`: `4, 1, 14, 0x5D02D18B...`), `0x24`, `0x1A`, zeros; depois `1`, `14`, a textura de
  novo e os blocos de vértices a partir de `0x4A8`, de 64 bytes cada (posição em 3 floats, índices de osso,
  normal, cor `0x80808080`, UV, pesos). **Isto é o que foi lido; o resto (contagens por malha, tiras, esfera
  delimitadora, mapa de ossos) ainda não foi decifrado.**
- **Oráculo:** `NeversoftMultitool mesh woody.skin.ps2 --tex woody.tex.ps2` converte o Woody em `.glb` (2.682
  triângulos). O decodificador do conversor do CJ deve reproduzir essa contagem e as posições antes de gerar o
  `cj.skin.ps2`.
- **Foto:** `ps2tex` sobre `SkateShop.tex.ps2` (dicionário com 79 texturas por checksum) só decodificou 2
  (`9924D0D8`: aliens do Toy Story; `D7286160`: tela "NOT AVAILABLE"), ou seja, os quadros de vídeo da seleção. Os
  nomes `customGirl.png`, `movie.png` etc. (CRC-32 dos nomes em minúsculas) não aparecem no arquivo, então a
  textura da foto de cada skatista ainda não foi localizada.
- **Não feito nesta seção (feito na seguinte):** o conversor, o registro nos `.pre` e a ligação do perfil ao corpo.

### Mod do CJ: formato decifrado, conversor e registro (22/12/2026)

- **`.skin.ps2` (THPS4, `3,4,1`), decifrado em `woody.skin.ps2` e conferido contra o multitool:** cabeçalho `3, 4, 1,
  nmat`; `nmat` materiais de 0x54 bytes a partir de `0x10` (`checksum do material, flag, checksum da textura,
  checksum do dicionário .tex, 36 (0x24), 26 (0x1A), 12 zeros, 1, 4, 0xC1000000`); depois `1, nmat, checksum do
  dicionário, nmat`; depois `nmat` malhas, **uma por material**. Cada malha: 22 palavras (0x58) — `0x485B2EED`
  (Woody; o Kid usa outro valor), `0, 0x4B189680, 0, 0`, esfera do modelo (centro xyz + raio), checksum do material,
  `0x80002097`, meia-extensão do modelo (3 floats), meia-extensão da malha (3), centro e raio da malha (4), nº de
  vértices — seguida de N vértices de 64 bytes: `u, v, cor 0x80808080, nx, ny, nz, w0, w1, w2, osso0..2, x, y, z,
  flags` (`0x8000` = ADC). Cauda de 4 bytes zero. O Woody parseia até o último byte (14 malhas) e dá 2.684
  triângulos contra os 2.682 do multitool (que descarta 2 degenerados); o `.skin` do CJ gerado aqui é lido pelo
  multitool com 2.332 triângulos, igual às faces do OBJ.
- **Tiras:** a malha é uma lista de tiras; os dois primeiros vértices de cada tira levam ADC e o terceiro não. A
  conta de paridade do GS (inverte nos índices ímpares) vale a partir do 1º vértice da tira; o triângulo
  `(i-2, i-1, i)` com `i - início` par tem o produto vetorial **para dentro** (contra a normal do vértice). O
  conversor emite triângulos soltos (3 vértices, ADC nos dois primeiros) na ordem horária vista de fora. Tamanho
  máximo de malha nos arquivos do jogo: 870 vértices (Kid); o conversor corta em 780 e cria um material por pedaço
  (materiais podem dividir a mesma textura, como no `boy.skin`).
- **`.tex.ps2`:** `4, 1, n, checksum do dicionário, 0, 0, n` (28 bytes), depois n registros: `checksum, log2(largura),
  log2(altura), 0x13 (PSMT8), cf, zeros` (36 bytes no primeiro, 32 nos demais), CLUT de 256 cores (`cf` 2 = RGBA5551
  de 16 bits, `cf` 0 = RGBA8 de 32 bits com alfa `0x80`) e `largura*altura` índices de 8 bits, de cima para baixo
  (UV `v` direto, sem inverter). Conferido: o render das 14 texturas do Woody bate com o multitool. O CJ usa `cf` 0
  e 4 texturas quantizadas para 256 cores (cabeça 128x128, tronco 256x256, calça 128x256, tênis 64x64).
- **Esqueleto:** o CJ é humano, então joga com o esqueleto, as animações e os truques do **Kid** (`skeleton = kid`,
  `anim_checksum = animload_kid`), não os do Woody. O corpo ajustado à pose-base do `boy.skin.ps2` (T com pernas
  abertas ~23°, braços a 90°, cabeça grande): braços girados de ~71° em torno do ombro e esticados (comprimento
  42,5), pernas giradas ~23° em torno do quadril e comprimidas (x0,94), pés só transladados, tronco remapeado em
  y, cabeça ampliada 2,5x. Pesos: 3 vértices mais próximos do corpo do `boy.skin` (inverso da distância), até 3 ossos.
  Sobreposição com o Kid conferida em vista frontal e lateral; nenhuma animação foi vista no jogo.
- **Código novo (`src/host/mod_idiomas.cpp`):** `addCjSkaterProfile` agora clona o **Kid** (último elemento), com
  `appearance_cj`; `addCjAppearance` (entrada `CJBody` → `models/cj/cj.skin` na tabela `body = [...]` e
  `appearance_cj`); `addCjStagePed` (nó `TRG_Ped_CJ` em `SkateShop.qb`, esqueleto e animações do Kid); `addCjSelectEntry`
  passa a usar `TRG_Ped_CJ`; os 3 arquivos `models\cj\cj.{skin,tex,cas}.ps2` são acrescentados a `anims_kid.pre`
  (carregado por `load_pro_skater` com `first_name`) e a `skateshopped.pre` (peds do palco). Os arquivos vêm de
  `mods/disneys-extreme-skate-adventure-cj-skater/models/cj/` (pasta ignorada pelo git), apontada pelo launcher em `DISNEY_MOD_CJ_DIR`. O mod só liga se
  os 3 arquivos, o perfil, o corpo, a entrada e o ped forem todos aplicáveis.
- **Gerador:** `mods/disneys-extreme-skate-adventure-cj-skater/ferramentas/` (`extrair_boy.py`, `cjbuild.py`, `cjfit.py`, `skinlib.py`, `texlib.py`, `render.py`);
  o OBJ e as texturas do CJ (Rockstar) ficam só na máquina do usuário.
- **Validação offline:** teste offline recompilado (`cl`, exit 0) e rodado com `DISNEY_MODS_ATIVOS=cj` e
  `DISNEY_MOD_CJ_DIR`: `anims_kid.pre` 978.676 bytes e `skateshopped.pre` 3.349.356 bytes, com os 3 arquivos
  idênticos aos gerados; `qb.pre` com 14 perfis (o último `'CJ'`, `Name = cj`, `skeleton = kid`,
  `anim_checksum = animload_kid`, `default_appearance = appearance_cj`), `appearance_cj` e `CJBody` presentes;
  `skateshop.pre` com `TRG_Ped_CJ` (`SkeletonName = kid`, `AnimName = animload_kid`, `profile = appearance_cj`) e a
  entrada da seleção apontando para ele. Launcher recompilado (exit 0, sem `warning C`).
- **Não medido:** o runtime completo não foi recompilado (o worktree não tem a árvore de build) e **o jogo não foi
  aberto**. Não se sabe se: o jogo carrega `cj.skin` com materiais divididos em vários pedaços e 780 vértices por
  malha; o mapa de ossos do Kid vale para os índices copiados; `animload_kid` já está carregado no palco (o ped depende
  disso); a cabeça 2,5x e o pescoço ficam aceitáveis em movimento; a posição 14 da faixa de fotos ainda mostra a
  foto do "custom girl"; o vídeo e a música da seleção ainda são os do Woody; faltam as falas.
- **Foto (mesmo dia):** `SkateShop.tex.ps2` (`skateshopscn.pre`, 1.600.320 bytes) tem 4 imagens 32 bits de 256x256 (quadros
  de vídeo), 13 fotos 64x64 PSMT8 a partir de `0x1449D0` (Tarzan, Zurg, Buzz, Jessie, Nala, Timon, Rafiki, Simba, kid
  menina, kid menino, Terk, Tantor, Jane) e a do **Woody** em `0x185720` (checksum `0x44240C56`); registros de 32 bytes
  de cabeçalho + CLUT RGBA8 (1.024) + 4.096 índices, linhas de baixo para cima. Os nomes (`customGirl.png` etc.) não
  batem com nenhum CRC testado, então não dá para usar `Obj_ReplaceTexture`: a foto é gravada nos bytes da face do
  Woody. Como a faixa gira `360*(i-6)/14`, o CJ passou a ocupar o índice 6 e o Woody foi para o 14 (mostra a
  face da kid menina). Verificado offline: ordem dos `id` com `TRG_Ped_CJ` no 7º lugar e `TRG_Ped_Woody` no último;
  os 5.120 bytes da foto idênticos aos de `foto.bin`. Falta ver no jogo.

### Mod do CJ: falas (22/12/2026)

- **Como o motor toca voz:** `PlaySkaterStream Type = "bail" chance = 50` (`bails.q`, `GeneralBail`) é nativo; ele monta o nome
  da voz do skatista (`kidm_bail05` etc. para o Kid, `<nome>_bailNN` para os outros). `Playstream <nome>` (QB) chega a
  `0x11a398` com o CRC do nome (`native_audio.cpp`, `streamHashes` = CRC do nome-base do que está no catálogo).
  `ProfileEquals is_named = <nome>` já é usado em `SKATER_SFX.q`.
- **Bytecode:** `0x23 nome` abre script, `0x25` é `if`, `0x26` `else`, `0x28` `endif`, `0x24` `endscript`, sem
  deslocamentos (só `Random`: `0x2F n` + n offsets relativos ao fim de cada campo, ramos `nome + 0x2E off`, o último sem salto).
- **Código:** `detail::addCjBailVoice` (`mod_idiomas.cpp`) troca os 26 bytes da chamada original por uma chamada a
  `cj_voice_bail` e acrescenta o script antes do `0x00` final (só se existir ao menos um `cj_bailNN.wav` em
  `mods/disneys-extreme-skate-adventure-cj-skater/vozes`); `native_audio.cpp` registra os `cj_*.wav` como `stream/pros/cj/<nome>`. Sem relocação de saltos:
  a chamada fica dentro de `if NOT GotParam NoScuff`, que não usa offsets.
- **Validação:** teste offline com 3 arquivos fantasmas: `bails.qb` tokeniza até o fim, o script tem 6 ramos
  (3 vozes + 3 `nostream`) com offsets coerentes e só resta 1 chamada a `PlaySkaterStream` (dentro do `else`);
  `native_audio.cpp` passa em `cl /Zs`. **Não medido:** nada rodou; os WAVs do CJ não existem na máquina; as falas de
  manobra (`trickStream`) e as de pulo não foram ligadas.
- **Manobras (22/12/2026):** `addCjTrickVoice` troca o checksum de `PlaySkaterStream` por `cj_voice_trick` nas 9 chamadas
  `Type = $ trickStream` (airtricks 4, grindscripts 2, liptricks 2, manualtricks 2) e define o script em `airtricks.qb`: se o
  perfil é o CJ toca `cj_trickNN` (N vozes + N `nostream`), senão repassa `Type`/`chance` à chamada original. Offline com 2
  arquivos fantasmas: os 4 `.qb` tokenizam até o fim, 1 chamada original restante (dentro do `else`). Diferença: no CJ o
  `chance` do original é ignorado (sempre 50%). Falas de pulo e `kidm_special` não ligadas; nada rodou no jogo.

### Mod do CJ: foto real e música da seleção (22/12/2026)

- **Foto:** `ferramentas/fotopng.py` converte uma imagem (PNG/JPG) em `foto.bin` (imagem inteira reduzida para 64x64,
  256 cores, CLUT RGBA8 + índices de baixo para cima); a foto do CJ passou a ser a imagem fornecida pelo usuário
  (`foto.png`, local). Offline: `foto.bin` idêntico à região gravada em `skateshop.tex.ps2`.
- **Música:** se existir `musica/cj.wav`, `addCjSelectEntry(qb, true)` troca a string `music\Woody` do clone do CJ por
  `music\CJ` e o `native_audio` registra o arquivo como `music/cj`. Offline: o `.qb` fica com 1 `music\CJ` (CJ) e 1
  `music\Woody` (a entrada do Woody, no fim). O arquivo de áudio **não** é baixado pelo agente (o usuário indicou um
  vídeo do YouTube; o recorte a partir de 0:20 precisa ser feito por ele). O vídeo (`movies\woody`) continua o do Woody.
- **Diagnóstico da primeira abertura:** `analysis/launcher/config.ini` tinha `mods=` vazio e o `game-session.log` não
  tinha linhas `[mod-cj]`: o mod não estava ligado na aba Mods, por isso o CJ não apareceu.

### Mod do CJ: falas recortadas e correção do travamento (22/12/2026)

- **Travamento ao ligar o mod:** o `native_audio.cpp` lia `DISNEY_MOD_CJ_DIR` com `getenv` (bytes ANSI) e `u8path` lançava
  "Não existe mapeamento para o caractere Unicode..." por causa do acento em "Área de Trabalho"; a exceção derrubava o jogo ao
  entrar no menu (`game-session.log`). Agora o caminho vem de `_wgetenv` (UTF-16) e o bloco tem `try/catch`.
- **Falas:** do MP3 fornecido pelo usuário (`fonte/falas.mp3`, local), transcrito com `faster-whisper` (modelo `small`, inglês;
  o áudio é o original em inglês). Recortes por tempo de palavra e conferidos transcrevendo cada WAV: `cj_bail01..05`
  ("Ah, shit. Here we go again." / "At least it was before I fucked everything up" / "It's my constitutional right, bitch!" /
  "Ain't that a surprise?" / "I'm just a fat bitch, huh?") e `cj_trick01..06` ("What's up, player?..." / "Hey, let me show you
  this." / "You think I ain't a player?" / "Yes, I'm a maniac with a gun." / "I'm a businessman and this is my business" /
  "You think I'm just a well-dressed clown?"). Mono, 44,1 kHz, volume normalizado, fade de 20/60 ms. Offline: `bails.qb` e os 4
  scripts de manobra com os 5 + 6 ramos tokenizam até o fim. **Não medido:** nada rodou no jogo; a escolha queda/manobra é
  por sentido da frase, sem teste de jogo.

### Mod do CJ: travamento ao entrar no menu, segunda correção (22/12/2026)

- **Sintoma:** com o mod ligado o jogo congelava ao entrar no menu e o log terminava em `window close requested`, logo depois
  da busca de `SKATE4.WAD`/`MUSIC.WAD`/`STREAMS.WAD`, sem exceção (a de acento já estava corrigida: `[native-audio] 1286 named PCM`).
- **Falha de projeto encontrada:** o ped do palco (`TRG_Ped_CJ`) apontava `AnimName = animload_kid`, mas a tela de seleção
  carrega as animações dos peds por `load_level_anims` (`animload_<nome>ped`, arquivos dentro de `SkateShopPed.pre`) e
  `animload_kid` não é chamado ali (o `anims_kid.pre` só é carregado temporariamente por `load_pro_skater`); sem `default.ska`
  e `Stage_*` o ped ficava sem animações. Agora `addCjPedAnims` define `animload_cjped` em `SkateShop.qb` (5 `LoadAnim` com
  `anims\cjped\*.ska`), `load_level_anims` o chama logo depois de `animload_woodyped` e o build copia as 5 animações do Kid
  (`default`, `StandIdle`, `Stage_Idle`, `Stage_FidgetA/B`) de `anims_kid.pre` para `SkateShopPed.pre`.
- **Scripts de fala:** `cj_voice_bail` e `cj_voice_trick` não tinham tokens de fim de linha (`0x01`), que todo script do jogo
  tem entre comandos; passaram a ter.
- **Validação:** offline, `skateshop.qb` tokeniza até o fim com 1 definição, 1 chamada e 1 referência do ped; as 5 cópias
  `anims\cjped\*.ska.ps2` estão no `skateshopped.pre`. **Não medido:** nada rodou no jogo; a causa do congelamento ainda não
  está confirmada (corpo com 10 malhas de até 780 vértices e memória do palco continuam como hipóteses).

### Mod do CJ: etapas de diagnóstico e validador offline (22/12/2026)

- **Por que o menu congela:** `skateshop_Setup` define `disney_skater = 6` ao entrar na loja; `manifest_cur_skater` cria logo o ped do
  índice 6 (agora `TRG_Ped_CJ`), toca `music\CJ` e o filme dele. Qualquer falha na criação do ped (corpo, animações, esqueleto) aparece
  como congelamento ao entrar no menu. O índice 14 (Woody, no fim) só é usado se o jogador girar até ele.
- **Etapas:** `DISNEY_MOD_CJ_ETAPA` ou `mods/<mod>/etapa.txt`: 1 = perfil com corpo do Kid; 2 = + roleta/palco com ped copiado do Woody
  (testa a estrutura sem corpo novo); 3 = completo. O resultado de cada etapa no jogo diz qual camada trava.
- **Validador:** `mods/<mod>/ferramentas/validar_saida.py`; as três etapas passam offline (todos os `.qb` tokenizam, perfil, aparência,
  array, ped, script de animações, corpo idêntico ao gerado, foto idêntica ao `foto.bin`). **Não medido:** o jogo.

### Ghidra nos scripts e onde o jogo travou com o mod do CJ (22/12/2026)

- **Ghidra/REA:** `scripts/Ghidra.Common.ps1` só procurava `tools\ghidra-12.1.4` dentro do repositório (ignorado pelo git e ausente). Agora usa a
  instalação existente do REA (`Documentos\ChatGPT\REA\tools\ghidra-12.1.4\ghidra_12.1.4_PUBLIC`) com o JDK do sistema. Validado: o
  `ps2_function_report.java` decompilou `0x16b6a8`. O MCP do REA não abre o ELF MIPS no Windows (o provedor Ghidra aceita só PE), então a
  análise do ELF vai pelo Ghidra em modo headless.
- **Local do travamento:** `game-session.log` termina com `PC=0x16be98 RA=0x16b64c`. `0x16b4b0` é o carregador de **texturas** (`.tex.ps2`)
  e `0x16b6a8` trata cada textura (cabeçalho `hash, log2 larg, log2 alt, psm, ?, mips`; psm `0x13` = PSMT8 com paleta de 0x400 bytes), não
  o personagem. O laço em `0x16be98` roda `mips` vezes (pulado se `mips < 1`); com `mips` lixo vira laço quase infinito.
- **Verificado offline:** as 4 texturas de `cj.tex.ps2` têm cabeçalho igual ao do Kid (mips = 0) e o tamanho calculado pela fórmula do motor
  fecha exatamente no fim do arquivo (123040). **Não medido:** qual textura desalinha de fato no jogo; falta teste no jogo (etapas 1–3).

### Mod do CJ: roleta sem substituir ninguém (22/12/2026)

- **Limite do tambor:** a faixa de fotos (`movie_strip`, em `SkateShop.geom.ps2`) tem 14 faces com pacotes VIF prontos e `TEX0` com o
  endereço de VRAM de cada textura gravado (`TBP0` desce 0x10 por face). Uma 15ª face exigiria geometria nova e uma textura nova fora
  desses endereços; não foi feito.
- **Como o jogo acha texturas:** `Obj_ReplaceTexture` (handler em `0x1ea764`, `0x19bd20` → `0x1a3ba0`) procura a chave
  `crc(nome em minúsculas) * m`, com `m` da lista `2,3,4,6,12,8` (`0x2fd618`). Os `.png` do `SkateShop.tex.ps2` usam `m = 2`
  (conferido com as 11 `Crew_*.png`, `Crew_blank.png`, `customGirl/Boy(.png/_orig.png)`).
- **Solução dinâmica (sem efeito colateral):** o CJ é acrescentado no índice 14 e o Woody fica no 6. Como `cj_strip_size = 14`, o 14 cai na face
  do índice 0 (textura `customGirl.png`). Com o mod ligado, os pixels de `customGirl.png` (chave `0x16a07976`) são regravados com a foto do CJ;
  só a faixa usa essa textura, e o jogo sempre a substitui por `$mug_shot` (`customGirl_orig.png`, byte a byte igual ao original). O script novo
  `cj_strip_face`, chamado no começo de `manifest_cur_skater`, põe `customGirl.png` na face quando `disney_skater > 13` e devolve a foto da
  menina nos outros índices. Nenhuma outra textura é alterada (uma versão anterior usava `Crew_blank.png` e mudava a tela de CAK em branco).
- **Verificado offline:** `validar_saida.py` passa nas etapas 1–3 (script definido/chamado, foto idêntica ao `foto.bin`).
  **Não medido:** o comportamento no jogo (troca de personagem na roleta, ped do CJ).

## Mod do CJ: estado de 22/12/2026

- **Roleta:** o CJ é o 15º elemento de `skater_select_array` (índice 14), clone do Woody com ped `TRG_Ped_CJ`, música `music\CJ` e vídeo `movies\cj`.
  As três contas de ângulo recebem `$ array_size = 14` (variável local, inserida antes de cada conta), então o CJ cai no ângulo do índice 0, a face
  da menina da criação de personagem: a faixa tem 14 faces fixas em `SkateShop.geom.ps2`. Uma face só dele exige reconstruir essa geometria para 15 faces; não iniciado.
- **Duas chamadas a `addCjSelectEntry`** em `src/host/mod_idiomas.cpp`: a primeira é só uma pré-checagem e a segunda monta o script de fato. Durante horas só a
  primeira recebia as mudanças (foto/vídeo), por isso elas não apareciam no jogo; as duas passam agora `cjPhoto` e `cjVideo`.
- **Foto própria (experimental, desligada por padrão):** `cj.tex.ps2.foto` traz `cj_photo.png` (64x64) como 5ª textura e um bloco em `manifest_cur_skater`
  troca a face da faixa para ela. Com esse conjunto o CJ deixou de ser selecionável (rodadas sem jogador: Woody → Timon → Mallie → Ryan, sem CJ, e nenhum
  `music/cj` no log). Sem ele (`cj.tex.ps2` de 4 texturas) o CJ aparece com modelo, estatísticas e música. Não se sabe qual das duas partes (textura de 5 itens ou bloco de script) causa a falha;
  `DISNEY_MOD_CJ_FOTO=tex` liga só a textura e `DISNEY_MOD_CJ_FOTO=tudo` (ou o arquivo `foto_na_faixa.txt`) liga as duas. Não testado.
- **Vídeo:** o jogo procura `\MOVIES\CJ.PSS` direto no disco quando o nome não está na lista de 26 vídeos (`FUN_00116bd8`, mensagem "Didn't find in cache!").
  O PS2Recomp local (`Support.h`, `cdModOverlayLookup`, também em `vendor/PS2Recomp-port.patch`) serve esse arquivo de `mods/.../video/cj.pss` quando ele não existe no disco extraído.
  A primeira versão (`ffmpeg -f mpeg`, MPEG-1) foi encontrada pelo jogo (`lsn=0x200a53`, 14129152 bytes) mas a tela ficou preta: o demuxer do runtime espera MPEG-2 (pack `0x44`, PES `0x80`). Convertido com `-c:v copy -f vob`; **não testado em jogo**.
- **Não reproduzido:** o travamento ao confirmar o CJ. As rodadas sem jogador fecharam a janela (`window close requested`) antes dos botões de confirmar.
- **Geometria da faixa (leitura offline de `SkateShop.geom.ps2`, 134224 bytes, 22/12/2026):** o nome `movie_strip` (`0xaeffa246`) aparece em 16 entradas de 96 bytes:
  uma de raio 124 (`0x1d780`, provável pivô do objeto), 14 em `0x1fac0..0x1ff40` (esfera de corte x,y,z,r nos 16 primeiros bytes; ponteiro do pacote VIF em `+0x10`;
  nome em `+0x20`) e duas repetições em `0x20600`/`0x20660`. Cada pacote tem 224 bytes (`0xE0`), um `UNPACK V4-16` (`09 80 04 6d`) com 4 vértices `s16` (x,y,z,flag) e a
  escala `1/16`. **Decodificado depois (offline):** os vértices `s16/16` de cada pacote são pares (±x, 0..29, ±z) em torno da origem do tambor, ou seja, cada face é um
  retângulo **diametral** (largura 39 = 2 × raio 19,5) que passa pelo eixo. As 14 entradas são 7 planos a 25,7° um do outro (12,9°, 38,6°, 64,3°, 90°, 115,7°, 141,4°, 167,1°),
  cada um com duas entradas de enrolamento oposto (frente e verso). O tambor é, portanto, uma "agenda de cartões" de 7 planos × 2 lados = 14 faces. Para o CJ ter face
  própria é preciso um 8º plano (16 lados, 22,5°), o que obriga a girar os 7 planos existentes (recalcular os vértices e as esferas de corte), acrescentar 2 entradas de 96 bytes
  e um pacote VIF de 224 bytes (com o TBP/TEX0 de uma textura residente), e trocar `$ array_size` de 14 para 16 nas três contas de ângulo. **Não feito:** a tabela de entradas tem
  tamanho/contagem no cabeçalho e ponteiros (`0x1fa..`) que precisam ser conferidos no carregador do `.geom.ps2` (Ghidra) antes de crescer o arquivo; o campo de textura de cada
  pacote também ainda não foi lido.
- **Carregador do `.geom.ps2` (Ghidra headless, 22/12/2026):** o REA (`mcp__rea__*`) não abre ELF MIPS no Windows ("Windows Ghidra P0 accepts PE targets only"); o que funciona é
  `scripts/Ghidra.Common.ps1` (`Initialize-Ghidra`) com `analyzeHeadless analysis DisneySkate -process SLUS_206.07 -noanalysis -readOnly -postScript <script.java>`.
  O formato `"levels\%s\%s.geom.%s"` está em `0x312478` e só é usado em `FUN_00192808` (`0x192814`), que monta o nome e chama `FUN_00171b88`
  → `FUN_001549b8(hash, 1)` (carrega o arquivo) e guarda o ponteiro em `cena+0x294` (`FUN_00183a08`). `FUN_001549b8` trata o arquivo **no lugar**:
  `raiz = base + *base; no = raiz + *raiz` (para este arquivo: cabeçalho `16`, e `no = base + 0x10 + 117504 = 0x1cb10`), chama `FUN_001529c0` (soma `base`
  aos ponteiros relativos do nó: `+0x20` filho, `+0x24`, `+0x28` irmão, `+0x34`, `+0x38`, `+0x4c`, recursivo; `-1` vira 0; a lista em `+0x38` é
  `[n, (ptr, m, m ponteiros)...]`) e `FUN_00152bf8` (encadeia o nó na lista de cenas). Conclusão: os ponteiros do `.geom.ps2` são deslocamentos relativos ao início do
  arquivo e **nenhuma contagem global** precisa mudar, mas um nó novo deve entrar na árvore (irmão/filho) e na lista `+0x38`, e as 96 bytes que li
  como "entradas" (nome em `+0x20`, ponteiro de pacote em `+0x10`) são folhas de malha, não esses nós. Falta decompilar a rotina de desenho/`+0x38` para ligar a 15ª face.
- **Criação dos objetos da cena (Ghidra, `FUN_00183b10`, chamada por `FUN_00183cc8`):** a partir de `cena+0x294` (raiz do `.geom.ps2`), percorre a árvore de nós
  (`FUN_001545b0` = filho em `+0x20`, só se `flags & 2 == 0`; `FUN_00154660` = irmão em `+0x28`; `FUN_00154510` = nome em `+0x30`; `FUN_001540b8` = bit 2 de `+0x1c`). Para
  cada nó com o bit 2 cria **um objeto de jogo** (`FUN_00183eb0`, 0x90 bytes) com o nome `+0x30` e o modelo desse nó. Ou seja, `movie_strip` é um único objeto cujos 14 retângulos
  são a malha do nó; a rotação (`Obj_Rotate`) gira o objeto inteiro. Dos nós, o raiz (`0x1cb10`) lido offline tem flags `0xff000001`, filho em `0x1cb60`; o nó de `movie_strip` e o
  formato exato da lista de malhas (`+0x38`) ainda precisam ser decompilados (consumidor do `+0x38`, rotina de desenho) para saber onde acrescentar o 8º cartão.
- **Árvore do `SkateShop.geom.ps2` decodificada (22/12/2026):** os ponteiros são relativos a `R = 0x10` (`raiz = R + *R = 0x1cb10`; `FUN_001529c0` soma `R`). Nó = 0x60 bytes: esfera de corte
  `+0x00` (x,y,z,r), flags `+0x1c` (bit 2 = grupo com filhos, `0xff000003` = malha), filho/pacote `+0x20`, irmão `+0x28`, nome `+0x30`. O grupo `movie_strip` (`0xaeffa246`) é o nó `0x1d770`
  (filhos a partir de `0x1fab0`) com **14 malhas-cartão** (nós `0x1fab0..0x1ff30`, passo `0x60`, mais o nó `0x20650` fora da sequência), ligadas por `+0x28`; o nó `0x205f0` do mesmo nome é outra malha
  (fundo, sem retângulo de 4 vértices) e não é cartão. Cada cartão tem pacote VIF de 224 bytes em `R + *(nó+0x20)`: `UNPACK V4-16` com 4 vértices `s16` (x,y,z,flag) em coordenadas
  centradas no eixo (por exemplo `(244,232,-194)`, `(-245,232,193)`, `(244,-231,-194)`, `(-245,-231,193)`, unidade 1/16) e `TEX0` em `pacote+0x40` (TBP0 desce de `0x3760` a `0x35e0`, com saltos; o
  14º cartão usa `0x2c30`). O ângulo de cada cartão (atan2(z,x) do primeiro vértice) é −38,5°, −64,2°, −89,8°, −115,5°, −141,3°, −167°, 167,4°, 141,5°, 115,8°, 90,2° (nó `0x20650`), 64,5°, 38,7°, 13°, −12,6°:
  14 cartões a 25,7°, cada um um retângulo largo (39) pelo eixo. Para 15 cartões a 24° basta reescrever os vértices (rotação em torno do eixo vertical), acrescentar um nó de 0x60 bytes e um pacote
  de 224 bytes no fim do arquivo (`+0x28` do último irmão aponta para ele; ponteiros novos = deslocamento − 0x10) e usar `array_size = 15`. **Falta** saber, sem rodar o jogo, qual nó é o
  cartão do índice 6 (o que fica de frente com a roleta em repouso) e o sentido da rotação (`Obj_Rotate axis_angle` sobre `(0,0,-1)`), para atribuir o ângulo certo a cada índice, e qual textura
  (TBP0) o cartão novo usa sem deslocar as demais.
- **Ordem dos cartões resolvida offline (22/12/2026):** a ordem dos nós (`0x1fab0`, passo `0x60`, depois `0x20650`) é a ordem dos índices: o ângulo de cada nó cai exatamente em
  `−38,5° − 25,714° × k` (k = 0..13; o nó `0x20650`, 90,2°, é k = 9, só está no fim da cadeia). Confirmado por dois indícios: o TBP0 de k = 0 (`0x3760`) e k = 1 (`0x3750`) são vizinhos e
  a ordem do arquivo coloca `customBoy.png` (k = 1) antes de `customGirl.png` (k = 0) com TBP crescente. Logo, com o script `ângulo = 360·(índice−6)/array_size`, o layout de 15 cartões é
  `θ'_k = θ_6 − 24°·(k−6)` para k = 0..13 e `θ'_14 = θ_6 − 192°` (CJ), sem depender do sentido da rotação nem da câmera (θ_6 = −38,5° − 154,3° = 167,2°, nó `0x1fcf0`).
  **Pendente:** a textura do cartão novo. Os `.png` do `skateshop.tex.ps2` não trazem o TBP no registro; o TBP gravado nos pacotes é fixo e não deriva da posição no arquivo
  (pares de cartões a `0x10` separados por `0x20`), então uma textura nova no fim do arquivo não tem endereço previsível sem decifrar a alocação de VRAM (`FUN_0016b6a8`, 780 linhas).
  As 11 `Crew_*.png` são usadas como foto das predefinições da tela de criação (`info_esc`), por isso sobrescrever uma delas teria efeito colateral visível.
- **Alocação de VRAM das fotos (Ghidra, tentativa de 22/12/2026, sem conclusão):** `Obj_ReplaceTexture` → `FUN_0019bd20(obj, nome_do_modelo, src, dest)` percorre o vetor de modelos do objeto
  (`obj+0x64`, hash do nome em `+0x14`; `-0x3b1871de` = todos) e chama `FUN_001a3cc0(modelo, src, dest)`, que acha a textura `src` no dicionário do modelo (`modelo+8`; chave `crc*m`, `FUN_001a3ba0` →
  `FUN_001a3da8` → `FUN_001a4348`, tabela hash de nós de 12 bytes) e despacha por método virtual (`FUN_001a3458`, vtable `+0x1c`) a troca para a textura `dest`. O carregador `FUN_0016b6a8` lê, por
  textura do `.tex.ps2`, `hash, flags(−1 = sem dados), log2 larg, log2 alt, psm, mips` e usa dois buffers de 0xa20 bytes alternados (`DAT_00346be8 ^= 0x1e20`) — **não** há endereço de VRAM no registro.
  Os TBP0 fixos do `.geom` (`0x3760`, `0x3750`, `0x3720`...) vêm de um layout calculado fora do arquivo; os 14 TBP não seguem a ordem dos índices (o índice 9 usa `0x2c30`, longe dos demais). Sem
  decifrar o método virtual que liga a textura ao endereço, não dá para prever o TBP de uma textura nova; **não resolvido**.

## Mod do CJ: tambor de fotos com 15 cartões (22/12/2026)

- **O que foi feito:** `detail::addCjDrum15` (`src/host/mod_idiomas.cpp`) reescreve, só em memória e com o mod ligado, `levels\skateshop\skateshop.geom.ps2` dentro de `\pre\skateshopscn.pre`.
  Os 14 cartões do `movie_strip` passam de 25,71° para 24° (mesmo raio do anel, largura de cada cartão `2·R·tan(π/15)`, 7 % mais estreita), e um 15º cartão
  (cópia do índice 0, mesma textura e mesmo banco de texturas) entra no fim do arquivo e da cadeia de irmãos. Com a lista de 15 personagens a conta
  de ângulo do jogo (`360·(índice−6)/array_size`) já usa o tamanho real, então os três `$ array_size = 14` locais não são mais inseridos quando o tambor é aplicado.
- **Correção da ordem dos cartões:** o cartão do índice 6 (Woody, o que fica de frente em repouso) é o único de outro banco de texturas (chave `0x81eaf44d` em `+0x2c`, TBP `0x2c30`, nó `0x20650`,
  ψ = 0,2°). As 11 texturas desconhecidas + `customBoy`/`customGirl` são 13 registros consecutivos do `skateshop.tex.ps2`, com TBP crescente na ordem do arquivo; isso põe
  `customGirl` (índice 0) no nó `0x1fbd0` e `customBoy` (índice 1) no vizinho `0x1fc30`. Logo o índice `j` está no cartão de ângulo `ψ_frente − 25,714°·(j−6)`.
  Uma leitura anterior desta página (índice = ordem dos nós, `θ_6 = 77°`) estava deslocada 3 posições e foi corrigida.
- **Verificação offline:** o modelo do cartão (centro em `R` do eixo, vértice 0 a +90° do centro, `v1 = −v0`) reproduz os 14 originais com erro máximo de 1/16 de unidade;
  a saída C++ é idêntica byte a byte à de um protótipo Python independente; `validar_saida.py` confere 15 cartões na cadeia, ψ a 24,00° entre vizinhos, simetria de vértices,
  largura, o cartão da frente em ψ ≈ 0,2° e o cartão novo no fim do arquivo (`tudo certo`).
- **Não medido:** o jogo. O anel de fundo (nó `0x205f0`, 56 vértices, polígono de 14 lados em raio ~88,5) **não** foi alterado; foto própria do CJ ainda não existe (o cartão novo mostra a mesma
  foto do cartão da menina); a alocação de VRAM das fotos continua sem decifrar. Para voltar à roleta antiga: `DISNEY_MOD_CJ_TAMBOR15=0`.

### Mod do CJ: primeira rodada em jogo com o tambor de 15 cartões (22/12/2026)

Rodada única autorizada (`run-d1`, save de teste, 5600 quadros, entradas sintéticas). Observado nas capturas e nos logs:

- `[mod-cj] tambor de fotos com 15 cartoes: aplicado`; a seleção do CJ abre, o modelo aparece no palco, a música `music/cj` toca (`Start PCM music/cj`).
- A faixa de fotos **não mostra a foto do CJ**: o cartão novo copia o nó do índice 0, então exibe a textura CAK (um rosto de criança). Confirma que a foto própria depende de uma textura residente com TBP próprio (ainda não resolvido).
- O relato do usuário de roleta "dessincronizada" não foi isolado nas capturas: os vizinhos do cartão do CJ mostram terk (13) de um lado e rostos CAK do outro, coerente com 15 cartões a 24°, mas o cartão da frente repete a foto CAK. Falta uma sequência de capturas índice a índice para separar "cartão repetido" de "ângulo deslocado".
- Vídeo: `\MOVIES\CJ.PSS;1` é encontrado 54 vezes (`sceCdSearchFile:ok`, 0xd95000 bytes), mas nenhuma captura mostra o vídeo; reprodução ainda não confirmada.
- Voz: nenhum `Start PCM stream` apareceu na rodada inteira, nem para manobras e quedas do CJ; os scripts `cj_voice_trick`/`cj_voice_bail` não geraram evento de voz. Causa não identificada (hash do nome confere com `originalHash`; falta rastrear se `ProfileEquals is_named = cj` é verdadeiro em jogo).
- Gameplay: na rodada sintética a fase carregou e correu normalmente (pontuação subindo até a pausa); o travamento relatado pelo usuário não foi reproduzido.

Segunda rodada (`run-d2`, capturas a cada 30 quadros, 22/12/2026): a janela fechou logo após o CJ aparecer na seleção (antes das entradas de confirmação), então a confirmação continua sem teste. Com o CJ selecionado a faixa mostra, da esquerda para a direita: Terk (13), um cartão com **rosto de menino** (o cartão novo), outro rosto de menino e o restante; com Mallie Ann (0) selecionada o cartão da frente é a menina e o vizinho da esquerda é o menino. Ou seja, o cartão novo (cópia do nó 0x1fbd0, TBP 0x3710) aparece com a foto de menino, não com a da menina, e a menina (índice 0) não aparece ao lado do CJ onde a ordem 13, 14, 0 prevê. A associação nó↔textura dos dois cartões CAK (0 e 1) precisa ser reavaliada: possivelmente os dois estão trocados em relação ao previsto pelas TBPs. Pendente: mapear TBP 0x3710/0x36e0 contra as imagens exibidas (rodar com o CAK 0 e 1 selecionados e comparar).

Nota (22/12/2026): o diagnóstico por etapas (`DISNEY_MOD_CJ_ETAPA`, `etapa.txt`) descrito acima foi removido; com o mod ligado no launcher o CJ é sempre aplicado por inteiro. Também saíram os botões de depuração `DISNEY_MOD_CJ_PEDWOODY` e `DISNEY_MOD_CJ_BODYKID`. O validador agora recebe `<saida> <pasta-do-jogo>`.

Nota (22/12/2026): a variável `DISNEY_MOD_CJ_TAMBOR15` foi removida; com o mod ligado o tambor de 15 cartões (o 15º é o CJ) é sempre aplicado. A foto própria do CJ no cartão continua pendente.

### Mod do CJ: textura própria do cartão novo (22/12/2026)

**Como o jogo guarda as fotos (Ghidra + análise do arquivo):** `skateshop.tex.ps2` (1.600.320 bytes) é `4, 7 seções, 79 texturas` seguido de 7 seções `[id, p3, float, n]` + `n` registros (cabeçalho de 32 bytes `hash, log2 larg, log2 alt, psm, cf, mips`, CLUT, pixels; dados alinhados a 16). A seção `0x18e3a5f7` (prioridade 750,0, 28 texturas) é a dos cartões; a `0x81eaf44d` (1500,0, 4 texturas) é a do Woody e do fundo. Os pacotes do `.geom` guardam TBP0/CBP **fixos** no TEX0 (`+0x40`); a ordem do arquivo bate exatamente com eles: foto `j` (0..12) tem CBP `0x3ffc − 4j` e TBP `0x35e0 + 0x20j (+0x10 se j ímpar)`, e o cartão da cadeia `k` mostra a foto `12 − k`, que é o índice de personagem `10, 9, 8, 7, 5, 4, 3, 2, 1, 0, 13, 12, 11`. A alocação sequencial das texturas seguintes (CBP descendo 4 por 64x64/256 cores, 1 por 16 cores) também bate com os TEX0 de todos os meshes do banco.
O VRAM não dá para estender acrescentando um registro (o alocador intercala a seção da UI `0xf18000c2` nos mesmos endereços), então o cartão novo reutiliza o slot de uma textura 64x64 PSMT8 que nenhum cartão usa: `0x5e53c668` (bola de basquete, TBP `0x3a20`, CBP `0x3fb1`, mesmo formato dos cartões: `tbw 2, psm 0x13, tw=th=6, cpsm 0`). `patchCjPhotoTexture` regrava o registro com `foto.bin` (CLUT RGBA8 + 4096 índices de baixo para cima, o mesmo formato dos registros) e `addCjDrum15` aponta o TEX0 do cartão novo para `0x3a20/0x3fb1`. Efeito colateral: o mesh que usa a bola (nó `0x20170`, plano de 14,5 unidades na origem; não aparece nas capturas da seleção) passa a mostrar a foto do CJ.
**Validado:** `validar_saida.py` (TEX0 do cartão novo e bytes do registro) passa com o runtime construído (`build=0`). **Não visto em jogo:** a captura do cartão do CJ continua pendente de uma rodada do jogo.

### Mod do CJ: anel de fundo com 15 painéis (22/12/2026)

O nó `0x205f0` do `movie_strip` (flags `0xff000003`, TBP `0x2bc0`, textura de 128x128 4 bits) não é parede: é o anel das **bordas de filme**, 14 painéis de 4 vértices (56), um por cartão, a raio ~88,46 e altura ±14,62. Com os cartões a 24°, os 14 painéis (25,71°) deixavam de acompanhá-los. `addCjDrum15` agora regenera esse pacote com 15 painéis (60 vértices): os três `UNPACK` (`0x65388007` ST V2-16, `0x6e38c008` cores V4-8, `0x6d388009` posições V4-16 com `w = 0xc000` no topo e 0 embaixo; há um `STCYCL 0x05000001` entre cores e posições) passam a 60 elementos, o tag GIF `[0x34c08038, 0x302e403c, 0x512, 0xa8]` vira NLOOP 60 e `w = 0xb4` (= 3 × vértices, a mesma regra dos cartões de 4 vértices: `0x...8004` e `0xc`), as cores copiam o painel antigo mais próximo e os cantos ficam em `ψ_frente + 12° + 24°·m`, com o mesmo apótema do anel original (raio novo 88,16). O pacote novo (+1056 + 64 bytes) é anexado ao fim do arquivo e o nó passa a apontar para ele (o antigo fica órfão). `validar_saida.py` confere contagens, tag GIF, raio, 15 cantos a 24° e a continuidade dos painéis. **Não visto em jogo**: se o VU1 aceitar a contagem 60 é a hipótese, a validação é só estrutural.


### Menos custo por desenho na thread de OpenGL (22/12/2026)

**Por que.** O `[frame-pacing]` de 12/12/2026 (153 amostras de 10 s em `analysis/game-session.log`, anterior ao filtro de estado do GL)
mostrou a thread de OpenGL em 96% de média e 98% abaixo de 57 FPS. O FPS acompanha o trabalho de desenho: correlação de -0,76 com
`drawCalls` e de -0,74 com `prims` por quadro; média de 372 desenhos e ~12 mil primitivas por quadro, com cerca de 32 primitivas por
desenho. Uma regressão simples (R² 0,56, só ordem de grandeza) deu ~11 ms de base, ~0,018 ms por desenho e ~0,0004 ms por
primitiva. Por faixa de desenhos por quadro: até 200 = 55,9 FPS; 200–350 = 48,5; 350–500 = 42,3; acima de 500 = 34,3. Isso é o que
motivou reduzir o custo fixo de cada desenho em `GSHwBackend::draw` (`native/original/graphics/gpu/gs_hw_backend.cpp`).

**1. Agrupamento por estado relevante (`sameDrawState`).** O `sameState` comparava o `GSDrawState` inteiro com `memcmp`, inclusive
os bytes de preenchimento (a struct mistura `bool`/`uint8_t` com `uint64_t`) e registradores que o backend não lê. O `sameState`
continua só no caminho de shuffle. Para os lotes de desenho entrou `sameDrawState`, que compara campo a campo apenas o que
`draw()` lê: `frame`, `zbuf`, `scissor`, `test`, `fba`, bit 0 de `colclamp`, `tex0.tfx`/`tcc`, `prim.iip`/`tme`/`abe` e se o tipo é
SPRITE ou não. `alpha` só entra com `abe`; `tex0` completo, `clamp`, `fst`, `texa`, `textureWidth/Height` e `linearFilter` só entram
com `tme`. Ficaram de fora: `fge`, `aa1`, `ctxt`, `fix`, `scanmsk`, `dimx`, `dthe`, `fogR/G/B`, `pabe`, `tex1`, `miptbp1/2`,
`texclut` (nenhum é lido no diretório `native/original/graphics/gpu`, conferido por busca) e `xyoffset`, que `addVertex` e o
cálculo de UV de sprite já aplicam por primitiva, com o estado de cada uma. Tipos que não são SPRITE já viram triângulos em
`addVertex`/linha, então triângulo, tira, leque e linha podem dividir um desenho. Risco conhecido: `isZInversion` e
`mirrorDepthClearToColor` olham o lote inteiro; um lote maior só entra nelas se todos os vértices obedecerem às mesmas condições.
Se alguma sombra ou blend ficar errado, o primeiro suspeito é um campo ignorado; reverter só ele em `sameDrawState`.

**2. Buffer circular de vértices.** O `BufferData(STREAM_DRAW)` por lote (`:2615` antes) fazia o driver trocar o armazenamento a
cada desenho. O `vbo` principal só é escrito por `draw()` (o shuffle usa `shuffleVao`/`shuffleVbo`), então virou um anel de 8 MiB
(`kVertexRingBytes`, 131.072 vértices de 64 bytes): cada lote entra com `BufferSubData` atrás do anterior e os `DrawArrays` passam a
usar `firstVertex` (três pontos: desenho normal, desenho triângulo a triângulo dos volumes de sombra e a passada de falha do teste
alfa). Anel cheio faz `BufferData(nullptr)` e volta ao início; lote maior que o anel dobra o tamanho. `vertexRingBytes/Pos` voltam a
zero quando o `vbo` é criado. A cópia `flippedZ` (só no caminho de inversão de Z, raro) não foi mexida.

**3. Parâmetros de amostragem só quando mudam.** O filtro de estado de `gs_gl.cpp` não cobre `TexParameteri` porque as texturas
são compartilhadas com o contexto da janela. Aqui o cache fica em `Texture` (`samplerId`, `samplerKey`), só para texturas
decodificadas pelo backend, que a janela nunca toca; render targets e texturas de profundidade continuam sendo escritos sempre
(`ownedTexture`), porque outros pontos (`:1605`, `:1688`, apresentação) também mexem neles. O filtro efetivo é calculado uma vez
(`linearFilter && !indexed && !zsrc`), o que trocou até 8 chamadas por 4 e por 0 quando nada mudou. O cache é invalidado em
`textureFor` (nome novo), no upload de `indexTextureFor` (que regrava o filtro), na saída do nome para o pool de versões e na volta
dele (`tex.id` mudando). Um nome apagado pode ser reaproveitado pelo GL; por isso a chave só vale com o mesmo `samplerId`.

**4. `TEXFLUSH` não fecha mais o desenho (`GSHwBackend::TextureFlush`).** O método chamava `flushPending()` embora o próprio
comentário dissesse que as texturas são relidas no upload, "não no TEXFLUSH". `TEXFLUSH` só manda o GS descartar o cache de
textura; as texturas são lidas do `store` quando o lote é desenhado, e tudo que escreve nele (`BeginTransfer`, `LoadClut`, `Reset`)
já chama `flushPending()` antes. Um lote aberto atravessa o `TEXFLUSH` e continua amostrando os mesmos bytes, então desenhos com o
mesmo estado ficam num só desenho de GL. O `batchSerial` continua avançando: tiras de sprites dos dois lados de um `TEXFLUSH` são
imagens separadas e não podem receber o tratamento de costura de `addPrimitive`. Quantos `TEXFLUSH` o jogo manda por quadro e
quantos deles cortavam um lote que o estado manteria igual não aparece em nenhum log: o ganho pode ser nulo.

**5. `hashBlocks` com quatro faixas.** Roda em `revalidate`, `markDecoded` e `swapTextureVersion`, isto é, em toda textura que um
upload invalidou e o jogo volta a usar, e esse custo não entra em `texDecodes` (o log de 12/12 tem mediana 0 e média 0,25 decodificações
por quadro). A versão antiga era uma cadeia única de rotação e multiplicação, limitada pela latência. As quatro faixas
independentes (32 bytes por passo) devem ser de 3 a 4 vezes mais rápidas sobre os mesmos bytes. O valor do hash muda, mas só é
comparado dentro do processo (`contentHash` e as chaves de `textureVersions`), nunca gravado. Quanto isso pesa por quadro depende de
quantas texturas invalidadas voltam a ser usadas, número que nenhum log tem.

**Analisado e não feito.** `texDecodes` (mediana 0): o cache de texturas já funciona. Operações síncronas do worker (`Present`,
`ReadVram`, `ClearFramebuffer`): raras e fora do caminho de desenho; espera de GPU de 4% no Zurg. Restos mortos no caminho de sprites de `submit`
(`GSDrawState sp = s` e `GSVertex corner[4]`, ambos com `(void)`): o compilador deve eliminá-los, então o ganho esperado é nulo; mesmo assim foram removidos por limpeza (sem efeito no comportamento). `LoadClut` também
fecha o lote sempre; evitar isso exigiria saber, antes de gravar, se o CLUT muda, o que o `GSTextureStore` não expõe. Perfil
`analysis/ee-profile-last.txt`: de 11:19, anterior ao `.map` de 22:41, então os deslocamentos não casam e não foi usado (40% das
amostras caem em `ntdll`, 39% no executável).

**Cache de ligações do GL e relógio por desenho (gs_gl.cpp, gs_hw_backend.cpp).** Cada `draw()` chamava `BindFramebuffer`, `BindVertexArray`, `BindBuffer`,
`ActiveTexture`/`BindTexture` e `UseProgram` mesmo com o mesmo objeto já ligado, e o filtro de estado de 12/12 não os cobria. Os
envoltórios do `StateFilter` agora lembram, por thread, o framebuffer combinado, o VAO, o `GL_ARRAY_BUFFER`, a unidade ativa, a textura 2D
de cada unidade (16) e o programa, e pulam a chamada repetida. Ligação é estado do contexto: nenhum outro contexto a altera, e o `Api`
filtrado só é usado pela thread que tem o contexto do GS (a janela usa o `Api` do host, sem filtro). Cuidados: `Delete*` de um nome
possivelmente ligado atualiza o registro (apagar um objeto ligado desliga-o); ligar só `READ` ou `DRAW` do framebuffer deixa o combinado
desconhecido; a unidade ativa começa desconhecida, então `BindTexture` passa direto até o primeiro `ActiveTexture`; `LinkProgram`,
`ProgramBinary` e `DeleteProgram` do programa corrente invalidam o `UseProgram` lembrado; trocar de contexto (`Create`,
`MakeWorkerCurrent`) zera tudo pela época. Risco conhecido: se o contexto da janela apagar uma textura compartilhada que continua ligada
aqui, o registro ainda a considera ligada; as texturas do GS só são apagadas por esta thread. `DISNEY_GL_STATE_FILTER=0` desliga tudo.
Também: `std::chrono::steady_clock::now()` era lido em todo `draw()` só para o `GOW_GS_HW_DUMPAT` de depuração; agora só é lido quando
essa variável está definida. Nada compilado nem medido.

**Limite do ganho.** O `[frame-pacing]` só mede a thread de OpenGL e o VU1. Em 12/12 a thread principal do EE estava em 98% no Zurg
(com diagnóstico ligado, que a infla). Se ela também for um limite, aliviar só a thread de OpenGL não sobe o FPS no mesmo tanto.

**Validação e o que não foi medido.** Em 22/12/2026 o jogo e o launcher foram compilados (`Compilar-Candidato-Original.ps1`, saída 0, 33 min) e os alvos de teste também (saída 0); o `ctest` passou 5 de 5 (`runtime_flow`, `graphics_driver`, `native_load_decompress`, `native_async_gfx`, `DisneyLauncherTests`). Log: `analysis/build-full-20261222.log`. Nenhum ganho de FPS, de desenhos por quadro ou de ocupação da
thread GL foi medido; a estimativa por desenho (~0,018 ms) é do ajuste acima e não vale como previsão. Nenhuma sessão de jogo foi aberta e os testes não cobrem os desenhos do OpenGL. Não conferidos em jogo: sombras (volumes e inversão de Z), transparências, texturas indexadas, filtro
bilinear e `CLAMP` em UV, e o comportamento do anel com lotes enormes. Para medir: sessão com `DISNEY_FRAME_PACING`,
comparando `drawCalls`, `prims/drawCalls` e `glThread` com a linha de 12/12/2026.

**Hipótese descartada: índice por `tbp` para `findTarget` (22/12/2026).** `findTarget`, o laço de `target()`, o de `zsrc` em `draw()`, o
de `addPrimitive` (por primitiva) e `findReinterpretSource` (com `overwrittenByDepth` aninhado) varrem `targets` linearmente. O
`game-session.log` de 12/12/2026 registra, em toda a sessão, **6 criações de render target e só 5 FBPs distintos** (0, 80, 140,
210 e 496). Com no máximo 5 entradas, cada varredura são poucas comparações inteiras (o caso aninhado, uns 25 passos por lote), uma
fração mínima dos ~17 µs por desenho estimados na regressão acima. Um índice não traria ganho mensurável e teria custo real: o
vetor realoca em `emplace_back` (o próprio shuffle já guarda índice em vez de ponteiro por isso) e `destroy` zera a entrada para
`fbp = 0`, que então casaria com `findTarget(0)`. Não implementado. Não medido em jogo: o número de alvos em outras fases, que
só o log de uma sessão nelas mostraria; se passar de algumas dezenas, vale reabrir.

**Pastas de idiomas em inglês e tabela sem "Situação" (22/12/2026).** Renomeados com `git mv` (histórico preservado): `idiomas/` → `languages/`,
`languages/textos/` → `texts/`, `fontes/` → `fonts/` e `ferramentas/` → `scripts/`. Não usei `tools/` porque o `.gitignore` ignora qualquer pasta
com esse nome. Os arquivos mantiveram o nome (`*.tsv`, `*.receita`, `nao-traduzir.txt`, `idiomas.py`) e a variável `DISNEY_IDIOMAS_DIR` também.
Caminhos atualizados: `src/host/main.cpp` (padrão de `DISNEY_IDIOMAS_DIR`), `src/host/mod_idiomas.cpp` (`texts`, `fonts`), `src/launcher/languages.cpp`,
`installer/DisneySkateLauncher.iss`, `scripts/Empacotar-Instalador.ps1`, `scripts/Testar-Pacote-Distribuicao.ps1` (allowlist e regex), `languages/scripts/idiomas.py`
(pasta `fonts` das receitas) e comentários/docs. A coluna **Situação** de `languages/README.md` foi removida; o texto que ela trazia era "gerado com ajuda de IA"
para todos, "a revisar no jogo" para `pt-BR` e `fr` e "nunca visto no jogo" para os outros nove; essa informação continua nos itens do `README.md` principal.
**O que não foi medido:** nada foi compilado, empacotado nem aberto no jogo; só `py_compile` do `idiomas.py` e o parser do PowerShell nos dois scripts (0 erros).
Um pacote antigo ou uma cópia local com a pasta `idiomas/` deixa de ser lida pelo runtime novo: reempacotar ou renomear a pasta.

### Ferramentas versionadas em `tools\` (22/12/2026)

- `tools\` deixou de ser ignorada: CMake 4.4.4, 7-Zip, Neversoft Multitool 1.3.4, JDK 25 (copiado do REA), Ghidra 12.1.4 (copiado do REA) e o PS2Recomp (commit `e5636981…` com o patch aplicado) são open source e ficam no git, para o clone já vir com as versões compatíveis. `.gitignore` tem `!/tools/**` no fim (anula `*.zip`, `*.bin`, `*.dll` etc.) e deixa de fora `tools/ghidra-user/`, `src.zip` do JDK, o zip de javadoc do Ghidra e zips soltos. `tools/jdk-25/lib/modules` (145 MB, acima do limite de 100 MB do GitHub) vai por Git LFS (`.gitattributes`). O `.git` do PS2Recomp foi renomeado para `.git-upstream` (ignorado) para não virar repositório embutido.
- `scripts/Bootstrap-Tools.ps1` e `Bootstrap-Ghidra.ps1` não baixam mais nada: só conferem se as ferramentas estão em `tools\`. `scripts/Ghidra.Common.ps1` ganhou `Invoke-GhidraHeadless` e `Get-DisneyTool`, usa JDK 25 de `tools\`, guarda as configurações do Ghidra em `tools\ghidra-user` (`APPDATA` local) e, quando o caminho tem acento ("Área de Trabalho"), inicia o Ghidra por uma junção `C:\ghidra-disney-link` (o log4j quebra com acento e os `println` dos scripts somem). Scripts Java em `ghidra-scripts\` (`Dec.java`).
- Verificado: `Bootstrap-Tools.ps1` ok nas seis ferramentas e `Invoke-GhidraHeadless -Script Dec.java -ScriptArgs 16b6a8` decompilou `FUN_0016b6a8` com o JDK 25 local. Nenhum commit nem push feito; a primeira subida precisa de `git lfs install`. Licenças: o `.gitignore` não resolve a atribuição; os `LICENSE` das ferramentas vão junto nas próprias pastas.

**REA em `tools\rea\` (22/12/2026):** o REA é o pacote npm `rea-agents` 6.4.0 (licença MIT, `github.com/morluto/rea`), servidor MCP que rodava por `npx` a partir do cache do npm. Foi copiado com as dependências (`package.json`, `package-lock.json`, `node_modules`, 6.560 arquivos, ~100 MB) para `tools\rea\`; `node tools\rea\node_modules\rea-agents\scripts\rea.mjs --version` devolveu 6.4.0. Para o MCP usar a cópia local, troque o comando da configuração do servidor `rea` de `npx rea-agents mcp` para `node <projeto>\tools\rea\node_modules\rea-agents\scripts\rea.mjs mcp` (a configuração do usuário não foi alterada). O Node.js 22+ continua fora de `tools\` (pré-requisito). Os `LICENSE` das dependências estão em `node_modules`; não foram auditados um a um. O REA continua sem abrir o ELF MIPS do jogo nesta máquina; o Ghidra é o caminho de decompilação.

### Mod do CJ: travamento do anel de fundo (etiqueta DMA) e vídeo sem código de fim (22/12/2026)

- **Sintoma (rodada do usuário, `analysis/game-session.log`):** a janela parou com o aviso "Carregando. Não remova o memory card…" sobre a seleção de skatista; o log traz `[vu-budget] VU1 MSCAL entry=40 left mid-program after 65536 cycles` seguido de `[async-gfx] job failed: Native VU code reached an unsupported state`. O aviso é o carregamento do save no começo da cena (o save foi lido e gravado normalmente, `[mc-req]`); o que parou foi o renderizador, que morreu no primeiro job de VU1 inválido, então a tela ficou congelada com o aviso e a roleta já desenhada (parcialmente) por trás.
- **Causa:** o primeiro quadword de cada pacote da `movie_strip` é uma etiqueta DMA (`0x60af0041` no anel; `QWC` = 16 bits baixos = quadwords que seguem o cabeçalho, 65 no original; nos cartões `0x6013000d`, 13). O anel regenerado por `addCjDrum15` cresceu 4 quadwords (60 em vez de 56 vértices) mas manteve `QWC = 0x41`: o DMA cortava o fim do pacote (último `STMOD`/`MSCAL 8`, que dá a entrada `0x40` do microprograma), e o VU1 rodava com dados incompletos e nunca chegava ao `E-bit`. O orçamento de 65.536 ciclos denunciou o laço. A contagem 60 em si não é limite do microprograma (60 é múltiplo de 4, como os 56 e os 4 dos cartões); isso **não** foi medido no VU1, só deduzido do pacote.
- **Correção:** `addCjDrum15` (`src/host/disc_overlay.cpp`) grava `QWC = (tamanho − 16) / 16` (69 = `0x45`) na etiqueta do pacote novo e recusa o anel se a etiqueta original não for `0x60af0041`. `validar_saida.py` ganhou a checagem "etiqueta DMA com QWC=69 … MSCAL 8 no último quadword" (falhava antes da correção; agora `RESULTADO: tudo certo`).
- **Vídeo (`video\cj.pss`):** comparado com `MOVIES\WOODY.PSS`: mesmo perfil de MPEG-2 (cabeçalho de sequência `000001b3 100100 2405b8a380`, ES de vídeo parseável). Diferenças: o original termina com o código de fim `00 00 01 b9` (tamanho ≡ 4 mod 2048) e o `cj.pss` não tinha; o original tem faixa de áudio (private stream 1, `0xbd`) e o `cj.pss` não. Foi anexado o `b9` ao arquivo local (14.241.796 bytes). **Não medido:** se o jogo exige a faixa de áudio para iniciar o filme; o demuxer do runtime (`MPEG.cpp`) tolera vídeo sem áudio, mas o guest não foi observado tocando o `cj.pss`.
- **Não reproduzido nesta sessão:** a roleta com o anel corrigido e o vídeo; o jogo não foi aberto.

### Mod do CJ: anel de fundo em dois pacotes (22/12/2026)

- **Medido em jogo:** com o QWC corrigido o anel de 60 vértices em um pacote **continuou** estourando o VU1 (`[vu-budget] VU1 MSCAL entry=40`, logo no começo da cena); a etiqueta DMA não era a única causa, e a causa real (limite do microprograma na contagem) não foi lida. Voltando ao anel original (14 painéis, 56 vértices) a seleção abriu, com a foto do CJ no cartão novo.
- **Hipótese de trabalho (não medida):** o VU1 aceita 4 vértices (cartões) e 56 (anel original), mas não 60 em um só pacote. `addCjDrum15` agora gera o anel de 15 painéis (24° cada, mesmo apótema do original) em **dois nós/pacotes**: 8 painéis (32 vértices) e 7 (28), copiando o nó do anel (mesma esfera de corte e textura) e com QWC, `UNPACK`, tag GIF (NLOOP = n, w = 3n) e `MSCAL 8` coerentes. `validar_saida.py` confere os dois pacotes, o raio, os 15 cantos a 24° e a continuidade dos painéis; `RESULTADO: tudo certo`.
- **Build:** `run-build-video.ps1` continua falhando com `LNK1104` ao criar `runtime\DisneySkateRuntime.exe` (causa não achada); o executável foi gerado com `MSBuild ps2EntryRunner.vcxproj /p:BuildProjectReferences=false /p:OutDir=<pasta temporária>` e copiado para `runtime\`. **Não visto em jogo:** os dois pacotes do anel.

### Mod do CJ: anel de fundo com dois pacotes de 56 vértices (23/12/2026)

- **Medido em jogo:** o anel em dois pacotes de 32 e 28 vértices também travou (`[vu-budget] VU1 MSCAL entry=40`). O que funcionou até agora: o anel original (56 vértices) e os cartões (4 vértices, formato de pacote diferente). Pacotes do formato do anel com 60, 32 e 28 vértices falharam; o motivo (lido no microprograma ou não) continua desconhecido.
- **Abordagem:** `addCjDrum15` mantém o formato do anel com exatamente 56 vértices e só troca posições: um nó com os painéis 0..13 a 24° e um nó novo (cópia do anel) com o painel 14 e 13 painéis degenerados (4 vértices no mesmo ponto). `validar_saida.py` confere os dois pacotes, os 15 cantos a 24° e a degeneração. **Não visto em jogo.**

### Mod do CJ: vídeo com faixa de áudio (23/12/2026)

- **Resultado em jogo:** com o anel em dois nós de 56 vértices a roleta ficou alinhada (cartões e bordas de filme). O vídeo do CJ seguia sem aparecer; o log só mostra `sceCdSearchFile` de `\MOVIES\CJ.PSS;1` repetido (72 vezes, `lsn=0x200a53`, `sectors=0x1b2b`) e nada de MPEG.
- **Comparação com `WOODY.PSS`:** `ffprobe`/`ffmpeg` decodificam o `cj.pss` sem erro (MPEG-2 Main 256x256 29,97 fps, igual ao Woody), e a abertura do arquivo no guest (`FUN_00116bd8`: cópia do `CdlFILE` pela busca em disco) equivale à dos 26 filmes da tabela. A diferença estrutural que sobra é a **faixa de áudio** (private stream 1: `FF A0 00 00` + `SShd` (tipo 1, 48000 Hz, 2 canais, bloco 512) + `SSbd` + PCM16) que os originais têm e o `cj.pss` não tinha.
- **Ferramenta nova:** `mods/.../ferramentas/mux_audio_pss.py` acrescenta essa faixa (silêncio, ou um WAV PCM16 48 kHz) a um `.pss` só de vídeo, com os mesmos bytes de cabeçalho do `WOODY.PSS` (conferidos lado a lado), 8 setores iniciais só de vídeo e código de fim `00 00 01 b9`. `video/cj.pss` agora tem 31.598.596 bytes (6.954 setores de vídeo + 8.475 de áudio); o original só de vídeo ficou em `fonte/cj_video_only.pss`. O arquivo é lido em tempo de execução, sem recompilar.
- **Não medido:** se o jogo passa a tocar o filme. Hipótese não confirmada: o player do guest espera o áudio para sincronizar. Se não tocar, o próximo passo é rodar com `PS2X_MOVIE_TRACE=1` e ler o `[MPEG:PKT]`.

### Mod do CJ: braços e mãos do próprio Kid, pele recolorida (23/12/2026)

- **Defeito visto em jogo:** braços do CJ tortos/finos; remapear a malha do modelo da internet (pose A, malha grande, comprimida) e depois um tubo novo também ficaram ruins (sem deltoide nem dedos, fragmentos sob a axila) e o pescoço saiu largo (era ampliado 2,5x junto com a cabeça).
- **Correção (`ferramentas/cjbuild.py`, `cjfit.py`):** os triângulos do braço do modelo (grupo `torso`, |x| > 9) e as pontas de pele do topo do ombro (|x| > 6,6 e y > 55 depois do ajuste) são descartados. Os braços vêm das **malhas do `boy.skin`** (nº 1 e 7 = mangas/braços, nº 6 = antebraços e mãos), copiadas como estão (tiras, UV, normais, ossos e pesos), deslocadas -2,8 em y e 2,0 para dentro em x para saírem na cava da regata do CJ. As texturas de pele delas (`0x40068258` e `0xf87a0f18` do `boy.tex`, PSMT4) viram duas texturas novas de 8 bits em `cj.tex.ps2`, com a paleta recolorida para a pele do CJ (cor média 88, 56, 40, escalada pela luminância de cada entrada). O pescoço só amplia a cabeça (`smooth(60, 64, y)` sobre o fator 2,5x).
- **Instalado:** `models/cj/cj.skin.ps2` (386.696 bytes) e `cj.tex.ps2` (133.344 bytes, 6 texturas); os anteriores ficaram como `.tubo`, `.bracoantigo` e `.4tex`. O `validar_saida.py` agora espera 6 texturas. A variante experimental `cj.tex.ps2.foto` não foi regenerada (continua com as 4 antigas + foto; desligada por padrão). Teste offline do overlay `exit=0` e validador `tudo certo`. Sem recompilar.
- **Não medido:** o visual em jogo e os braços animados; os braços ficam 2,8 abaixo do eixo dos ossos do Kid, o que pode aparecer na remada e nas quedas. A pele do braço (cor da paleta) pode não casar exatamente com a do rosto na iluminação do jogo.


- **Proporção da cabeça (23/12/2026, ajuste posterior):** a cabeça do CJ passou de 2,5x para 2,05x (`head_s`) e o alvo da base da cabeça de y 64,5 para 62,6 (`head_y`), o que encurta o pescoço; só `cjfit.py` mudou. `cj.skin.ps2` regenerado (o anterior ficou como `.cabeca25`); teste offline `exit=0` e validador `tudo certo`. Não medido: o visual em jogo.

### Mod do CJ: vozes de queda e manobra na lista de streams (23/12/2026)

- **Relato:** as vozes do CJ (`mods/.../vozes/cj_bail01..05`, `cj_trick01..06`, WAV PCM 16 bits mono 44,1 kHz, válidos) não tocavam em jogo.
- **Causa (Ghidra, `0x11b510`/`0x11ad30`/`0x26db48`/`0x26dbb0`):** `Playstream <nome>` recebe o CRC do nome e `0x11b510` só segue para o mixer (`0x11af98` → `0x11a398`, onde o `native_audio` toca por CRC) se esse CRC existir no cabeçalho de streams que o jogo monta a partir de `\STREAMS\STREAMS.HED` (855 registros: deslocamento, tamanho e nome `\Streams\pros\<pasta>\<nome>`). `cj_bail01` etc. não estão lá, então a chamada morria antes de chegar ao áudio (nenhum `Start PCM stream` na rodada de 22/12, como já registrado acima). A música da seleção funcionava porque `music\CJ` é pedida por nome (`0x11a220`), sem essa lista.
- **Correção (`src/host/disc_overlay.cpp`, `detail::appendCjStreamEntries`):** depois que o jogo lê o `STREAMS.HED` (mesmo `onOpen`/`onRead` do `SKATE4.HED`), as vozes presentes na pasta do mod entram no fim da lista, em memória, como `\Streams\pros\cj\<nome>` (deslocamento 0 e tamanho 2048, campos que o `native_audio` não lê), antes do terminador `-1`. Cabe na folga que o jogo reserva (arquivo de 39.896 bytes arredondado para 40.960). Com o mod desligado nada muda.
- **Validação:** `tests/disc_overlay_offline_test.cpp` lê o `STREAMS.HED` real: 855 → 866 entradas (11 do CJ), as originais intactas, fim em 40.288 de 40.960 bytes; com o mod desligado, a lista fica idêntica. Teste offline `exit=0`, `validar_saida.py` `tudo certo`.
- **Não medido:** em jogo. Se ainda ficar mudo, o próximo ponto é `ProfileEquals is_named = cj` (se é verdadeiro para o perfil clonado) e a trilha `DISNEY_AUDIO_TRACE=1` (`Voice event <crc> -> stream/pros/cj/...`).


- **Voz grossa (23/12/2026, ajuste posterior):** na primeira rodada as vozes do CJ tocaram, mas uma oitava abaixo. Causa: `native_audio.cpp` (carga do WAV) força 22.050 Hz para toda chave `stream/` (as vozes do `STREAMS.WAD` são 22.050 Hz e o cabeçalho delas não é confiável), e os WAVs do CJ são 44.100 Hz mono, então tocavam a meia velocidade. Correção: a chave `stream/pros/cj/` (vozes do mod) mantém a taxa do cabeçalho do WAV; as vozes originais seguem em 22.050 Hz. Não medido: o timbre em jogo.

### Idiomas: mensagem da moeda (23/12/2026)

- **Relato:** ao pegar uma moeda (ícone de dinheiro) aparece "Default panel message" em vez da mensagem traduzida.
- **O que o script faz** (`scripts\cash_icons.qb`, decompilado com `scripts/qb_tool.py`): `FormatText TextName = message "You got $%i" i = $ amount` e depois `Create_Panel_Message text = $ message style = goal_message_got_money`. "Default panel message" é o valor padrão do parâmetro `text` de `Create_Panel_Message` (`scripts\PANELMESSAGE.qb`), ou seja, só aparece se o texto não chegar ao painel.
- **Achado:** as três mensagens de dinheiro não estavam no `idiomas/textos/pt-BR.tsv` ("You got $%i", "All cash cleared in this level!" em `cash_icons.qb` e "You got some cash" em `CPF_SCRIPTS.qb`), e `cash_icons.qb`/`PANELMESSAGE.qb` saíam idênticos ao original no `qb.pre` de pt-BR. Ou seja, nada do idioma toca esse caminho; a causa de o texto padrão aparecer não foi isolada.
- **Mudança:** as três mensagens foram traduzidas em `pt-BR.tsv` ("Você pegou $%i", "Toda a grana desta fase foi coletada!", "Você pegou uma grana"); `idiomas.py conferir` ok e o `cash_icons.qb` de pt-BR agora traz o texto novo (4.845 → 4.854 bytes), decompila sem erro. O tsv é lido em tempo de execução: sem recompilar.
- **Não medido:** em jogo. Se "Default panel message" continuar aparecendo, o problema não é a tradução, e o próximo passo é uma sessão com trilha em `FormatText`/`Create_Panel_Message` (e conferir se também ocorre com o idioma em inglês e sem o mod do CJ).

### CJ: "Default panel message" ao pegar moeda (27/12/2026)

- **Causa (isolada ao mod do CJ):** o perfil clonado tem `Name = cj`. `AddGoal_Collect25` (`scripts\GOAL_UTILITIES.qb`) escolhe o nome do item com `switch` sobre `Name`, só com os 13 originais; sem `case cj`, `type_text`/`collect_type` ficava sem valor, o `FormatText "%c of %n %t"` de `goal_collect_got_object` não gerava o texto e `Create_Panel_Message` usava o padrão. O item são as 25 moedas da fase (`Goal_Collect25`), não o `cash_icons.qb` apontado em 23/12, cujo diagnóstico estava errado (as traduções acrescentadas lá são inofensivas).
- **Mesmo defeito, mesma correção:** `AddGoal_Super`, os botões dos três especiais em `goal_get_special_trick_display_text`.
- **Correção (`src/host/disc_overlay.cpp`, `detail::addCjNameCases`):** em memória, cada `case kid` de `GOAL_UTILITIES.qb` ganha uma cópia como `case cj` (5 blocos). Sem o mod nada muda. O `gamemenu.qb` fica de fora de propósito: a primeira versão também copiava o caso da faixa de fases e o CJ passou a ver só Olliewood na carreira (relatado em jogo em 27/12/2026); sem `case cj` ele volta a ver todas as fases.
- **Validação:** teste offline (`analysis/offline-cj-names.log`, pt-BR e en, `exit=0`) e decompilação do `qb.pre` servido: os 6 blocos `case cj` presentes. **Não medido:** em jogo.
- **Nomes dos itens (corrigido depois, 27/12/2026):** os 12 nomes (`Medals`, `Badges`, ...), `Collect 25 %i`, `Collect %i` e a frase `%c of %n %t` de `GOAL_COLLECT.qb`/`CPF_SCRIPTS.qb` (só havia a de `strings.qb`) não estavam nos `.tsv`, então saíam em inglês com qualquer personagem. Entraram nos 11 idiomas; os nomes ficam restritos a `GOAL_UTILITIES.qb`. Lido em tempo de execução, sem recompilar. `idiomas.py conferir` ok nos 11 e teste offline pt-BR/en com `exit=0` (1.081 → 1.099 strings trocadas). Traduções geradas por IA, não vistas em jogo.

### CJ: falava demais nas manobras (27/12/2026)

- **Causa:** as manobras chamam `PlaySkaterStream ... chance = genericTrickStreamChance` (= 5, `scripts\disneytricks.qb`), e o `cj_voice_trick` ignorava o `chance`: o CJ falava em 50% das manobras, 10 vezes mais que os outros. A quantidade de falas não era a causa (poucas falas só aumentam a repetição). As quedas já seguiam o original (50%).
- **Correção (`addCjTrickVoice`):** `chance = 100` sempre fala; o resto sorteia 1 voz a cada 20 (5%).
- **Validação:** teste offline e decompilação do script servido. **Não medido:** em jogo.

### CJ: vídeo sem barras pretas (27/12/2026)

- **Causa:** o `cj.pss` era 256x256 com o conteúdo em 256x188 (barras de 34 linhas em cima e embaixo); os filmes do jogo (`WOODY.PSS`) preenchem as 256 linhas e são exibidos em 4:3.
- **Correção:** recodificado a partir de `fonte/cj_video_only.pss` com `crop=256:188:0:34,scale=256:256` (MPEG-2, `-f vob`, 2000 kb/s) e a faixa de áudio muda refeita com `mux_audio_pss.py`. Lido em tempo de execução, sem recompilar.
- **Validação:** `ffmpeg` decodifica sem erro e os quadros foram conferidos. Não visto em jogo.

### CJ: pernas arqueadas (27/12/2026)

- **Causa:** a conversão (`cjfit.fit`) misturava rotação e deslocamento ao longo da perna; na pose de repouso as duas ficavam arqueadas e isso aparecia nas animações.
- **Correção (`ferramentas/endireitar_pernas.py`):** desfaz essa rotação por inversa numérica (o OBJ original não está no projeto), inclina cada perna em reta até o eixo da perna do Kid. Segunda passada, depois de a perna ainda parecer estranha em jogo: a seção entre o tornozelo e a coxa virou um tubo liso centrado nos ossos (a canela tinha metade da profundidade da do Kid e a barra abria sobre o sapato), os pesos da perna passaram a seguir o perfil por altura do Kid (o vizinho mais próximo dava transições irregulares) e as normais dessa região foram recalculadas. Textura e UV mantidas; só `models/cj/cj.skin.ps2` mudou.
- **Validação:** render das malhas lado a lado com o Kid, numa pose parada simulada (rotação no quadril, sem as animações do jogo), teste offline do overlay e `validar_saida.py`. Não visto em jogo.

### CJ: mais falas de queda, sem sobreposição nem repetição (27/12/2026)

- **Falas novas:** `cj_bail06`..`cj_bail16`, cortadas do áudio de https://www.youtube.com/watch?v=qkDWk1HAIIw ("CJ's Falling quotes", 13 s), a pedido do dono do projeto; WAV PCM 16 bits mono 44100 Hz, pico em -4,4 dB (o mesmo do `cj_bail01`). Cortes pelos tempos de palavra do `faster-whisper` (modelo `small`), não conferidos de ouvido.
- **Sobreposição:** o jogo tem dois canais de voz (`0x11a398`, `b < 2`) e uma fala nova tocava por cima da anterior. `native_audio.cpp` agora recusa (retorno 0) uma fala `stream/pros/cj/` enquanto outra ainda toca; a fala recusada é descartada, não enfileirada.
- **Repetição:** `cj_line_bail`/`cj_line_trick` sorteiam com `RandomNoRepeat` (token `0x40`) só entre as vozes; a chance de falar (1/2 nas quedas, 1/20 nas manobras sem `chance = 100`) fica num `Random` separado.
- **Limite:** o `STREAMS.HED` tem 40960 bytes de buffer e cada voz do CJ ocupa 36: cabem 29 vozes ao todo (hoje 22). Acima disso o mod não acrescenta nenhuma.
- **Validação:** teste offline do overlay em pt-BR e inglês e os dois scripts decompilados. Não compilado no runtime nem ouvido em jogo.

### CJ: braço próprio girado (23/12/2026)

- **Motivo:** o braço do Kid (malhas 1, 7 e 6) deixava o braço do CJ "flutuando" e a cabeça/ombro desproporcionais. Decisão do usuário: o CJ é um personagem próprio, não se compara com o Kid.
- **Mudança (`ferramentas/cjbuild.py` e `cjfit.py`):** os braços voltam a ser os do próprio modelo do CJ (pose em A, ~30° para baixo na folha `cj.JPG`), girados em torno do ombro até a horizontal da pose em T (skinning suave: peso sobe de 0 a 1 em ~6,5 unidades ao longo do eixo, cai fora da faixa do braço) e esticados 10% (mão e dedos dele). A regata fica no tronco e a pele perto dela acompanha aos poucos (KD-tree, 0,3 a 3,5). O primeiro desenho, rígido, deixou degrau no ombro. Cabeça com escala 1,65 (y 61,4). Backups: `cj.skin.ps2.bracorigido`. `cj.tex.ps2` volta a 4 texturas (validador atualizado).
- **Backups:** `cj.skin.ps2.bracokid`, `cj.tex.ps2.6tex` (versão com braços do Kid).
- **Validado:** teste offline (`offline-cj-20261223g.log`) e `validar_saida.py` sem falhas. **Não medido:** em jogo (ombro/pescoço/cabeça).

### CJ: nova base "GTA SA - Carl Johnson" (23/12/2026)

- **Motivo:** o modelo anterior (pose em A, 6.996 vértices) exigia girar o braço e deixava ombro/pescoço/cabeça fora de proporção mesmo com skinning suave. O usuário forneceu `gta-sa-carl-johnson.rar` (OBJ/FBX, 1.734 vértices), que já está em **pose em T**, com tronco, braços e mãos numa só malha (`upper body.png`).
- **Ajuste (`ferramentas/cjfit.py`, `cjbuild.py`):** nada é girado. Braço: estica de 35,6 para 43,4 (comprimento do esqueleto) e fica no eixo y 58,9, espessura ×1,22. Pernas e sapatos: cada perna gira como bloco em torno do quadril (~18,8°) até o eixo das pernas do esqueleto do Kid (abertas no repouso); perto do pé a rotação vira só deslocamento (sapato reto), com transições longas (a 1ª versão, um deslocamento em x por altura, deixou quinas nas laterais da calça; backup `cj.skin.ps2.pernascisalha`). Cabeça ×1,4 em torno de (0; 62,6; 0,8), com o pescoço misturado. Altura: y 0→2,5 e 44→44,4. Texturas: `head.png`, `upper body.png`, `legs.png`, `shoes.png` (4, como antes). Pesos: vizinho mais próximo no skin do Kid.
- **Backups:** `cj.skin.ps2.modelo1` (modelo anterior), `.bracorigido`, `.bracokid`.
- **Validado:** render offline com textura e teste offline (`offline-cj-20261223i.log`) + `validar_saida.py`. **Não medido:** em jogo (animações, queda, roleta). Arquivos de terceiros (Rockstar) ficam fora do git.

### Launcher: novidades do mod do CJ (23/12/2026)

- `docs/releases/0.9.0.md` (versão ainda não publicada, embutida no launcher) ganhou a seção "Mod do CJ (Carl Johnson)" e três verbetes no topo do histórico (os tópicos do cartão NOVIDADES da home e da tela Atualizações); a descrição do mod na página Mods (`kMods` em `app.cpp`) deixou de dizer que o vídeo é o do Woody. README e `docs/mod-cj.md` atualizados.
- Compilado com `scripts/Compilar-Launcher.ps1` (saída 0, testes do launcher passando, incluindo o histórico embutido; log em `analysis/build-launcher-20261223b.log`). O primeiro build falhou com `LNK1104` no exe do launcher; renomear o exe antigo antes de recompilar resolveu. **Não visto:** a tela do launcher aberta.

### README: capturas do CJ em jogo (23/12/2026)

- `docs/mod-cj-gameplay.png` reúne três capturas reais da janela do jogo com o CJ no quarto do Andy (Japan Air, kickflip e grind), tiradas pelo usuário jogando, com o mod ligado; um capturador em segundo plano tirou os prints da janela a cada 8 s (nenhuma partida foi aberta por mim). O README ganhou a seção "Jogue com o CJ". Da seleção de skatista só saiu a captura da Jessie (o CJ não foi enquadrado); nenhuma das capturas mostra a roleta com o CJ.

### Opção 4K/60 no launcher (23/12/2026)

- Pílula `4K/60` na linha "Qualidade de renderização" (`src/launcher/app.cpp`, `ActScale4k60`): grava `render_scale=6`, `fps_limit=60` e `widescreen=1`. `config.cpp` e `src/host/main.cpp` passam a aceitar 6 (4 e 5 continuam caindo em 3). Caso novo em `launcher_tests.cpp`.
- O backend já lia `PS2X_GS_HW_SCALE` sem teto. Em 6x a largura é 640 × 6 = 3840; a altura interna é 448 × 6 = 2688, reduzida para a janela. Cada render target de 640 px de largura tem 3840 × 6144 (~90 MB de cor, e a profundidade do mesmo tamanho).
- Referência consultada: [gt4-staticrecomp](https://github.com/moesuito/gt4-staticrecomp) (só a documentação). O 4K dele também é um multiplicador do quadro do PS2; o renderizador Vulkan é de outro runtime e não foi portado.
- **Não medido:** nada em jogo (FPS, uso de memória de vídeo, defeitos visuais em 6x). Nas fases pesadas o port já fica abaixo de 60 FPS em resolução menor.
- Build de gravação do PGO (23/12/2026, `build/run-build-pgo-record-4k60.ps1`, `analysis/build-pgo-record-4k60.log`): configuração, alvos de teste e CTest 5/5 com o CMake de `tools\`; a ligação falhou com `LNK1104` porque esse CMake roda em integridade baixa (rótulo da pasta) e não grava em `runtime\`. A religação com o CMake do Build Tools e o manifesto terminaram com código 0. A gravação foi dispensada a pedido do usuário antes da partida, e o runtime foi religado com `DISNEY_PGO=off` (`analysis/build-4k60.log`: tudo com código 0, manifesto atualizado e verificado). O PGO segue sem uso.

#### Teste em jogo e apresentação direta ligada (27/12/2026)

Relato do jogador: o `4K/60` mostra a imagem certa, mas o jogo fica lento e travado, sem condição de jogar. A sessão
(`analysis/game-session.log`, `scale 6.00 x 12.00`, render targets 3840×6144) não tem medição de FPS (relatório de
desempenho desligado).

- Causa lida no código: a apresentação direta nunca foi ligada. `GSSharedPresent::CaptureHostContext()` e `Acquire()`
  não tinham chamador (achado já registrado em 08/12) e `GSHwBackend::Present` fixava `shared = false`. Todo quadro
  saía por `glReadPixels`, era copiado na RAM e reenviado à janela; em 6x são 3840×2688×4 ≈ 41 MB por quadro.
- Correção: `src/host/main.cpp` solta o contexto da janela enquanto o worker cria o contexto compartilhado;
  `src/host/pc_runtime.cpp` (`UploadFrame`) desenha a textura compartilhada; `gs_hw_backend.cpp` publica a textura em
  vez de ler de volta. `PS2X_GS_DIRECT_PRESENT=0` volta à cópia pela RAM. Vale para todas as qualidades.
- Build (`build/run-build-4k-present.ps1`, `analysis/build-4k-present.log`): a primeira tentativa falhou na ligação dos
  testes, porque `gs_gl.cpp` só entrava no executável do jogo; `CMakeLists.original-aot.txt` passou a ligar
  `DisneyNativeGpu` também a `ps2_runtime`. Depois: CTest 5/5, runtime religado, manifesto atualizado e verificado.
- Medição em jogo (27/12/2026), mesmo executável, `PS2X_GS_HW_SCALE=6`, roteiro `DISNEY_DIAG_MENU_INPUT=1` com
  `DISNEY_FRAME_PACING=1`, cópia do save e sem conta de conquistas; `PS2X_GS_DIRECT_PRESENT=0` contra `=1`:

| Cena | pela RAM | direta |
|---|---|---|
| Menu (~93 desenhos e ~4.870 primitivas por quadro) | 26,9–27,6 FPS (36,1–37,0 ms) | 33,7 FPS (29,6 ms) |
| Menu, quadros acima de 33,5 ms por janela de 10 s | 229–262 | 4 |
| Quarto do Andy, janelas de 10 s | 15,9–26,1 FPS | 23,1–42,5 FPS |
| `present_us` (amostras dos quadros 2700–5400) | 24.656–28.633 | 9.124–11.692 |

- Limites da medição: só o menu é comparável cena a cena (uma janela na rodada direta). Na fase o jogador também
  controlou o personagem, então as cenas diferem; a faixa é indicativa. A rodada pela RAM foi encerrada a pedido do
  usuário e suas capturas foram sobrescritas pelas da segunda.
- O 4K ainda não chega a 60 FPS: nas janelas pesadas a thread de OpenGL segue em 92–99% de ocupação. Não foi medido
  quanto disso depende da resolução.
- Rodada em `3x` (27/12/2026, apresentação direta, mesmo roteiro até o quadro 3600): nas janelas de fase com
  13.000–17.000 primitivas, 54,5–59,5 FPS (16,8–18,3 ms), contra 23–26 FPS nas janelas de carga parecida em 6x. O
  custo que sobra depende da resolução. Cenas não idênticas (indicativo). Se a GPU satura ou se a espera é do
  driver na thread de OpenGL, ainda não foi medido.

#### 4K limitado à resolução do monitor (27/12/2026)

- **Base:** nas medições acima, janelas de fase com carga parecida ficam em 23–26 FPS em 6x e 54,5–59,5 FPS em 3x. O preset renderizava 3840×2688 em qualquer monitor, e cada render target tinha 3840×6144.
- **Mudança (`gs_hw_backend.cpp`, `gs_gl.cpp`):** acima de 3x a escala passa a ser `min(pedida, max(3, ceil(linhas_do_monitor / 448)))`, lida do modo atual do monitor principal (`GSGL::DisplayLines`). Os filtros do 4K (`uHd == 2`, letras traçadas) continuam ligados pelo preset, não pela escala efetiva. O log mostra a escala usada em `[gs-hw] ... ready, scale`.
- **Referência pesquisada:** o port de PC do P.T. (LoreanXavier/pt-pc) é um motor reescrito em C++ com renderizador Vulkan próprio e DLSS; a arquitetura não se transfere para a emulação do GS e não achei detalhes sobre memória ou travadas.
- **Limites:** não medido em jogo. Num monitor 4K a escala cai só de 6x para 5x, então o ganho lá é menor. Travadas de carga (vídeo da Activision) não foram tocadas.

#### FPS em fase pesada e controle de threads (27/12/2026)

- **Medido em jogo** (4K já limitado a 3x, `[frame-pacing]`): 40–56 FPS nas janelas pesadas, `glThread` 54–71%, `vu1` 79–84%, pior quadro 23–34 ms.
- **Gravação de PGO:** o executável instrumentado ficou lento demais para jogar. Uma sessão curta chegou a gravar `.pgc`, mas cobre quase só vídeo e menu (27 quadros de vídeo), e por isso **não** foi usada para otimizar.
- **Mudança (`src/host/pc_scheduler.cpp`):** a contagem daquela gravação mostrou o controle de threads entre os maiores gastos de instruções. `EeScheduler::thread` reaproveita a última resposta (invalidada quando uma thread é removida) e `processPendingEvents` só cria a fila local quando há evento.
- **Limite:** o gargalo medido nas fases é o VU1; esta mudança alivia a thread do jogo e o ganho em FPS não foi medido.

#### Amostras de jobs do VU1 (27/12/2026)

- **Motivo:** o gargalo das fases pesadas é o VU1 (`vu1` 79–84%), e não havia captura utilizável: os `last-vu-job.bin` antigos em `analysis/` têm código, dados e registradores zerados.
- **Coleta (`src/host/pc_runtime.cpp`, `sampleVu1Job`):** só com o relatório de desempenho (`DISNEY_FRAME_PACING`), um job em cada 997 vai para `analysis/vu-sample-NN.bin` (anel de 64).
- **Medidor:** `tests/vu1_replay_bench.cpp` (alvo `DisneyVu1Bench`, fora do build padrão) repete os jobs sem encaminhar o XGKICK e imprime ciclos, tempo por job e um hash do resultado, para comparar antes e depois. Compilado; ainda não rodou com jobs válidos. Ele não mede o custo do GS depois do XGKICK.
- **Pendente:** nenhuma mudança no VU1 foi feita. O `ps2EntryRunner` não foi recompilado com a coleta (o jogo estava aberto).
- **Testes:** 4 de 5 passaram; `graphics_driver` (só raylib) não conseguiu criar o contexto de vídeo (`GLFW 65544`) nessa máquina naquele momento, e tinha passado nas compilações anteriores do dia.

#### Textura em 4K (27/12/2026)

- Filtro HD a partir de 4x (`gs_hw_backend.cpp`, `sharpTexel`, `uHd == 2`): o Catmull-Rom de 16 amostras fazia até
  32 leituras por pixel nas texturas de paleta. Passa a ser uma amostra bilinear com o peso puxado para o texel mais
  próximo: 8 leituras na paleta, 1 nas demais. Não é idêntico ao filtro antigo; em 1x–3x nada muda.
- Chiado ao reduzir (`pc_runtime.cpp`): imagem com altura acima de 1,25× a da janela ganha mipmaps e filtro
  trilinear antes de ser desenhada, em vez de uma única amostra bilinear.
- Memória (`gs_gl.cpp`): 8 → 4 texturas compartilhadas de apresentação (cada uma ~41 MB em 6x).
- O que **não** foi medido: FPS e aparência em jogo com estas três mudanças.

Teste do jogador (27/12/2026, runtime das 14:20): 4K com texturas, iluminação e sombras visíveis. Relatos abertos:
travada ao pular o vídeo da Activision (os da Disney e da Toys for Bob não travam), menus e vídeos de demonstração
sem aparência de 4K e personagens sem fala. Depois do teste, `sharpTexel` ficou restrito às texturas de paleta: as de
cor direta (vídeos, imagens de menu) voltaram ao Catmull-Rom de 16 amostras. No log dessa sessão o bridge de voz
(`0x11a398`) e o de canal livre (`0x11a8c8`) não foram chamados nenhuma vez; causa não identificada. Suspeita a testar:
o mod do CJ troca as chamadas de fala dos skatistas nos scripts (`addCjBailVoice`/`addCjTrickVoice`).

#### Travada no vídeo da Activision (27/12/2026): aberta

- Depois do primeiro vídeo o motor fica cerca de 5 s sem desenhar, com o último quadro na tela.
- Tentativas desfeitas no mesmo dia: montar os mods numa thread (a montagem leva 0,5 s, não era a causa); tela de
  carregamento na janela (recusada pelo jogador); soltar o relógio do EE durante a carga (o log do teste mostrou
  paradas de 5.545 e 5.030 ms, sem ganho). Nos testes com as duas últimas versões o jogador não viu os vídeos da
  Disney e da Toys for Bob, que tocavam na versão das 14:20; o código voltou a ela, exceto pelo ajuste de textura. Causa da parada: não identificada.

#### Letras e menu borrados em 4K (27/12/2026)

- O jogador enviou capturas com contorno borrado nas letras do menu. `sharpTexel` (`gs_hw_backend.cpp`, texturas de
  paleta em escala 4x ou maior) agora estreita a transição bilinear só onde os quatro texels têm contraste alto, na
  proporção da ampliação; gradientes suaves ficam como antes. Mesmas quatro amostras.
- Limite: não cria detalhe que a arte original não tem.
- **Não verificado:** aparência em jogo.
- Depois, a pedido do jogador, letras e ícones desenhados de frente na tela passaram a ser traçados (`vectorTexel`):
  cobertura dos 4x4 texels suavizada e cortada em 0,5, uma vez para a forma e outra para o miolo claro. Vale para
  texturas de paleta com texels vazios e sólidos, ampliadas mais de 2x, sem perspectiva. Conferido antes em simulação
  Python com as letras do jogo e do mod; árabe, japonês e chinês por aproximação com fontes do Windows.


## Geração de VU e IOP a partir da ISO (23/12/2026)

Os geradores que produziram `native/original/vu/generated` e `native/original/iop/generated` não estavam no repositório.
Foram trazidos para `tools/aot` (procedência em `tools/aot/PROVENANCE.md`, GPL-3.0), e `tools-src/col8-converter` foi
movido para `tools/col8-converter`; a pasta `tools-src` deixou de existir.

Uso:

```powershell
cmake -S tools/aot -B build/aot-tools -G "Visual Studio 17 2022" -A x64
cmake --build build/aot-tools --config Release
python scripts/Gerar-Codigo-Jogo.py --iso "original/<jogo>.iso"
```

- O microcódigo vem das tags MPG do `SLUS_206.07` (VU0: `0x1F73A4`, `0x1F7BAC`; VU1: `0x1F7D24` a `0x1FA54C`), com o
  hash FNV-1a de cada imagem de 16 KB conferido. As capturas feitas em execução não são mais necessárias.
- A VU1 usa blocos de 32 pares (mudança de 25/10/2026); a VU0, 128.
- O gerador de VU mantém cópia própria de `ps2_vu1_impl.inl` e `ps2_vu1_core.cpp`: compilado contra o núcleo atual de
  `native/original/vu`, ele abortava.
- Os módulos IOP são relocados por `disney_prepare_iop` a partir de `IOP/*.IRX` do disco.
- Medido: saída para pasta temporária idêntica (ignorando fim de linha) aos arquivos em uso, em Windows.
  `scripts/Compilar-Launcher.ps1` saiu com código 0 após a mudança de caminho.
- **Não** feito: compilar ou rodar os geradores no macOS; gerar o código do EE (`src/generated-ghidra` ainda depende de
  correções manuais e de 16 corpos realocados que o pipeline não reproduz); compilar o jogo ou o instalador.

## Versão para Mac (23/12/2026)

**Separação por sistema.** `cmake/platform/{windows,macos}.cmake` e `src/platform/{windows,macos}/` guardam o que difere; os arquivos compartilhados só escolhem um dos dois. Comparação dos projetos do Visual Studio gerados pela `main` e pela branch: 45 nos dois, com as mesmas opções e bibliotecas; diferenças apenas em `ee_sampler.cpp` e `retroachievements.cpp` movidos, o novo `renderer.cpp` e aspas no comando que copia as DLLs do FFmpeg.

**EE a partir da ISO.** `recomp/functions.csv`, `recomp/recovered-functions.json`, `scripts/Corrigir-Recompilado.py` e `scripts/Gerar-Codigo-Jogo.py`. Comparação com a árvore em uso: VU, IOP e a lista de `src/recovered` iguais; no EE sobraram diferenças de rastreios de depuração, comentários e a tabela de registro, e 14 arquivos recuperados têm a tradução de 64 bits mais nova.

**Mac.** `launch_settings.cpp` (o `config.ini` vira ambiente), `retroachievements.cpp` (libcurl e CommonCrypto), `glyphs.cpp` (Core Text), launcher SwiftUI, `scripts/mac/`. Renderizador: `gs_gl_metal.mm` implementa a tabela `GSGL::Api` em Metal e `shader_translate.cpp` converte GLSL em MSL (glslang 15.1.0, SPIRV-Cross 1.3.296); `tests/metal_translate` confere a conversão em qualquer sistema.

**Não medido:** nada disso foi compilado num Mac, salvo os geradores de VU/IOP e o recompilador do EE. Desempenho, imagem e comportamento em jogo no Mac são desconhecidos; no Windows não houve teste jogando.

### Primeira execução num Mac (23/12/2026)

- Erros corrigidos: quatro referências sem `__strong` em `gs_gl_metal.mm` (ARC); `ps2_exp_trace.h` sem `<sys/stat.h>` para o `mkdir` fora do Windows; a etapa de áudio dependia do extrator de Windows, substituído no Mac por `scripts/mac/extract_vags.py` (741 VAGs, pacotes PRE com LZSS; catálogo com 1.285 entradas).
- Sessão com `DISNEY_DIAG_MENU_INPUT=1 DISNEY_SESSION_FRAMES=6000`: capturas do menu, da seleção de fase e de Andy's Room corretas; `game_fps` entre 59,7 e 60,0; dentro da fase `flip_fps` entre 45 e 61; `vu0_runaway=0 vu1_truncated_jobs=0`.
- **Não** medido: jogo à mão, som, controle, saves, outras fases e o `.dmg`.

### Launcher e instalador do Mac (23/12/2026)

- `DisneyLauncher.swift` (modelo) e `Views.swift` (telas) seguem as páginas e as chaves de `config.ini` do launcher do Windows; `package.sh` passou a gerar também o `.pkg` (não relocável, em `/Applications`) e a incluir os arquivos do mod do CJ.
- Verificado: compilação, geração dos dois pacotes e a sequência da instalação (extrair `source.tar.gz` e `build.sh`) numa pasta com espaço no caminho. **Não** verificado: as telas, o login na RetroAchievements, cancelar, desinstalar e o assistente do `.pkg`.

### Lentidão no Mac: renderizador Metal (24/12/2026)

- Relato do usuário: jogo injogável no Mac, com comandos e música atrasados. O `config.ini` tinha `render_scale=3` (alvos de 1920×3072; um registro anterior dizia 1920×6144, o que estava errado).
- Indício: no `analysis/session-performance.csv` da sessão automática de 23/12 (1x, sem mod), a thread da GPU ficou 91–100% ocupada na fase e a thread do jogo passou 78–88% no caminho GIF (`gif_pct`), com a fila enchendo (`queue_blocks`); o mais provável é espera pela GPU. O `gpu_wait_pct` (78–90%) soma esperas síncronas como o `Present` da janela e não mede a thread do jogo.
- `gs_gl_metal.mm` e `shader_translate.cpp`: `uDest` passou a ser lido por framebuffer fetch (antes, cópia da área e novo passe a cada desenho, triângulo por triângulo nas sombras); `TextureBarrier` virou nada; envios a texturas ainda não usadas no command buffer vão num buffer à parte, sem encerrar o passe; as posições dos uniforms são resolvidas uma vez no link.
- Máquina de 8 GB: havia 6,5 GB de swap em uso com o jogo fechado, o que pode agravar a lentidão.
- Verificado: build incremental (saída 0) e programa de teste na GPU do M2, com a validação do Metal, ligando os quatro programas do renderizador, lendo o destino entre triângulos sobrepostos num mesmo desenho e conferindo a ordem dos envios de textura.
- **Não** medido: desempenho, imagem e sombras em jogo; o jogo não foi aberto.
- VU (mesma sessão, antes da correção): `vu1_pct` 84–93% contém o caminho GIF (78–88%), o que deixa cerca de 5–6% de um núcleo para o VU1 em si; o VU0 roda o microprograma de colisão de 50 ciclos. Por isso o VU não foi alterado.
- Teste do usuário em 3x depois da correção: melhorou, com o FPS ainda um pouco abaixo e defeitos em partes com sombras (causa não investigada; não se sabe se já existiam antes).
- Diagnóstico (24/12): o `scripts/mac/play.sh` liga `DISNEY_FRAME_PACING=1` e guarda o relatório em `build/mac-perf.log`; com ele, o backend Metal imprime a cada ~5 s uma linha `[gs-metal]` (tempo de GPU, espera, passes, desenhos, cópias, envios de textura, leituras síncronas). Compilado e teste de GPU fora do jogo sem falhas; **ainda não** há medição em jogo. O usuário relata lentidão do personagem e do vídeo no menu.
- Diferença de arquitetura confirmada no código: o Windows apresenta o quadro por textura compartilhada (`PS2X_GS_DIRECT_PRESENT=1`); o Mac copia o quadro para a memória e o reenvia à janela (`GSSharedPresent::Active()` é sempre falso).
- Sessão do usuário em 3x (25/12, cerca de 3 min pelo contador de áudio): `[async-gfx] jobs=41637 worker_ms=107935 ee_wait_ms=2248`. A thread VIF/VU/GIF ficou ocupada ~60% do tempo (inclui esperar a GPU), e a lógica do jogo esperou por ela só 2,2 s; isso enfraquece a explicação de que a lógica do jogo parava por causa da fila.

### Mac: menos pixels por tela e sombras num só desenho (25/12/2026)

- Pedido do usuário: resolver a lentidão sem que ele precise rodar o jogo de novo para medir.
- `PS2X_GS_HW_VSCALE` (novo, em `gs_hw_backend.cpp`): fator vertical das telas internas, 2 por padrão (Windows inalterado) ou 1. O `launch_settings.cpp` do Mac define 1 quando `render_scale` é 2 ou mais. Em 3x as telas passam de 1920×3072 para 1920×1536 (cor mais profundidade: ~47 MB para ~24 MB por alvo). Nas fases, cada linha de campo passa a ser repetida, com menos nitidez vertical.
- O shader de apresentação passou a receber o passo de linha em meias linhas (2/4 com fator 2, 1/2 com fator 1).
- `GSGL::Api::orderedDestination` (novo, `false` no OpenGL): no Metal as sombras com `COLCLAMP=0` pela via do shader são um só desenho, em vez de um por triângulo.
- A thread da GPU pede `QOS_CLASS_USER_INTERACTIVE` no Mac.
- Verificado fora do jogo (M2, validação do Metal): build com saída 0; `GSHwBackend` real desenhando quadro inteiro, campo entrelaçado e mistura com estouro em três sprites sobrepostos, com tamanho e posição corretos em 3x/2, 3x/1, 2x/1 e 1x/2; os programas do renderizador ligam. `ctest` não rodou: os executáveis de teste não estão compilados no build do Mac.
- **Não** medido: FPS, imagem e sombras em jogo. O shader alterado é compartilhado com o Windows e não foi compilado nem testado lá.

### Mac: menos trabalho por desenho no Metal (25–28/12/2026)

- Pedido do usuário: 60 FPS e gameplay melhor, sem ele rodar o jogo para medir.
- Teste de carga fora do jogo (M2, `GSHwBackend` real, ~31 mil triângulos texturizados por quadro, um estado novo a cada 30 ou 8 triângulos), perfilado com `sample`: o custo da CPU estava na camada Metal (cópia dos uniforms membro a membro por chamada de `memmove`, ~13% das amostras; arena de 8 MB nova a cada vez que enchia; estado reenviado a cada desenho).
- `gs_gl_metal.mm`: só envia pipeline, profundidade, viewport, scissor, cor de blend, texturas, samplers e uniforms quando mudam; uniforms copiados com tamanhos fixos; blocos da arena reaproveitados depois que a GPU termina; programa atual guardado em ponteiro.
- Medido no teste, em 3x com fator vertical 1: de 4,14 para 3,15 ms/quadro (um estado a cada 30) e de 7,80 para 6,86 ms (a cada 8). Repetições posteriores variaram muito porque o Mac, na bateria, entrou em repouso durante os testes; as que deram 1 FPS foram descartadas.
- Imagem idêntica à da versão anterior (soma do quadro, com blend, scissor, filtro e mistura com estouro variados); testes anteriores do renderizador sem falhas.
- O teste de carga sustenta mais de 100 FPS, mas não reproduz o quadro real (trocas de alvo, leituras de volta, envios de textura por quadro, a CPU do jogo): **não** comprova 60 FPS em jogo, que continua não medido.

### Mac: junção com a main e imagem direto da GPU para a janela (28/12/2026)

- A `main` (PRs 36 e 37: 4K/60, apresentação direta, menos custo no controle de threads, amostras do VU1) foi trazida para o branch do Mac. A escolha do renderizador ficou em `src/platform/<sistema>/renderer.cpp` (as chamadas `Capture/RestoreHostContext` do Windows foram para lá) e a ligação `ps2_runtime` → `DisneyNativeGpu` para `cmake/platform/`. No Windows nada disso foi compilado depois da junção.
- Apresentação direta no Mac (`src/platform/macos/metal/shared_present.mm`): o Metal copia o quadro para uma de quatro `IOSurface`, e a janela (OpenGL do raylib) a copia na própria GPU para uma textura. Antes o quadro passava pela RAM (leitura, cópia e reenvio; ~10 MB em 3x). `PS2X_GS_DIRECT_PRESENT=0` volta ao caminho antigo.
- `GSGL::DisplayLines` no Mac usa os pontos do modo do monitor principal (o que a janela sem alta densidade mostra); no `4K/60` um Mac de ~950 pontos fica em 3x com os filtros de texto do 4K. O launcher do Mac ganhou a opção `4K/60` (`render_scale=6`, `fps_limit=60`, `widescreen=1`).
- Teste fora do jogo (M2, `GSHwBackend` real, janela escondida, validação do Metal): 6 quadros em 3x idênticos byte a byte entre o caminho antigo e o novo, também com o preset 4K pedido (`PS2X_GS_HW_SCALE=4`, limitado a 3x). CPU gasta na entrega de cada quadro (thread do GS + janela): 1,22 → 0,10 ms em 3x e 0,47 → 0,11 ms em 2x. Testes de posição e tamanho sem falhas em 3x, 2x e 1x.
- `ctest`: `native_load_decompress` e `native_async_gfx` passaram; `runtime_flow` é só do Windows. `DisneyNativeGifStreamTest` não liga no Mac (usa `wmain`).
- VU1: nenhuma mudança. `DisneyVu1Bench` compila no Mac, mas ainda não há amostras; elas são gravadas em `analysis/vu-sample-NN.bin` quando o jogo roda pelo `play.sh`.
- **Não** medido: nada em jogo (FPS, imagem, travadas, memória).

#### Medição em jogo no Mac (28/12/2026)

- Sessão automática (`DISNEY_DIAG_MENU_INPUT=1`), autorizada pelo usuário, com cópia do save e sem conta de conquistas; `4K/60` (3x neste Mac, fator vertical 1), M2 com 8 GB, na bateria, Docker fechado e WebStorm aberto. O usuário fechou o jogo depois de ~140 s medidos.
- Menus: ~60 FPS. Início (logotipos e cargas): uma janela de 10 s a 27,8 FPS, com paradas de até 600 ms.
- Fase pesada: 51,3–57 FPS (17,6–19,4 ms), p95 ~23–26 ms, pior quadro 31 ms; thread do renderizador 88–99% ocupada, VU1 72–88%.
- `[gs-metal]` nas cenas com desenho contínuo: 46–80 leituras síncronas por segundo (até ~100) e 33–73% do tempo à espera da GPU. Pelo código, a leitura provável é a da paleta calculada a partir de uma tela (`ReadPixels` em `gs_hw_backend.cpp`); **não** confirmado por medição isolada.
- Ficaram 64 amostras de VU1 em `analysis/vu-sample-NN.bin`, para o `DisneyVu1Bench`.

#### Paleta sem espera no Mac e VU1 medido (28/12/2026)

- `PS2X_GS_HW_CLUT_LATE=1` (definido pelo `launch_settings.cpp` do Mac; Windows inalterado): `clutFromTarget` copia o resultado para um buffer de GPU e devolve o da mesma carga na imagem anterior, sem `waitUntilCompleted`. A primeira vez de cada carga ainda espera.
- Teste fora do jogo (M2, `GSHwBackend` real, validação do Metal): paleta desenhada numa tela e usada por uma textura T8. Sem a opção, a cor nova aparece na mesma imagem; com ela, na seguinte.
- Risco: um efeito que dependa da paleta do quadro atual aparece um quadro atrasado. **Não** visto em jogo, e o ganho de FPS não foi medido.
- VU1: `DisneyVu1Bench` sobre as 64 amostras da sessão: ~3,4 µs por tarefa em média, o que dá ~13–18% de um núcleo a 37–52 mil tarefas/s. O contador `vu1` da sessão (até 85%) inclui o que vem depois do XGKICK (GIF e GS, com espera). Nenhuma mudança no código do VU1.

### CJ: 10 falas de queda mudas (28/12/2026)

- **Achado:** `cj_bail07.wav`..`cj_bail16.wav` têm todas as amostras em zero, já no commit 31453c62 (o "pico em -4,4 dB" registrado em 27/12 não vale para eles). Como entravam no sorteio, 10 de cada 16 falas de queda saíam em silêncio. Os arquivos são os mesmos no Windows.
- **Correção:** `disc_overlay.cpp` (`hasSound`) deixa de fora da lista do mod o WAV totalmente mudo e avisa no log. Os arquivos não foram apagados; basta substituí-los por um recorte com som.
- **Validação:** `hasSound` compilada à parte sobre os WAVs do mod aponta exatamente esses 10; runtime do Mac compilado (`analysis/build-cj-voz.log`). Não ouvido em jogo, e o Windows não foi compilado.

## Ícones dos botões conforme o aparelho (28/12/2026)

**Como o jogo desenha os botões.** Os textos usam a fonte `fonts\buttons\ButtonsPs2.fnt.ps2` (`meta_button_map_ps2` / `buttons_font = Buttons/ButtonsPs2`), presente em `hubpanel.pre`, `lionking.pre`, `tarzan.pre` e `toystory.pre`: atlas PSMT8 de 256×64, paleta linear e 19 glifos (triângulo ×2, quadrado, círculo, X, 4 setas, Start, Select, 4 diagonais, L1, R1, L2, R2). O disco também traz `ButtonsXbox` (atlas de 256×128, retângulos diferentes) e `ButtonsNgc`; elas não são usadas pelo port, para o layout não mudar durante a troca.

**O que foi feito.**

- `src/host/button_icons.cpp`: três versões do atlas do PS2 com os mesmos retângulos e a mesma paleta. PlayStation é o original; Xbox (A/B/X/Y, LB/RB/LT/RT, Menu e View) e teclado (V, Z, C, SPC, ENTER, TAB, Q, E, LSHIFT, RSHIFT) são desenhos do port, gerados em código. As cores novas ocupam índices que o atlas original não usa. As setas continuam as do jogo.
- `src/host/disc_overlay.cpp`: a fonte servida ao jogo ganha a paleta comum e uma assinatura `DSKBTN` + estilo na última linha do atlas, que nenhum retângulo usa. O tamanho do arquivo não muda.
- `src/host/button_icons_gs.cpp` e `runtime/gs/gs_upload_hook.h` (PS2Recomp): quando um atlas assinado sobe para o GS, os pixels do estilo atual entram no lugar; na troca de aparelho, o atlas que já está na VRAM é regravado, só se a assinatura ainda estiver lá.
- `src/host/pc_pad.cpp`: vale o último aparelho usado (tecla, botão ou analógico acima de 50%); conectar um controle já troca; sem controle, volta ao teclado. O tipo sai do nome do controle: Xbox/XInput, PlayStation (DualShock, DualSense, "Wireless Controller"); nome desconhecido conta como Xbox.
- `DISNEY_BUTTON_ICONS=playstation|xbox|keyboard` fixa o estilo; `original` deixa a fonte como no disco.

**Validação.** `button_icons` no `ctest` (fonte sintética: formato, paleta, assinatura, retângulos, classificação e troca) e prévia dos desenhos em imagem.

**Em jogo (Mac, 28/12/2026).** O usuário confirmou que os ícones mudaram para os de teclado.

**Não verificado.** A troca de aparelho com o jogo aberto e os nomes que controles reais informam no Windows e no Mac. Um controle de PlayStation que o Windows enxergue por XInput (por exemplo, via DS4Windows) aparece como Xbox. O build do Windows não foi feito.

## Esc: voltar no menu, Start no jogo (28/12/2026)

**Defeito.** O Esc fechava o jogo na hora, sem chance de salvar: é a tecla de saída padrão do raylib. `src/host/pc_runtime.cpp` passa a chamar `SetExitKey(KEY_NULL)`.

**Novo uso.** Com um menu aberto, o Esc aperta triângulo (o `pad_back` de `scripts\MenuButtonRemap.qb`); sem menu, Start. No menu de pausa o `pad_back` chama `handle_start_pressed`, então o Esc volta ao jogo. "Menu aberto" é a existência do elemento `current_menu_anchor`, lido da tabela de elementos de tela na RAM (`src/host/esc_key.h`). A escolha vale até soltar a tecla.

**Validação.** `esc_key` no `ctest` (RAM sintética). A leitura da tabela foi conferida num dump de RAM de gameplay (88 elementos, sem `current_menu_anchor`). **Em jogo (Mac, 28/12/2026):** o usuário confirmou que funciona. Telas sem essa âncora recebem Start. No Trick Attack de sessão única o próprio jogo desliga o voltar na pausa (use CONTINUE). O botão de fechar da janela continua saindo sem perguntar.

## Mod do Dante: segundo personagem de mod (27/12/2026)

- **Modelo:** OBJ fornecido pelo usuário (10.739 vértices, ~21 mil triângulos), convertido por `mods/disneys-extreme-skate-adventure-dante-skater/ferramentas/dantebuild.py`: 5.000 triângulos, 7.812 vértices em 22 malhas, 15 texturas; `dante.skin.ps2` 503.788 bytes e `dante.tex.ps2` 249.344 bytes. Modelo e saídas ficam fora do git e do pacote.
- **Runtime (`src/host/disc_overlay.cpp`):** as funções do CJ recebem um `ModSkater` (nome, aparência, ped, prancha). Cada personagem só entra se perfil, seleção e ped forem todos aplicáveis. `addCjDrum15` aceita 15 ou 16 cartões; o anel continua em dois pacotes de 56 vértices. A foto própria vai para o primeiro mod com `foto.bin`.
- **Validação:** teste offline do overlay com `cj,dante` (pt-BR), `dante` e `cj` (en), `exit=0`; `validar_saida.py` do CJ sem falhas na saída só com o CJ. **Não medido:** o jogo (roleta de 16 cartões, ped, animações, memória, saves).

### Dante: travamento no carregamento, prancha e mídia (27/12/2026)

- **Sintoma (sessão do usuário, `cj,dante`):** congelou ao montar a seleção (`frame-pacing` 1,9 fps), sem `[vu-budget]` nem exceção; o `PC=0x24a794` do fim do log é a thread que rodava ao fechar e não diz a causa.
- **Causa provável:** `appearance_dante` pedia `models/boy/BoyBoard.skin`, presente só em `skaterparts.pre`; o CJ leva cópia (`cjboard.*`, mesmos tamanhos) em `anims_kid.pre` e `skateshopped.pre`. `kDanteSkater.ownBoard` passou a `true` e o `dantebuild.py` copia a prancha. O corpo também caiu para 365.936 + 133.216 bytes (antes 503.788 + 249.344, 15 texturas).
- **Mídia:** música, vídeo e falas do Dante (`dante_voice_*` encadeado ao script do CJ), `STREAMS.HED` com teto de 14 + 12 falas quando os dois estão ligados.
- **Validação:** teste offline com `cj,dante`, `dante` e `cj`; `validar.py` sem falhas. **Não medido:** o jogo, inclusive se o travamento acabou.

### Dante: foto no cartão da roleta (27/12/2026)

- **Em jogo (usuário):** o Dante carrega e aparece no palco; o cartão dele mostrava o rosto da personagem criada, porque o único slot livre ficava com o CJ. Música e vídeo são os do Woody por não haver arquivos do Dante.
- **Correção:** `mergePhotos` junta os dois `foto.bin` em 64x32 cada (paleta comum por corte mediano) e `addCjDrum15(..., split)` ajusta o `t` do `UNPACK V2-16` dos cartões 14 e 15 para cada metade.
- **Validação:** teste offline com `cj,dante`, `dante` e `cj`; textura do slot conferida em imagem. **Não visto em jogo.**

### Tela cheia: captura de tela (27/12/2026)

- **Relato:** em "Tela cheia" não dava para tirar print.
- **Causa provável (não reproduzida):** o modo exclusivo do GLFW minimiza a janela ao perder o foco e pode sair preto na captura.
- **Correção (`src/host/pc_runtime.cpp`):** `fullscreen` usa `ToggleBorderlessWindowed()`, como "Sem borda". **Não visto em jogo.**

### Dante: 16 falas de queda e manobra (28/12/2026)

- **Origem:** MP3 fornecido pelo usuário (falas do Dante; áudio em inglês), guardado em `fonte/falas.mp3`. `vozes/dante_bail01`..`08` e `dante_trick01`..`08`, WAV PCM 16 bits mono 44100 Hz, pico em -4,4 dB, com rampas de 8 ms na entrada e 30 ms na saída. Ficam fora do git.
- **Cortes (s), alternando queda e manobra:** 4.05-5.15, 13.96-14.77, 11.56-13.33, 29.60-30.58, 7.92-9.45, 49.12-49.95, 9.50-11.41, 39.38-40.36, 46.76-48.36, 36.62-37.72, 35.67-36.56, 26.10-28.60, 32.24-33.34, 15.60-16.48, 43.00-44.00, 15.03-15.62.
- **Validação:** cada arquivo transcrito isoladamente com `faster-whisper` (`small`) devolve a frase esperada. Não ouvidos, e **não testados em jogo**. Com o CJ ligado entram só as 6 primeiras de cada tipo (teto de 12).

### Dante: música da seleção (28/12/2026)

- `musica/dante.wav` (local, fora do git): "Devils Never Cry" (Devil May Cry 3), MP3 fornecido pelo usuário, guardado em `fonte/musica.mp3`. PCM 16 bits estéreo 44100 Hz, sem os 1,85 s de silêncio inicial e com -4,5 dB para ficar no volume da música do CJ (média -17,2 dB).
- **Validação:** só o formato e o volume do arquivo. **Não testado em jogo**, e o executável ainda não foi recompilado desta branch. Não há `video/dante.pss`: o vídeo da seleção continua o do Woody.

### Falas dos mods: fim do teto do `STREAMS.HED` (28/12/2026)

- **Causa do teto:** `FUN_0026dbb0` mede o arquivo com `sceLseek(fd, 0, SEEK_END)` (`FUN_002c6600`), reserva o tamanho arredondado para 2048 e lê. Sobravam 1.064 bytes; o resto da função conta as entradas e aloca as tabelas pela contagem, sem limite fixo.
- **Correção:** a ponte de `FUN_002c6600` chama `DisneyMods::onSeek`, que soma ao `SEEK_END` do `STREAMS.HED` o tamanho das entradas dos mods. Saíram os tetos por personagem (29/24, ou 14+12); ficam 32 por tipo (`kCjMaxVoices`). WAV todo em silêncio fica fora do sorteio (mesma regra de `c265f519`, na `main`).
- **Falas mudas do CJ:** `cj_bail07`..`16`, como estão no repositório desde `31453c62`, são silêncio total (pico -91 dB): das 16 quedas, só 6 têm som. O áudio de origem desses cortes não está na pasta do projeto.
- **Validação:** após juntar a `main`, build Release do runtime e do launcher e `ctest` 7/7. `tests/disc_overlay_offline_test.cpp` (idioma `en`): com `cj,dante`, 40 falas, 855 → 895 entradas, fim em 41.460 de 43.008 bytes (acima do buffer original de 40.960); com `dante`, 16; com `cj`, 24. **Não visto em jogo.**

### CJ: falas de queda recortadas; Dante: vídeo da seleção (28/12/2026)

- **CJ:** `cj_bail06`..`18` cortadas do MP3 "CJ's Falling quotes" enviado pelo usuário (13 s), substituindo os 10 arquivos mudos; WAV PCM 16 bits mono 44100 Hz, pico -4,4 dB. Cortes (s): 0.00-0.84, 0.84-1.91, 2.50-3.47, 3.47-4.35, 4.35-5.29, 5.34-5.99, 6.12-7.14, 7.30-8.12, 8.18-9.25, 9.44-10.34, 10.34-10.96, 11.01-11.97, 12.02-12.85. `scripts/Package.Common.psm1` passou a listar 18 quedas.
- **Dante:** `video/dante.pss` (local) a partir do MP4 enviado (640x360, 115 s): corte central 480x360, escala lanczos para 256x256 com aspecto 4:3, como os filmes do jogo; faixa de áudio muda. As bordas do HUD da gravação saem parcialmente cortadas. `preparar_midia.py` passou a usar lanczos e `-aspect 4:3`.
- **Validação:** cada fala transcrita com `faster-whisper` (`cj_bail12`, um grito curto, não transcreve como frase); `ffmpeg` decodifica o vídeo e não acha barras pretas. **Não visto nem ouvido em jogo.**

## Save com o CJ ou o Dante e mod desligado (28/12/2026)

**Defeito (visto em jogo).** Com o último save feito jogando de CJ e o mod desligado, o jogo carregava sem personagem.

**Causa.** O save (`BASLUS-20607*`) guarda `CurrentSkater = cj` e um perfil cuja aparência pede `appearance_cj`, o corpo `CJBody` e a prancha `CJBoard`. Sem o mod, nada disso existia nos scripts.

**Correção.** Para cada personagem de mod desligado (ou não aplicado), `src/host/disc_overlay.cpp` continua cadastrando o perfil `cj`/`dante` (`addCjFallbackProfile`: perfil, aparência, corpo e prancha com os modelos do Kid) e os `case` correspondentes de `GOAL_UTILITIES.qb`. A tela de seleção não ganha entrada, o save não é alterado e religar o mod traz o personagem de volta. Consequências: o `qb.pre` passa a ser reconstruído sempre, e a lista de skatistas tem 15 perfis com ou sem mods.

**Validação.** `tests/disc_overlay_offline_test.cpp` sobre o disco real (idioma `en`), com `DISNEY_MODS_ATIVOS` vazio, `cj`, `dante` e `cj,dante`: `exit=0` nas quatro, com o perfil reserva de cada mod ausente conferido. **Não medido:** o build completo e o `ctest` após juntar a `main`, e o carregamento desse save em jogo.

## Mod players-co-op: disputa de pontos para 2 jogadores (28/12/2026)

A prova de 4 telas travou no primeiro teste (sem memória para o 3º skatista) e, a pedido, foi removida. O mod passou a acrescentar ao menu de dois jogadores a disputa por meta de pontos, usando o "Score Challenge" do jogo. Detalhe e o que se aprendeu sobre 4 jogadores em [mod-players-co-op.md](mod-players-co-op.md). `ghidra-scripts/Dec.java` passou a criar a função quando o endereço ainda não era uma.

**Validação:** jogo e launcher compilados; testes do launcher, `ctest` 7/7 e manifesto conferidos. Nenhum teste automatizado cobre a alteração do `gamemenu.qb`.

**Depois do primeiro teste em jogo:** o menu com o item apareceu e o usuário considerou jogável. Pedidos corrigidos no código, compilados (testes do launcher, `ctest` 7/7 e manifesto) e ainda não vistos em jogo: nome "Multiplayer", meta regulável pelo menu de opções do jogo e CJ/Dante travados na escolha em tela dividida.

**Pranchas próprias do CJ e do Dante (28/12/2026).** Antes as duas eram cópia da prancha do Kid, com o mesmo checksum de dicionário e de texturas entre si e com a original. `mods/disneys-extreme-skate-adventure-cj-skater/ferramentas/pranchabuild.py` desenha lixa, desenho e rodas e troca os cinco checksums no `.tex` e no `.skin` (mesmos tamanhos de arquivo). O usuário relatou o CJ sem prancha na tela de escolha; a causa não foi identificada e os checksums repetidos são só uma hipótese.

Depois o usuário forneceu a arte de baixo das duas (`prancha.png` em cada mod); ela entra em 128x256 (o dobro da original), e o `.tex` passa de 23.712 para 48.288 bytes.

**Validação:** prévia das texturas em imagem e formato dos registros conferido. **Não medido:** o jogo, inclusive a memória com a textura maior.

**Limpeza e nova validação (28/12/2026).** Saíram cinco scripts sem uso e cópias antigas do modelo no mod do CJ, caches e restos de compilação do Ghidra em `tools/`. Depois: jogo e launcher compilados, testes do launcher, `ctest` 7/7, manifesto, e o teste offline do overlay com `cj,dante,players-co-op` (en) com todas as alterações aplicadas e `validar.py` sem falhas. **Não medido:** o jogo.

**Ferramentas separadas por mod (28/12/2026).** A pasta do Dante ganhou cópia própria de `prelib`, `qbx`, `skinlib`, `extrair_boy`, `fotopng`, `mux_audio_pss` e `pranchabuild`; nenhum dos dois mods lê mais a pasta do outro. A duplicação é proposital, para cada pasta poder ser distribuída sozinha.

**Validação:** com cada pasta de ferramentas copiada para um local isolado, as pranchas dos dois e a conversão completa do Dante saíram idênticas, byte a byte, às instaladas. **Não medido:** o conversor completo do CJ. Os mods continuam valendo só no port: o runtime aplica as alterações em memória.

**Instalador dos mods em ISO (28/12/2026).** Novo `src/iso_mods/` (`disney-mods-iso`, projeto CMake à parte): inclui o `disc_overlay.cpp`, chama o `build()` sobre o `SKATE4.WAD` extraído da ISO e grava os pacotes no fim do WAD; converte falas (PS-ADPCM mono 22.050 Hz, `STREAMS`) e música (estéreo 48 kHz, intercalada em 0x18000, `MUSIC`), copia o vídeo para `\MOVIES` e atualiza o ISO9660. No `disc_overlay.cpp`, o campo `portMenu` deixa o instalador sem o "Quit Game". Análise e limites em [mod-iso-ps2.md](mod-iso-ps2.md).

**Validação:** compilado (MSVC x64, Release) e executado com `cj,dante`; ISO conferida por leitura independente (números em [mod-iso-ps2.md](mod-iso-ps2.md#conferido-offline-28122026)). **Não feito:** um mod só, teste em emulador.

**Multiplayer traduzido (28/12/2026).** As opções da partida ficavam em inglês porque os textos estão em `languages/texts/nao-traduzir.txt` (o jogo os grava nas preferências): o runtime ignora traduções globais deles. Os 11 `.tsv` ganharam 198 linhas cada, restritas por arquivo QB aos scripts que exibem os textos (`net`, `gameoptions`, `gamemode`, `gamemenu`, `scorechallenge`, `king`, `netmessages`, `game`, `horse`): modos e descrições, opções (tempo, meta, vantagem, divisão de tela), mensagens da disputa, placar, menu de pausa e os itens criados pelo mod co-op. As palavras do modo Horse (PIG, HORSE etc.) continuam no original, pois são soletradas letra a letra. `idiomas.py conferir` passou a aceitar os textos que o mod co-op cria em memória.

**Validação:** `conferir` sem problemas nos 11 idiomas; teste offline (executável já compilado) aplica cada idioma com os três mods, e os textos aparecem no `qb.pre` em pt-BR. **Não medido:** nada em jogo, inclusive o encaixe dos textos longos nos menus. A lógica do jogo compara checksums, não esses textos; um save antigo pode mostrar o valor em inglês até a opção ser escolhida de novo. Textos gerados pelo executável, se houver, continuam em inglês.

## Registro movido do README (28/12/2026)

Texto integral das seções retiradas quando o `README.md` foi resumido; as datas e ressalvas são as da época.

### Jogue com o CJ

O launcher tem a página **MODS**, onde o **CJ (Carl Johnson)** liga como 15º skatista na seleção de personagem, com corpo próprio, vídeo, música e vozes. Os arquivos do mod (modelo, vídeo, vozes e música) ficam em `mods/disneys-extreme-skate-adventure-cj-skater` (ver [docs/mod-cj.md](mod-cj.md)); o modelo e as falas vêm do GTA San Andreas, da Rockstar.



- **Moedas com o CJ:** pegar uma moeda mostrava "Default panel message" (problema só do mod, não da tradução); corrigido. Validado offline nos scripts gerados, falta confirmar em jogo.
- **Falas do CJ:** nas manobras ele falava 10 vezes mais que os outros (50% em vez dos 5% do jogo); corrigido. Validado offline, falta confirmar em jogo.
- **Mais falas de queda, sem atropelo:** o CJ não repete a última nem fala por cima de si mesmo. Das 16 falas de queda, 10 vieram mudas e agora são ignoradas; falta recortá-las e confirmar em jogo.
- **Vídeo do CJ sem barras pretas:** o filme da seleção agora preenche o telão como os dos outros skatistas; falta ver em jogo.
- **Pernas do CJ:** estavam arqueadas no modelo; agora são retas. Validado offline por imagem do modelo, falta ver em jogo.
- **Save com o CJ ou o Dante e mod desligado:** o jogo carregava sem personagem; agora carrega com o corpo do Kid, e religar o mod traz o personagem de volta. Teste offline; falta confirmar em jogo.

### Jogue com o Dante

Também dá para jogar com o **Dante (Devil May Cry)**: ele liga na página **MODS** como mais um skatista, sozinho ou junto com o CJ, sobre o esqueleto, as animações e os truques do Kid. O modelo, o áudio e o vídeo são fornecidos por você e não vão no repositório nem no instalador (ver [docs/mod-dante.md](mod-dante.md)). Ele já aparece na seleção de personagem; a partida com ele ainda não foi conferida. Ele tem 16 falas próprias de queda e manobra, conferidas só por transcrição. O teto de falas por lista foi removido (CJ e Dante entram com todas), compilado e conferido no teste offline, não em jogo; as falas de queda mudas do CJ foram recortadas de novo (`cj_bail06`..`18`), ainda não ouvidas em jogo. A música e o vídeo da seleção também podem ser os seus, ainda não vistos em jogo.

### O que é este projeto?

É um projeto não oficial para transformar o código de **Disney's Extreme Skate Adventure**, de PlayStation 2, em um programa para **Windows x64**. Não é um emulador como o PCSX2.

Para jogar, é preciso ter a **ISO** do jogo na versão de PlayStation 2 (atualmente testada e validada apenas na versão americana): o projeto não traz nenhum arquivo do jogo e roda a partir da sua própria cópia.

### Como jogar (passo a passo)

1. Abra a página [Releases](https://github.com/vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure/releases) e baixe o instalador da versão mais recente (`DisneySkateSetup-….exe`).
2. Execute o instalador. O Windows pode mostrar um aviso do SmartScreen, porque o instalador não é assinado: clique em **Mais informações** e depois em **Executar assim mesmo**.
3. Abra **Disney's Extreme Skate Adventure** pelo atalho ou pela pasta onde instalou.
4. Escolha a sua **ISO** e clique em **Instalar jogo**. Isso usa cerca de **2,3 GB** de espaço e leva alguns minutos. A ISO fica no seu computador e não é enviada para a internet.
5. Quando terminar, clique em **JOGAR**.

Prefere sem instalar? Na página de Releases também há um ZIP portátil: extraia a pasta inteira e abra o launcher de dentro dela.

No launcher você escolhe o idioma, a janela ou tela cheia, o modo 16:9 e liga as conquistas. Seus saves ficam guardados mesmo se você desinstalar o jogo pelo launcher. A opção "Tela cheia" agora é uma janela sem borda, para o print de tela funcionar (ainda não conferido no jogo).

### Controles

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

O jogo aceita até **dois controles ao mesmo tempo** (falta jogar com dois controles de verdade): a porta 0 do PlayStation 2 usa
o primeiro gamepad reconhecido e a porta 1 usa o segundo, entre os quatro slots que o
raylib expõe. O teclado continua ativo junto com o controle e pertence ao jogador 1;
analógicos têm zona morta radial de 18%, com a resposta começando do zero logo depois dela. As posições de botão estão em [`docs/controles.md`](controles.md).

**Ícones dos botões (28/12/2026):** o jogo mostra teclas, botões de Xbox ou de PlayStation conforme o último aparelho usado. Teclas vistas em jogo no Mac; controles ainda não. [Detalhe](#ícones-dos-botões-conforme-o-aparelho-28122026).

**Esc (28/12/2026):** não fecha mais o jogo; volta nos menus e é o Start durante o jogo. Conferido em jogo no Mac. [Detalhe](#esc-voltar-no-menu-start-no-jogo-28122026).

#### Controles que funcionam

| Controle                                                                         | Como ligar                                        |
| -------------------------------------------------------------------------------- | ------------------------------------------------- |
| **Xbox 360** e **GameSir Nova Lite** (ainda testando outras marcas de controles) | Cabo USB (ou dongle 2,4 GHz, com a luz **verde**) |
| **Teclado**                                                                      | Nada a fazer                                      |

Se o seu controle tiver mais de um modo, escolha o **XInput** (no Nova Lite, a luz verde).

### Requisitos

- Windows x64.
- GPU e driver compatíveis com **OpenGL 3.3**.
- Cerca de **2,3 GB livres** para os dados extraídos.
- As DLLs necessárias do Microsoft Visual C++ acompanham o runtime; o launcher usa CRT estática.

Os requisitos mínimos de processador e memória ainda não foram medidos em diferentes computadores.

### Desempenho

O jogo roda liso nas fases leves, como o quarto do Andy. Nas fases pesadas, como o Mundo do Zurg e as que têm muitos objetos em movimento, ainda há quedas de FPS: é nisso que o projeto está trabalhando agora. Os números abaixo são o que já foi medido; o que não foi medido está dito.

#### Evolução de FPS registrada

| Data       | Cenário                                      |                              Resultado | Comparação ou limite                                                                           |
| ---------- | -------------------------------------------- | -------------------------------------: | ---------------------------------------------------------------------------------------------- |
| 06/11/2026 | HUB, frame 10500                             |    **21,69 FPS** após otimização do GS | 17,06 FPS antes, na mesma cena                                                                 |
| 06/11/2026 | HUB, perfil de 10.500 frames                 |          **18,3–27,2 FPS** no gameplay | Menu entre 59 e 60 FPS                                                                         |
| 23/11/2026 | `ToyStory_Bedroom`, frames 8400–10500        |            **59,98 FPS** (59,82–60,14) | 8 amostras; VIF1 36,9%, VU1 26,2% e GIF/GS 9,4% de ocupação                                    |
| 10/12/2026 | Sessão de 32 min, antes das correções do VU0 | **Abaixo de 50 FPS em 73%** do tempo   | Abaixo de 30 FPS em 17%; diagnóstico ligado, que deixa tudo mais lento (1.803 amostras de 1 s) |
| 12/12/2026 | Mundo do Zurg, ~3 min jogados                |                    **45–52 FPS**      | Limite de 60; diagnóstico ligado                                                               |
| 12/12/2026 | Mundo do Zurg (Buzz), 7 amostras             |       **45,7 FPS** (35,2–69,2)         | Sem diagnóstico; 6 de 7 amostras abaixo de 50 FPS                                              |
| 12/12/2026 | Selva do Rei Leão, 4 amostras                |       **43,0 FPS** (28,1–56,5)         | Sem diagnóstico; 2 de 4 amostras abaixo de 50 FPS                                              |
| 12/12/2026 | Cidade com a Mallie Ann, 4 amostras          |       **35,8 FPS** (32,9–43,1)         | Sem diagnóstico; todas as 4 amostras abaixo de 50 FPS                                          |

As três últimas linhas vêm de **uma única sessão de ~5 minutos** em 12/12/2026, com o save do jogador, sem diagnósticos ligados e com uma amostra a cada 10 s. O FPS é o de quadros entregues por segundo (`flip_fps`), que na sessão anterior coincidiu com o FPS de lógica e de desenho. As fases foram identificadas pelas capturas de tela da própria sessão, e a primeira amostra depois de cada carregamento ficou de fora. Valores acima de 60 são rajadas logo após um engasgo, não FPS real. Com tão poucas amostras, a tabela mostra a ordem de grandeza, não uma medição definitiva; nenhuma dessas fases tem comparação "antes e depois" das correções.

Desde 10/12/2026 o VU0 deixou de copiar dezenas de KB a cada chamada, o 3D passou a rodar em outra thread e o código do jogo foi recompilado com mais otimização. Jogando no Mundo do Zurg, o desempenho **melhorou** (relato), mas **ainda precisa melhorar mais**. Os números sem diagnóstico no Zurg (média 45,7) estão na mesma faixa da medição com diagnóstico (45–52), então não mostram, sozinhos, quanto melhorou.

#### Medição de 12/12/2026 — Mundo do Zurg

| O que foi medido                                | Resultado                                  |
| ----------------------------------------------- | -----------------------------------------: |
| FPS de lógica e de desenho                      | 45–52                                      |
| Processador, thread principal do jogo           | 98% (o limite)                             |
| Thread do 3D do VU1 (microprocessador gráfico)  | ~78% ocupada; o jogo quase não espera por ela |
| Thread de vídeo                                 | 53–58% ocupada                             |
| Espera pela GPU                                 | 4%                                         |

Conclusão: a thread principal do jogo é a que chega ao limite; o VU1 e a GPU não são o gargalo. Detalhes e ressalvas em [docs/historico-tecnico.md](#medição-no-mundo-do-zurg-e-o-que-ela-mudou-12122026).

**Correção (12/12/2026):** essa tabela foi medida com diagnóstico ligado, que infla a thread principal. Na sessão sem diagnóstico, a thread de OpenGL ficou **94–99% ocupada** nas cenas pesadas e a fila de desenho encheu 72 mil vezes: o limite está nessa thread (CPU), não na placa de vídeo. O filtro de estado do OpenGL desta versão ataca isso, sem ganho medido ainda; a linha `[frame-pacing]` no log (a cada 10 s) só existe com `DISNEY_FRAME_PACING` definido: o jogo aberto pelo launcher não liga nenhum contador de diagnóstico. Detalhes no [histórico técnico](historico-tecnico.md).

**Menos custo por desenho na thread de OpenGL (22/12/2026):** mais primitivas passam a ser agrupadas no mesmo desenho, os vértices vão para um buffer circular em vez de um novo buffer por desenho e os filtros de textura só são reenviados quando mudam, o `TEXFLUSH` deixou de fechar o desenho, a verificação de texturas ficou mais rápida e o filtro de estado do GL passou a pular também as ligações repetidas (framebuffer, VAO, buffer, textura, programa). Compilado e com os 5 testes do `ctest` passando; sem sessão de jogo e sem ganho de FPS medido. Detalhes no [histórico técnico](#menos-custo-por-desenho-na-thread-de-opengl-22122026).

**Opção 4K/60 (23/12/2026):** qualidade `4K/60` em Configurações → Vídeo (6x, 60 FPS, 16:9). A imagem saiu certa em jogo, mas pesada demais; em 27/12 a imagem passou a ir direto para a janela: no menu foi de ~27 para ~34 FPS em 4K. Ainda não chega a 60. Depois, o filtro de textura em 4K ficou mais leve (falta jogar). [Detalhe](#opção-4k60-no-launcher-23122026).
- **4K mais leve (27/12/2026):** o preset agora renderiza no máximo o que o monitor mostra (até 5x numa tela 4K, 3x em 1080p), mantendo a nitidez das letras. Medido em jogo: 40–56 FPS nas fases pesadas, ainda sem 60 constantes.
- **Menos trabalho por passo do jogo (27/12/2026):** o controle de threads deixou de repetir buscas e alocações. Compilado; sem medição isolada de FPS.
- **Medição do VU1 (27/12/2026):** com o relatório de desempenho ligado, o jogo guarda amostras para otimizar o gargalo das fases pesadas. Ainda não está no executável compilado.
- **Coleta das 25 moedas traduzida (27/12/2026):** o nome do item e a frase "1 de 25…" saem no idioma escolhido, para todos os personagens. Conferido em jogo.
- **Letras e menu em 4K (27/12/2026):** o contorno das letras e ícones agora é traçado em curvas, em todos os idiomas. Compilado e simulado fora do jogo; falta conferir jogando.

O cursor do mouse some depois de 3 s parado e volta ao mexer o mouse.

**Idiomas (12/12/2026):** nomes de manobra, nomes de fase e os atributos `Ollie`, `Speed`, `Spin`, `Trick` e `Balance` ficam em inglês em todos os idiomas; os textos de menu que citam "tricks" (como `VIEW TRICKS`) continuam traduzidos. No árabe, japonês e chinês a fonte reconstruída deixou de passar do tamanho original no disco (suspeita para botões do controle sumindo nas missões); não foi visto no jogo. Detalhe em [docs/historico-tecnico.md](historico-tecnico.md).

**Novos idiomas (22/12/2026):** alemão, italiano, holandês, português de Portugal e catalão entram na lista do launcher (11 idiomas). Textos gerados com ajuda de IA; validados só offline (`conferir` e `simular`), nunca vistos no jogo. Detalhe em [docs/historico-tecnico.md](#novos-idiomas-alemão-italiano-holandês-português-de-portugal-e-catalão-22122026).

**Mod do CJ (23/12/2026):** a página **MODS** do launcher liga o CJ como 15º skatista, com corpo próprio (modelo fornecido pelo usuário, só local) sobre o esqueleto e os truques do Kid, cartão na roleta, vídeo (com áudio) e música próprios e vozes de queda e manobra; roleta, vídeo e vozes confirmados pelo usuário em jogo. O corpo foi refeito sobre um modelo já em pose em T e ainda não foi visto no jogo. Detalhe em [docs/mod-cj.md](mod-cj.md) e [docs/historico-tecnico.md](#mod-do-cj-tambor-de-fotos-com-15-cartões-22122026).

**Pastas de idiomas em inglês (22/12/2026):** `idiomas/` virou `languages/`, com `texts/`, `fonts/` e `scripts/` (antes `textos/`, `fontes/` e `ferramentas/`); a tabela de `languages/README.md` perdeu a coluna Situação. Só caminhos mudaram, nenhum arquivo foi alterado; validado só por leitura e sintaxe (nada compilado nem rodado). Detalhe em [docs/historico-tecnico.md](historico-tecnico.md).

#### Medição de 23/11/2026 — quarto do Andy

| Métrica em ToyStory_Bedroom | Média de 8 amostras |
| --------------------------- | ------------------: |
| FPS lógico                  | 59,98 (59,82–60,14) |
| VIF1                        |               36,9% |
| VU1                         |               26,2% |
| GIF/GS                      |                9,4% |
| Worker GPU ocupado          |               72,4% |
| Espera de GPU               |               25,5% |

As amostras cobriram os frames 8400–10500. O log confirmou `Loading Scene ToyStory_Bedroom ...... done`, `CAREER_STARTED` e `starting a run`. A comparação controlada com o HUB e as demais fases ainda está pendente.

### Se algo não abrir

Atualize o driver da GPU pelo fabricante. Se faltar uma DLL do Microsoft Visual C++, instale o [Redistributable x64 mais recente](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist).

O launcher grava `analysis\launcher.log`, `analysis\game-session.log` e relatórios de travamento. Em uma instalação, os logs ficam em `%LOCALAPPDATA%\HighSky\DisneySkate\logs`.

Ao relatar um problema, informe a fase, o personagem, a ação e o resultado. **Nunca anexe ISO, WAD, saves ou outros dados originais do jogo.**

### Quer contribuir?

Quem quiser contribuir deve falar antes com o responsável pelo projeto. Toda a parte técnica fica na pasta [`docs/`](): comece por [CONTRIBUINDO.md](CONTRIBUINDO.md) (build, pacote e ferramentas), [progresso-do-projeto.md](progresso-do-projeto.md) (o que já foi feito e o que falta) e [historico-tecnico.md](historico-tecnico.md) (detalhe de cada correção e medição).

**Ferramentas do projeto:** tudo o que o desenvolvimento usa (CMake, 7-Zip, Neversoft Multitool, JDK 25, Ghidra, REA e o checkout do PS2Recomp) fica na pasta `tools\`, e nada é baixado da internet. Em outro PC, instale só Git, PowerShell e o Visual Studio Build Tools, copie a pasta do projeto inteira (com `tools\`) e rode `scripts\Bootstrap-Tools.ps1` para conferir. Para Ghidra/JDK/CMake use sempre `scripts\Ghidra.Common.ps1` (`Initialize-Ghidra`, `Invoke-GhidraHeadless`, `Get-DisneyTool`), sem criar scripts novos para localizá-los.

**Versão para Mac (23/12/2026):** compila e roda num Mac com Apple Silicon; numa sessão automática chegou à fase Andy's Room a ~60 quadros de jogo por segundo. Reduzido em 25/12 o custo do renderizador (em 2x e 3x, metade das linhas internas; teste de GPU fora do jogo, ganho em jogo não medido). Em 28/12 a imagem passou a ir direto da GPU para a janela, como no Windows; teste fora do jogo, falta jogar. Veja [docs/mac.md](mac.md) e o [detalhe](#versão-para-mac-23122026).

## Versão 0.10.0 do launcher (28/12/2026)

- Número da versão em `src/launcher/version.h`, `launcher.rc`, `launcher.manifest`, `installer/DisneySkateLauncher.iss`, `docs/BUILDING.md`, `docs/DISTRIBUTION.md`, `docs/launcher.md` e `installer/LEIA-ME.md`.
- `IDR_RELEASE_NOTES` passa a embutir `docs/releases/0.10.0.md`; o launcher do Mac copia o mesmo arquivo em `scripts/mac/package.sh`.
- **Co-op no pacote:** `Get-DisneyModFileNames` não listava `mods/disneys-extreme-skate-adventure-players-co-op/mod.cfg`; sem ele o mod não ligava na versão instalada. O arquivo passou a ir no instalador e no ZIP. Os arquivos do Dante que o jogo lê (corpo, prancha, `foto.bin`, música, vídeo e 16 vozes) passaram a ser versionados e a ir no pacote, por decisão do responsável, avisado de que o material é de terceiros (Capcom e a música "Devils Never Cry") e fica público. `fonte/` continua fora.
- **Workflow do macOS:** o passo "Host sources that need no game code" falhava desde os PRs anteriores por tentar compilar `platform_bridges.cpp`, `sdk_bridges.cpp` e `boot_diagnostics.cpp`, que incluem `ps2_recompiled_functions.h` (gerado do disco). Os três saíram desse passo.
- **Mac:** a release leva `DisneySkateSetup.pkg` e `DisneySkate.dmg`, gerados num Mac por `scripts/mac/package.sh` a partir da branch. A validação em jogo no Mac é informação do responsável, sem detalhe do que foi conferido.
- **Dante no Mac:** o launcher do Mac só oferecia o CJ e `launch_settings.cpp` não definia `DISNEY_MOD_DANTE_DIR`, então os arquivos iam no pacote sem como ligar o mod. A página MODS (`DisneyLauncher.swift`, `Views.swift`) ganhou o Dante, a lista `mods` do `config.ini` passa a guardar um ou os dois e o jogo recebe a pasta do mod. O código do mod em `disc_overlay.cpp` e `native_audio.cpp` já era comum aos dois sistemas. Pacotes gerados e jogo compilado a partir do código empacotado; o mod não foi visto em jogo no Mac. O co-op continua oferecido só no Windows.
- **Cópia instalada antiga no Mac:** depois de atualizar o app, a página MODS acusava os arquivos do Dante como ausentes. O código e os mods só são copiados para `Application Support` em **Instalar**, e `refresh()` considerava instalado qualquer jogo completo. `package.sh` passa a gravar `source-commit` no app; o launcher grava `.source-commit` na cópia instalada e, se forem diferentes, pede **Atualizar instalação** (mesma ISO, reaproveitando o que já foi gerado). Visto pelo responsável no app antigo; a correção compilou no workflow do macOS. Depois dela o responsável relatou que o Dante funcionou no Mac (28/12/2026), sem detalhar o que foi conferido.

## Integração com o RecompLauncher (29/12/2026)

Base: [guia do desenvolvedor](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md) e
[SDK](https://recomplauncher.com/sdk). Branch `feat/recomplauncher-integration`.

- `recomplauncher.json` na raiz: ISO `SLUS_206.07`, `prepare` (`--prepare --game=<iso>`, `keeps_copy`), `start`
  (`--play`), saves, pastas, ajustes em `{data}/launcher/config.ini` (resolução, janela, widescreen, texturas,
  idioma, mods) e requisitos.
- `src/launcher/main.cpp`: `--prepare` emite `progress`, `wrong-input game` e `Already built`; `--play` usa
  `ds::playWithoutWindow` (`app.cpp`), que compartilha `launchRuntime` com o botão JOGAR. Sem instalação, sai com 20.
- `layout.cpp` e `src/host/main.cpp`: `RECOMPLAUNCHER_DATA` vira a raiz de dados (depois de `DISNEY_DATA_ROOT`).
  O login do RetroAchievements vai para o mesmo lugar.
- `pc_runtime.cpp`: `DISNEY_SAVE_ROOT` lido com `_wgetenv`; o filtro de caminho ASCII saiu do launcher e do runtime,
  então pasta com acento não manda mais o save para `%LOCALAPPDATA%`. Quem usa o ZIP com o repositório ou o pacote
  em caminho com acento passa a ver os saves em `game\mc0`, e não em `%LOCALAPPDATA%`.
- Com `RECOMPLAUNCHER=1` não há busca de atualização. `RECOMPLAUNCHER_MODE=bigpicture` abre em tela cheia. Os
  ícones de botão já seguem o controle em uso.
- Pacote: o ZIP passa a `DisneySkate-<versão>-windows-x64.zip` e leva o `recomplauncher.json`.
- Requisito corrigido no README: o renderizador GPU pede contexto OpenGL 4.6 (`gs_gl.cpp`, `contextHints(6)`);
  o README e a tela de configurações diziam 3.3, e os dois foram corrigidos.
- **Saves de quem já instalou pelo RecompLauncher:** ficavam em `game\mc0` e passam para `recompdata\saves`, sem
  cópia automática (regra do guia). Avisar nas notas da release.
- **O que não foi feito:** login do RetroAchievements dentro do jogo (hoje, com Easy Setup, só desligando-o uma vez
  para abrir o launcher), CHD, pacote Mac, `LICENSE`, releases pelo CI e a decisão sobre os arquivos do CJ e do Dante.
- **Versão 0.10.1 (29/12/2026):** compilação Release em `build\port` e CTest 7/7. Duas falhas eram do ambiente, não do
  código: o `tools\cmake` roda em integridade baixa e o link não sobrescreve arquivos com rótulo médio (`runtime\` e o
  `.exe` da raiz), então o runtime saiu em `build\runtime-out` (`-Ddisney_runtime_output_dir`); e os testes de
  `dist\native-tools` precisam dessa pasta no `PATH` para achar as DLLs de mídia (`0xc0000135` sem ela). O app do Mac
  não mudou: a release leva o `.dmg` e o `.pkg` da 0.10.0.
- **`--prepare` do pacote 0.10.1** (extraído fora do projeto, com `RECOMPLAUNCHER=1` e a ISO): saiu com 0 e instalou
  em `recompdata`; a segunda execução respondeu `progress 1 Already built` em 1,4 s.
- **O que não foi medido:** jogo não aberto e nada testado dentro do RecompLauncher antes da publicação. O
  `recomplauncher.json` foi conferido contra o schema publicado com um validador próprio (não com uma biblioteca de
  JSON Schema).

## RetroAchievements no RecompLauncher (31/12/2026)

- A [página do jogo](https://recomplauncher.com/game/recomp-ps2-pc-disneys-extreme-skate-adventure) citava as
  conquistas só no texto, sem a nota "Works with RetroAchievements (casual)": faltava `"retroachievements": true`
  no `recomplauncher.json` (guia e schema publicados do RecompLauncher). O campo foi acrescentado; o arquivo é o
  mesmo nos pacotes do Windows (`scripts/Empacotar-Instalador.ps1`) e do Mac (`scripts/mac/package.sh`).
- O catálogo lê o arquivo de dentro de cada release, nunca do repositório. Os `.zip` já publicados (0.10.1 do
  Windows e 0.10.2 do Mac) levam o arquivo antigo.
- **Release 0.10.3:** os dois `.zip` publicados foram reempacotados trocando só o `recomplauncher.json` (e a linha dele em
  `package-files.sha256`, no Windows); instaladores anexados sem mudança. A versão em `version.h` e afins foi para
  0.10.3, mas os binários publicados seguem 0.10.1 (Windows) e 0.10.2 (Mac).
- O schema descreve o campo para quem usa a parte de RetroAchievements da biblioteca Recomp Achievements, só em
  modo casual. O port usa o `rcheevos` direto: casual por padrão, com hardcore opcional no launcher.
- **Não medido:** nada compilado; os pacotes reempacotados não foram instalados nem abertos; o selo não foi visto no site. Em 01/01/2027 o responsável relatou que o selo já aparece no site.

## Port para Android, fase 1 (01/01/2027)

Branch `feat/android-port`. Meta da fase: um APK `arm64-v8a` independente, que prepare o jogo a partir da ISO no
próprio aparelho, com renderizador por software.

- **Build:** `cmake/platform/android.cmake` (ligado em `CMakeLists.legacy.txt`). O PS2Recomp já gera o
  `ps2EntryRunner` como biblioteca no Android, com FFmpeg desligado: os vídeos viram quadros vazios.
- **Primeira abertura:** `SetupActivity.java` (único código Java) pede a ISO, e `disc_import.cpp` (porte de
  `DiscData.swift`) grava `original/extracted` e `assets/native/audio` em
  `/sdcard/Android/data/rec.highsky.disneyskate/files`. O APK leva só `languages/`; nenhum arquivo do disco.
- **Jogo:** `NativeActivity` em processo próprio. Saves ficam na pasta interna do app.
- **Controles:** `touch_pad.cpp` desenha analógico, quatro botões, L1/L2/R1/R2, Select e Start, e some quando um
  gamepad é usado. Ligado em `src/host/pc_pad.cpp` e `src/host/pc_runtime.cpp` só sob `__ANDROID__`.
- **Plataforma (`src/platform/android/`):** renderizador por software, `GSSharedPresent` e RetroAchievements inertes,
  `host_process.h` e `mod_paths.h` próprios, escolhidos pelos seletores de `src/platform/`.
- **Código compartilhado:** `src/host/main.cpp` pega o ELF e o diretório de trabalho da pasta do app; a janela usa a
  tela inteira e o `native_handle` da thread do jogo é convertido para `void *` (`src/host/pc_runtime.cpp`).
- **Scripts:** `scripts/android/build.sh` gera `dist/android/DisneySkate.apk` a partir do código já gerado do disco.
  `scripts/android/install.sh` é atalho de desenvolvimento: instala e copia os arquivos já extraídos no computador.
- **Fora da fase 1:** renderizador em Vulkan, vídeos, mods, RetroAchievements e configurações.
- **Validado (Mac, NDK 27.1):** `build.sh` saiu com 0; APK assinado (chave de depuração) e alinhado para páginas de
  16 KB. `tests/android_disc_import_test.cpp`, rodado no Mac sobre a ISO americana, gerou 42 arquivos do disco e
  1285 sons idênticos byte a byte aos do build de desenvolvimento, com os mesmos pontos de repetição.
- **Não medido:** o APK não foi instalado nem aberto. A tela de escolha da ISO, os controles de toque, o gamepad e o
  desempenho nunca rodaram em um Android. Os builds de Windows e macOS não foram refeitos depois das mudanças no
  código compartilhado.

## Port para Android, fase 2: Vulkan, vídeos e mods (01/01/2027)

Fecha os três itens que a fase 1 deixou de fora.

- **Renderizador pela GPU:** `src/platform/android/vulkan/gs_gl_vulkan.cpp` implementa em Vulkan 1.0 a tabela
  `GSGL::Api`, como o Metal faz no Mac; `vk_shader.cpp` compila os mesmos shaders GLSL para SPIR-V (glslang 15.1.0,
  SPIRV-Cross só para reflexão). `gs_hw_backend.cpp` não mudou.
- **Pixel de destino:** `uDest` é um *input attachment* com dependência do subpasso nele mesmo. As imagens ficam em
  `GENERAL`.
- **Sem *dual source blending*** (comum em GPUs Mali): o desenho com fator `SRC1` é feito em duas passadas, cor com o
  fator no alfa e depois alfa/profundidade. Limite: na primeira passada, primitivas sobrepostas do mesmo desenho não se
  escondem pela profundidade.
- **Apresentação:** o quadro é lido de volta para a RAM e exibido pelo GLES do raylib, sem compartilhamento de textura
  (`shared_present.cpp` segue inerte). Escala 1x.
- **Vídeos:** `scripts/android/ffmpeg.sh` compila o FFmpeg 7.1.1 estático, LGPL, só com MPEG-2, como no Mac; o APK leva
  a licença. O link usa `-Wl,-Bsymbolic`.
- **Mods:** o APK leva `mods/` de CJ e Dante (62 arquivos, sem `ferramentas/`). A tela inicial tem as caixas dos dois
  mods, "desenhar sem a placa de vídeo" e "Jogar"; os arquivos são copiados uma vez por instalação e as escolhas vão
  para `android.cfg`, lido por `launch_settings.cpp`. As escolhas valem a partir de um jogo aberto do zero.
- **Teste do renderizador:** `tests/android_vulkan_test.cpp` (`scripts/android/test-renderer.sh`) desenha 13 cenas
  sintéticas no backend de software e no Vulkan e compara, sem abrir o jogo. No emulador:
  - driver SwiftShader, sem *dual source*: 13 de 13;
  - driver do emulador sobre a GPU do Mac (M2), com e sem *dual source*: 10 de 13. Falham as três cenas que leem o
    pixel de destino; como o mesmo código passa no SwiftShader, a causa provável é o driver do emulador, o que não foi
    confirmado.
  - Na cena de COLCLAMP desligado o backend de software não serve de referência; o teste confere o valor esperado.
- **Validado:** `build.sh` saiu com 0; APK de 153 MB, assinado e alinhado para 16 KB, sem símbolos do FFmpeg em aberto.
- **Não medido:** o APK não foi instalado nem aberto. Nenhum celular real (Adreno, Mali) testou o renderizador;
  desempenho, vídeos, mods, tela inicial e controles nunca rodaram. RetroAchievements e as demais configurações do
  launcher continuam de fora. Builds de Windows e macOS não refeitos.

## RecompLauncher no Android (01/01/2027)

Fonte: [ANDROID.md](https://github.com/elripalda/RecompLauncher/blob/main/docs/ANDROID.md) e o [esquema](https://recomplauncher.com/schema/recomplauncher.json) do `recomplauncher.json`.

- O suporte a Android é declarado pelo próprio arquivo `.apk` anexado a uma release do GitHub (não em zip). O APK não leva `recomplauncher.json`, e o esquema não tem `system.android`: **nada foi acrescentado ao manifesto**.
- Opções (resolução, idioma, mods) não têm mecanismo documentado para chegar ao APK; valem os padrões do app e a tela inicial dele.
- A ISO chega pelo seletor de arquivos do Android, em "RecompLauncher"; o app já usa `ACTION_OPEN_DOCUMENT`.
- `scripts/android/build.sh` passa a gerar `dist/android/DisneySkate-<versão>-android-arm64.apk`, com `versionCode` derivado da versão (0.10.3 = 1003) e assinatura por `DISNEY_ANDROID_KEYSTORE`, `DISNEY_ANDROID_KEYSTORE_PASS` e `DISNEY_ANDROID_KEY_ALIAS`; sem elas, usa a chave de debug. `android:debuggable` saiu do manifesto.
- Pendente: criar a chave de release (atualizações só instalam sobre a mesma chave) e publicar o APK; saves na nuvem (opcional) exigem o `RecompSaveDoor.java` do RecompLauncher ou `android_saves` com saves em pasta compartilhada.
- Não validado: o script não foi rodado depois da mudança (só `bash -n`), e nada foi testado no RecompLauncher.

## Testes no celular: controles, ícone e símbolos (01/01/2027)

Primeiro teste em um celular Android (relato do usuário): o app abre, mas os controles de toque eram ruins, sem os ícones certos e sem gestos, e não dava para jogar.

- **Controles** (`src/platform/android/touch_pad.cpp`): botões com os símbolos do PlayStation desenhados em código; L1/L2/R1/R2, SELECT e START em pílulas; o analógico nasce onde o polegar encosta no canto inferior esquerdo e continua enviando também o direcional.
- **Gestos:** fora dos controles, arrastar na horizontal ou vertical envia um passo do direcional a cada 13% da altura da tela (arrastar para a esquerda = direita; para cima = baixo); um toque curto na metade central envia X. Não há detecção de menu, então os gestos também valem durante a fase.
- **Símbolos no jogo:** sem teclado nem controle, `button_icons.cpp` assumia teclado. No Android o padrão agora é PlayStation; um controle físico troca para o estilo dele e tocar a tela volta ao PlayStation (`pc_pad.cpp`). As teclas de sistema do Android não contam como teclado.
- **Ícone:** o PNG de 256 px de `src/launcher/logo.ico` (o do app do Mac), extraído por `src/platform/android/make_icon.py` no build.
- **Validação:** `tests/android_touch_test.cpp` (toques simulados, no Mac) passou nos 9 casos; o desenho foi conferido em uma imagem gerada com o raylib do Mac. Nada disto foi visto no celular.

## Controles por tela, atraso e controle físico (01/01/2027)

Um vídeo do usuário, com o APK anterior, mostra o jogo no celular: menus, escolha de personagem, carregamento e o quarto do Andy. SELECT/START cobriam a barra de ajuda do jogo.

- **Dois modos:** o jogo informa se há menu (`current_menu_anchor`, o mesmo teste da tecla Esc). No menu não há analógico; arrastar em qualquer ponto envia o direcional e tocar envia X; os botões ficam mais fracos. Na fase há analógico e botões, e o toque solto não faz nada.
- **Atraso e toques perdidos:** `touch_events.cpp` envolve o `onInputEvent` do raylib e trata cada evento na chegada, em vez de uma vez por quadro. O ganho esperado é de cerca de um quadro; não foi medido.
- **Analógico:** curso menor (13% da altura) e o centro segue o polegar que passa da borda.
- **Vibração** curta ao apertar um botão (permissão `VIBRATE`).
- **Controle físico:** nome do aparelho lido por JNI (símbolos de PlayStation ou Xbox), L2/R2 analógicos, controles de toque escondidos quando o controle é usado. Continua um jogador e sem vibração do jogo.
- **Voltar do Android:** funciona como Esc (volta no menu, pausa na fase).
- L1/L2/R1/R2, SELECT e START passaram para as barras pretas ao lado da imagem.
- **Pesquisa:** não há layout oficial do Android; seguimos a orientação de [esconder o toque com controle conectado](https://developer.android.com/games/sdk/game-controller/recommended-practices) e o layout usual de jogos de ação.
- **Validação:** `tests/android_touch_test.cpp`, 12 casos no Mac. Nada desta seção foi visto no celular. Não foi conferido se a tela de personagens conta como menu.

## Descoberta e SEO (01/01/2027)

Título e introdução do `README.md` com os termos "PC port", "recomp de PS2" e o serial; seção curta em inglês; `.recomp.json` na raiz no formato de https://recomp.fyi/spec (sem citar ROM ou ISO, exigência do site). Levantamento, ajustes do GitHub e canais em [divulgacao.md](divulgacao.md). Não medido: efeito em buscas, leitura do `.recomp.json` pelo recomp.fyi e o título no RecompLauncher.

## Tela cheia e área segura (01/01/2027)

Fotos do usuário (celular Android, horizontal): a barra de navegação ficava sobre os botões e a imagem presa em 16:9.

- **Barras do sistema:** `GameActivity` (subclasse de `NativeActivity`) as esconde ao abrir e ao recuperar o foco ([modo imersivo](https://developer.android.com/develop/ui/views/layout/immersive)); o tema desenha sob o recorte da câmera ([recortes](https://developer.android.com/develop/ui/views/layout/display-cutout)).
- **Área segura:** recorte, [cantos arredondados](https://developer.android.com/develop/ui/views/layout/insets/rounded-corners) (Android 12+) e 10 dp de folga; em tablets os controles param de crescer em 2,9 polegadas de altura.
- **Proporção:** a tela inicial grava `DISNEY_ASPECT`; a câmera do jogo usa esse formato (4:3 a 2,4), mantendo o campo vertical (`disc_overlay.cpp`, `setScreenFor`). A opção "Preencher a tela toda" vem ligada; menus, HUD e vídeos esticam junto.
- **Controles:** L1/L2 e R1/R2 nas laterais, abaixo do placar; SELECT e START embaixo, ao centro.
- **Validação:** `tests/android_touch_test.cpp` confere 9 formatos de tela (celulares, tablets e dobrável) sem sobreposição e dentro da área segura. Não visto em aparelho: a câmera larga (objetos podem surgir nas bordas), o esticamento e o modo imersivo.

## Desempenho no Android: renderizador Vulkan (01/01/2027)

Relato do usuário: menu e fase muito lentos no celular, áudio normal. **Não há medição**: as causas abaixo saíram da leitura do código. Descartado: otimização do compilador (`-O3` em `build/android/build.ninja`) e VU0/VU1 interpretados (os programas recompilados entram no build).

Correções em `src/platform/android/vulkan/gs_gl_vulkan.cpp`:

- `fenceSync` não envia mais o trabalho à GPU; o envio fica para o `flush` de cada quadro (ou para uma espera que precise dele). Antes, cada paleta lida de um alvo de renderização gerava um envio, e com o limite de 4 envios em voo a CPU parava para esperar a GPU.
- A barreira entre passes não segura mais o trabalho de vértices do passe seguinte (nenhum shader de vértice lê textura).
- Imagens liberadas pela GPU são reaproveitadas (até 192), em vez de criar e alocar memória de novo no meio do jogo; o buffer da cópia de profundidade fica guardado na textura e o das leituras síncronas é um só.
- Criar, apagar ou reescrever por inteiro uma textura não encerra mais o passe aberto quando ela não é alvo de renderização.
- Cache de pipelines do Vulkan gravado em `pipeline.cache`, na pasta de dados do app.
- A memória de leitura usa o cache da CPU também quando o aparelho não a oferece coerente.

**Não verificado:** ganho de FPS, o teste do renderizador (sem aparelho ligado) e o comportamento no celular.

## Desempenho no Android: exceções C++ e relógio (01/01/2027)

Depois das correções do renderizador, o usuário não viu melhora no celular. Perfil com `simpleperf` no emulador (API 36, Apple M2, 6 núcleos), no menu de personagens, **desenho por software** (o renderizador Vulkan cai no emulador, ver abaixo), 15 s, na `GameThread`:

- `__cxa_throw` 23% e `_Unwind_Resume` 19% (inclusivos): as trocas de thread do EE são exceções C++; `dl_iterate_phdr` do linker (31%) percorria todas as bibliotecas do processo a cada quadro de pilha.
- `steady_clock::now` 13%, quase todo de `EeScheduler::processDueDeadlines`.

Correções:

- `src/platform/android/unwind_phdr.cpp` + `-Wl,--wrap=dl_iterate_phdr`: a própria biblioteca é oferecida primeiro à libunwind.
- `processDueDeadlines` (`src/host/pc_scheduler.cpp`, só Android): sem prazo em ciclos vencido, o relógio é lido uma vez a cada 32 chamadas.
- `<profileable android:shell="true">` no manifesto, para o `simpleperf` funcionar sem o app ser `debuggable`.

**Não verificado:** o ganho destas duas correções (não foi medido depois delas) e o jogo com elas no celular. Também no perfil, sem correção: `__emutls_get_address` 8% (TLS emulado com `minSdk` 28).

**Renderizador no emulador:** `SIGSEGV` em `transient()` no primeiro envio de textura de 4 MB, com `-gpu host` e `swiftshader_indirect`; com `host` o próprio emulador abortou depois. No celular o jogo roda; causa não investigada.

**Teste no celular (01/01/2027):** o usuário instalou o APK com estas correções e relatou que "melhorou bastante". Sem FPS medido; modelo do aparelho não informado.

## Licença GPL-3.0 (01/01/2027)

`LICENSE` na raiz com o texto oficial da GPL versão 3, a pedido do responsável (SHA-256 `3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986`). Atualizados o aviso legal do `README.md` e os "Direitos e limites" de `docs/DISTRIBUTION.md`. Texto anterior do README: "Há componentes de terceiros com licenças próprias, incluindo GPL-3.0. A revisão final da proveniência e da licença global ainda está pendente." Não verificado: compatibilidade de cada componente de terceiros com a GPL-3.0 e a proveniência de todo o código.

## Release 0.10.4 (01/01/2027)

Primeira release com Android (`DisneySkate-0.10.4-android-arm64.apk`). Os pacotes de Windows e Mac são os da 0.10.3 com os nomes padronizados em 0.10.4, sem recompilar: por dentro continuam se identificando como 0.10.1 (Windows) e 0.10.2 (Mac). O APK é assinado com a chave de depuração do Mac que o gerou (`~/.android/debug.keystore`); as próximas versões precisam da mesma chave para atualizar por cima.
