# AGENTS.md — Disney's Extreme Skate Adventure (PS2 → Windows Static Recomp)

## Contexto do Projeto

- **Objetivo:** Recompilação estática / port de **Disney's Extreme Skate Adventure** (PlayStation 2, Emotion Engine / MIPS R5900 + VU0/VU1 + GS) para **Windows (x86/x64, C/C++, CMake)**.
- **Repositório:** `vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure`
- **Ambiente de trabalho:** Windows 11, VS Code, CMake, compiladores C/C++ nativos e **Ghidra** instalado localmente para análise estática do binário PS2 (ELF / módulos / símbolos / funções / estruturas).

## Compatibilidade com Agentes e Ferramentas de IA

- Este arquivo foi redigido de forma agnóstica a fornecedor ou modelo para funcionar em diferentes IAs e agentes de código (ex.: Cursor, Cline, Qoder, GitHub Copilot, Claude Code, Codex, Gemini CLI, Windsurf ou execuções manuais via chat/terminal).
- Siga estas regras independentemente de o agente ler `AGENTS.md` automaticamente ou recebê-lo colado no contexto:
  - Respeite rigorosamente tudo o que já foi observado no repositório, nos arquivos abertos, no terminal ou no Ghidra.
  - Quando uma ferramenta (como terminal, busca de arquivos ou Ghidra) não estiver disponível no ambiente do agente, não simule saídas nem invente resultados de execução; informe exatamente qual comando ou verificação ficou pendente.
  - Em ambientes multi-agente ou sessões longas, releia o estado atual do arquivo antes de editar e não reverta alterações de outros trechos fora do escopo pedido.

## Ferramentas e Fluxo de Engenharia Reversa Disponíveis

- **Ghidra:** Disponível na máquina local para inspecionar funções MIPS R5900, referências cruzadas (XREFs), constantes, tabelas de ponteiros, estruturas de dados, rotinas de VU/GS e chamadas de sistema/runtime do PS2.
- Quando faltar contexto de endereço, assinatura de função, registradores, convenção de chamada MIPS ou layout de _struct_ do binário original:
  - **Não invente** endereços virtuais (`0x...`), offsets de estrutura ou comportamentos de hardware/jogo.
  - Indique exatamente o que deve ser verificado ou exportado no **Ghidra** (nome/endereço da função, XREFs, decompilação C do Ghidra, offsets de struct ou constantes).

## Estrutura e Áreas Críticas do Projeto

- `README.md`: fachada do projeto para jogador e colaborador; reflete o estado real, mas em **resumo** (regra 4).
- `docs/historico-tecnico.md`: detalhe técnico de cada correção — arquivos, medições, validações e o que não foi medido. Destino natural de tudo que não cabe em três linhas no `README.md`.
- `recomp/` e `runtime/`: infraestrutura de recompilação estática e runtime em Windows.
- `native/` (incluindo `native/original/vu/...`): implementações nativas e rotinas ligadas a VU/runtime do PS2.
- `tests/` (ex.: `runtime_flow_test.cpp`, `test_irq_atomic.inl`, `test_native_vblank.inl`): testes de fluxo do runtime, atomicidade/IRQ e temporização/vblank.
- `CMakeLists.txt`, `CMakeLists.legacy.txt`, `CMakeLists.original-aot.txt`: configuração de build e alvos.

## Regras de Trabalho e Edição de Código

