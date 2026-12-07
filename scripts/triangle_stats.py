#!/usr/bin/env python3
"""Estatisticas das linhas triangle_test (sonda em 0x10c354).

Uso: python scripts/triangle_stats.py <collision-events.csv>

Colunas usadas, conforme o emissor ps2TraceTriangleTest (reescrito em 07/12 depois do smoke):
  v0         = veredito vivo de FUN_00109f48 (0 = teste negou)
  object     = ponteiro da geometria
  descriptor = *(u8*)(geom+0x0A) = flag do formato de indice (0 -> u16 em +4/+6/+8, stride 12;
               senao -> u8 em +4/+5/+6, stride 8)
  value0     = pool = *(geom+0x30)
  value1     = candidato u16 que o laco leu do snapshot do host (collisionCandidateAt)
  value2     = i0 | i1<<8 | i2<<16 = os tres indices relidos do registro no formato da flag
  position/result/motion = float4 desempacotados de $s0/$s1/$s2 = os 3 vertices (pool + indice*16)
  velocity   = float4 desempacotado de $s5 = o segmento que a varredura passou em $a0
Antes desta reescrita value0 era o cursor $s3 (offset do laco, 0..56) e value1 um peek16 no mesmo
offset, que lia RAM em endereco baixo e devolvia sempre 0: esses dois valores no CSV do smoke
(analysis/smoke-triangle-20261207) nao sao evidência de indice.
"""
import csv
import math
import sys


def f4(row, base):
    return [float(row[f"{base}_{c}"]) for c in "xyzw"]


def main(path):
    rows = list(csv.DictReader(open(path, newline="", encoding="utf-8", errors="replace")))
    stages = {}
    for r in rows:
        stages[r["stage"]] = stages.get(r["stage"], 0) + 1
    print(f"total={len(rows)} triangle_test={len([r for r in rows if r['stage']=='triangle_test'])}")
    print("stages:", sorted(stages.items(), key=lambda kv: -kv[1]))
    tri = [r for r in rows if r["stage"] == "triangle_test"]
    if not tri:
        return
    hits = [r for r in tri if int(r["v0"], 16) != 0]
    misses = [r for r in tri if int(r["v0"], 16) == 0]
    print(f"hits={len(hits)} misses_sampled={len(misses)}")

    for name, bucket in (("HIT", hits), ("MISS", misses)):
        if not bucket:
            continue
        flags = {}
        finite = 0
        dists = []
        for r in bucket:
            flags[r["descriptor"]] = flags.get(r["descriptor"], 0) + 1
            pa, pb, pc = f4(r, "position"), f4(r, "result"), f4(r, "motion")
            seg = f4(r, "velocity")
            c = [(pa[i] + pb[i] + pc[i]) / 3.0 for i in range(3)]
            s = [seg[0], seg[1], seg[2]]
            if not all(math.isfinite(v) for v in c + s):
                continue
            finite += 1
            dists.append(math.dist(c, s))
        print(f"{name}: flag_dist={flags} vertices_finitos={finite}/{len(bucket)} "
              f"centroid->box[0..2]: n={len(dists)} min={min(dists) if dists else -1:.3f} "
              f"med={sorted(dists)[len(dists)//2] if dists else -1:.3f} max={max(dists) if dists else -1:.3f}")

    geos = {}
    for r in tri:
        geos[r["object"]] = geos.get(r["object"], 0) + 1
    print(f"geometrias_distintas={len(geos)} top={sorted(geos.items(), key=lambda kv: -kv[1])[:6]}")
    for r in hits[:8]:
        print("HIT row:", r["seq"], r["pc"], r["object"], r["descriptor"], r["value1"], r["value2"],
              r["position_x"], r["position_y"], r["position_z"], r["result_x"], r["motion_x"], r["velocity_x"])
    for r in misses[-8:]:
        print("MISS row:", r["seq"], r["pc"], r["object"], r["descriptor"], r["value1"], r["value2"],
              r["position_x"], r["position_y"], r["position_z"], r["result_x"], r["motion_x"], r["velocity_x"])


if __name__ == "__main__":
    main(sys.argv[1])
