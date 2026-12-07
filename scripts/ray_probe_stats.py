#!/usr/bin/env python3
"""Analisa os dois vetores que decidem o ray/triangle do VU0 numa CSV de collision-events.

Uso: python scripts/ray_probe_stats.py <collision-events.csv>

Semântica (confirmada por leitura, scripts em ps2TraceTriangleTest):
  velocity_* = $s5 = $a0 de FUN_00109f48 -> $vf4 = ORIGEM P do raio (pc_07F8 faz vf13=vf4-vf6)
  query_*    = *(0x88($sp)) = $a1        -> $vf5 = DIREÇÃO d (pc_0808/0810 cruzam vf5 com vf10)
  v0         = $vi2 depois do vcallms 0x7E8: 1 = tocou, 0 = não
"""
import csv
import math
import sys


def v4(row, base):
    return tuple(float(row[f"{base}_{c}"]) for c in "xyzw")


def main(path):
    rows = [r for r in csv.DictReader(open(path, newline="", encoding="utf-8", errors="replace"))
            if r["stage"] == "triangle_test"]
    print(f"triangle_test={len(rows)}")
    if not rows:
        return
    for label, base in (("ORIGIN($vf4/$s5)", "velocity"), ("DIR($vf5/0x88sp)", "query")):
        vals = [v4(r, base) for r in rows]
        finite = [q for q in vals if all(math.isfinite(x) for x in q)]
        print(f"{label}: finitos={len(finite)}/{len(vals)}")
        if not finite:
            continue
        xyz = [q[:3] for q in finite]
        norms = [math.sqrt(sum(c * c for c in q)) for q in xyz]
        zeros = sum(1 for n in norms if n == 0.0)
        w = [q[3] for q in finite]
        print(f"  |d| min={min(norms):.4f} med={sorted(norms)[len(norms)//2]:.4f} max={max(norms):.4f} "
              f"zerados={zeros}/{len(norms)}")
        print(f"  w min={min(w):.6g} max={max(w):.6g}")
        print(f"  exemplo={tuple(round(c, 4) for c in xyz[0])} |w|={finite[0][3]:.6g}")

    hits = [r for r in rows if int(r["v0"], 16) != 0]
    print(f"hits={len(hits)}")
    for r in hits[:6]:
        o, d = v4(r, "velocity"), v4(r, "query")
        print(f"  HIT seq={r['seq']} o={tuple(round(c, 3) for c in o)} "
              f"d={tuple(round(c, 4) for c in d)} |d|={math.sqrt(sum(c*c for c in d[:3])):.4f}")
    # correlacao: modulo da direcao em hits vs misses
    for name, bucket in (("HIT", hits), ("MISS", [r for r in rows if int(r["v0"], 16) == 0])):
        ns = []
        for r in bucket:
            d = v4(r, "query")[:3]
            n = math.sqrt(sum(c * c for c in d))
            if math.isfinite(n):
                ns.append(n)
        if ns:
            print(f"{name}: |dir| n={len(ns)} p0={min(ns):.4f} "
                  f"med={sorted(ns)[len(ns)//2]:.4f} p100={max(ns):.4f}")


if __name__ == "__main__":
    main(sys.argv[1])
