# Idiomas

Traduções do port Windows de **Disney's Extreme Skate Adventure** (SLUS_206.07): trocam os textos
dos menus e completam as fontes do jogo com as letras que faltam. A pasta contém só texto e
receitas: os dados do jogo continuam vindo da ISO do próprio jogador, e nada do disco é alterado.

## Idiomas disponíveis

| Código | Nome | Situação |
| --- | --- | --- |
| *(vazio)* | Inglês (original) | texto do disco |
| `pt-BR` | Português (Brasil) | gerado com ajuda de IA, a revisar no jogo |
| `fr` | Français | gerado com ajuda de IA, a revisar no jogo |
| `es` | Español | gerado com ajuda de IA, nunca visto no jogo |
| `ar` | العربية (árabe) | gerado com ajuda de IA, nunca visto no jogo |
| `ja` | 日本語 (japonês, só kana) | gerado com ajuda de IA, nunca visto no jogo |
| `zh-CN` | 简体中文 (chinês simplificado) | gerado com ajuda de IA, nunca visto no jogo |
| `de` | Deutsch | gerado com ajuda de IA, nunca visto no jogo |
| `it` | Italiano | gerado com ajuda de IA, nunca visto no jogo |
| `nl` | Nederlands | gerado com ajuda de IA, nunca visto no jogo |
| `pt-PT` | Português (Portugal) | gerado com ajuda de IA, nunca visto no jogo |
| `ca` | Català | gerado com ajuda de IA, nunca visto no jogo |

O que não está nos arquivos de `textos/` continua em inglês.

## Estrutura

```
idiomas/
  textos/<código>.tsv original<TAB>tradução[<TAB>arquivo QB opcional], UTF-8
  fontes/*.receita    receitas dos glifos acentuados, uma por fonte (hash FNV-1a 64 do arquivo)
  ferramentas/idiomas.py
```

## Como o port usa a pasta

O jogador escolhe o idioma em **Configurações → Idioma**; o launcher grava `language=` no
`config.ini` e abre o runtime com `DISNEY_IDIOMAS_DIR` e `DISNEY_IDIOMA`. O runtime
(`src/host/disc_overlay.cpp`) reconstrói em memória o `qb.pre` com os textos traduzidos e os
pacotes de fonte com os glifos novos, e os serve no lugar dos originais quando o jogo lê o
`SKATE4.HED`/`SKATE4.WAD`. Detalhes e evidência do Ghidra em `docs/mod-traducao.md`.

## Árabe, japonês e chinês

Essas escritas não cabem nas fontes do jogo (um byte por letra, até 255 glifos), então não usam
receitas: o runtime desenha as letras na hora com as fontes instaladas no Windows (Tahoma, Yu
Gothic, Microsoft YaHei e substitutas). Nenhum arquivo de fonte vai para o repositório. No Windows
sem os pacotes de fonte asiáticos, os caracteres sem desenho ficam em branco.

- **Árabe:** o `.tsv` é escrito em árabe normal, na ordem de leitura e sem sinais vocálicos. O
  runtime liga as letras e inverte cada linha ao desenhar. Limite de 128 letras e sinais
  diferentes (hoje 123).
- **Japonês e chinês:** até 96 caracteres diferentes por texto (hoje no máximo 55). Use espaços
  entre as frases: é neles que o jogo quebra a linha.

## Adicionar um idioma

1. Extraia as strings: `python -I ferramentas/idiomas.py extrair <pasta-extraida-da-ISO> todas.tsv`.
2. Crie `textos/<código>.tsv` com `original<TAB>tradução`. Mantenha `%s`, `%d`, `%i` e os
   espaços finais do original. Use `\t`, `\n` e `\\` para tabulação, quebra de linha e barra.
3. Acrescente o código e o nome em `src/launcher/languages.cpp` (o seletor aceita até 15 idiomas além do inglês) e o `.tsv` em `scripts/Testar-Pacote-Distribuicao.ps1`.
4. Confira: `python -I ferramentas/idiomas.py conferir <pasta> textos/<código>.tsv` e
   `python -I ferramentas/idiomas.py simular <pasta> textos/<código>.tsv`.
5. Se o idioma usar letras que ainda não têm receita, inclua-as em `TARGETS` da ferramenta e
   regenere: `python -I ferramentas/idiomas.py glifos <pasta> fontes --previa <pasta-de-previas>`.
