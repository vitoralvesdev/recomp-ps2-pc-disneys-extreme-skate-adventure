# R5900 SQRT.S fd, ft takes its operand from the ft field (bits 20..16); fs is zero. ps2xRecomp used to emit
# FPU_SQRT_S(ctx->f[fs]). This rewrites the already generated tree from the instruction word in the comment that
# precedes each FPU_SQRT_S, without regenerating the AOT.
# Usage (repository root): python scripts/patch_sqrt_ft.py [--apply] [dir ...]   (default: src/generated-ghidra, src/generated-initial, src/recovered)
import collections
import os
import re
import sys

COMMENT = re.compile(r'// (0x[0-9a-f]+): (0x[0-9a-f]+) ')
SQRT = re.compile(r'ctx->f\[(\d+)\] = FPU_SQRT_S\(ctx->f\[(\d+)\]\);')


def main():
    apply = '--apply' in sys.argv
    roots = [a for a in sys.argv[1:] if a != '--apply'] or ['src/generated-ghidra', 'src/generated-initial', 'src/recovered']
    stats = collections.Counter()
    files = set()
    for root in roots:
        for dirpath, _, names in os.walk(root):
            for name in names:
                if not name.endswith('.cpp'):
                    continue
                path = os.path.join(dirpath, name)
                with open(path, encoding='utf-8', newline='') as f:
                    text = f.read()
                if 'FPU_SQRT_S(' not in text:
                    continue
                lines = text.split('\n')
                word = None
                address = '?'
                modified = False
                for i, line in enumerate(lines):
                    m = COMMENT.search(line)
                    if m:
                        address, word = m.group(1), int(m.group(2), 16)
                        continue
                    m = SQRT.search(line)
                    if not m:
                        continue
                    if word is None or word >> 26 != 0x11 or (word >> 21) & 31 != 0x10 or word & 63 != 4:
                        stats['unknown'] += 1
                        print('unknown encoding', path, i + 1)
                        continue
                    fd, ft = (word >> 6) & 31, (word >> 16) & 31
                    if int(m.group(1)) != fd:
                        stats['fd-mismatch'] += 1
                        print('fd mismatch', path, address)
                        continue
                    if int(m.group(2)) == ft:
                        stats['ok'] += 1
                        continue
                    stats['fixed'] += 1
                    files.add(path)
                    lines[i] = line[:m.start(2)] + str(ft) + line[m.end(2):]
                    modified = True
                if modified and apply:
                    with open(path, 'w', encoding='utf-8', newline='') as f:
                        f.write('\n'.join(lines))
    print(dict(stats), 'files to fix:', len(files), '(applied)' if apply else '(dry run)')


if __name__ == '__main__':
    main()
