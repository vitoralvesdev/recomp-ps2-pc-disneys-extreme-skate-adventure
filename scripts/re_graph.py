#!/usr/bin/env python3
"""Consulta offline do grafo exportado por scripts/ps2_graph_export.java.

Sem Ghidra e sem build: carrega os TSVs e responde perguntas de fluxo
(callers, callees, caminho, alcance, quem toca um registrador de hardware)
e desenha o resultado com Graphviz.

Uso: python scripts/re_graph.py <comando> [args]
     python scripts/re_graph.py --help
"""
import argparse
import collections
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_DIR = os.path.join(ROOT, "analysis", "regraph")

EE_REGS = (0x10000000, 0x11000000)
IOP_REGS = (0x1F800000, 0x1FA00000)
IOP_ROM = (0x1FC00000, 0x20000000)


def norm(value):
    v = str(value).strip().lower().replace("_", "")
    if v.startswith("0x"):
        v = v[2:]
    return int(v, 16) if all(c in "0123456789abcdef" for c in v) else int(v)


def hx(v):
    return "0x%x" % v


def region(addr):
    if EE_REGS[0] <= addr < EE_REGS[1]:
        return "EE-reg"
    if IOP_REGS[0] <= addr < IOP_REGS[1]:
        return "IOP-reg"
    if IOP_ROM[0] <= addr < IOP_ROM[1]:
        return "IOP-rom"
    return ""


class Graph:
    def __init__(self, d):
        self.calls = collections.defaultdict(set)
        self.callers = collections.defaultdict(set)
        self.data = collections.defaultdict(set)
        self.sites = collections.defaultdict(set)
        self.hw = collections.defaultdict(list)
        self.names = {}
        edges = os.path.join(d, "ghidra-edges.tsv")
        if not os.path.exists(edges):
            sys.exit("falta %s - rode scripts/ps2_graph_export.java primeiro" % edges)
        with open(edges, encoding="utf-8") as fh:
            header = fh.readline()
            for line in fh:
                c = line.rstrip("\n").split("\t")
                if len(c) < 13:
                    continue
                src_fn, src_name, src_addr, dst_addr, dst_fn, dst_name, rtype, kind, access, mapped, space, source, mnem = c[:13]
                if dst_fn != "-":
                    self.names[norm(dst_fn)] = dst_name
                if src_fn == "-" or mapped != "1":
                    continue
                self.names.setdefault(src_fn, src_name)
                a, b = norm(src_fn), norm(dst_fn) if dst_fn != "-" else -1
                if kind == "FLOW" and b > 0 and a != b:
                    self.calls[a].add(b)
                    self.callers[b].add(a)
                if kind == "FLOW" and b > 0:
                    self.sites[b].add((a, norm(src_addr)))
                elif kind == "DATA" and b > 0 and a != b:
                    self.data[a].add(b)
        hwp = os.path.join(d, "ghidra-hw.tsv")
        if os.path.exists(hwp):
            with open(hwp, encoding="utf-8") as fh:
                fh.readline()
                for line in fh:
                    c = line.rstrip("\n").split("\t")
                    if len(c) < 8:
                        continue
                    c += [""] * (9 - len(c))
                    hw_addr, reg, fn, fn_name, addr, mnem, access, origin, detail = c[:9]
                    self.hw[norm(hw_addr)].append((norm(addr), fn, fn_name, access, mnem, origin, reg, detail))
                    if fn != "-" and fn not in self.names:
                        self.names[norm(fn)] = fn_name
        funcs = os.path.join(d, "ghidra-functions.tsv")
        if os.path.exists(funcs):
            with open(funcs, encoding="utf-8") as fh:
                fh.readline()
                for line in fh:
                    c = line.rstrip("\n").split("\t")
                    if len(c) >= 3:
                        self.names[norm(c[0])] = c[1]

    def label(self, a):
        n = self.names.get(a, "?")
        return "%s %s" % (hx(a), n)

    def path(self, start, goal):
        prev = {start: None}
        q = collections.deque([start])
        while q:
            cur = q.popleft()
            if cur == goal:
                break
            for nxt in self.calls.get(cur, ()):
                if nxt not in prev:
                    prev[nxt] = cur
                    q.append(nxt)
        if goal not in prev:
            return None
        out, cur = [], goal
        while cur is not None:
            out.append(cur)
            cur = prev[cur]
        return out[::-1]

    def reach(self, start, reverse=False, depth=1):
        frontier, seen = {start}, {start}
        levels = []
        for _ in range(depth):
            nxt = set()
            for a in frontier:
                nxt |= (self.callers if reverse else self.calls).get(a, set())
            nxt -= seen
            if not nxt:
                break
            levels.append(nxt)
            seen |= nxt
            frontier = nxt
        return seen, levels


