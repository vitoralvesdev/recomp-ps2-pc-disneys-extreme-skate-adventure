from pathlib import Path
import argparse
import csv
import json
import re
import struct

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--elf', type=Path, default=root / 'original/extracted/SLUS_206.07')
parser.add_argument('--functions-csv', type=Path, default=root / 'analysis/functions.csv')
parser.add_argument('--generated-dir', type=Path, default=root / 'src/generated-ghidra')
parser.add_argument('--extra-entry-points', type=Path, default=root / 'recomp/extra-entry-points.json')
parser.add_argument('--disjoint-functions', type=Path, default=root / 'analysis/disjoint-initial-functions.json')
parser.add_argument('--guest-output', type=Path, default=root / 'src/host/guest_entries.cpp')
parser.add_argument('--report', type=Path, default=root / 'analysis/recovered-switch-targets.json')
parser.add_argument('--patch-collision-only', action='store_true')
args = parser.parse_args()
elf = args.elf.read_bytes()
assert elf[:6] == b'\x7fELF\x01\x01'
phoff = struct.unpack_from('<I', elf, 28)[0]
phsize, phnum = struct.unpack_from('<HH', elf, 42)


def read_words(address, count):
    for i in range(phnum):
        kind, offset, base, _, filesz, _, _, _ = struct.unpack_from('<8I', elf, phoff + i * phsize)
        if kind == 1 and base <= address and address + count * 4 <= base + filesz:
            return struct.unpack_from('<' + 'I' * count, elf, offset + address - base)
    raise ValueError(hex(address))


rows = [] if args.patch_collision_only else list(csv.DictReader(args.functions_csv.open(encoding='utf-8-sig')))
records = []
extra = set() if args.patch_collision_only else {int(value, 16) for value in json.loads(args.extra_entry_points.read_text(encoding='utf-8-sig'))}
recovered = [] if args.patch_collision_only else json.loads(args.disjoint_functions.read_text(encoding='utf-8'))
targets = set() if args.patch_collision_only else set(read_words(0x30b2e0, 13)) | extra
for target in sorted(targets):
    owners = [row for row in rows if int(row['Start'], 16) <= target < int(row['End'], 16)]
    if not owners:
        assert any(int(item['start'], 16) == target for item in recovered), hex(target)
        continue
    owner = min(owners, key=lambda row: int(row['End'], 16) - int(row['Start'], 16))
    candidates = list(args.generated_dir.glob(f'*_0x{int(owner["Start"], 16):x}.cpp'))
    assert len(candidates) == 1, owner
    source = candidates[0]
    text = source.read_text(encoding='utf-8-sig')
    symbol = re.search(r'void (\w+)\(uint8_t\*', text).group(1)
    if target != int(owner['Start'], 16):
        label = f'label_{target:x}'
        if label + ':' not in text:
            marker = f'    // 0x{target:x}:'
            assert marker in text, (hex(target), source.name)
            text = text.replace(marker, label + ':\n' + marker, 1)
        if not re.search(r'case 0x' + f'{target:x}' + r'u:', text, re.I):
            text = text.replace('    switch (ctx->pc) {',
                                f'    switch (ctx->pc) {{\n        case 0x{target:x}u: goto {label};', 1)
        if source.read_text(encoding='utf-8-sig') != text:
            source.write_text(text, encoding='utf-8')
    records.append({'target': hex(target), 'owner': symbol, 'source': source.name})
text = '#include "ps2_runtime.h"\n#include "ps2_recompiled_functions.h"\nvoid registerDisneyGuestEntries(PS2Runtime& runtime) {\n'
for record in records:
    text += f' if (!runtime.hasFunction({record["target"]}u)) runtime.registerFunction({record["target"]}u, &{record["owner"]});\n'
text += '}\n'
if not args.patch_collision_only:
    args.guest_output.parent.mkdir(parents=True, exist_ok=True)
    args.guest_output.write_text(text, encoding='utf-8')
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps({'table': '0x30b2e0', 'count': 13, 'source': 'original ELF jump table at JR 0x1337b8', 'entries': records}, indent=2), encoding='utf-8')


def instruction_marker(address):
    return f'    // 0x{address:x}:'


# Um corpo entry_* e o FUN_* da mesma instrucao sao caminhos alternativos: o dispatcher salta
# para o corpo que register_functions.cpp associa ao pc. Por isso o window cobre os starts que
# ainda podem conter a instrucao alvo e bodies_at() filtra pela presenca do marcador.
ENTRY_START_WINDOW = 0x600


def load_registered_owners():
    owners = {}
    table = args.generated_dir / 'register_functions.cpp'
    if not table.exists():
        return owners
    pattern = re.compile(r'g_ps2RecompiledFunctionTable\[\d+\] = (\w+); // 0x([0-9a-fA-F]+)')
    for symbol, address in pattern.findall(table.read_text(encoding='utf-8-sig')):
        owners.setdefault(int(address, 16), symbol)
    return owners


