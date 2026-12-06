"""Reescreve os sítios MOVZ/MOVN do AOT para a semântica de 64 bits do R5900.

O tradutor do PS2Recomp emitía `SET_GPR_VEC` (cópia de 128 bits) para `movz`/`movn`,
trocando também a metade alta de `$rd`. No R5900 essas duas instruções são cópias
condicionais de 64 bits: `rd[63:0] = rs[63:0]` e `rd[127:64]` intacto (mesma forma do
PCSX2, `GPR.r[rd].UD[0] = GPR.r[rs].UD[0]`), que é exatamente o que `SET_GPR_U64` já
faz via `Ps2SetGprLow64` — inclusive a guarda de `$0`.

A reescrita é ancorada no comentário de desmontagem que o próprio Ghidra exportou
(`// 0x103368: 0x3100a  movz  $v0, $zero, $v1`), então apenas linhas cuja instrução é
`movz`/`movn` mudam; nada de texto coincidente por perto é tocado.

Uso:
    python scripts/patch_movz_movn_64bit.py            # relatório, sem escrever
    python scripts/patch_movz_movn_64bit.py --apply    # reescreve em place
"""

from pathlib import Path
import argparse
import re
import sys

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--generated-dir', type=Path, default=root / 'src/generated-ghidra')
parser.add_argument('--apply', action='store_true', help='escreve em vez de só relatar')
args = parser.parse_args()

mnemonic = re.compile(r'^\s*// 0x[0-9a-fA-F]+: 0x[0-9a-fA-F]+\s+(movz|movn)\s')
site = re.compile(
    r'^(\s*)if \(GPR_U64\(ctx, (\d+)\) (==|!=) 0\) '
    r'SET_GPR_VEC\(ctx, (\d+), GPR_VEC\(ctx, (\d+)\)\);(\s*)$')

files = sorted(args.generated_dir.glob('*.cpp'))
changed_files = 0
changed_sites = 0
unexpected = 0

for path in files:
    with path.open('r', encoding='utf-8-sig', newline='') as handle:
        text = handle.read()
    lines = text.split('\n')
    pending = None
    touched = 0
    for index, line in enumerate(lines):
        match = mnemonic.match(line)
        if match:
            pending = match.group(1)
            continue
        site_match = site.match(line)
        if not site_match:
            stripped = line.strip()
            if stripped and not stripped.startswith('//') and not stripped.startswith('ctx->pc ='):
                pending = None
            continue
        if pending is None:
            unexpected += 1
            continue
        indent, test_reg, condition, dest, source, tail = site_match.groups()
        lines[index] = (f'{indent}if (GPR_U64(ctx, {test_reg}) {condition} 0) '
                        f'SET_GPR_U64(ctx, {dest}, GPR_U64(ctx, {source}));{tail}')
        pending = None
        touched += 1
    if touched:
        changed_files += 1
        changed_sites += touched
        if args.apply:
            with path.open('w', encoding='utf-8', newline='') as handle:
                handle.write('\n'.join(lines))

verb = 'reescritos' if args.apply else 'encontrados (dry-run)'
print(f'{changed_sites} sítios MOVZ/MOVN {verb} em {changed_files} arquivos de {len(files)}')
if unexpected:
    print(f'AVISO: {unexpected} linhas com a forma de MOVZ/MOVN sem comentário de desmontagem '
          'imediatamente antes — não foram alteradas')
sys.exit(0)
