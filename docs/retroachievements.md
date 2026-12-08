# RetroAchievements

O runtime do port fala com a [RetroAchievements](https://retroachievements.org/game/20532) pela biblioteca oficial
[rcheevos](https://github.com/RetroAchievements/rcheevos) (`rc_client`, tag `v12.5.0`, licença MIT). As conquistas
são as mesmas do jogo de PlayStation 2: o runtime entrega à biblioteca a memória do EE e a biblioteca avalia as
condições do conjunto publicado no site.

> **Estado:** código escrito em 08/12/2026, **ainda não compilado nem jogado**. O hash do jogo foi conferido no
> servidor da RetroAchievements e identifica o jogo 20532. Veja "Pendências" no fim.

## Como ligar

1. Abra o jogo uma vez. O runtime cria o arquivo
   `%LOCALAPPDATA%\HighSky\DisneysExtremeSkateAdventure\retroachievements.ini`.
2. Feche o jogo e preencha `username` e `password` com a sua conta da RetroAchievements:

   ```ini
   [RetroAchievements]
   enabled=1
   username=SeuUsuario
   password=SuaSenha
   token=
   hardcore=0
   ```

3. Abra o jogo de novo. No primeiro login o runtime troca a senha por um **token** da RetroAchievements, grava o token
   e **apaga a senha do arquivo**. Dali em diante o login usa só o token.

Sem `username`, ou com `enabled=0`, o módulo não faz nada e o jogo roda como antes.

| Chave      | Padrão | Efeito |
| ---------- | ------ | ------ |
| `enabled`  | `1`    | `0` desliga a integração sem apagar as credenciais. |
| `username` | vazio  | Usuário da RetroAchievements. |
| `password` | vazio  | Usada uma vez para obter o token; o runtime a apaga depois do login. |
| `token`    | vazio  | Preenchido pelo runtime. Se o servidor recusar (token expirado), é limpo e é preciso informar a senha de novo. |
| `hardcore` | `0`    | `1` liga o modo hardcore. Ligado antes do login; não muda com o jogo aberto. |
| `hash`     | vazio  | Sobrepõe o hash calculado do jogo (só para diagnóstico). |

A variável de ambiente `DISNEY_RA_CONFIG` aponta para outro arquivo `.ini`.

## O que aparece na tela

Cartões no canto superior direito, por alguns segundos: login, jogo identificado (conquistas e pontos já
desbloqueados), conquista desbloqueada, placares iniciados/cancelados/enviados, jogo concluído/dominado, perda e volta
da conexão. As mesmas linhas saem no log do runtime com o prefixo `[cheevos]`. Senha e token nunca vão para o log.

## Como funciona

- **Identificação do jogo:** hash de PS2 do rcheevos — MD5 do nome do executável de boot como aparece no `BOOT2` do
  `SYSTEM.CNF` (sem `cdrom0:\` e sem `;1`, isto é, `SLUS_206.07`) seguido do conteúdo inteiro do executável. O
  launcher já exige o `SLUS_206.07` NTSC-U com SHA-256 conferido, então o hash é o mesmo em toda instalação.
- **Memória:** o mapa de PS2 do rcheevos — RDRAM de 32 MB em `0x00000000` e scratchpad de 16 KB em `0x02000000`.
- **Quando avalia:** uma vez por vblank, na thread executora do EE (`EeScheduler::processEvent`, evento
  `VBlankStart`), com o código do jogo parado. Quando o jogo não gera vblanks (carregamento), a thread de
  apresentação chama `rc_client_idle` a cada meio segundo para manter pings e reenvio de desbloqueios.
- **Rede:** WinHTTP numa thread própria, com fila; o jogo nunca espera pela rede.

Arquivos: `src/host/retroachievements.{h,cpp}` (cliente, HTTP, hash, credenciais),
`src/host/retroachievements_overlay.cpp` (cartões em raylib) e o bloco "RetroAchievements" de
`CMakeLists.legacy.txt` (rcheevos via `FetchContent`, ou `-DDISNEY_RCHEEVOS_DIR=<cópia local>` para build offline).

## Pendências

- Compilar e jogar uma sessão com conta real: login, identificação e um desbloqueio.
- Hardcore: a RetroAchievements pode tratar um cliente não registrado de forma diferente no hardcore; não verificado.
- Tela de login no launcher (hoje a configuração é só pelo `.ini`). Fica para depois da reforma do launcher em abas.
- Copiar a licença do rcheevos para `docs/third-party-runtime/` no empacotamento.