REGISTERED_OWNERS = load_registered_owners()


def bodies_at(address, declared):
    """Corpos AOT que executam a instrucao em `address`.

    Patchar apenas o FUN_* deixa morto o caminho retomado pela gameplay: varios pcs da area de
    colisao pertencem a bodies entry_* registrados em register_functions.cpp, e a captura, a
    consulta e a liberacao precisam existir em todos eles.
    """
    marker = instruction_marker(address)
    candidates = [declared]
    owner = REGISTERED_OWNERS.get(address)
    if owner:
        candidates.append(args.generated_dir / f'{owner}.cpp')
    candidates.extend(
        args.generated_dir / f'entry_00{address - offset:06x}_0x{address - offset:x}.cpp'
        for offset in range(0, ENTRY_START_WINDOW, 4)
    )
    bodies = []
    for candidate in candidates:
        if candidate in bodies or not candidate.exists():
            if candidate is declared and not candidate.exists():
                raise AssertionError((str(candidate), 'missing declared AOT body'))
            continue
        text = candidate.read_text(encoding='utf-8-sig')
        if marker in text:
            bodies.append(candidate)
        elif candidate is declared:
            raise AssertionError((hex(address), declared.name, 'declared body lacks the instruction marker'))
    if not bodies:
        raise AssertionError((hex(address), declared.name, 'no AOT body executes this instruction'))
    return bodies


def instruction_block(text, address):
    start = text.index(instruction_marker(address))
    end = text.find('\n    // 0x', start)
    return start, len(text) if end < 0 else end


def collapse_repeats(text, line):
    # Um patch antigo podia inserir a linha em outro ponto do arquivo; reescrever o corpo a partir
    # de zero garante uma unica chamada por instrucao, independentemente de onde estava a copia.
    return text.replace(line, '')


def insert_before_instruction(address, declared, line):
    """Garante `line` exatamente uma vez, imediatamente antes da instrucao em cada corpo."""
    touched = []
    for body in bodies_at(address, declared):
        text = collapse_repeats(body.read_text(encoding='utf-8-sig'), line)
        start, end = instruction_block(text, address)
        body.write_text(text[:start] + line + text[start:], encoding='utf-8')
        touched.append(body.name)
    return touched


def patch_collision_sweep(source, register, read_addresses, zero_address=None,
                          loop_address=None, release_address=None):
    if zero_address is not None:
        pattern = re.compile(
            rf'(    // 0x{zero_address:x}:[^\n]*\n)( +)SET_GPR_(?:S32|U64)\(ctx, {register}, [^\n]*\);')
        for body in bodies_at(zero_address, source):
            text = body.read_text(encoding='utf-8-sig')
            updated, count = pattern.subn(rf'\g<1>\g<2>SET_GPR_S32(ctx, {register}, 0);', text, count=1)
            if count and updated != text:
                body.write_text(updated, encoding='utf-8')
    read_pattern = re.compile(
        rf'SET_GPR_ZE32\(ctx, (\d+), (?:\(uint16_t\)READ16\(ADD32\(GPR_U32\(ctx, {register}\), 0\)\)'
        rf'|runtime->collisionCandidateAt\(ctx, GPR_U32\(ctx, {register}\)(?:, rdram)?\))\);')
    for address in read_addresses:
        for body in bodies_at(address, source):
            text = body.read_text(encoding='utf-8-sig')
            start, end = instruction_block(text, address)
            block = text[start:end]

            def reroute(match):
                return (f'SET_GPR_ZE32(ctx, {match.group(1)}, '
                        f'runtime->collisionCandidateAt(ctx, GPR_U32(ctx, {register}), rdram));')

            updated = read_pattern.sub(reroute, block)
            if updated != block:
                body.write_text(text[:start] + updated + text[end:], encoding='utf-8')
    if loop_address is not None:
        for body in bodies_at(loop_address, source):
            text = body.read_text(encoding='utf-8-sig')
            if 'runtime->eeCheckpointDue()' in text:
                continue
            branch = f'            ctx->pc = 0x{loop_address:X}u;'
            check = '            if (runtime->eeCheckpointDue()) {\n                return;\n            }'
            if branch in text:
                text = text.replace(branch, branch + '\n' + check, 1)
            else:
                start, end = instruction_block(text, loop_address)
                text = text[:start] + '    if (runtime->eeCheckpointDue()) {\n        return;\n    }\n' + text[start:]
            if text != body.read_text(encoding='utf-8-sig'):
                body.write_text(text, encoding='utf-8')
    if release_address is not None:
        insert_before_instruction(release_address, source, '    runtime->releaseCollisionCandidates(ctx);\n')