1. **Edições cirúrgicas e verificáveis:** Altere apenas o arquivo e o trecho necessários para resolver o problema pedido. Preserve convenções de estilo, tipos inteiros de largura fixa (`uint8_t`, `int32_t`, `uint64_t`, etc.) e portabilidade Windows.
2. **Sem alucinação de símbolos ou hardware:** Se um símbolo, função recompilada, registrador GS/VU/VIF/GIF/DMAC ou endereço do ELF do PS2 não estiver visível no contexto fornecido, deixe claro a suposição ou peça o trecho correspondente do código/Ghidra.
3. **Cuidado com matemática e precisão de PS2:** Atenção redobrada a overflow/underflow de 32/64 bits, saturação, alinhamento de memória, endianness (little-endian no PS2/x86, mas atenção a operações SIMD/VU de 128 bits), estados globais e sincronização entre threads/vblank/IRQ.
4. **Atualização contínua e fiel do `README.md`:** Sempre que houver alterações relevantes no código, build, testes, estrutura de pastas, fluxo de recompilação ou status/funcionalidades do port, atualize também o `README.md`:
   - Siga estritamente o estilo, o tom, a estrutura de seções e o padrão de formatação já existentes no `README.md` atual.
   - Registre apenas o que foi de fato alterado, verificado ou observado nos arquivos/diffs/testes/Ghidra — **nunca** alucine recursos implementados, benchmarks, percentuais de progresso, compatibilidade não testada, caminhos inexistentes ou símbolos não confirmados.
   - Se o `README.md` não estiver presente no contexto ou exigir confirmação de um comportamento não verificado, mantenha o registro restrito aos fatos comprovados e indique o que precisa ser checado.
   - **Uma correção = um item curto no `README.md`.** O `README.md` é a fachada do projeto para jogador e colaborador: cada mudança entra como **um** item de no máximo três linhas, dizendo o que foi corrigido e qual validação existe (offline, teste, sessão ou nada). Não escreva a sessão de engenharia inteira no README.
   - **O detalhe técnico vive em [`docs/historico-tecnico.md`](docs/historico-tecnico.md).** Arquivos e linhas, endereços do ELF, contadores, tabelas de medição, transcrições de build, hipóteses descartadas e os parágrafos "o que **não** foi medido" vão para lá, e o `README.md` só linka. Ao registrar uma correção, escreva o resumo no README e o detalhe no histórico, na mesma edição.
   - **Não acumular poluição:** antes de acrescentar, leia a seção inteira. Se o item novo couber como linha extra em um item existente, funda; se a seção cresceu além do tamanho das vizinhas, simplifique-a na mesma entrega. Nunca mantenha no README duas versões do mesmo registro (resumo e detalhe).
   - **Simplificar é mover, não apagar:** ao encurtar ou reescrever um trecho do README, transfira o texto integral para `docs/historico-tecnico.md`. Informação de medição, validação ou pendência nunca é descartada por questão de espaço.
5. **Formato de resposta ao editar código:**
   - Explique brevemente a causa ou o ajuste necessário.
   - Forneça o código completo e pronto para colar/substituir do trecho ou arquivo alterado (incluindo atualizações no `README.md` quando aplicável), indicando o caminho exato do arquivo e os símbolos/funções/seções afetados.
   - Liste o que precisa ser conferido no build (CMake/compilador/testes), na documentação (`README.md`) ou no Ghidra após aplicar a mudança.
6. **Build somente quando solicitado:** Não execute compilação, link, `ctest`, `runtime_flow_test`, `scripts/Compilar-*.ps1`, `cmake --build`, regeneração do AOT nem nenhuma variante do build para "validar" uma edição: o build deste projeto é caro em tokens e em tempo e o agente deve encerrar a entrega na lista do que precisa ser checado (regra 5). Um build só pode começar depois de um pedido explícito do usuário na conversa corrente ("compila", "roda os testes", "faz o build"), e um pedido cobre aquele build, não os seguintes.
   - Edite, registre e atualize documentação à vontade; antes de compilar, verifique por leitura se as edições são coerentes (sintaxe, includes, símbolos) e declare o que ficou sem compilação.
   - Se houver motivo para acreditar que o build é curto (um arquivo isolado, por exemplo), ainda assim aguarde o pedido e diga por que seria barato.
   - Quando o build for pedido, use o fluxo já documentado neste repositório: `TMP`/`TEMP` apontando para `build/msbuild-temp`, MSBuild serial (`-m:1 -nodeReuse:false`), saída redirecionada para log em `analysis/` com o código de saída gravado junto, e nunca em pipe para `tail`/`head`. Se aparecer `MSB6003 ... CMAKE_PCH.PCH ... usado por outro processo`, o culpado é um `cl.exe`/`vctip.exe` órfão de uma tentativa anterior: liste os processos, encerre-os e remova o PCH antes de repetir.

7. **Git e GitHub exclusivamente em inglês:** nomes de branch, mensagens de commit, títulos e descrições de pull request, comentários de revisão e textos de issue são escritos somente em inglês (ex.: `fix/loading-screens`, não `fix/telas-de-loading`). A regra vale também para o título e o corpo de PRs abertos pelo workflow automático: ajuste-os para inglês antes de entregar. A documentação do repositório (`README.md`, `docs/`) e as respostas ao usuário continuam em português.
