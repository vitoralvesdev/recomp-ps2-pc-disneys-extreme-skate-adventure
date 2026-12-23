#!/usr/bin/env python3
"""Fixes the port applies on top of the recompiled EE code .

Each entry replaces one exact snippet of one generated file; a missing snippet is an error, so a
change in the recompiler cannot silently drop a fix. Running it twice is harmless.
"""
from pathlib import Path
import argparse
import re

FIXES = [
    # The consumer of the PTS queue never runs, so evict the oldest entry instead of reporting overflow.
    ('FUN_00118210_0x118210.cpp',
     r'(if \(branch_taken_0x118244\) \{\n)[ \t]*ctx->pc = 0x1182FCu;\n[ \t]*goto label_1182fc;\n',
     '''\\1            // HLE-port: evict the oldest PTS entry and go on with the push.
            const uint32_t qAddr = GPR_U32(ctx, 16);
            const uint32_t qSize = READ32(ADD32(qAddr, 84));
            const uint32_t qCount = READ32(ADD32(qAddr, 88));
            const uint32_t qIdx = READ32(ADD32(qAddr, 92));
            if (qCount >= qSize && qSize != 0u) {
                const uint32_t oldestIdx = (uint32_t)(((int64_t)qIdx - (int64_t)qCount + (int64_t)qSize) % (int64_t)qSize);
                const uint32_t slot = ADD32(READ32(ADD32(qAddr, 80)), oldestIdx * 0x18u);
                WRITE64(ADD32(slot, 0), 0xFFFFFFFFFFFFFFFFull);
                WRITE64(ADD32(slot, 8), 0xFFFFFFFFFFFFFFFFull);
                WRITE32(ADD32(slot, 16), 0u);
                WRITE32(ADD32(slot, 20), 0u);
                WRITE32(ADD32(qAddr, 88), qCount - 1u);
            }
'''),
    # Short movies ran past the original 330 ms deadline before the HLE cleared the decode flag.
    ('entry_00115f1c_0x115f1c.cpp',
     r'(SET_GPR_S32\(ctx, 20, \(int32_t\)ADD32\(GPR_U32\(ctx, 2\), )2000\)\);',
     '\\g<1>15000)); // HLE-port'),
    # The decode ISR no longer exists: the end-of-movie marker (1) has to leave the flag wait.
    ('entry_00115f80_0x115f80.cpp',
     r'(if \(branch_taken_0x115f88\) \{\n[ \t]*)ctx->pc = 0x115F50u;',
     '\\1ctx->pc = (GPR_U32(ctx, 2) == 1u) ? 0x116200u : 0x115F50u; // HLE-port'),
    # The relocated exception handler is entered in the middle (guest_entries.cpp, 0x303fc0).
    ('FUN_00303f90_0x303f90.cpp',
     r'(?s)(?=    ctx->pc = 0x303f90u;\n\s*\n    // 0x303f90:)(.*?)(?=    // 0x303fc0:)',
     '    switch (ctx->pc) { // HLE-port\n        case 0x303fc0u: goto label_303fc0;\n'
     '        default: break;\n    }\n\\1label_303fc0:\n'),
]


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--generated-dir', type=Path, required=True)
    args = parser.parse_args()
    for name, pattern, replacement in FIXES:
        path = args.generated_dir / name
        text = path.read_text(encoding='utf-8-sig')
        if 'HLE-port' in text:
            continue
        text, count = re.subn(pattern, replacement, text)
        if count != 1:
            raise SystemExit(f'{name}: expected 1 place to fix, found {count}')
        path.write_text(text, encoding='utf-8')
    print(f'{len(FIXES)} fixes applied')


if __name__ == '__main__':
    main()
