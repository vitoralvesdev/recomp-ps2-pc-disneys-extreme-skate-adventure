#!/usr/bin/env python3
"""Censo de alcançabilidade dos alvos de despacho do SLUS_206.07.

Pega os ponteiros-para-função que já estão no grafo exportado
(analysis/regraph/ghidra-edges.tsv), lê as primeiras instruções de cada alvo no
ELF original e aplica exatamente a regra de LooksLikeCallableEntry de
tools/PS2Recomp/ps2xRecomp/src/lib/elf_parser.cpp:502-600.  Depois cruza com os
corpos AOT que existem no repositório (src/generated-ghidra,
src/generated-initial, src/recovered).

Saída: quantos alvos não têm prólogo reconhecido, quantos desses não têm corpo
AOT e, portanto, só existem como despacho indireto.  É a evidência do item 15 do
README, que anunciava "59 alvos de despacho sem prólogo" — número que este censo
não reproduz a partir de nenhum artefato do repositório.

Uso: python scripts/fnptr_prologue_census.py [--elf PATH] [--csv OUT]
"""
import argparse
import collections
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EDGES = os.path.join(ROOT, "analysis", "regraph", "ghidra-edges.tsv")
FUNCS = os.path.join(ROOT, "analysis", "regraph", "ghidra-functions.tsv")
BODY_DIRS = ("src/generated-ghidra", "src/generated-initial", "src/recovered")

OPCODE_SPECIAL, FUNCTION_JR = 0x00, 0x08
OPCODE_ADDIU, OPCODE_DADDIU, OPCODE_SW, OPCODE_SD = 0x09, 0x1B, 0x2B, 0x2F
OPCODE_SQ, OPCODE_J, OPCODE_LUI = 0x1F, 0x02, 0x0F
GPR_RA, GPR_SP = 31, 29
K_STANDARD_PROBE, K_DELAYED_PROBE = 8, 12


def opcode(w): return (w >> 26) & 0x3F
def rs(w): return (w >> 21) & 0x1F
def rt(w): return (w >> 16) & 0x1F
def imm(w): return w & 0xFFFF
def func(w): return w & 0x3F


def looks_like_entry(words, allow_leaf_thunk=True, restrict_tail_thunk=False):
    """Retorna o nome do teste que aceitou o endereço, ou None."""
    only_const = True
    for i, raw in enumerate(words[:max(K_STANDARD_PROBE, K_DELAYED_PROBE)]):
        op, r, t, im = opcode(raw), rs(raw), rt(raw), imm(raw)
        if (op in (OPCODE_ADDIU, OPCODE_DADDIU)) and r == GPR_SP and t == GPR_SP and (im & 0x8000):
            if i < K_DELAYED_PROBE and (i < 4 or only_const):
                return "stack-prologue"
        if i < K_STANDARD_PROBE and op in (OPCODE_SW, OPCODE_SD, OPCODE_SQ) and r == GPR_SP and t == GPR_RA:
            return "save-ra"
        leaf_ret = i < K_STANDARD_PROBE and op == OPCODE_SPECIAL and func(raw) == FUNCTION_JR and r == GPR_RA
        tail_probe = 4 if restrict_tail_thunk else K_STANDARD_PROBE
        if allow_leaf_thunk and (leaf_ret or (i < tail_probe and op == OPCODE_J)):
            return "leaf-return" if leaf_ret else "tail-jump"
        if op != OPCODE_LUI:
            only_const = False
    return None


def norm(v):
    v = str(v).strip().lower().replace("_", "")
    if v.startswith("0x"):
        v = v[2:]
    return int(v, 16) if all(c in "0123456789abcdef" for c in v) else int(v)


def hx(v):
    return "0x%06x" % v if v < 0x1000000 else "0x%08x" % v


def load_elf(path):
    blob = open(path, "rb").read()
    ph = struct.unpack_from("<HHIIIIIHHHHHH", blob, 16)
    e_phoff, e_phentsize, e_phnum = ph[4], ph[8], ph[9]
    segs = []
    for i in range(e_phnum):
        p_type, p_offset, p_vaddr, _, p_filesz, _, _, _ = struct.unpack_from("<IIIIIIII", blob, e_phoff + i * e_phentsize)
        if p_type == 1:
            segs.append((p_vaddr, p_offset, p_filesz))
    return blob, segs


