#!/usr/bin/env python3
"""Quem chama FUN_00109f48 com direcao degenerada: separa o CSV por chamada.

Uso: python scripts/ray_caller_split.py <collision-events.csv> [<collision-events.csv> ...]

O emissor (ps2TraceTriangleTest em native/original/vu/include/ps2_collision_trace.h) grava:
  ra    = 0x10c354 fixo (a sonda esta logo apos o jal), por isso o "chamador" real e o par
          object=REG23 (s7 = descritor do grupo) + value0=pool (geom+0x30).
  velocity_* = $s5 = $a0 -> $vf4  = ORIGEM P do raio
  query_*    = float4 apontado por 0x88($sp) = $a1 -> $vf5 = DIRECAO d
  v0         = $vi2: 1 = o microcodigo aceitou
Bits sao impressos como hex para nao ler denormal como zero.
"""
import csv
import math
import struct
import sys


def bits(x):
    return f"{struct.unpack('<I', struct.pack('<f', x))[0]:08X}"


def load(path):
    rows = [r for r in csv.DictReader(open(path, newline="", encoding="utf-8", errors="replace"))
            if r["stage"] == "triangle_test"]
    return rows


def classify(r):
    d = tuple(float(r[f"query_{c}"]) for c in "xyzw")
    o = tuple(float(r[f"velocity_{c}"]) for c in "xyzw")
    dn = math.sqrt(sum(c * c for c in d[:3]))
    if not all(math.isfinite(v) for v in d):
        return "dir:NAO-FINITO", dn
    if dn == 0.0:
        return "dir:zero", dn
    if dn < 1e-20:
        return "dir:DENORMAL", dn
    if dn < 1e-3:
        return "dir:minusculo", dn
    if dn < 3.0:
        return "dir:unitario-ish", dn
    return "dir:grande", dn


def main(paths):
    for path in paths:
        rows = load(path)
        print(f"\n=== {path}  triangle_test={len(rows)}")
        if not rows:
            continue
        groups = {}
        for r in rows:
            kind, dn = classify(r)
            key = (r["object"], r["value0"], kind)
            g = groups.setdefault(key, {"n": 0, "hit": 0, "dn": [], "o": [], "d": []})
            g["n"] += 1
            g["hit"] += 1 if int(r["v0"], 16) else 0
            g["dn"].append(dn)
            g["o"].append(tuple(float(r[f"velocity_{c}"]) for c in "xyzw"))
            g["d"].append(tuple(float(r[f"query_{c}"]) for c in "xyzw"))
        print(f"distintos (grupo,pool,tipo) = {len(groups)}")
        for key, g in sorted(groups.items(), key=lambda kv: -kv[1]["n"])[:18]:
            obj, pool, kind = key
            print(f"  geom={obj} pool={pool} {kind}: n={g['n']} hits={g['hit']} "
                  f"|d|={min(g['dn']):.3e}..{max(g['dn']):.3e}")
            print(f"    dir[0]=({', '.join(bits(v) for v in g['d'][0])})")
            print(f"    org[0]=({', '.join(bits(v) for v in g['o'][0])})")
        # resumo agregado por tipo
        agg = {}
        for (obj, pool, kind), g in groups.items():
            a = agg.setdefault(kind, {"n": 0, "hit": 0, "geoms": set()})
            a["n"] += g["n"]
            a["hit"] += g["hit"]
            a["geoms"].add(obj)
        print("  agregado:")
        for kind, a in sorted(agg.items(), key=lambda kv: -kv[1]["n"]):
            print(f"    {kind}: n={a['n']} hits={a['hit']} grupos={len(a['geoms'])}")
        # origem: finita?
        bad = sum(1 for r in rows if not all(math.isfinite(float(r[f"velocity_{c}"])) for c in "xyzw"))
        tiny = sum(1 for r in rows
                   if all(math.isfinite(float(r[f"velocity_{c}"])) for c in "xyzw")
                   and math.sqrt(sum(float(r[f"velocity_{c}"]) ** 2 for c in "xyz")) < 1e-20)
        print(f"  origem P: nao-finita={bad} denormal/zero={tiny}")


if __name__ == "__main__":
    main(sys.argv[1:])