def dot_path():
    return shutil.which("dot") or r"C:\Program Files\Graphviz\bin\dot.exe"


def render(graph, addrs, out_file, title=""):
    d = dot_path()
    if not d:
        sys.exit("Graphviz (dot) nao encontrado no PATH")
    seen_nodes = set()
    body = []
    for a in sorted(set(addrs)):
        seen_nodes.add(a)
        body.append('  n%x [label="%s"];' % (a, graph.label(a)))
    lines = ["digraph x {", "  rankdir=TB;", '  graph [fontname="Consolas", label="%s", labellocation=t];' % title,
             '  node [fontname="Consolas", shape=box, style=rounded];'] + body
    for s in sorted(set(addrs)):
        for t in graph.calls.get(s, ()):
            if t in seen_nodes:
                lines.append("  n%x -> n%x;" % (s, t))
        for t in graph.data.get(s, ()):
            if t in seen_nodes:
                lines.append("  n%x -> n%x [style=dashed color=gray40];" % (s, t))
    lines.append("}")
    dot_file = out_file + ".dot"
    with open(dot_file, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")
    subprocess.run([d, "-Tpng", dot_file, "-o", out_file], check=True)
    print("grafo: %s (%d nos)" % (out_file, len(seen_nodes)))


def cmd_stats(g, _a):
    nf = len(g.names)
    ne = sum(len(v) for v in g.calls.values())
    nd = sum(len(v) for v in g.data.values())
    print("funcoes nomeadas: %d" % nf)
    print("arestas de chamada: %d" % ne)
    print("arestas de dados (alvo em funcao): %d" % nd)
    print("enderecos de hardware distintos acessados: %d" % len(g.hw))
    top = sorted(g.hw.items(), key=lambda kv: -len(kv[1]))[:25]
    print("\nregistradores mais tocados:")
    for addr, hits in top:
        fns = len({h[1] for h in hits})
        wr = len([h for h in hits if h[3] == "W"])
        print("  %s %-8s acessos=%-6d leitura=%-4d escrita=%-4d funcoes=%d"
              % (hx(addr), region(addr), len(hits), len(hits) - wr, wr, fns))


def cmd_callers(g, a):
    t = norm(a.addr)
    hits = sorted(g.callers.get(t, ()))
    print("%s <- chamadores (%d)" % (g.label(t), len(hits)))
    for h in hits:
        sites = " ".join(hx(s) for f, s in sorted(g.sites.get(t, ())) if f == h)
        print("  %s  de: %s" % (g.label(h), sites))


def cmd_callees(g, a):
    t = norm(a.addr)
    print("%s -> chamadas (%d)" % (g.label(t), len(g.calls.get(t, ()))))
    for h in sorted(g.calls.get(t, ())):
        print("  %s" % g.label(h))
    if g.data.get(t):
        print("%s -> dados (%d)" % (g.label(t), len(g.data[t])))
        for h in sorted(g.data.get(t, ())):
            print("  . %s" % g.label(h))


def cmd_chain(g, a):
    s, t = norm(a.origem), norm(a.destino)
    p = g.path(s, t)
    if not p:
        print("nenhum caminho de chamada entre %s e %s" % (g.label(s), g.label(t)))
        return
    print("caminho minimo: %d saltos" % (len(p) - 1))
    for i, n in enumerate(p):
        print("  %2d) %s" % (i, g.label(n)))
    if a.png:
        render(g, p, a.png, "EE chain")


def cmd_reach(g, a):
    t = norm(a.addr)
    seen, levels = g.reach(t, reverse=a.up, depth=a.depth)
    direction = "chamadores" if a.up else "chamados"
    print("a partir de %s: %d funcoes (%s, ate %d niveis)" % (g.label(t), len(seen) - 1, direction, a.depth))
    for i, lvl in enumerate(levels):
        print("  nivel %d: %d" % (i + 1, len(lvl)))
        if a.list:
            for n in sorted(lvl):
                print("    %s" % g.label(n))


def cmd_hw(g, a):
    t = norm(a.addr)
    hits = g.hw.get(t, [])
    print("%s %s - %d acessos" % (hx(t), region(t), len(hits)))
    by_fn = collections.defaultdict(list)
    for addr, fn, fn_name, access, mnem, origin, reg, detail in hits:
        by_fn[fn].append((addr, access, mnem, origin, detail))
    for owner, rows in sorted(by_fn.items(), key=lambda kv: -len(kv[1])):
        label = g.label(norm(owner)) if owner != "-" else "(fora de funcao)"
        kinds = "".join(sorted({r[1] for r in rows}))
        print("  %-46s %s %d acesso(s)" % (label, kinds, len(rows)))
        for addr, access, mnem, origin, detail in sorted(rows):
            print("      %s %s %-7s %-5s %s" % (hx(addr), access, mnem, origin, detail))


def cmd_dot(g, a):
    addrs = [norm(x) for x in a.addr]
    if a.expand:
        extra = set()
        for s in addrs:
            extra |= g.calls.get(s, set()) | g.callers.get(s, set())
        addrs += list(extra)
    render(g, addrs, a.out or os.path.join(ROOT, "analysis", "regraph", "grafo.png"), "XREF")


def main():
    ap = argparse.ArgumentParser(description="consulta offline do grafo do Ghidra")
    ap.add_argument("--dir", default=DEFAULT_DIR, help="pasta com os TSVs (default: analysis/regraph)")
    sub = ap.add_subparsers(dest="cmd", required=True)

    sub.add_parser("stats").set_defaults(fn=cmd_stats)
    for name, help_ in (("callers", "quem chama um endereco"), ("callees", "para onde um endereco chama")):
        p = sub.add_parser(name)
        p.add_argument("addr")
        p.set_defaults(fn=cmd_callers if name == "callers" else cmd_callees)
    p = sub.add_parser("chain", help="menor caminho de chamada entre dois enderecos")
    p.add_argument("origem")
    p.add_argument("destino")
    p.add_argument("--png", help="arquivo PNG de saida")
    p.set_defaults(fn=cmd_chain)
    p = sub.add_parser("reach", help="fecho transitivo de chamadas")
    p.add_argument("addr")
    p.add_argument("--depth", type=int, default=3)
    p.add_argument("--up", action="store_true", help="subir pelos chamadores")
    p.add_argument("--list", action="store_true")
    p.set_defaults(fn=cmd_reach)
    p = sub.add_parser("hw", help="quem le/escreve um registrador de hardware")
    p.add_argument("addr")
    p.set_defaults(fn=cmd_hw)
    p = sub.add_parser("dot", help="desenha um subgrafo com Graphviz")
    p.add_argument("addr", nargs="+")
    p.add_argument("--expand", action="store_true", help="inclui vizinhos diretos")
    p.add_argument("--out")
    p.set_defaults(fn=cmd_dot)

    args = ap.parse_args()
    g = Graph(args.dir)
    args.fn(g, args)


if __name__ == "__main__":
    main()
