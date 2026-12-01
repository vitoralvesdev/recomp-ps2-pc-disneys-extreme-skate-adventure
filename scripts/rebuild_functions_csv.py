"""Rebuild analysis/functions.csv from the already generated AOT sources.

ps2_recomp reads the CSV as an input (ghidra_output -> loadGhidraFunctionMap), so losing it
blocks any AOT regeneration. Ghidra is not required to recover it: every file written by the
previous export carries its own name and address range.
"""

from pathlib import Path
import argparse
import re

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--generated-dir', type=Path, default=root / 'src/generated-ghidra')
parser.add_argument('--output', type=Path, default=root / 'analysis/functions.csv')
args = parser.parse_args()

address_re = re.compile(r'^// Address: 0x([0-9a-fA-F]+) - 0x([0-9a-fA-F]+)', re.MULTILINE)
name_re = re.compile(r'^// Function: (\S+)', re.MULTILINE)

records = []
skipped = []
for source in sorted(args.generated_dir.glob('*.cpp')):
    match_start = re.search(r'_0x([0-9a-fA-F]+)\.cpp$', source.name)
    if not match_start:
        skipped.append(source.name)
        continue
    text = source.read_text(encoding='utf-8-sig')
    address = address_re.search(text)
    if not address:
        skipped.append(source.name)
        continue
    start = int(address.group(1), 16)
    end = int(address.group(2), 16)
    if end <= start:
        skipped.append(source.name)
        continue
    name_match = name_re.search(text)
    name = name_match.group(1) if name_match else f'FUN_{start:08X}'
    records.append((start, end, name))

records.sort(key=lambda record: (record[0], record[1] - record[0]))
args.output.parent.mkdir(parents=True, exist_ok=True)
with args.output.open('w', encoding='utf-8', newline='') as handle:
    handle.write('Name,Start,End,Size\n')
    for start, end, name in records:
        handle.write(f'{name},0x{start:08X},0x{end:08X},{end - start}\n')

duplicates = len(records) - len({start for start, _, _ in records})
print(f'registered={len(records)} skipped={len(skipped)} duplicate_starts={duplicates}')
print(f'output={args.output}')
