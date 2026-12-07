"""Cruza as sondas de varredura (sweep_*/static_test_*/dynamic_test_*) com o chamador externo.

Uso: python scripts/sweep_cross.py <collision-events.csv>

A atribuicao he por sequencia: cada linha recebe o ra do marcador de consulta mais recente
(forward_collision_query ou collision_query_entry), ou "none" antes da primeira consulta. Precisou
ser assim porque as sondas dentro de FUN_001ab918 veem $ra ja sobrescrito pelo jal local, e a
coluna ra de static_test_return e sempre 0x0010a320 (o ultimo jal interno), nunca a chamada real.

Colunas: pc/ra/a0..a3/sp/v0/object/space/descriptor/value0..value2 vem em hex ("0x..");
position_*/result_*/motion_*/velocity_* ja sao floats decodificados pelo emitter (ponteiro lido
pelo emissor). Uma linha toda zero nesses campos significa "pointer era 0, nada foi lido".
"""
import csv
import struct
import sys
from collections import Counter, defaultdict

HEX_FIELDS = ('pc', 'ra', 'a0', 'a1', 'a2', 'a3', 'sp', 'v0', 'object', 'space',
              'descriptor', 'value0', 'value1', 'value2', 'caller', 'velocity_reg')
FLOAT_FIELDS = ('position', 'result', 'motion', 'velocity')


def u32(row, field):
    raw = row.get(field, '')
    if not raw:
        return 0
    try:
        return int(raw, 16) & 0xFFFFFFFF
    except ValueError:
        try:
            return int(raw) & 0xFFFFFFFF
        except ValueError:
            return 0


def f32(row, group, lane):
    raw = row.get(f'{group}_{lane}', '')
    if raw in (None, ''):
        return float('nan')
    try:
        return float(raw)
    except ValueError:
        return float('nan')


def f32_bits(row, group, lane):
    value = f32(row, group, lane)
    try:
        return struct.unpack('<I', struct.pack('<f', value))[0]
    except (OverflowError, struct.error):
        return 0


def main(path):
    with open(path, newline='') as handle:
        rows = list(csv.DictReader(handle))

    outer = 'none'
    per_outer = defaultdict(lambda: defaultdict(list))
    for row in rows:
        stage = row['stage']
        # collision_query_entry e a unica sonda cujo $ra ainda e o chamador de FUN_00203e68;
        # collision_query_raw / dynamic_query_entry ja veem $ra do jal interno.
        if stage in ('collision_query_entry', 'forward_collision_query'):
            outer = row['ra']
        per_outer[outer][stage].append(row)

    print('total de linhas no csv:', len(rows))

    def rate(bucket, stage):
        rows_of_stage = bucket[stage]
        good = sum(1 for r in rows_of_stage if u32(r, 'value0'))
        return f'{good}/{len(rows_of_stage)}'

    print('\n=== por chamador externo (ra de collision_query_entry) ===')
    header = (f"{'ra':>12} {'queries':>8} {'gate s5/s7/n':>22} {'sweep_static':>13} "
              f"{'sweep_dyn':>10} {'static_ret':>11} {'dyn_ret':>10}")
    print(header)
    order = sorted(per_outer, key=lambda k: -len(per_outer[k]['collision_query_entry']))
    for ra in order:
        bucket = per_outer[ra]
        if not bucket['collision_query_entry'] and not bucket['sweep_gate']:
            continue
        gates = Counter((f'{u32(r, "value0"):x}', f'{u32(r, "value1"):x}', f'{u32(r, "value2"):x}')
                        for r in bucket['sweep_gate'])
        gate_text = ','.join(f's5={a},s7={b},n={n}:{c}' for (a, b, n), c in gates.most_common(2)) or '-'
        print(f'{ra:>12} {len(bucket["collision_query_entry"]):>8} {gate_text:>22} '
              f'{rate(bucket, "sweep_static_v0"):>13} {rate(bucket, "sweep_dynamic_v0"):>10} '
              f'{rate(bucket, "static_test_return"):>11} {rate(bucket, "dynamic_test_return"):>10}')

    for ra in order:
        bucket = per_outer[ra]
        if not bucket['static_test_input']:
            continue
        returns = bucket['static_test_return']
        print(f'\n=== static_test_input de {ra} ===')
        for index, row in enumerate(bucket['static_test_input'][:14]):
            start = [f32(row, 'position', lane) for lane in 'xyzw']
            end = [f32(row, 'result', lane) for lane in 'xyzw']
            cands = [f32_bits(row, 'motion', lane) for lane in 'xyzw']
            verdict = f'{u32(returns[index], "value0"):x}' if index < len(returns) else '?'
            print(f'  #{index:>3} struct=0x{u32(row, "object"):08x} lista=0x{u32(row, "space"):08x} '
                  f'a2=0x{u32(row, "descriptor"):08x} n={u32(row, "value0")} flag={u32(row, "value1")} '
                  f'hw=0x{u32(row, "value2"):08x} '
                  f'inicio=({start[0]:.3f},{start[1]:.3f},{start[2]:.3f},{start[3]:.3f}) '
                  f'fim=({end[0]:.3f},{end[1]:.3f},{end[2]:.3f},{end[3]:.3f}) '
                  f'cands={[f"0x{c:08x}" for c in cands]} veredito={verdict}')

        lengths = []
        for row in bucket['static_test_input']:
            dx = f32(row, 'result', 'x') - f32(row, 'position', 'x')
            dy = f32(row, 'result', 'y') - f32(row, 'position', 'y')
            dz = f32(row, 'result', 'z') - f32(row, 'position', 'z')
            if dx == dx:
                lengths.append((dx * dx + dy * dy + dz * dz) ** 0.5)
        if lengths:
            lengths.sort()
            print(f'  |fim-inicio| min={lengths[0]:.3f} mediana={lengths[len(lengths) // 2]:.3f} '
                  f'max={lengths[-1]:.3f} n={len(lengths)}')
        counts = Counter(u32(r, 'value0') for r in bucket['static_test_input'])
        print('  n mais comum: ' + ', '.join(f'{k}:{v}' for k, v in counts.most_common(6)))
        print(f'  pares: static_test_input={len(bucket["static_test_input"])} '
              f'static_test_return={len(returns)}')

    for stage in ('sweep_gate', 'sweep_static_v0', 'sweep_dynamic_v0', 'static_test_input',
                  'dynamic_test_jalr'):
        rows_of_stage = [r for r in rows if r['stage'] == stage]
        if not rows_of_stage:
            print(f'\n{stage}: nenhuma linha')
            continue
        pcs = Counter(r['pc'] for r in rows_of_stage)
        print(f'\n{stage}: {len(rows_of_stage)} linhas em {dict(pcs.most_common(4))}')
        if stage == 'dynamic_test_jalr':
            targets = Counter(f'{u32(r, "value0"):08x}' for r in rows_of_stage)
            print('  alvos virtuais: ' + ', '.join(f'0x{k}: {v}' for k, v in targets.most_common(8)))


if __name__ == '__main__':
    main(sys.argv[1])