sweep_sources = [
    ('FUN_0010c228_0x10c228.cpp', 19, (0x10c2c0, 0x10c2c8, 0x10c3a4), 0x10c29c, 0x10c2b8, 0x10c4ac),
    ('FUN_0010c908_0x10c908.cpp', 21, (0x10ca00, 0x10ca08, 0x10cae0), 0x10c9dc, 0x10c9f8, 0x10cc78),
]
for name, register, read_addresses, zero_address, loop_address, release_address in sweep_sources:
    patch_collision_sweep(args.generated_dir / name, register, read_addresses, zero_address,
                          loop_address, release_address)


def patch_spatial_candidates():
    collector = args.generated_dir / 'FUN_001ad6a0_0x1ad6a0.cpp'
    # The collector stores the list terminator at 0x1ada34, after this capture point, so the
    # runtime appends the terminator instead of copying the previous query's stale pointer.
    capture = ('    runtime->captureSpatialCandidates(ctx, rdram, 0x372318u, GPR_U32(ctx, 19),\n'
               '                                      ADD32(GPR_U32(ctx, 29), 0xd0u));\n')
    stale_capture = ('    runtime->captureSpatialCandidates(ctx, rdram, 0x372318u, GPR_U32(ctx, 19) + 1u,\n'
                     '                                      ADD32(GPR_U32(ctx, 29), 0xd0u));\n')
    capture_bodies = bodies_at(0x1ada04, collector)
    assert capture_bodies, (hex(0x1ada04), collector.name)
    for body in capture_bodies:
        text = body.read_text(encoding='utf-8-sig').replace(stale_capture, capture)
        if text != body.read_text(encoding='utf-8-sig'):
            body.write_text(text, encoding='utf-8')
    insert_before_instruction(0x1ada04, collector, capture)

    for name, register, addresses, release_address in (
        ('FUN_0010a038_0x10a038.cpp', 20, (0x10a338, 0x10a388), 0x10a398),
        ('FUN_001094f0_0x1094f0.cpp', 19, (0x109604, 0x109640), 0x1096f4),
    ):
        source = args.generated_dir / name
        old = f'READ32(ADD32(GPR_U32(ctx, {register}), 0))'
        stale = f'runtime->spatialCandidateAt(ctx, GPR_U32(ctx, {register}))'
        new = f'runtime->spatialCandidateAt(ctx, GPR_U32(ctx, {register}), rdram)'
        for address in addresses:
            for body in bodies_at(address, source):
                text = body.read_text(encoding='utf-8-sig')
                start, end = instruction_block(text, address)
                block = text[start:end]
                if old in block:
                    block = block.replace(old, new, 1)
                else:
                    assert stale in block or new in block, (hex(address), body.name, block)
                    block = block.replace(stale, new)
                if block != text[start:end]:
                    body.write_text(text[:start] + block + text[end:], encoding='utf-8')
        # The capture key is this frame's own SP, so the release must not shift it by the frame size.
        stale_release = '    runtime->releaseSpatialCandidates(ctx, ADD32(GPR_U32(ctx, 29), 0xd0u));\n'
        for body in bodies_at(release_address, source):
            text = body.read_text(encoding='utf-8-sig')
            if stale_release in text:
                body.write_text(text.replace(stale_release, '    runtime->releaseSpatialCandidates(ctx);\n'),
                                encoding='utf-8')
        insert_before_instruction(release_address, source, '    runtime->releaseSpatialCandidates(ctx);\n')


patch_spatial_candidates()

broadphase = args.generated_dir / 'FUN_0010e7d8_0x10e7d8.cpp'
text = broadphase.read_text(encoding='utf-8-sig')
if 'runtime->beginGuestCriticalSection();' not in text:
    marker = '    // 0x10e7d8:'
    assert marker in text, broadphase.name
    text = text.replace(marker, '    runtime->beginGuestCriticalSection();\n' + marker, 1)
if 'runtime->endGuestCriticalSection();' not in text:
    marker = '    // 0x10e834:'
    assert marker in text, broadphase.name
    text = text.replace(marker, '    runtime->endGuestCriticalSection();\n' + marker, 1)
if text != broadphase.read_text(encoding='utf-8-sig'):
    broadphase.write_text(text, encoding='utf-8')
# Somente o FUN_* abre e fecha a secao critica; um entry_0010e824 nao herda o begin correspondente
# e fechar ali descontaria m_guestCriticalDepth para underflow, desativando os checkpoints.
capture_line = ('    runtime->captureCollisionCandidates(ctx, rdram, GPR_U32(ctx, 2), GPR_U32(ctx, 3),\n'
                '                                        ADD32(GPR_U32(ctx, 29), 48));\n')
insert_before_instruction(0x10e824, broadphase, capture_line)

print(f'{len(records)} switch targets recovered from original ELF')
