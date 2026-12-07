#!/usr/bin/env python3
"""Censo dos ponteiros-para-funcao do grafo exportado (analysis/regraph).

Responde quantas referencias de dados apontam para uma funcao, de onde vem
(constante embutida vs. endereco absoluto), para vao e se o alvo tem
alguem que chame por FLOW. Foi escrito para conferir o número do item 15 do
README ("59 alvos de despacho sem prologo"): mede 496 referências, 368 alvos
distintos. A triagem de prólogo está em scripts/fnptr_prologue_census.py.

Uso: python scripts/fnptr_census.py [--top N] [--csv OUT]
"""
import argparse
import collections
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EDGES = os.path.join(ROOT, "analysis", "regraph", "ghidra-edges.tsv")
FUNCS = os.path.join(ROOT, "analysis", "regraph", "ghidra-functions.tsv")


def norm(v):
    v = str(v).strip().lower().replace("_", "")
    if v.startswith("0x"):
        v = v[2:]
    return int(v, 16) if all(c in "0123456789abcdef" for c in v) else int(v)


def hx(v):
    return "0x%x" % v


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--top", type=int, default=25)
    ap.add_argument("--csv")
    a = ap.parse_args()

    if not os.path.exists(EDGES):
        sys.exit("falta %s" % EDGES)

    names = {}
    with open(FUNCS, encoding="utf-8") as fh:
        fh.readline()
        for line in fh:
            c = line.rstrip("\n").split("\t")
            if len(c) >= 3:
                names[norm(c[0])] = c[1]

    # arestas FLOW: quem chama quem (prologo "visto" pelo Ghidra como CALL)
    flow_calls = collections.defaultdict(set)   # dst -> {src fn}
    with open(EDGES, encoding="utf-8") as fh:
        fh.readline()
        for line in fh:
            c = line.rstrip("\n").split("\t")
            if len(c) < 13:
                continue
            src_fn, _, _, dst_addr, dst_fn, _, rtype, kind, access, mapped = c[:10]
            if kind == "FLOW" and mapped == "1" and dst_fn != "-" and src_fn != "-" and src_fn != dst_fn:
                flow_calls[norm(dst_fn)].add(src_fn)

    # DATA com alvo dentro de uma funcao = ponteiro-para-funcao
    rows = []
    seen_pair = set()
    with open(EDGES, encoding="utf-8") as fh:
        fh.readline()
        for line in fh:
            c = line.rstrip("\n").split("\t")
            if len(c) < 13:
                continue
            src_fn, src_name, src_addr, dst_addr, dst_fn, dst_name, rtype, kind, access, mapped, space, source, mnem = c[:13]
            if kind != "DATA" or dst_fn == "-":
                continue
            rows.append({
                "srcFn": src_fn, "srcName": src_name, "srcAddr": src_addr,
                "dstFn": dst_fn, "dstName": dst_name, "dstAddr": dst_addr,
                "refType": rtype, "access": access, "mapped": mapped,
                "space": space, "source": source, "mnem": mnem,
            })
            if mapped == "1" and src_fn != "-" and src_fn != dst_fn:
                seen_pair.add((src_fn, dst_fn))

    dst_fns = collections.Counter(r["dstFn"] for r in rows if r["dstFn"] != "-")
    src_fns = collections.Counter(r["srcFn"] for r in rows if r["srcFn"] != "-")
    by_ref = collections.Counter(r["refType"] for r in rows)
    by_src_kind = collections.Counter(("literal" if r["srcFn"] == "-" else "in-function") for r in rows)
    by_access = collections.Counter(r["access"] for r in rows)

    print("=== ponteiros-para-funcao no grafo ===")
    print("referencias brutas (linhas DATA com alvo em funcao): %d" % len(rows))
    print("pares distintos srcFn->dstFn (mapeados): %d" % len(seen_pair))
    print("funcoes-alvo distintas: %d" % len(dst_fns))
    print("funcoes-fonte distintas: %d" % len(src_fns))
    print("\npor refType:")
    for k, v in by_ref.most_common():
        print("  %-24s %d" % (k, v))
    print("\npor origem da referencia:")
    for k, v in by_src_kind.most_common():
        print("  %-24s %d" % (k, v))
    print("\npor acesso:")
    for k, v in by_access.most_common():
        print("  %-24s %d" % (k, v))

    alvos_sem_flow = [f for f in dst_fns if norm(f) not in flow_calls]
    print("\nalvos apontados por ponteiro SEM nenhum CALL de FLOW: %d / %d" % (len(alvos_sem_flow), len(dst_fns)))

    print("\n.top %d alvos mais apontados:" % a.top)
    for f, n in dst_fns.most_common(a.top):
        callers = len(flow_calls.get(norm(f), ()))
        print("  %-10s %-28s refs=%-4d chamadores-flow=%d" % (f, names.get(norm(f), "?"), n, callers))

    print("\n.top %d fontes que mais publicam ponteiros:" % a.top)
    for f, n in src_fns.most_common(a.top):
        print("  %-10s %-28s refs=%d" % (f, names.get(norm(f), "?"), n))

    if a.csv:
        with open(a.csv, "w", encoding="utf-8") as out:
            out.write("dstFn\tdstName\trefs\tflowCallers\tsourceSites\n")
            for f, n in dst_fns.most_common():
                sites = ";".join(sorted({r["srcAddr"] for r in rows if r["dstFn"] == f})[:12])
                out.write("%s\t%s\t%d\t%d\t%s\n" % (f, names.get(norm(f), "?"), n, len(flow_calls.get(norm(f), ())), sites))
        print("\ncsv: %s" % out.name)


if __name__ == "__main__":
    main()
