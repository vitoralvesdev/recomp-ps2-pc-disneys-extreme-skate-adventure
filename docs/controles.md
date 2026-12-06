# Controles de PC

O teclado permanece ativo com um controle conectado e pertence ao jogador 1.
Cada porta do PS2 recebe um controle do PC por ordem de detecção: a porta 0 usa o
primeiro gamepad conectado e a porta 1 usa o segundo, entre os quatro slots que o
raylib expoe. Os dois funcionam ao mesmo tempo, para as ate duas pessoas do jogo.
Analogicos possuem zona morta de 18%. Mapeamento por posicao de botao, mantendo os
comandos definidos pelo jogo PS2:

| PS2 | Xbox | Teclado |
|---|---|---|
| Direcional | D-pad / analogico esquerdo | WASD / setas |
| Cruz | A | Espaco ou X |
| Quadrado | X | Z |
| Circulo | B | C |
| Triangulo | Y | V |
| L1 / R1 | LB / RB | Q / E |
| L2 / R2 | LT / RT | Shift esquerdo / direito, ou 1 / 3 |
| Start | Menu | Enter |
| Select | View | Tab |
| L3 / R3 | Clique nos analogicos | Ctrl esquerdo / direito |
| Analogico direito | Analogico direito | I J K L |

Escape fecha a janela. A atribuicao de manobras e determinada pelo jogo.

## Dois controles ao mesmo tempo (jogador 1 e jogador 2)

O jogo PS2 consulta o pad por porta, e o port de cada canal vem do proprio
binario: em `FUN_00112770` (SLUS_206.07, `0x112770`) o campo `device+0xe4` e usado
como indice das tabelas por porta (`DAT_0034edc8`, `DAT_0034edd0`, `DAT_0034edd8`,
sempre `+ port*4`) e o valor 0 recebe um tratamento separado. Decompilacao
registrada em `analysis/ghidra-pad2p-decompile.txt`.

O host segue a mesma numeração, por ordem de detecção:

- `src/host/pc_pad.cpp:40` (`hostPadForPort`) - porta 0 pega o primeiro gamepad
  conectado, porta 1 pega o segundo. Um aparelho presente e mudo continua contando
  como ocupado.
- `src/host/pc_pad.cpp:120` - teclado so vale para a porta 0 (`isPlayerOne`). Sem
  isso os dois jogadores andariam com as mesmas teclas.
- `src/host/pc_pad.cpp:247` (`disneySampleOriginalPad`) - aceita as portas 0 e 1 do
  canal que o jogo esta lendo; qualquer outro valor nao e um canal de pad.
- `native/original/input/native_pad_services.cpp:87` (`gamepadForPort`) - mesma
  regra no caminho `scePadRead` emulado, chamada em `:328`.
- Emulacao da libpad: `kPadPortCount = 2` e `scePadGetPortMax` devolve 2, entao o
  jogo tem como abrir a porta 1.

Se sobrar uma porta sem controle, ela devolve o pacote neutro
(botoes `0xff 0xff`, analógicos `128`) em vez de repetir o jogador 1 - o segundo
personagem fica parado ate alguem apertar algo no segundo pad.

## Como o runtime reconhece um controle

O host usa raylib, que no Windows delega ao GLFW. A enumeracao
(`raylib-src/src/external/glfw/src/win32_joystick.c:496-545`) tem dois ramos:

1. **XInput**: quatro slots, lidos de `xinput1_4.dll` (`win32_init.c:119-135`).
   Cada slot ativo ganha o GUID `78696e707574<subtipo>...`
   (`win32_joystick.c:526`), e esse GUID ja tem entrada no banco embutido do
   raylib (`external/glfw/src/mappings.h`, linhas "XInput Gamepad",
   "XInput Wheel", ...). Controle nenhum precisa de arquivo extra nesse ramo.
2. **DirectInput**: o resto (`win32_joystick.c:541`). Dispositivos cujo caminho
   HID contem `IG_` (ja atendidos pelo XInput) sao pulados de proposito
   (`win32_joystick.c:367`, teste em `win32_joystick.c:244`). Os demais recebem o
   GUID no formato SDL `03000000 + VID(LE) + 0000 + PID(LE) + 000000000000`
   (`win32_joystick.c:455`) e so viram gamepad se esse GUID existir no banco de
   mapeamentos. A busca e `strcmp` exato (`input.c:70`) e os indices da linha
   precisam existir no dispositivo: `input.c:85` invalida a linha inteira se um
   botao ou eixo referenciado nao for reportado pelo aparelho.

