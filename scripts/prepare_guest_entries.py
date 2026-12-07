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


def patch_collision_diagnostics():
    probes = {
        'FUN_00197450_0x197450.cpp': [
            (0x197574, 'ps2TraceCollisionEvent(rdram, ctx, "loader_block", GPR_U32(ctx, 18), 0, GPR_U32(ctx, 19), READ32(ADD32(GPR_U32(ctx, 19), 4)), READ32(ADD32(GPR_U32(ctx, 19), 8)), READ32(ADD32(GPR_U32(ctx, 19), 12)));'),
            (0x1975bc, 'ps2TraceCollisionEvent(rdram, ctx, "loader_descriptor", GPR_U32(ctx, 18), 0, ADD32(READ32(ADD32(GPR_U32(ctx, 18), 140)), GPR_U32(ctx, 16)), GPR_U32(ctx, 17), READ32(ADD32(GPR_U32(ctx, 18), 136)));'),
            (0x1975fc, 'ps2TraceCollisionEvent(rdram, ctx, "loader_failed", GPR_U32(ctx, 18));'),
            (0x197610, 'ps2TraceCollisionEvent(rdram, ctx, "loader_return", GPR_U32(ctx, 18), 0, 0, GPR_U32(ctx, 2));'),
        ],
        'FUN_00192660_0x192660.cpp': [
            (0x1926d8, 'ps2TraceCollisionEvent(rdram, ctx, "space_create", GPR_U32(ctx, 18), GPR_U32(ctx, 18), 0, READ32(ADD32(GPR_U32(ctx, 18), 4032)), READ32(ADD32(GPR_U32(ctx, 18), 4036)), READ32(ADD32(GPR_U32(ctx, 18), 4040)));'),
        ],
        'FUN_001094f0_0x1094f0.cpp': [
            # Fim do laco que percorre a lista do grid (0x109604..0x109644) e unico ponto do
            # caminho que roda uma vez por consulta: $s3 saiu cursor advancement, entao
            # (objeto - 0x372318) / 4 = iteracoes reais. Compara com o total de
            # "spatial_candidates" para separar lista cortada por ponteiro nulo do gate
            # virtual em 0x109624 que devolve zero e descarta o candidato sem registrar.
            (0x109650, 'ps2TraceCollisionEvent(rdram, ctx, "grid_gate_exit", GPR_U32(ctx, 19), GPR_U32(ctx, 20), FAST_READ32(0x2FE4D8u), READ32(ADD32(GPR_U32(ctx, 20), 4032)), READ32(ADD32(GPR_U32(ctx, 20), 4036)), GPR_U32(ctx, 16));'),
        ],
        'FUN_00109700_0x109700.cpp': [
            (0x109738, 'ps2TraceCollisionEvent(rdram, ctx, "space_register_static", GPR_U32(ctx, 5), GPR_U32(ctx, 4), 0, GPR_U32(ctx, 6), GPR_U32(ctx, 2), READ32(ADD32(GPR_U32(ctx, 4), 4040)));'),
        ],
        'FUN_00109740_0x109740.cpp': [
            (0x109798, 'ps2TraceCollisionEvent(rdram, ctx, "space_register_dynamic", GPR_U32(ctx, 17), GPR_U32(ctx, 16), 0, GPR_U32(ctx, 4), READ32(ADD32(GPR_U32(ctx, 16), 4040)));'),
        ],
        'entry_002116bc_0x2116bc.cpp': [
            (0x21179c, 'ps2TraceCollisionEvent(rdram, ctx, "space_select", GPR_U32(ctx, 18), GPR_U32(ctx, 3), 0, READ32(ADD32(GPR_U32(ctx, 3), 4032)), READ32(ADD32(GPR_U32(ctx, 3), 4036)), READ32(ADD32(GPR_U32(ctx, 3), 4040)));'),
        ],
        'FUN_001e2df0_0x1e2df0.cpp': [
            (0x1e2e50, 'ps2TraceCollisionEvent(rdram, ctx, "query_create", GPR_U32(ctx, 16), 0, 0, GPR_U32(ctx, 17), GPR_U32(ctx, 5), GPR_U32(ctx, 6));'),
            (0x1e2e58, 'ps2TraceCollisionEvent(rdram, ctx, "query_created", GPR_U32(ctx, 16), 0, 0, GPR_U32(ctx, 2));'),
        ],
        'FUN_00214690_0x214690.cpp': [
            (0x2146f0, 'ps2TraceCollisionEvent(rdram, ctx, "skater_create", GPR_U32(ctx, 17), GPR_U32(ctx, 2), 0, READ32(ADD32(GPR_U32(ctx, 17), 8)), 0, 0, ADD32(GPR_U32(ctx, 17), 80));'),
        ],
        'FUN_001ede98_0x1ede98.cpp': [
            (0x1edecc, 'ps2TraceCollisionEvent(rdram, ctx, "movement_entry", GPR_U32(ctx, 20), 0, 0, ps2CollisionFloatBits(ctx->f[21]), ps2CollisionFloatBits(ctx->f[20]), 0, ADD32(GPR_U32(ctx, 20), 80));'),
            (0x1ee0a0, 'ps2TraceCollisionEvent(rdram, ctx, "movement_direct_test", GPR_U32(ctx, 20), 0, 0, GPR_U32(ctx, 8), GPR_U32(ctx, 9), 0, GPR_U32(ctx, 4), 0, GPR_U32(ctx, 5));'),
            (0x1ee0a8, 'ps2TraceCollisionEvent(rdram, ctx, "movement_direct_result", GPR_U32(ctx, 20), 0, 0, GPR_U32(ctx, 2), READ32(ADD32(GPR_U32(ctx, 29), 304)), 0, ADD32(GPR_U32(ctx, 20), 80));'),
            (0x1ee104, 'ps2TraceCollisionEvent(rdram, ctx, "movement_direct_hit", GPR_U32(ctx, 20), 0, 0, 1, 0, 0, ADD32(GPR_U32(ctx, 20), 80));'),
            (0x1ee174, 'ps2TraceCollisionEvent(rdram, ctx, "movement_dynamic_result", GPR_U32(ctx, 20), 0, 0, GPR_U32(ctx, 2), GPR_U32(ctx, 19), 0, ADD32(GPR_U32(ctx, 20), 80));'),
            (0x1ee334, 'ps2TraceCollisionEvent(rdram, ctx, "movement_dynamic_hit", GPR_U32(ctx, 20), 0, 0, 1, GPR_U32(ctx, 19), 0, ADD32(GPR_U32(ctx, 20), 80));'),
            (0x1ee3a4, 'ps2TraceCollisionEvent(rdram, ctx, "movement_return", GPR_U32(ctx, 20), 0, 0, GPR_U32(ctx, 2), 0, 0, ADD32(GPR_U32(ctx, 20), 80));'),
        ],
        'FUN_001ab918_0x1ab918.cpp': [
            (0x1ab958, 'ps2TraceCollisionEvent(rdram, ctx, "dynamic_query_entry", GPR_U32(ctx, 17), 0, 0, GPR_U32(ctx, 23), GPR_U32(ctx, 21), 0, GPR_U32(ctx, 17), 0, GPR_U32(ctx, 23), READ32(ADD32(GPR_U32(ctx, 29), 32)));'),
            (0x1ab9d0, 'ps2TraceCollisionEvent(rdram, ctx, "dynamic_query_space", GPR_U32(ctx, 17), GPR_U32(ctx, 18), 0, READ32(ADD32(GPR_U32(ctx, 17), 212)), FAST_READ32(0x2FE4D8u), 0, GPR_U32(ctx, 17));'),
            # $s5 (= $a2 do caller) escolhe o teste: 0 cai em FUN_0010a038 + FUN_0010a3f8, !=0 cai em
            # FUN_0010a3c8/FUN_0010a820. Os tres pontos abaixo separam qual teste roda e o que ele devolve.
            (0x1ab9e8, 'ps2TraceCollisionEvent(rdram, ctx, "sweep_gate", GPR_U32(ctx, 17), GPR_U32(ctx, 20), 0, GPR_U32(ctx, 21), GPR_U32(ctx, 23), GPR_U32(ctx, 18), GPR_U32(ctx, 17), ADD32(GPR_U32(ctx, 17), 16));'),
            (0x1aba28, 'ps2TraceCollisionEvent(rdram, ctx, "sweep_static_v0", GPR_U32(ctx, 17), 0, 0, GPR_U32(ctx, 2), GPR_U32(ctx, 21), GPR_U32(ctx, 22), GPR_U32(ctx, 16), ADD32(GPR_U32(ctx, 29), 0));'),
            (0x1aba48, 'ps2TraceCollisionEvent(rdram, ctx, "sweep_all_v0", GPR_U32(ctx, 17), 0, 0, GPR_U32(ctx, 2), GPR_U32(ctx, 21), GPR_U32(ctx, 22), GPR_U32(ctx, 16), ADD32(GPR_U32(ctx, 29), 0));'),
            (0x1aba88, 'ps2TraceCollisionEvent(rdram, ctx, "sweep_dynamic_v0", GPR_U32(ctx, 17), 0, 0, GPR_U32(ctx, 2), GPR_U32(ctx, 21), GPR_U32(ctx, 22), GPR_U32(ctx, 16), ADD32(GPR_U32(ctx, 29), 0));'),
            (0x1abb34, 'ps2TraceCollisionEvent(rdram, ctx, "dynamic_query_return", GPR_U32(ctx, 17), 0, 0, GPR_U32(ctx, 4), READ32(ADD32(GPR_U32(ctx, 17), 192)), GPR_U32(ctx, 22), GPR_U32(ctx, 17));'),
        ],
        'FUN_0010a038_0x10a038.cpp': [
            # $s1 = $a0 de entrada (o quadro com os 8 floats do segmento copiado por FUN_001ab918),
            # $s3 = $a1 (a lista de candidatos, struct+0x30), $s2 = $a3. Usar $a0/$a1 aqui estaria errado:
            # 0x10a05c/0x10a064 os reatribuem para o frame local e para $s1 antes deste ponto.
            (0x10a078, 'ps2TraceCollisionEvent(rdram, ctx, "static_test_input", GPR_U32(ctx, 17), GPR_U32(ctx, 19), GPR_U32(ctx, 6), GPR_U32(ctx, 18), GPR_U32(ctx, 21), FAST_READ32(0x2FE4E8u), GPR_U32(ctx, 17), ADD32(GPR_U32(ctx, 17), 16), GPR_U32(ctx, 19));'),
            # 0x10a114: bnez $s5 decide a grade. $s5 != 0 (caixa do segmento em 0x0/0x10($sp) contida na
            # caixa do espaco $s2) percorre a lista em $s2+0x20 e nao chama FUN_001ad6a0.
            (0x10a114, 'ps2TraceCollisionEvent(rdram, ctx, "static_grid_gate", GPR_U32(ctx, 17), GPR_U32(ctx, 19), GPR_U32(ctx, 18), GPR_U32(ctx, 21), GPR_U32(ctx, 18) ? READ32(ADD32(GPR_U32(ctx, 18), 4036)) : 0u, 0, GPR_U32(ctx, 29), ADD32(GPR_U32(ctx, 29), 16), GPR_U32(ctx, 18), READ32(ADD32(GPR_U32(ctx, 29), 64)), GPR_U32(ctx, 18) ? ADD32(GPR_U32(ctx, 18), 16) : 0u);'),
            # 2) ponteiros das duas listas que o teste estatico pode percorrer.
            (0x10a258, 'ps2TraceSpaceList(rdram, ctx);'),
            (0x10a338, 'ps2TraceGridList(rdram, ctx, runtime);'),
            (0x10a398, 'ps2TraceCollisionEvent(rdram, ctx, "static_test_return", GPR_U32(ctx, 22), GPR_U32(ctx, 18), 0, GPR_U32(ctx, 22), GPR_U32(ctx, 19), 0, GPR_U32(ctx, 17));'),
        ],
        'FUN_0010a3f8_0x10a3f8.cpp': [
            # 0x10a7ac e o PRIMEIRO jalr do teste dinamico: $v0 = *(*(obj+0xC)+0x7C). Em 140.564 linhas
            # de 07/12 o segundo jalr (0x10a7c8) nunca executou, ou seja, este metodo devolve 0 e o
            # beql de 0x10a7b4 pula o teste real. $v1 = a vtable; se for 0, o alvo e a RAM 0x7C.
            (0x10a7ac, 'ps2TraceCollisionEvent(rdram, ctx, "dynamic_test_vmethod", GPR_U32(ctx, 16), GPR_U32(ctx, 3), 0, GPR_U32(ctx, 2), READ16(ADD32(GPR_U32(ctx, 3), 120)), GPR_U32(ctx, 19), GPR_U32(ctx, 4), ADD32(GPR_U32(ctx, 29), 48));'),
            # $v0 aqui ja e o alvo do jalr (lw $v0,0x5C($v1) em 0x10a7c4): registra o metodo virtual
            # resolvido, porque o teste dinamico devolve 0 em todas as chamadas de todas as builds.
            (0x10a7c8, 'ps2TraceCollisionEvent(rdram, ctx, "dynamic_test_jalr", GPR_U32(ctx, 16), GPR_U32(ctx, 3), 0, GPR_U32(ctx, 2), GPR_U32(ctx, 21), GPR_U32(ctx, 19), GPR_U32(ctx, 4));'),
            (0x10a7f4, 'ps2TraceCollisionEvent(rdram, ctx, "dynamic_test_return", GPR_U32(ctx, 21), GPR_U32(ctx, 19), 0, GPR_U32(ctx, 21), GPR_U32(ctx, 18));'),
        ],
        'FUN_001ad6a0_0x1ad6a0.cpp': [
            # 0x2FE4E8 so recebe store quando global < $s3 (0x1ad9c0/0x1ad9cc): e marca de
            # maximo, nunca o total desta varredura. O que a sessao de 0.6.0 precisa mostrar
            # sao os valores vivos: $s3, o ponteiro da grade e as dimensoes dela.
            (0x1ada04, 'ps2TraceCollisionEvent(rdram, ctx, "spatial_candidates", GPR_U32(ctx, 19), FAST_READ32(0x2FE4D8u), GPR_U32(ctx, 18), READ32(ADD32(GPR_U32(ctx, 18), 40)), READ32(ADD32(GPR_U32(ctx, 18), 44)), FAST_READ32(0x2FE4E4u), 0, 0, 0, READ32(ADD32(GPR_U32(ctx, 29), 64)));'),
        ],
        'FUN_0010e7d8_0x10e7d8.cpp': [
            (0x10e824, 'ps2TraceCollisionEvent(rdram, ctx, "broadphase_candidates", 0, 0, 0, GPR_U32(ctx, 3), GPR_U32(ctx, 2));'),
        ],
        'FUN_0010c228_0x10c228.cpp': [
            (0x10c298, 'ps2TraceCollisionEvent(rdram, ctx, "sweep_candidates", GPR_U32(ctx, 23), 0, READ32(ADD32(GPR_U32(ctx, 23), 8)), GPR_U32(ctx, 3));'),
            # 0x10c34c jal func_109F48 / 0x10c354 beqz $v0: e aqui que ~600 mil testes por sessao
            # viram ~20 mil acertos. FUN_00109f48 so carrega cinco float4 em VU0 e o veredito vem do
            # microcodigo vcallms 0x7E8, entao a sonda grava os cinco (vertices $s0/$s1/$s2, $s5 e o
            # slot 0x88($sp) que foi $a1), o candidato do snapshot e os indices do registro.
            (0x10c354, 'ps2TraceTriangleTest(rdram, ctx, READ32(ADD32(GPR_U32(ctx, 23), 8)), Ps2CollisionTrace::traceRequested() ? runtime->collisionCandidateAt(ctx, GPR_U32(ctx, 19), rdram) : 0u, READ32(ADD32(GPR_U32(ctx, 29), 136)));'),
        ],
        'FUN_0010c908_0x10c908.cpp': [
            (0x10c9d8, 'ps2TraceCollisionEvent(rdram, ctx, "sweep_candidates", GPR_U32(ctx, 19), 0, READ32(ADD32(GPR_U32(ctx, 19), 8)), GPR_U32(ctx, 3));'),
        ],
        'FUN_00109f48_0x109f48.cpp': [
            (0x109f64, 'ps2TraceVuCollision(rdram, ctx, "vu0_collision_result");'),
        ],
        'FUN_00109c10_0x109c10.cpp': [
            (0x109e8c, 'ps2TraceCollisionEvent(rdram, ctx, "narrowphase_mask", GPR_U32(ctx, 16), 0, GPR_U32(ctx, 19), GPR_U32(ctx, 23), GPR_U32(ctx, 17), READ16(ADD32(GPR_U32(ctx, 16), 56)));'),
            (0x109f0c, 'ps2TraceCollisionEvent(rdram, ctx, "narrowphase_return", GPR_U32(ctx, 16), 0, GPR_U32(ctx, 19), GPR_U32(ctx, 23), GPR_U32(ctx, 17), READ16(ADD32(GPR_U32(ctx, 16), 58)));'),
        ],
        'FUN_001f9ef8_0x1f9ef8.cpp': [
            (0x1f9f40, 'ps2TraceCollisionEvent(rdram, ctx, "game_skater_dispatch", GPR_U32(ctx, 17), 0, 0, GPR_U32(ctx, 2), READ32(ADD32(GPR_U32(ctx, 17), 14916)), 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 17), 1792, 16), ps2CollisionStateAt(rdram, GPR_U32(ctx, 17), 1792, 96), ps2CollisionStateAt(rdram, GPR_U32(ctx, 17), 1792, 32));'),
        ],
        'FUN_002115f0_0x2115f0.cpp': [
            (0x211600, 'ps2TraceCollisionEvent(rdram, ctx, "skater_update_entry", GPR_U32(ctx, 4), 0, 0, READ32(ADD32(GPR_U32(ctx, 4), 14916)), 0, 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 16), ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 96), ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 32));'),
        ],
        'FUN_00207820_0x207820.cpp': [
            (0x208010, 'ps2TraceCollisionEvent(rdram, ctx, "forward_collision_call", GPR_U32(ctx, 17), 0, 0, READ32(ADD32(GPR_U32(ctx, 22), 4)), 0, 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 17), 1792, 16), ps2CollisionStateAt(rdram, GPR_U32(ctx, 17), 1792, 96), ps2CollisionStateAt(rdram, GPR_U32(ctx, 17), 1792, 32));'),
        ],
        'FUN_00204ab8_0x204ab8.cpp': [
            (0x204ad8, 'ps2TraceCollisionEvent(rdram, ctx, "forward_collision_entry", GPR_U32(ctx, 4), 0, 0, READ32(ADD32(GPR_U32(ctx, 4), 14916)), 0, 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 16), ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 32), ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 64));'),
            (0x204b80, 'ps2TraceCollisionEvent(rdram, ctx, "forward_collision_delta", GPR_U32(ctx, 18), 0, 0, ps2CollisionFloatBits(ctx->f[0]), 0, 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 18), 1792, 16), ps2CollisionStateAt(rdram, GPR_U32(ctx, 18), 1792, 32), ps2CollisionStateAt(rdram, GPR_U32(ctx, 18), 1792, 64));'),
            (0x204d60, 'ps2TraceCollisionEvent(rdram, ctx, "forward_collision_query", GPR_U32(ctx, 18), ADD32(GPR_U32(ctx, 18), 14992), 16, GPR_U32(ctx, 2), 0, 0, ADD32(GPR_U32(ctx, 18), 14960), ADD32(GPR_U32(ctx, 18), 14992), ps2CollisionStateAt(rdram, GPR_U32(ctx, 18), 1792, 64));'),
            (0x204e20, 'ps2TraceCollisionEvent(rdram, ctx, "forward_collision_adjust", GPR_U32(ctx, 18), 0, 0, 1, 0, 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 18), 1792, 16), ADD32(GPR_U32(ctx, 29), 64), ps2CollisionStateAt(rdram, GPR_U32(ctx, 18), 1792, 32), 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 18), 1792, 64));'),
            (0x204e38, 'ps2TraceCollisionEvent(rdram, ctx, "forward_collision_result", GPR_U32(ctx, 18), 0, 0, GPR_U32(ctx, 2), 0, 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 18), 1792, 16), GPR_U32(ctx, 2), ps2CollisionStateAt(rdram, GPR_U32(ctx, 18), 1792, 32), 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 18), 1792, 64));'),
        ],
        'FUN_00203e68_0x203e68.cpp': [
            (0x203e88, 'ps2TraceCollisionEvent(rdram, ctx, "collision_query_entry", GPR_U32(ctx, 19), GPR_U32(ctx, 18), 0, GPR_U32(ctx, 17), GPR_U32(ctx, 16), 0, ADD32(GPR_U32(ctx, 19), 14960), ADD32(GPR_U32(ctx, 19), 14976), ps2CollisionStateAt(rdram, GPR_U32(ctx, 19), 1792, 32), 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 19), 1792, 64));'),
            (0x203ec4, 'ps2TraceCollisionEvent(rdram, ctx, "collision_query_raw", GPR_U32(ctx, 19), GPR_U32(ctx, 18), 0, GPR_U32(ctx, 2), READ32(ADD32(GPR_U32(ctx, 18), 192)), 0, GPR_U32(ctx, 18), ADD32(GPR_U32(ctx, 18), 96));'),
            (0x203f04, 'ps2TraceCollisionEvent(rdram, ctx, "collision_query_flags", GPR_U32(ctx, 19), GPR_U32(ctx, 18), 0, GPR_U32(ctx, 20), GPR_U32(ctx, 2), 0, GPR_U32(ctx, 18));'),
            (0x203fcc, 'ps2TraceCollisionEvent(rdram, ctx, "collision_query_return", GPR_U32(ctx, 19), GPR_U32(ctx, 18), 0, GPR_U32(ctx, 20), GPR_U32(ctx, 17), READ32(ADD32(GPR_U32(ctx, 19), 15452)), GPR_U32(ctx, 18), ADD32(GPR_U32(ctx, 18), 96));'),
        ],
        'FUN_00204268_0x204268.cpp': [
            (0x20428c, 'ps2TraceCollisionEvent(rdram, ctx, "forward_collision_geometry", GPR_U32(ctx, 4), 0, GPR_U32(ctx, 6), GPR_U32(ctx, 5), 0, 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 16), GPR_U32(ctx, 5), ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 32), 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 64));'),
        ],
        'FUN_00202978_0x202978.cpp': [
            (0x20298c, 'ps2TraceCollisionEvent(rdram, ctx, "ground_snap_entry", GPR_U32(ctx, 4), 0, 0, 0, 0, 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 16), ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 96), ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 32), 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 64));'),
        ],
        'FUN_00208480_0x208480.cpp': [
            (0x2090dc, 'ps2TraceCollisionEvent(rdram, ctx, "collision_height_call", GPR_U32(ctx, 18), 0, 0, READ32(ADD32(GPR_U32(ctx, 18), 14916)), 0, 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 18), 1792, 16), GPR_U32(ctx, 5), ps2CollisionStateAt(rdram, GPR_U32(ctx, 18), 1792, 32));'),
            (0x2090e4, 'ps2TraceCollisionEvent(rdram, ctx, "collision_height_return", GPR_U32(ctx, 18), 0, 0, GPR_U32(ctx, 2), 0, 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 18), 1792, 16), GPR_U32(ctx, 2), ps2CollisionStateAt(rdram, GPR_U32(ctx, 18), 1792, 32));'),
        ],
        'FUN_00205198_0x205198.cpp': [
            (0x2051c0, 'ps2TraceCollisionEvent(rdram, ctx, "collision_height_entry", GPR_U32(ctx, 4), 0, 0, 0, GPR_U32(ctx, 5), 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 16), GPR_U32(ctx, 5), ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 32), 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 4), 1792, 64));'),
        ],
        'FUN_001cb200_0x1cb200.cpp': [
            (0x1cb248, 'ps2TraceCollisionEvent(rdram, ctx, "local_skater_candidate", GPR_U32(ctx, 2), 0, 0, READ32(ADD32(GPR_U32(ctx, 2), 14928)), GPR_U32(ctx, 5), 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 2), 1792, 16), ps2CollisionStateAt(rdram, GPR_U32(ctx, 2), 1792, 96), ps2CollisionStateAt(rdram, GPR_U32(ctx, 2), 1792, 32), 0, ps2CollisionStateAt(rdram, GPR_U32(ctx, 2), 1792, 64));'),
        ],
    }
    for name, entries in probes.items():
        source = args.generated_dir / name
        for address, call in entries:
            stage_match = re.search(r'"([^"]+)"', call)
            stage = stage_match.group(1) if stage_match else 'vu0_collision_result'
            strip = [r'^\s*ps2Trace\w*\([^\n]*"' + re.escape(stage) + r'"[^\n]*\);[^\n]*\n']
            if not stage_match:
                # Sondas que delegam para um helper (ps2TraceTriangleTest) nao carregam o nome do
                # stage na linha injetada, entao o filtro por literal nunca as encontraria e cada
                # execucao deste script empilharia uma copia. Pelo nome do helper identifica-se a
                # chamada sem alcancar as ps2TraceCollisionEvent de outros estagios.
                helper = re.match(r'\s*(ps2Trace\w*)\(', call)
                if helper:
                    strip.append(r'^\s*' + re.escape(helper.group(1)) + r'\([^\n]*\);[^\n]*\n')
            existing = re.compile('|'.join(strip), re.MULTILINE)
            # O probe precisa existir em todo corpo que executa a instrucao, senao o log fica mudo
            # exatamente no caminho entry_* que a gameplay usa.
            for body in bodies_at(address, source):
                text = body.read_text(encoding='utf-8-sig')
                text = text.replace('#include "runtime/ps2_collision_trace.h"', '#include "ps2_collision_trace.h"')
                text, _ = existing.subn('', text)
                start, end = instruction_block(text, address)
                text = text[:start] + '    ' + call + '\n' + text[start:]
                if '#include "ps2_collision_trace.h"' not in text:
                    include = '#include "ps2_runtime.h"'
                    assert include in text, body.name
                    text = text.replace(include, include + '\n#include "ps2_collision_trace.h"', 1)
                if text != body.read_text(encoding='utf-8-sig'):
                    body.write_text(text, encoding='utf-8')


patch_collision_diagnostics()

print('collision sweep patches and diagnostics applied' if args.patch_collision_only else f'{len(records)} switch targets recovered from original ELF')
