# Mod `players-co-op`

Estado em 28/12/2026: disputa de pontos para **2 jogadores** primeira versão jogada em 28/12/2026; os ajustes pedidos depois do teste estão compilados (`ctest` 7/7), **ainda não vistos em jogo**.

## Como funciona

Ligar: aba Mods do launcher do Windows (id `players-co-op` em `DISNEY_MODS_ATIVOS`). A pasta
`mods/disneys-extreme-skate-adventure-players-co-op` precisa ter o `mod.cfg`; o launcher passa o caminho em
`DISNEY_MOD_COOP_DIR`. O launcher do macOS ainda não tem a opção.

1. Menu principal → **Multiplayer** (o "2 jogadores" do jogo, renomeado com o mod ligado).
2. Escolher a fase e os skatistas (fluxo original do jogo).
3. No menu **MULTIPLAYER**, o item **CO-OP** abre as opções da partida em "Score Challenge": a meta é escolhida em
   **TARGET SCORE** (começa em 50.000, do `mod.cfg`) e **READY** começa. **START GAME** continua sendo o modo original.

Os personagens de mod (CJ, Dante) ficam liberados na escolha em tela dividida. Na versão anterior ficavam travados: ali o
jogo só libera os skatistas criados e os quatro do mundo da fase (`create_select_skater_menu`). A correção
(`detail::unlockModSkatersInSplitScreen`) vale sempre que o mod do personagem está ligado, com ou sem o `players-co-op`.

## Implementação

Tudo em `src/host/disc_overlay.cpp`, alterando os scripts em memória:

- `detail::renameCoopMainMenu` — item do menu principal (`SkateShop_scripts.qb`);
- `detail::addCoopMenuOption` — em `scripts\gamemenu.qb`: título, item `CO-OP` antes de `START GAME` e o script
  `coop_start_score`, que põe nas preferências de tela dividida `game_type = scorechallenge` (e a meta inicial, se o tipo
  era outro) e abre `create_network_game_options_menu`, o menu de opções do próprio jogo.

O resto é o modo "Score Challenge" do jogo, lido nos scripts: placar durante a partida, fim quando alguém alcança a meta
(`scorechallenge.qb`), classificação e volta ao menu (`close_rankings`).

## A conferir no jogo

- se CJ e Dante carregam na fase como jogador 1 e como jogador 2;
- se o menu de opções abre pelo **CO-OP** e a meta escolhida vale na partida;
- se a classificação deixa claro quem venceu e quem perdeu (pode faltar uma mensagem própria).

## Quatro jogadores (adiado em 28/12/2026)

A pedido, o mod ficou em 2 jogadores e o código de 4 foi removido. O que foi descoberto, para quando voltar:

- o motor tem o modo de tela `split_quarters` (4 viewports, `FUN_001a5378`), que os menus lidos não oferecem;
- os jogadores são criados por `initial_players` (`JoinServer`, `0x237848`), e a memória de cada skatista por
  `InitSkaterHeaps`, pelo `max_players` de `mode_skateshop` (deixá-lo em 2 travou o primeiro teste);
- o gerenciador de pads tem só 2 dispositivos (`FUN_001123a8`); controles 3 e 4 exigem código nativo;
- `goal_scorechallenge_activate` só coloca os skatistas 0 e 1 na disputa.
