# Disney's Extreme Skate Adventure — versão para Windows

<p align="center">
  <img src="docs/mosaico-fases.png" alt="Mosaico de 16 capturas de tela do jogo rodando no Windows: Mundo do Zurg, selva do Rei Leão e uma cidade com a Mallie Ann" width="100%">
</p>

<p align="center"><em>Capturas reais do port rodando no Windows, em três fases diferentes (sessão de 12/12/2026).</em></p>

> **Estado: em desenvolvimento — atualizado em 12/12/2026.**
> O jogo já está 100% jogável no PC e é compatível com o sistema de conquistas (RetroAchievements). Ainda não consegui terminar o jogo do início ao fim no port, e o projeto continua em desenvolvimento: o desempenho em algumas fases pesadas ainda está sendo melhorado.

## Jogue com o CJ

<p align="center">
  <img src="docs/mod-cj-gameplay.png" alt="Três capturas de tela do port com o CJ (Carl Johnson) andando de skate no quarto do Andy: um Japan Air, um kickflip e um grind" width="100%">
</p>

<p align="center"><em>O CJ jogável no port, no quarto do Andy (captura real de 23/12/2026).</em></p>

O launcher tem a página **MODS**, onde o **CJ (Carl Johnson)** liga como 15º skatista na seleção de personagem, com corpo próprio, vídeo, música e vozes. Os arquivos do mod (modelo, vídeo, vozes e música) ficam em `mods/disneys-extreme-skate-adventure-cj-skater` (ver [docs/mod-cj.md](docs/mod-cj.md)); o modelo e as falas vêm do GTA San Andreas, da Rockstar.



- **Moedas com o CJ:** pegar uma moeda mostrava "Default panel message" (problema só do mod, não da tradução); corrigido. Validado offline nos scripts gerados, falta confirmar em jogo.
- **Falas do CJ:** nas manobras ele falava 10 vezes mais que os outros (50% em vez dos 5% do jogo); corrigido. Validado offline, falta confirmar em jogo.
- **Mais falas de queda, sem atropelo:** o CJ não repete a última nem fala por cima de si mesmo. Das 16 falas de queda, 10 vieram mudas e agora são ignoradas; falta recortá-las e confirmar em jogo.
- **Vídeo do CJ sem barras pretas:** o filme da seleção agora preenche o telão como os dos outros skatistas; falta ver em jogo.
- **Pernas do CJ:** estavam arqueadas no modelo; agora são retas. Validado offline por imagem do modelo, falta ver em jogo.
- **Save com o CJ ou o Dante e mod desligado:** o jogo carregava sem personagem; agora carrega com o corpo do Kid, e religar o mod traz o personagem de volta. Teste offline; falta confirmar em jogo.

## Jogue com o Dante

Também dá para jogar com o **Dante (Devil May Cry)**: ele liga na página **MODS** como mais um skatista, sozinho ou junto com o CJ, sobre o esqueleto, as animações e os truques do Kid. O modelo, o áudio e o vídeo são fornecidos por você e não vão no repositório nem no instalador (ver [docs/mod-dante.md](docs/mod-dante.md)). Ele já aparece na seleção de personagem; a partida com ele ainda não foi conferida. Ele tem 16 falas próprias de queda e manobra, conferidas só por transcrição. O teto de falas por lista foi removido (CJ e Dante entram com todas), compilado e conferido no teste offline, não em jogo; as falas de queda mudas do CJ foram recortadas de novo (`cj_bail06`..`18`), ainda não ouvidas em jogo. A música e o vídeo da seleção também podem ser os seus, ainda não vistos em jogo.

## Co-op para 2 jogadores (em construção)

- **Mod `players-co-op`:** menu Multiplayer com disputa CO-OP por meta de pontos regulável; CJ e Dante liberados na tela dividida e com pranchas próprias (não vistas em jogo). Primeira versão jogada; os ajustes estão compilados, ainda não vistos em jogo ([detalhes](docs/mod-players-co-op.md)).
- Menus, opções e mensagens do multiplayer traduzidos nos 11 idiomas; validado offline, ainda não em jogo.

## Mods em emulador de PS2 (em construção)

- **Instalador de ISO:** grava os mods CJ e/ou Dante numa cópia da sua própria ISO; compilado e conferido offline, ainda não testado em emulador ([viabilidade e uso](docs/mod-iso-ps2.md)).

