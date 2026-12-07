#!/usr/bin/env python3
"""Cruza os corpos entry_* órfãos do censo com os blocos quentes dos logs.

Reconstrui a populacao de scripts/fnptr_prologue_census.py (corpos entry_* fora
de toda FUN_ do Ghidra e sem prologo reconhecida) e soma as linhas
[hang-hot-time] de todo .log conservado em analysis/, por endereco.  E a
procedencia da tabela de ms acumulados da secao "Censo de alcancabilidade dos
alvos de despacho" de docs/historico-tecnico.md.

Uso: python scripts/fnptr_hot_cross.py
"""
import collections
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fnptr_prologue_census as m  # noqa: E402

blob, segs = m.load_elf(os.path.join(ROOT, "original", "extracted", "SLUS_206.07"))

# 1) reconstroi a populacao do censo: corpos entry_* fora de toda FUN_ do Ghidra e sem prologo
names, ranges = {}, []
for line in open(m.FUNCS, encoding="utf-8").read().splitlines()[1:]:
    c = line.split("\t")
    if len(c) >= 3:
        a = m.norm(c[0])
        names[a] = c[1]
        if len(c) >= 4 and c[3].isdigit():
            ranges.append((a, a + int(c[3])))
ranges.sort()
starts = [s for s, _e in ranges]
import bisect


def contained(addr):
    i = bisect.bisect_right(starts, addr) - 1
    while i >= 0 and starts[i] + 0x8000 >= addr:
        if addr < ranges[i][1]:
            return True
        i -= 1
    return False


bodies = collections.defaultdict(list)
for d in m.BODY_DIRS:
    p = os.path.join(ROOT, d)
    if os.path.isdir(p):
        for n in os.listdir(p):
            mm = re.search(r"_0x([0-9a-f]{6,8})\.cpp$", n)
            if mm:
                bodies[int(mm.group(1), 16)].append(os.path.join(d, n))

orphans = set()
for addr, files in bodies.items():
    if not any(os.path.basename(f).startswith("entry_") for f in files):
        continue
    plain = addr & 0x1FFFFFFF
    if not (0x100000 <= plain < 0x2F63A0) or contained(plain):
        continue
    if not m.looks_like_entry(m.read_words(blob, segs, addr, 12)):
        orphans.add(plain)
print("corpos entry_* fora de toda FUN_ e sem prologo: %d" % len(orphans))
by_block = collections.Counter(a >> 12 for a in orphans)
print("agrupados por bloco de 4 KB (top 12):")
for blk, n in by_block.most_common(12):
    print("  0x%03x000  %d" % (blk, n))

# 2) soma de [hang-hot-time] em todos os logs conservados
hot = collections.Counter()
lines = 0
for root, _dirs, files in os.walk(os.path.join(ROOT, "analysis")):
    for n in files:
        if not n.endswith(".log"):
            continue
        try:
            txt = open(os.path.join(root, n), "rb").read().decode("latin1")
        except OSError:
            continue
        for line in txt.splitlines():
            if "[hang-hot-time]" not in line:
                continue
            lines += 1
            for mm in re.finditer(r"\b([0-9a-f]{6,8}):([0-9.]+)ms", line):
                hot[int(mm.group(1), 16)] += float(mm.group(2))
print("\nlinhas [hang-hot-time] somadas: %d | enderecos distintos: %d" % (lines, len(hot)))
inter = sorted(((a, ms) for a, ms in hot.items() if a in orphans), key=lambda kv: -kv[1])
print("enderecos quentes que SAO orfaos sem prologo: %d" % len(inter))
for a, ms in inter[:25]:
    print("  0x%06x  %8.1f ms  [%s]" % (a, ms, os.path.basename(bodies.get(a, ["-"])[0])))
print("\ntop 15 blocos quentes de todos os logs:")
for a, ms in hot.most_common(15):
    print("  0x%06x %8.1f ms  %-22s %s" % (a, ms, names.get(a, "?"), "ORFAO-SEM-PROLOGO" if a in orphans else ""))