raylib marca o gamepad como disponivel por `glfwJoystickPresent`
(`raylib-src/src/platforms/rcore_desktop_glfw.c:1178`), mas le botoes e eixos por
`glfwGetGamepadState` (`:1193`). **Sem mapeamento o dispositivo aparece como
"presente e mudo"**: nenhum botao responde. E o sintoma de um controle que o
Windows mostra em `joy.cpl`, o jogo ve como gamepad, e ainda assim nao funciona.

## Controles homologados

| Controle | Conexao / modo | O que foi medido | Estado |
|---|---|---|---|
| Gamepad Xbox 360 por cabo (driver `xusb22`) | USB | XInput slot 0 ativo: `type=1 subtype=1`, mascara de botoes `0xffc0`, nome `Controller (XBOX 360 For Windows)`, colecao `HID\VID_045E&PID_028E&IG_00` com `HidP_GetCaps` = pagina 0x01 / uso 0x05 (GAME PAD), relatorio de entrada de 15 bytes | **homologado** em 06/12/2026 com `scripts/Homologar-Controles.ps1` |
| GameSir Nova Lite | cabo USB-C **ou** dongle 2.4G, LED verde (XInput) | o registro desta maquina tem `USB\VID_3537&PID_1040&MI_00` = "Controlador XBOX 360 para Windows" com `inf=xusb22.inf service=xusb22` e a colecao de jogo `HID\VID_3537&PID_1040&IG_03` ("Controlador de jogo compativel com HID") — mesmo driver e mesmo caminho do Xbox 360. Esta **desconectado agora**, entao o jogo ainda nao foi aberto com ele | **falta abrir o jogo** com o LED verde para virar "homologado"; o caminho do Windows ja esta provado |
| GameSir Nova Lite | conexao atual em 06/12/2026 (aparelho GameSir aceso, fora do modo XInput) | presente como `USB\VID_3537&PID_2106`, uma unica colecao HID de fornecedor (pagina 0xff7a, relatorio de 65 bytes, nome `HID zkm`). Nenhuma colecao de game pad / joystick e nenhum slot XInput livre. O `VID_3537` e da GameSir e o dispositivo ocupa a mesma porta USB do `PID_1040` descrito acima; a associacao ao Nova Lite e inferida dai, nao confirmada por nome | **nao e um gamepad neste modo** — nenhum jogo enxerga isso. Trocar de modo resolve; arquivo de mapeamento nao resolve |
| GameSir Nova Lite | Bluetooth (LED azul do manual) | **nao ha radio Bluetooth nesta maquina** (`Get-PnpDevice -Class Bluetooth` = zero). Somado a isso, o modo Bluetooth expoe "Wireless Controller" (DirectInput) com GUID que nao esta no banco embutido do raylib | **indisponivel nesta maquina** e, mesmo com radio, exigiria linha em `gamecontrollerdb.txt` |

A regra que vale para qualquer controle de PC: **se ele expoe um slot XInput,
funciona sem nada extra; se so expoe DirectInput, precisa de uma linha de
mapeamento**. Switch Pro, DualSense e a maioria dos pads genericos USB caem na
segunda regra.

## GameSir Nova Lite

O manual oficial (`gamesir.com/support/manuals/gamesir-nova-lite`) define o LED do
Home como indicador do modo: **verde = XInput**, amarelo = Android, vermelho =
Switch, azul = Bluetooth PC. Tambem registra que "XInput Mode ... is the most
compatible mode for PC wired or dongle connections" e que, pela restricao da
própria Microsoft, **XInput nao esta disponivel via Bluetooth**; em Bluetooth o
Windows expoe o aparelho como "Wireless Controller" (DirectInput).

Para usar no jogo:

1. **Cabo USB-C** no PC. Indicador verde = XInput. Nenhum pareamento extra.
2. **Dongle 2.4G**: com o controle desligado, aperte **X + Home** ate piscar verde
   rapido; verde fixo = conectado. Para repara forcing, segure **Screenshot + Home**
   por 3 s.
