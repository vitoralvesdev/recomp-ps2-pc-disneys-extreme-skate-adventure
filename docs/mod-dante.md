# Mod do Dante — segundo personagem novo na seleção de skatista

Estado em 28/12/2026: **jogável; visto em jogo em capturas do usuário (seleção, manobras e equilíbrio). Áudio, vídeo e saves ainda não conferidos.** O Dante (Devil May Cry) é um skatista novo que
joga com o esqueleto, as animações e os truques do Kid e tem corpo próprio. Funciona sozinho (15 posições na seleção)
ou junto com o [mod do CJ](mod-cj.md) (16 posições).

## Como liga

Launcher, página **MODS**, linha "Dante (Devil May Cry)". Grava `mods=dante` (ou `cj,dante`) no `config.ini`. O launcher
aponta `DISNEY_MOD_DANTE_DIR` para `mods\disneys-extreme-skate-adventure-dante-skater`.

## Arquivos

Desde a 0.10.0, por decisão do responsável, o que o jogo lê (corpo, prancha, foto, música, vídeo e vozes) está no git e no
instalador, como no CJ. Só as fontes brutas em `fonte/` ficam fora. Na pasta do mod:

- `fonte/modelo/` (OBJ e MTL) e `fonte/textures/` (PNG);
- `models/dante/` — `dante.{skin,tex,cas}.ps2` e a prancha `danteboard.*`, gerados pelo `dantebuild.py`;
- `foto.bin` — foto 64x64 do cartão da roleta (`ferramentas/fotopng.py`);
- `musica/dante.wav`, `video/dante.pss`, `vozes/dante_bail01.wav`.. e `dante_trick01.wav`.. — opcionais, gerados pelo
  `preparar_midia.py` a partir dos seus arquivos.

Na pasta do mod (`<trabalho>` é a pasta criada pelo `ferramentas\extrair_boy.py`):

```powershell
python -I ferramentas\dantebuild.py fonte\modelo fonte\textures <trabalho> models\dante ..\..\original\extracted
```

```powershell
python -I ferramentas\preparar_midia.py --musica fonte\musica.mp4 --video fonte\video.mp4 --falas fonte\falas.mp3
```

## Conversão

- 21 mil triângulos simplificados para 3.600, em tiras; dois atlas de textura 256x256. O corpo fica do tamanho do corpo do
  CJ (366 KB de malha e 133 KB de textura).
- Braços esticados até o comprimento do esqueleto; pernas inclinadas em reta até o eixo das pernas do Kid; cabeça 1,3x.
- Sobretudo pesado entre quadril e coxas; espada rígida no osso do peito. A textura `slow_shirt` não vem no arquivo.

## Travamento no carregamento (27/12/2026)

A primeira versão travava ao montar a seleção. Causa provável: o Dante usava a prancha do Kid, que só existe em
`skaterparts.pre`, não carregado pelo menu. Agora o mod leva a própria cópia (como o CJ) e o corpo foi reduzido.
`ferramentas/validar.py <saida-do-teste-offline> dante` confere que todo modelo citado está nos pacotes.

**Prancha própria (28/12/2026):** o `dantebuild.py` gera a `danteboard.*` com o `ferramentas/pranchabuild.py`: a arte de `prancha.png` (fornecida pelo
usuário) em 128x256, lixa e rodas vermelhas e checksums de textura próprios. Ainda não vista em jogo.

Com o mod desligado, o perfil `dante` continua cadastrado com o corpo e a prancha do Kid, fora da seleção, para que um save feito com o Dante não carregue sem personagem ([histórico](historico-tecnico.md#save-com-o-cj-ou-o-dante-e-mod-desligado-28122026)).

## Limites conhecidos

- A roleta tem um único espaço de textura livre: com os dois mods, cada foto ocupa uma metade (metade da resolução vertical).
- Sem teto na lista de vozes: o jogo reserva a memória pelo tamanho do `STREAMS.HED`, e o mod informa o tamanho já com as falas (até 32 quedas e 32 manobras por personagem).
- Não medido em jogo: a correção do travamento, animações, sobretudo, memória e saves.