## O que é este projeto?

É um projeto não oficial para transformar o código de **Disney's Extreme Skate Adventure**, de PlayStation 2, em um programa para **Windows x64**. Não é um emulador como o PCSX2.

Para jogar, é preciso ter a **ISO** do jogo na versão de PlayStation 2 (atualmente testada e validada apenas na versão americana): o projeto não traz nenhum arquivo do jogo e roda a partir da sua própria cópia.

## Como jogar (passo a passo)

1. Abra a página [Releases](https://github.com/vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure/releases) e baixe o instalador da versão mais recente (`DisneySkateSetup-….exe`).
2. Execute o instalador. O Windows pode mostrar um aviso do SmartScreen, porque o instalador não é assinado: clique em **Mais informações** e depois em **Executar assim mesmo**.
3. Abra **Disney's Extreme Skate Adventure** pelo atalho ou pela pasta onde instalou.
4. Escolha a sua **ISO** e clique em **Instalar jogo**. Isso usa cerca de **2,3 GB** de espaço e leva alguns minutos. A ISO fica no seu computador e não é enviada para a internet.
5. Quando terminar, clique em **JOGAR**.

Prefere sem instalar? Na página de Releases também há um ZIP portátil: extraia a pasta inteira e abra o launcher de dentro dela.

No launcher você escolhe o idioma, a janela ou tela cheia, o modo 16:9 e liga as conquistas. Seus saves ficam guardados mesmo se você desinstalar o jogo pelo launcher. A opção "Tela cheia" agora é uma janela sem borda, para o print de tela funcionar (ainda não conferido no jogo).

## Controles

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
analógicos têm zona morta radial de 18%, com a resposta começando do zero logo depois dela. As posições de botão estão em [`docs/controles.md`](docs/controles.md).

**Ícones dos botões (28/12/2026):** o jogo mostra teclas, botões de Xbox ou de PlayStation conforme o último aparelho usado. Teclas vistas em jogo no Mac; controles ainda não. [Detalhe](docs/historico-tecnico.md#ícones-dos-botões-conforme-o-aparelho-28122026).

**Esc (28/12/2026):** não fecha mais o jogo; volta nos menus e é o Start durante o jogo. Conferido em jogo no Mac. [Detalhe](docs/historico-tecnico.md#esc-voltar-no-menu-start-no-jogo-28122026).

### Controles que funcionam

| Controle                                                                         | Como ligar                                        |
| -------------------------------------------------------------------------------- | ------------------------------------------------- |
| **Xbox 360** e **GameSir Nova Lite** (ainda testando outras marcas de controles) | Cabo USB (ou dongle 2,4 GHz, com a luz **verde**) |
| **Teclado**                                                                      | Nada a fazer                                      |

Se o seu controle tiver mais de um modo, escolha o **XInput** (no Nova Lite, a luz verde).

## Requisitos

- Windows x64.
- GPU e driver compatíveis com **OpenGL 3.3**.
- Cerca de **2,3 GB livres** para os dados extraídos.
- As DLLs necessárias do Microsoft Visual C++ acompanham o runtime; o launcher usa CRT estática.

Os requisitos mínimos de processador e memória ainda não foram medidos em diferentes computadores.

## Desempenho

O jogo roda liso nas fases leves, como o quarto do Andy. Nas fases pesadas, como o Mundo do Zurg e as que têm muitos objetos em movimento, ainda há quedas de FPS: é nisso que o projeto está trabalhando agora. Os números abaixo são o que já foi medido; o que não foi medido está dito.

### Evolução de FPS registrada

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

### Medição de 12/12/2026 — Mundo do Zurg

| O que foi medido                                | Resultado                                  |
| ----------------------------------------------- | -----------------------------------------: |
| FPS de lógica e de desenho                      | 45–52                                      |
| Processador, thread principal do jogo           | 98% (o limite)                             |
| Thread do 3D do VU1 (microprocessador gráfico)  | ~78% ocupada; o jogo quase não espera por ela |
| Thread de vídeo                                 | 53–58% ocupada                             |
| Espera pela GPU                                 | 4%                                         |

Conclusão: a thread principal do jogo é a que chega ao limite; o VU1 e a GPU não são o gargalo. Detalhes e ressalvas em [docs/historico-tecnico.md](docs/historico-tecnico.md#medição-no-mundo-do-zurg-e-o-que-ela-mudou-12122026).

**Correção (12/12/2026):** essa tabela foi medida com diagnóstico ligado, que infla a thread principal. Na sessão sem diagnóstico, a thread de OpenGL ficou **94–99% ocupada** nas cenas pesadas e a fila de desenho encheu 72 mil vezes: o limite está nessa thread (CPU), não na placa de vídeo. O filtro de estado do OpenGL desta versão ataca isso, sem ganho medido ainda; a linha `[frame-pacing]` no log (a cada 10 s) só existe com `DISNEY_FRAME_PACING` definido: o jogo aberto pelo launcher não liga nenhum contador de diagnóstico. Detalhes no [histórico técnico](docs/historico-tecnico.md).

**Menos custo por desenho na thread de OpenGL (22/12/2026):** mais primitivas passam a ser agrupadas no mesmo desenho, os vértices vão para um buffer circular em vez de um novo buffer por desenho e os filtros de textura só são reenviados quando mudam, o `TEXFLUSH` deixou de fechar o desenho, a verificação de texturas ficou mais rápida e o filtro de estado do GL passou a pular também as ligações repetidas (framebuffer, VAO, buffer, textura, programa). Compilado e com os 5 testes do `ctest` passando; sem sessão de jogo e sem ganho de FPS medido. Detalhes no [histórico técnico](docs/historico-tecnico.md#menos-custo-por-desenho-na-thread-de-opengl-22122026).

**Opção 4K/60 (23/12/2026):** qualidade `4K/60` em Configurações → Vídeo (6x, 60 FPS, 16:9). A imagem saiu certa em jogo, mas pesada demais; em 27/12 a imagem passou a ir direto para a janela: no menu foi de ~27 para ~34 FPS em 4K. Ainda não chega a 60. Depois, o filtro de textura em 4K ficou mais leve (falta jogar). [Detalhe](docs/historico-tecnico.md#opção-4k60-no-launcher-23122026).
- **4K mais leve (27/12/2026):** o preset agora renderiza no máximo o que o monitor mostra (até 5x numa tela 4K, 3x em 1080p), mantendo a nitidez das letras. Medido em jogo: 40–56 FPS nas fases pesadas, ainda sem 60 constantes.
- **Menos trabalho por passo do jogo (27/12/2026):** o controle de threads deixou de repetir buscas e alocações. Compilado; sem medição isolada de FPS.
- **Medição do VU1 (27/12/2026):** com o relatório de desempenho ligado, o jogo guarda amostras para otimizar o gargalo das fases pesadas. Ainda não está no executável compilado.
- **Coleta das 25 moedas traduzida (27/12/2026):** o nome do item e a frase "1 de 25…" saem no idioma escolhido, para todos os personagens. Conferido em jogo.
- **Letras e menu em 4K (27/12/2026):** o contorno das letras e ícones agora é traçado em curvas, em todos os idiomas. Compilado e simulado fora do jogo; falta conferir jogando.

O cursor do mouse some depois de 3 s parado e volta ao mexer o mouse.

**Idiomas (12/12/2026):** nomes de manobra, nomes de fase e os atributos `Ollie`, `Speed`, `Spin`, `Trick` e `Balance` ficam em inglês em todos os idiomas; os textos de menu que citam "tricks" (como `VIEW TRICKS`) continuam traduzidos. No árabe, japonês e chinês a fonte reconstruída deixou de passar do tamanho original no disco (suspeita para botões do controle sumindo nas missões); não foi visto no jogo. Detalhe em [docs/historico-tecnico.md](docs/historico-tecnico.md).

**Novos idiomas (22/12/2026):** alemão, italiano, holandês, português de Portugal e catalão entram na lista do launcher (11 idiomas). Textos gerados com ajuda de IA; validados só offline (`conferir` e `simular`), nunca vistos no jogo. Detalhe em [docs/historico-tecnico.md](docs/historico-tecnico.md#novos-idiomas-alemão-italiano-holandês-português-de-portugal-e-catalão-22122026).

**Mod do CJ (23/12/2026):** a página **MODS** do launcher liga o CJ como 15º skatista, com corpo próprio (modelo fornecido pelo usuário, só local) sobre o esqueleto e os truques do Kid, cartão na roleta, vídeo (com áudio) e música próprios e vozes de queda e manobra; roleta, vídeo e vozes confirmados pelo usuário em jogo. O corpo foi refeito sobre um modelo já em pose em T e ainda não foi visto no jogo. Detalhe em [docs/mod-cj.md](docs/mod-cj.md) e [docs/historico-tecnico.md](docs/historico-tecnico.md#mod-do-cj-tambor-de-fotos-com-15-cartões-22122026).

**Pastas de idiomas em inglês (22/12/2026):** `idiomas/` virou `languages/`, com `texts/`, `fonts/` e `scripts/` (antes `textos/`, `fontes/` e `ferramentas/`); a tabela de `languages/README.md` perdeu a coluna Situação. Só caminhos mudaram, nenhum arquivo foi alterado; validado só por leitura e sintaxe (nada compilado nem rodado). Detalhe em [docs/historico-tecnico.md](docs/historico-tecnico.md).

### Medição de 23/11/2026 — quarto do Andy

| Métrica em ToyStory_Bedroom | Média de 8 amostras |
| --------------------------- | ------------------: |
| FPS lógico                  | 59,98 (59,82–60,14) |
| VIF1                        |               36,9% |
| VU1                         |               26,2% |
| GIF/GS                      |                9,4% |
| Worker GPU ocupado          |               72,4% |
| Espera de GPU               |               25,5% |

As amostras cobriram os frames 8400–10500. O log confirmou `Loading Scene ToyStory_Bedroom ...... done`, `CAREER_STARTED` e `starting a run`. A comparação controlada com o HUB e as demais fases ainda está pendente.

## Se algo não abrir

Atualize o driver da GPU pelo fabricante. Se faltar uma DLL do Microsoft Visual C++, instale o [Redistributable x64 mais recente](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist).

O launcher grava `analysis\launcher.log`, `analysis\game-session.log` e relatórios de travamento. Em uma instalação, os logs ficam em `%LOCALAPPDATA%\HighSky\DisneySkate\logs`.

Ao relatar um problema, informe a fase, o personagem, a ação e o resultado. **Nunca anexe ISO, WAD, saves ou outros dados originais do jogo.**

## Quer contribuir?

Quem quiser contribuir deve falar antes com o responsável pelo projeto. Toda a parte técnica fica na pasta [`docs/`](docs/): comece por [CONTRIBUINDO.md](docs/CONTRIBUINDO.md) (build, pacote e ferramentas), [progresso-do-projeto.md](docs/progresso-do-projeto.md) (o que já foi feito e o que falta) e [historico-tecnico.md](docs/historico-tecnico.md) (detalhe de cada correção e medição).

**Ferramentas do projeto:** tudo o que o desenvolvimento usa (CMake, 7-Zip, Neversoft Multitool, JDK 25, Ghidra, REA e o checkout do PS2Recomp) fica na pasta `tools\`, e nada é baixado da internet. Em outro PC, instale só Git, PowerShell e o Visual Studio Build Tools, copie a pasta do projeto inteira (com `tools\`) e rode `scripts\Bootstrap-Tools.ps1` para conferir. Para Ghidra/JDK/CMake use sempre `scripts\Ghidra.Common.ps1` (`Initialize-Ghidra`, `Invoke-GhidraHeadless`, `Get-DisneyTool`), sem criar scripts novos para localizá-los.

**Versão para Mac (23/12/2026):** compila e roda num Mac com Apple Silicon; numa sessão automática chegou à fase Andy's Room a ~60 quadros de jogo por segundo. Reduzido em 25/12 o custo do renderizador (em 2x e 3x, metade das linhas internas; teste de GPU fora do jogo, ganho em jogo não medido). Em 28/12 a imagem passou a ir direto da GPU para a janela, como no Windows; teste fora do jogo, falta jogar. Veja [docs/mac.md](docs/mac.md) e o [detalhe](docs/historico-tecnico.md#versão-para-mac-23122026).

## Aviso legal

O jogo, seus personagens, marcas e a capa pertencem aos respectivos detentores de direitos. Este é um projeto não oficial, sem vínculo com eles. Não são distribuídos ISO, dados originais, saves ou binários prontos neste repositório.

O projeto contém componentes de terceiros com suas próprias licenças, incluindo GPL-3.0. A revisão final da proveniência e da licença global ainda está pendente.