3. Se o LED estiver em outra cor, segure **View + Menu** para ciclar
   XInput / Switch / DS4 ate ficar verde (FAQ oficial,
   `gamesir.com/pages/faq-questions-about-nova-lite`).

### O que a medicao de 06/12/2026 mostrou nesta maquina

O `scripts/Homologar-Controles.ps1` (bloco de colecoes HID + registro do Windows)
mede o estado real, sem depender do jogo:

- **Conexao de agora:** `USB\VID_3537&PID_2106`, com uma unica colecao HID de
  fornecedor (pagina `0xff7a`, relatorio de entrada de 65 bytes, nome `HID zkm`).
  `GetRawInputDeviceList` nao lista nenhuma colecao game pad/joystick para a
  GameSir, e os slots XInput 1-3 estao vazios. **Neste modo o Windows nao tem um
  controle de jogo para oferecer** — por isso o jogo esta mudo, e nenhum
  `gamecontrollerdb.txt` muda isso. A leitura acima e do aparelho GameSir presente
  na porta; o nome amigavel no Windows e generico ("Dispositivo de Entrada USB"),
  entao a associacao ao Nova Lite vem do VID 0x3537 e do fato de o `PID_1040` ter
  estado na mesma porta (`5&153678D8&0&3`).
- **Modo XInput ja visto aqui:** `USB\VID_3537&PID_1040&MI_00` esta no registro
  como **"Controlador XBOX 360 para Windows"**, `inf=xusb22.inf`,
  `service=xusb22`, com a colecao `HID\VID_3537&PID_1040&IG_03` "Controlador de
  jogo compativel com HID". E exatamente o caminho do Xbox 360: quando o Nova
  Lite assume o LED verde, o Windows o trata como controle Xbox e o raylib o le
  pelo ramo XInput, sem arquivo de mapeamento.
- **Radio Bluetooth:** nenhum (`Get-PnpDevice -Class Bluetooth` = zero aparelhos
  presentes). O modo azul do manual nao tem como funcionar neste PC.

Falta, para fechar a homologacao: conectar no verde (o Xbox 360 pode continuar
ligado, ele fica na porta 0 e o Nova Lite na porta 1), rodar o script com
`-Observar 12` e abrir o jogo.

Software do fabricante: a GameSir lista **GameSir App (celular)** como o
aplicativo compativel com este modelo; **GameSir Connect** e **GameSir Nexus**
nao incluem o Nova Lite na lista de dispositivos suportados
(`gamesir.com/support/downloads`). O app serve para firmware, remapeamento,
curva e calibracao, e nao ha driver oficial para Windows porque o modo XInput usa
o driver `xusb22` do proprio sistema. Sem app, o manual traz a calibracao por
hardware (girar os dois analogicos e segurar os gatilhos, sair com A).

Bluetooth no jogo so passa a funcionar com mapeamento explicito. A base
comunitaria SDL_GameControllerDB tem duas linhas "GameSir Nova Lite"
(VID 0x3537, PID 0x1041), mas ambas marcadas `platform:Mac OS X`, ou seja, com
indices de botao/eixo do macOS e com o campo versao preenchido no GUID. Sob GLFW
no Windows o GUID precisa da cauda zerada e dos indices que o proprio
aparelho reporta em modo DInput, entao a linha deve ser escrita a partir da
medida local, nao copiada do banco Mac.

## Como homologar um controle novo

1. **Conecte o controle novo junto com o que ja funciona.** Cada porta do PS2 pega
   um gamepad por ordem (`src/host/pc_pad.cpp:40`), entao o Xbox 360 fica na porta 0
   e o novo na porta 1. Para provar que os dois sao lidos ao mesmo tempo, o script
   abaixo mostra quantos slots XInput estao ocupados.
