# Mod Idiomas

Mod do port Windows de **Disney's Extreme Skate Adventure** (SLUS_206.07) que troca os textos dos
menus e completa as fontes do jogo com os acentos que faltam. Contém só texto e receitas: os
dados do jogo continuam vindo da ISO do próprio jogador, e nada do disco é alterado.

## Idiomas

| Código | Nome | Idioma do motor | Situação |
| --- | --- | --- | --- |
| *(vazio)* | Inglês (nativo) | 2 | texto original |
| `pt-BR` | Português (Brasil) | 8 | 158 textos de menu, gerados com ajuda de IA, a revisar no jogo |
| `fr` | Français | 3 | 158 textos de menu, gerados com ajuda de IA, a revisar no jogo |

O que não está nos arquivos de `textos/` continua em inglês: metas das fases, dicas,
Create-A-Skater, rede, editor de parque e os scripts próprios de cada fase.

## Estrutura

```
mods/idiomas/
  mod.json            manifesto (lista de idiomas, idioma do motor, arquivos)
  textos/<código>.tsv original<TAB>tradução[<TAB>arquivo QB opcional], UTF-8
  fontes/*.receita    receitas dos glifos acentuados, uma por fonte (hash FNV-1a 64 do arquivo)
  ferramentas/idiomas.py
```

## Como o port usa o mod

O launcher lista os idiomas do `mod.json` em **Configurações → Idioma**, grava `language=` no
`config.ini` e abre o runtime com `DISNEY_MODS_DIR` e `DISNEY_IDIOMA`. O runtime
(`src/host/mod_idiomas.cpp`) reconstrói em memória o `qb.pre` com os textos traduzidos e os
pacotes de fonte com os glifos novos, e os serve no lugar dos originais quando o jogo lê o
`SKATE4.HED`/`SKATE4.WAD`. Detalhes e evidência do Ghidra em `docs/mod-traducao.md` do port.

## Adicionar um idioma

1. Extraia as strings: `python -I ferramentas/idiomas.py extrair <pasta-extraida-da-ISO> todas.tsv`.
2. Crie `textos/<código>.tsv` com `original<TAB>tradução`. Mantenha `%s`, `%d`, `%i` e os
   espaços finais do original. Use `\t`, `\n` e `\\` para tabulação, quebra de linha e barra.
3. Acrescente o idioma em `mod.json` (`codigo`, `nome`, `motor`, `textos`). `motor` é o idioma
   que o jogo vai reportar aos scripts: 2 English, 3 French, 5 German, 8 Portuguese (outro valor
   que não seja 2 ativa os layouts mais largos que o jogo já tem para textos longos).
4. Confira: `python -I ferramentas/idiomas.py conferir <pasta> textos/<código>.tsv` e
   `python -I ferramentas/idiomas.py simular <pasta> textos/<código>.tsv`.
5. Se o idioma usar letras que ainda não têm receita, inclua-as em `TARGETS` da ferramenta e
   regenere: `python -I ferramentas/idiomas.py glifos <pasta> fontes --previa <pasta-de-previas>`.
