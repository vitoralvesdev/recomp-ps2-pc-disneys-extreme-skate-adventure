# Mods CJ e Dante numa ISO, para emulador de PS2

Estado em 28/12/2026: **viável pela análise; instalador compilado e ISO com os dois mods gerada e conferida offline; nada visto em emulador.**

## Relatório de viabilidade

O port não altera o disco: reconstrói os pacotes em memória e toca parte do áudio por fora do jogo. Numa ISO tudo
isso precisa virar arquivo do disco. O executável (`SLUS_206.07`) não muda, porque os mods são só dados e scripts QB.

| Item | No port | Na ISO | Situação |
|---|---|---|---|
| Perfil, roleta, ped do palco, tela dividida | `.pre` reconstruídos em memória | os mesmos `.pre`, no fim do `SKATE4.WAD`, com o `SKATE4.HED` apontando para eles | dá; mesmo código do port |
| Corpo e prancha 128x256 | dentro dos `.pre` | igual | dá; a textura passa pelo GS do próprio jogo. Prancha nova não vista nem no port |
| Foto da roleta | textura no `skateshop.tex.ps2`, num espaço de VRAM livre | igual | dá; com os dois mods cada foto fica com metade da altura |
| Falas | `native_audio` toca o WAV; `STREAMS.HED` ganha nomes com posição falsa | PS-ADPCM mono 22.050 Hz no `STREAMS.WAD`, com posição e tamanho reais no `STREAMS.HED` | dá; o instalador converte |
| Música da seleção | `native_audio` toca `musica/<tag>.wav` | PS-ADPCM estéreo 48 kHz (blocos de 0x18000 por canal) no `MUSIC.WAD`, entrada `music\CJ` / `music\Dante` no `MUSIC.HED` | dá; o instalador converte. O jogo procura a faixa pelo nome no `MUSIC.HED` (`FUN_0011a220` → `FUN_0026daa0`) |
| Vídeo da seleção | o runtime serve `video/<tag>.pss` | `\MOVIES\CJ.PSS` / `DANTE.PSS` no diretório ISO9660 | provável; o jogo já procura o arquivo no disco, mas o `.pss` convertido nunca passou pelo IPU/IOP de um emulador |
| "Quit Game", correções de arte, ícones de PC, widescreen, idiomas, co-op | só no port | **não vão** | "Quit Game" chamaria a saída do Xbox |

### Memória

O console emulado tem 32 MB, e o port também: o runtime não dá memória extra ao jogo (o heap termina em
`0x01F00000`). Portanto o que já funciona no port deve caber no emulador, mas a folga não foi medida.

- Cada mod acrescenta, sem compressão, cerca de 644 KB (CJ) e 577 KB (Dante) ao `anims_kid.pre` e ao
  `skateshopped.pre`.
- Os dois usam o esqueleto do Kid, então **os dois corpos** estão no `anims_kid.pre` sempre que o jogo carrega o Kid,
  o CJ ou o Dante.
- No port, só o CJ (versão anterior do corpo) foi confirmado em jogo. O Dante e os dois juntos **nunca foram vistos
  jogando**. É o maior risco: partida com os dois instalados e tela dividida.
- O ajuste de 128 MB do PCSX2 não muda nada, porque o jogo não usa a memória a mais.

### Outros limites

- Alvo é emulador. Console real (DVD gravado, OPL) não foi considerado.
- O disco é híbrido ISO9660/UDF; o instalador atualiza o ISO9660 (o que o PS2 lê) e apaga a identificação do UDF.
- A ISO nova fica com cerca de 3,8 GB (os arquivos alterados vão para o fim e as cópias antigas ficam no meio). Não
  cabe em FAT32 se passar de 4 GB.
- Sempre parta da ISO original. Para trocar ou somar um mod, gere outra com os `--cj`/`--dante` desejados.
- Um save que escolheu CJ ou Dante precisa da ISO com o mod (ou do perfil reserva: a ISO com um mod só mantém o perfil
  do outro com o corpo do Kid; a ISO original não tem nenhum). Use um memory card separado para testar.
- O instalador não distribui nada do jogo. Atenção aos **pacotes dos mods**: a `cjboard`/`danteboard` usa a forma da
  prancha do Kid e os pesos dos corpos foram copiados do Kid, ou seja, há dado derivado do jogo dentro deles. Modelos,
  falas, músicas e vídeos de terceiros continuam sendo responsabilidade de quem os distribui.

## Como usar

Compilar (uma vez, em `build\iso_mods`):

```powershell
.\tools\cmake\cmake-4.4.4-windows-x86_64\bin\cmake.exe -S src\iso_mods -B build\iso_mods -A x64
```

```powershell
.\tools\cmake\cmake-4.4.4-windows-x86_64\bin\cmake.exe --build build\iso_mods --config Release
```

Instalar (um mod ou os dois; cada `--cj`/`--dante` aponta para a pasta baixada do mod):

```powershell
.\build\iso_mods\Release\disney-mods-iso.exe "original\Disney's Extreme Skate Adventure (USA).iso" "C:\jogos\skate-mods.iso" --cj mods\disneys-extreme-skate-adventure-cj-skater --dante mods\disneys-extreme-skate-adventure-dante-skater
```

A pasta do mod precisa de `models/<tag>/` com os seis arquivos (corpo e prancha). `foto.bin`, `vozes/*.wav`,
`musica/<tag>.wav` e `video/<tag>.pss` são opcionais, como no port. Os WAV precisam ser PCM de 16 bits. A ISO
original só é lida; o resultado só aparece com o nome final se tudo der certo.

## Conferido offline (28/12/2026)

ISO com os dois mods (3.772.913.664 bytes), comparada com a original e com os arquivos dos mods:

- só mudaram `SKATE4`, `STREAMS` e `MUSIC` (`.HED`/`.WAD`), mais `CJ.PSS` e `DANTE.PSS` novos; os outros 36 arquivos são
  idênticos e o conteúdo antigo dos três `.WAD` está intacto no começo de cada um;
- `SKATE4.HED`: 5 pacotes redirecionados; `anims_kid.pre` 1.657.160 bytes e `skateshopped.pre` 4.027.840, com os dois corpos;
- `STREAMS.HED` 855 → 895 (40 falas; pior correlação com o WAV 0,976) e `MUSIC.HED` 37 → 39 (correlação 1,000 nos dois
  canais, primeiros segundos); vídeos idênticos aos dos mods.

## Falta conferir

1. Rodar o instalador com um mod só (`cj`, `dante`); só os dois juntos foram gerados.
2. No PCSX2: seleção (roleta, foto, vídeo, música), corpo e prancha, falas em quedas e manobras, uma fase inteira e
   tela dividida com os dois mods.
3. Ouvir a qualidade da conversão PS-ADPCM e a velocidade das falas.