2. Ligue o controle no modo desejado e rode
   `powershell -ExecutionPolicy Bypass -File scripts\Homologar-Controles.ps1 -Observar 12`.
   O script nao compila nada e nao escreve em disco.
   - "slot N : PRESENTE" no bloco XInput = o jogo vai funcionar como com o Xbox.
   - "COLECAO DE FORNECEDOR (pagina 0xff..)" e nenhuma colecao game pad/joystick =
     o Windows nao ve um controle: o modo do aparelho esta errado.
   - "So colecao HID (game pad), sem slot XInput" = modo certo, linha de mapeamento
     ausente.
   - A pagina/uso vem de `HidP_GetCaps` (código de sucesso `0x110000`, `Usage` no
     offset 0 e `UsagePage` no offset 2). GUID game pad = pagina 0x01 / uso 0x05.
   - O script imprime os GUIDs que o GLFW calcula, para a linha de mapeamento, o
     registro do Windows com os modos que ja passaram pela maquina (com o `.inf`
     atrelado) e se existe radio Bluetooth.
3. `joy.cpl` (Painel de Controle > Dispositivos de Jogo) mostra quantos botoes e
   eixos o modo atual expoe. Um DirectInput que reporta 0 eixos nao e um gamepad.
4. Se faltar mapeamento, crie `gamecontrollerdb.txt` na **raiz do projeto** (ou da
   instalacao) com uma linha no formato SDL. O runtime le o arquivo uma vez no
   inicio, em `src/host/main.cpp:326`, a partir do caminho do ELF
   (`original/extracted/SLUS_206.07` sobe tres niveis ate a raiz), e imprime
   `[input] custom mappings loaded: N` - **N e o retorno de
   `glfwUpdateGamepadMappings`, um booleano de sucesso, nao a quantidade de
   controles mapeados**.
5. Abra o jogo: `[input] controller N: <nome>` confirma qual slot foi registrado
   (`src/host/main.cpp:333-335` imprime um linha por gamepad, entao duas linhas = os
   dois controles chegaram ao raylib). Para ver os bits chegarem ao jogo, use
   `DISNEY_AOT_TRACE_PAD=1`: a linha e `[native-game-input] channel= device= port=
   buttons=` e `port=1` e a prova de que o jogo abriu o canal do segundo jogador.
   Se um canal aparecer com `port` maior que 1, o jogo imprime
   `[native-game-input-skip]` (no maximo 8 vezes). Para saber se
   o proprio Windows entregou o evento, `DISNEY_HANG_DIAGNOSTICS=1`
   (`[hang-host-pad-event] pads=N buttons=`, `src/host/pc_pad.cpp:104` - a linha
   conta quantos gamepads o Windows entregou, entao ela distingue "segundo controle
   mudo" de "segundo controle ausente").
6. Teste em jogo cada acao da tabela acima e registre o resultado nesta pagina.

## Limites conhecidos hoje

- **Ordem dos controles importa**: a porta 0 pega o primeiro gamepad que o raylib
  enumera, a porta 1 o segundo (`src/host/pc_pad.cpp:40`). Um aparelho presente e
  mudo (sem mapeamento) ocupa a porta 0 e empurra o controle bom para a porta 1 - o
  jogador 1 entao nao anda. Medido em 06/12/2026: o Xbox 360 esta no slot XInput 0.
  Isso ainda nao foi testado com dois controles fisicos ligados ao mesmo tempo; a
  logica esta coberta por `tests/pc_pad_test.cpp`, o jogo continua provado so com um.
- **Teclado = jogador 1** (`src/host/pc_pad.cpp:120`): o segundo jogador so existe
  com um segundo controle fisico.
- O prototipo nativo separado (`native/native_input.h:32`, alvo `DisneyNativeTest`)
  le um unico gamepad e continua monopersonagem - nao e o caminho do jogo recompilado.
- Zona morta fixa de 18% nos analogicos (`src/host/pc_pad.cpp:168-171`), sem
  ajuste por dispositivo.
- Os testes automatizados de `scripts/Testar-Controles.cmd` usam entrada simulada
  (`tests/pc_pad_test.cpp` stub a `IsGamepadAvailable`): eles provam a logica de
  porta, zona morta e retorno ao teclado, e **nao** provam nenhum hardware real.

Teste automatizado: scripts/Testar-Controles.cmd.
Verifica teclado e controle simultaneos, descoberta de slot, os dois controles ao
mesmo tempo em portas diferentes, zona morta, limites analogicos e retorno ao
teclado apos desconexao, usando entrada simulada.
