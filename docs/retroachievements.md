# RetroAchievements

O runtime do port fala com a [RetroAchievements](https://retroachievements.org/game/20532) pela biblioteca oficial
[rcheevos](https://github.com/RetroAchievements/rcheevos) (`rc_client`, tag `v12.5.0`, licença MIT). As conquistas
são as mesmas do jogo de PlayStation 2: o runtime entrega à biblioteca a memória do EE e a biblioteca avalia as
condições do conjunto publicado no site.

> **Estado:** login real funcionando e primeira conquista desbloqueada em jogo em 10/12/2026 (relato). O hash do jogo
> foi conferido no servidor (jogo 20532). O som de conquista também foi confirmado em jogo (relato). Veja "Pendências".

## Como ligar

As conquistas são **opcionais**. Sem conta conectada o jogo funciona normalmente, mas nenhuma conquista é
registrada. Para ligar:

1. Crie uma conta gratuita no site da [RetroAchievements](https://retroachievements.org/), se ainda não tiver.
2. Na página **Jogar** do launcher, clique em **Entrar / criar conta** no quadro **Conquistas**, logo abaixo da
   capa (em janelas baixas ele aparece na coluna da esquerda, abaixo da lista do pacote).
3. Informe usuário e senha e clique em **Entrar**. O launcher manda os dois ao servidor da RetroAchievements, recebe um
   **token** e grava só o usuário e o token. A senha não fica no computador.
4. Clique em **Jogar**. O jogo entra sozinho com essa conta e avisa na tela a cada conquista.

No mesmo quadro, **Gerenciar conta** mostra a conta conectada, liga ou desliga o **modo hardcore**, abre a página das
conquistas do jogo no site e tem **Sair da conta**. Se o servidor recusar o token (sessão expirada), o jogo avisa na
tela, o token é apagado e o launcher volta a pedir o login.

O launcher grava a conta em `%LOCALAPPDATA%\HighSky\DisneysExtremeSkateAdventure\retroachievements.ini` e passa esse
caminho ao jogo pela variável `DISNEY_RA_CONFIG`. O arquivo não precisa ser editado à mão:

| Chave      | Quem grava | Efeito |
| ---------- | ---------- | ------ |
| `enabled`  | launcher   | `0` desliga a integração sem desconectar a conta. |
| `username` | launcher   | Usuário da RetroAchievements devolvido pelo servidor. |
| `token`    | launcher   | Token da conta. Vazio significa desconectado; o runtime o apaga se o servidor recusar. |
| `hardcore` | launcher   | `1` liga o modo hardcore. Vale a partir da próxima vez que o jogo abrir. |
| `hash`     | à mão      | Sobrepõe o hash calculado do jogo (só para diagnóstico). |

## O que aparece na tela

Cartões no canto superior direito, por alguns segundos: login, jogo identificado (conquistas e pontos já
desbloqueados), conquista desbloqueada, placares iniciados/cancelados/enviados, jogo concluído/dominado, perda e volta
da conexão. As mesmas linhas saem no log do runtime com o prefixo `[cheevos]`. Senha e token nunca vão para o log.

A **conquista desbloqueada** toca um som curto junto com o cartão, e o **jogo concluído/dominado** toca uma fanfarra um
pouco mais longa. Os outros avisos são silenciosos.

## Como funciona

- **Identificação do jogo:** hash de PS2 do rcheevos — MD5 do nome do executável de boot como aparece no `BOOT2` do
  `SYSTEM.CNF` (sem `cdrom0:\` e sem `;1`, isto é, `SLUS_206.07`) seguido do conteúdo inteiro do executável. O
  launcher já exige o `SLUS_206.07` NTSC-U com SHA-256 conferido, então o hash é o mesmo em toda instalação.
- **Memória:** o mapa de PS2 do rcheevos — RDRAM de 32 MB em `0x00000000` e scratchpad de 16 KB em `0x02000000`.
- **Quando avalia:** uma vez por vblank, na thread executora do EE (`EeScheduler::processEvent`, evento
  `VBlankStart`), com o código do jogo parado. Quando o jogo não gera vblanks (carregamento), a thread de
  apresentação chama `rc_client_idle` a cada meio segundo para manter pings e reenvio de desbloqueios.
- **Rede:** WinHTTP numa thread própria, com fila; o jogo nunca espera pela rede.

- **Login:** o launcher chama `dorequest.php` com `r=login2` (o mesmo pedido do rcheevos) por HTTPS, em POST; o
  runtime só faz login com o token.

Arquivos: `src/host/retroachievements.{h,cpp}` (cliente, HTTP, hash, leitura da conta),
`src/host/retroachievements_overlay.cpp` (cartões em raylib), o bloco "RetroAchievements" de
`CMakeLists.legacy.txt` (rcheevos via `FetchContent`, ou `-DDISNEY_RCHEEVOS_DIR=<cópia local>` para build offline),
`src/launcher/retroachievements.{h,cpp}` (conta e login no launcher) e `src/launcher/retroachievements_dialog.{h,cpp}`
(janela de login).

## Pendências

- Hardcore: a RetroAchievements pode tratar um cliente não registrado de forma diferente no hardcore; não verificado.
- Testar a janela de login do launcher (login certo, senha errada, sem internet, sair da conta) e o layout do quadro.
- Copiar a licença do rcheevos para `docs/third-party-runtime/` no empacotamento.