def read_words(blob, segs, vaddr, count):
    a = vaddr & 0x1FFFFFFF
    for base, off, size in segs:
        if base <= a < base + size:
            pos = off + (a - base)
            out = []
            for i in range(count):
                if pos + 4 * i + 4 <= len(blob) and pos + 4 * i < off + size:
                    out.append(struct.unpack_from("<I", blob, pos + 4 * i)[0])
            return out
    return []


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--elf", default=os.path.join(ROOT, "original", "extracted", "SLUS_206.07"))
    ap.add_argument("--csv")
    a = ap.parse_args()

    if not os.path.exists(EDGES):
        sys.exit("falta %s" % EDGES)
    if not os.path.exists(a.elf):
        sys.exit("falta %s" % a.elf)
    blob, segs = load_elf(a.elf)

    names = {}
    with open(FUNCS, encoding="utf-8") as fh:
        fh.readline()
        for line in fh:
            c = line.rstrip("\n").split("\t")
            if len(c) >= 3:
                names[norm(c[0])] = c[1]

    targets = collections.Counter()
    src_sites = collections.defaultdict(set)
    flow_calls = collections.defaultdict(set)
    with open(EDGES, encoding="utf-8") as fh:
        fh.readline()
        for line in fh:
            c = line.rstrip("\n").split("\t")
            if len(c) < 13:
                continue
            src_fn, _, src_addr, _, dst_fn, _, _, kind, _, mapped = c[:10]
            if kind == "FLOW" and mapped == "1" and dst_fn != "-" and src_fn not in ("-", dst_fn):
                flow_calls[norm(dst_fn)].add(src_fn)
            if kind == "DATA" and dst_fn != "-":
                targets[norm(dst_fn)] += 1
                src_sites[norm(dst_fn)].add(src_addr if src_fn == "-" else src_fn)

    bodies = collections.defaultdict(list)
    for d in BODY_DIRS:
        p = os.path.join(ROOT, d)
        if not os.path.isdir(p):
            continue
        for nome in os.listdir(p):
            m = re.search(r"_0x([0-9a-f]{6,8})\.cpp$", nome)
            if m:
                bodies[int(m.group(1), 16)].append(os.path.join(d, nome))

    rows = []
    tally = collections.Counter()
    region_tally = collections.Counter()
    for tgt, refs in sorted(targets.items()):
        plain = tgt & 0x1FFFFFFF
        region = "text" if 0x100000 <= plain < 0x2F63A0 else ("vutext" if 0x2F63A0 <= plain < 0x2F9650 else "fora-de-texto")
        region_tally[region] += 1
        words = read_words(blob, segs, tgt, 12)
        verdict = looks_like_entry(words) if words else "fora-do-ELF"
        if region == "vutext" and words:
            verdict = "corpo-VU"
        if not words:
            verdict = "fora-do-ELF"
        elif len(words) < K_STANDARD_PROBE:
            verdict = (verdict or "") + "+janela-curta"
        has_body = bool(bodies.get(plain)) or bool(bodies.get(tgt))
        tally[(region, verdict or "SEM-PROLOGO", has_body)] += 1
        rows.append((tgt, names.get(tgt, "?"), refs, len(flow_calls.get(tgt, ())), verdict or "SEM-PROLOGO",
                     has_body, ";".join(bodies.get(plain, bodies.get(tgt, []))[:2]),
                     " ".join("%08x" % w for w in words[:4]), region))

    sem = [r for r in rows if r[4] == "SEM-PROLOGO"]
    sem_sem_corpo = [r for r in sem if not r[5]]
    print("=== alvos apontados por ponteiro no grafo ===")
    print("alvos distintos lidos do ELF: %d" % len(rows))
    print("\nregiao do alvo:")
    for k, n in region_tally.most_common():
        print("  %-16s %d" % (k, n))
    print("\nveredito x corpo AOT:")
    for (reg, v, b), n in sorted(tally.items(), key=lambda kv: -kv[1]):
        print("  %-14s %-16s corpo-AOT=%-5s %d" % (reg, v, "sim" if b else "nao", n))
    print("\nSEM prologue reconhecida: %d (dos quais %d tambem sem corpo AOT)" % (len(sem), len(sem_sem_corpo)))
    print("SEM prologue E sem FLOW-caller: %d" % len([r for r in sem if r[3] == 0]))

    print("\n--- alvos sem prologo E sem corpo AOT (despacho puro) ---")
    for row in sorted(sem_sem_corpo, key=lambda r: -r[2]):
        tgt, nm, refs, callers, verdict, has_body, files, hexw, region = row
        print("  %s %-26s refs=%-3d flow-callers=%-3d palavras: %s" % (hx(tgt), nm, refs, callers, hexw))

    print("\n--- alvos sem prologo QUE ja tem corpo AOT ---")
    for row in sorted([r for r in sem if r[5]], key=lambda r: -r[2])[:40]:
        tgt, nm, refs, callers, verdict, has_body, files, hexw, region = row
        print("  %s %-26s refs=%-3d flow-callers=%-3d palavras=%s  corpo=%s" % (hx(tgt), nm, refs, callers, hexw, os.path.basename(files)))

    # ---- censo de alcancabilidade de todos os corpos AOT ----
    print("\n=== censo de alcancabilidade dos corpos AOT (por prefixo de arquivo) ===")
    vistos = {}
    try:
        import json
        vistos = {int(k, 16): v for k, v in
                  json.load(open(os.path.join(ROOT, "analysis", "ee-corpo-faltante.json"), encoding="utf-8"))["contexto"].items()}
    except (OSError, ValueError, KeyError):
        print("(sem analysis/ee-corpo-faltante.json: nenhuma marca de execucao em log)")
    by_prefix = collections.defaultdict(collections.Counter)
    orphan = collections.defaultdict(list)
    for addr, files in bodies.items():
        for f in files:
            prefix = re.split(r"[_0-9]", os.path.basename(f).split(".")[0])[0] or "?"
            plain = addr & 0x1FFFFFFF
            if not (0x100000 <= plain < 0x2F63A0):
                by_prefix[prefix]["fora-de-texto"] += 1
                continue
            words = read_words(blob, segs, addr, 12)
            v = looks_like_entry(words)
            callers = len(flow_calls.get(addr, ()))
            refs = targets.get(addr, 0)
            classe = "chamado-direto" if callers else ("so-ponteiro" if refs else "sem-entrada-no-grafo")
            by_prefix[prefix]["%s/%s" % (classe, v or "SEM-PROLOGO")] += 1
            if classe == "sem-entrada-no-grafo":
                orphan[prefix].append((plain, v or "SEM-PROLOGO", vistos.get(plain, ""), f,
                                       " ".join("%08x" % w for w in words[:4])))
    for prefix, ctr in sorted(by_prefix.items(), key=lambda kv: -sum(kv[1].values())):
        print("  %s (total %d)" % (prefix, sum(ctr.values())))
        for k, n in ctr.most_common(8):
            print("      %-34s %d" % (k, n))
    print("\n--- orfaos de entrada estatica (nenhum CALL e nenhum ponteiro no grafo) ---")
    for prefix, lst in sorted(orphan.items(), key=lambda kv: -len(kv[1])):
        em_log = sum(1 for r in lst if r[2])
        print("  %-14s %d orfaos (dos quais %d aparecem em log de sessao)" % (prefix, len(lst), em_log))
    executados = sorted({(r[0], r[1], r[4], os.path.relpath(r[3], ROOT)) for lst in orphan.values() for r in lst if r[2] == "execucao"})
    print("\n  orfaos que FORAM vistos em contexto de execucao nos logs: %d" % len(executados))
    for addr, v, hexw, f in executados[:60]:
        print("    %s %-13s %s  [%s]" % (hx(addr), v, hexw, f))

    # ---- corpo entry_* esta DENTRO de uma funcao do Ghidra (re-entrada interna) ou nao? ----
    fn_ranges = []
    with open(FUNCS, encoding="utf-8") as fh:
        fh.readline()
        for line in fh:
            c = line.rstrip("\n").split("\t")
            if len(c) >= 4 and c[3].isdigit():
                fn_ranges.append((norm(c[0]), norm(c[0]) + int(c[3])))
    fn_starts = {s for s, _e in fn_ranges}
    fn_ranges.sort()
    import bisect
    starts = [s for s, _e in fn_ranges]

    def containers(addr):
        i = bisect.bisect_right(starts, addr) - 1
        hits = []
        while i >= 0 and starts[i] + 0x8000 >= addr:
            if addr < fn_ranges[i][1]:
                hits.append(fn_ranges[i][0])
            i -= 1
        return hits

    dentro = fora = 0
    fora_sem_pro = []
    for addr, files in bodies.items():
        for f in files:
            base = os.path.basename(f).split(".")[0]
            if not base.startswith("entry_"):
                continue
            plain = addr & 0x1FFFFFFF
            if not (0x100000 <= plain < 0x2F63A0):
                continue
            inside = [s for s in containers(plain) if s != plain]
            if inside:
                dentro += 1
            else:
                fora += 1
                if not looks_like_entry(read_words(blob, segs, addr, 12)):
                    fora_sem_pro.append((plain, vistos.get(plain, ""), f))
    print("\n=== corpos entry_*: re-entrada interna x endereco optado ===")
    print("  dentro de uma FUN_ do Ghidra (dispatch legitimo de bloco interno): %d" % dentro)
    print("  fora de toda FUN_ do Ghidra (endereco que so existe como despacho): %d" % fora)
    print("  desses, sem prologue reconhecida: %d" % len(fora_sem_pro))
    vistos_fora = [r for r in fora_sem_pro if r[1]]
    print("  desses, vistos em log de sessao: %d" % len(vistos_fora))
    for addr, ctx, f in sorted(fora_sem_pro)[:80]:
        print("    %s %-9s [%s]" % (hx(addr), ctx or "-", os.path.relpath(f, ROOT)))

    if a.csv:
        with open(a.csv, "w", encoding="utf-8") as out:
            out.write("addr,name,ptrRefs,flowCallers,prologue,hasAotBody,bodyFiles,firstWords,region\n")
            for r in rows:
                out.write("%s\t%s\t%d\t%d\t%s\t%s\t%s\t%s\t%s\n" % (hx(r[0]), r[1], r[2], r[3], r[4], "sim" if r[5] else "nao", r[6], r[7], r[8]))
        print("\ncsv: %s" % out.name)


if __name__ == "__main__":
    main()
