# Geradores AOT (VU0, VU1 e IOP)

Ferramentas offline que traduzem, a partir do disco do próprio jogador, o microcódigo das VUs e os módulos IOP para
C++. Uso: `python scripts/Gerar-Codigo-Jogo.py --iso <ISO>`. O resultado é derivado do jogo e não vai para o Git.

Licença GPL-3.0 (`LICENSE.GPL-3.0.txt`).

| Arquivo | Origem |
|---|---|
| `iopn_gen.py`, helpers IOP | Tobiichi-Port, commit 471c83180a8df575cff4abd3fae6c043b5096925 (https://github.com/YYOzcan/Tobiichi-Port) |
| `vu/vu1_recomp.cpp`, `vu/ps2_vu1_*` | runtime do urban-reign-recomp, commit 20b30fd731b153110bd1b60db61bc421d42586c4 (https://github.com/thiagordsfx/urban-reign-recomp), derivado do PS2Recomp, com adaptações Disney (ERCPR, saídas D/T, delay slots) |
| `loader/`, `prepare_iop_modules.cpp` | carregador de módulos IOP do PS2Recomp (https://github.com/ran-j/PS2Recomp) |
