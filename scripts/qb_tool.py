#!/usr/bin/env python3
"""Extrai e decompila os scripts QB do SKATE4.WAD (Disney's Extreme Skate Adventure, PS2, SLUS_206.07).

Uso:
  python -I scripts/qb_tool.py extract  <SKATE4.HED> <SKATE4.WAD> <saida>   # .qb crus, por .pre
  python -I scripts/qb_tool.py decompile <pasta-dos-.qb> <saida>            # .q legiveis + names.tsv
  python -I scripts/qb_tool.py names <pasta-dos-.qb> <saida.tsv>            # so a tabela checksum -> nome

Formatos, conferidos no disco do PS2 (docs/historico-tecnico.md, 08/12/2026):
- HED: (offset u32, tamanho u32, nome ASCIIZ alinhado a 4), terminado por offset 0xFFFFFFFF.
- PRE: tamanho u32, versao u16, magic u16, contagem u32; cada entrada: tamanho descomprimido u32,
  tamanho comprimido u32 (0 = sem compressao), tamanho do nome u32, nome, dados alinhados a 4. LZSS 4096/18
  (o mesmo de detail::lzssDecode em src/host/disc_overlay.cpp).
- QB: tokens de 1 byte (os mesmos tamanhos de tokenizeQb em src/host/disc_overlay.cpp), little-endian. Nomes sao
  checksums: CRC-32 do nome em minusculas sem a inversao final; o token 0x2B (checksum + nome) no fim de cada arquivo
  da os nomes originais. O comando `names` confere cada par recalculando o checksum.

Os significados dos tokens seguem a familia de motores THPS (Neversoft); os que nao foram confirmados no disco saem
marcados como <tok:XX> em vez de adivinhados.
"""
import os
import struct
import sys
import zlib

# ---------------------------------------------------------------- arquivos

def read_hed(path):
    d = open(path, 'rb').read()
    out, p = [], 0
    while p + 8 <= len(d):
        off, size = struct.unpack_from('<II', d, p)
        if off == 0xFFFFFFFF:
            break
        e = d.index(b'\0', p + 8)
        out.append((d[p + 8:e].decode('latin1'), off, size))
        p = (e + 1 + 3) & ~3
    return out


def lzss_decode(src, out_size):
    N, F = 4096, 18
    ring = bytearray(N)
    r = N - F
    out = bytearray()
    i = flags = 0
    while len(out) < out_size and i < len(src):
        flags >>= 1
        if not flags & 0x100:
            flags = src[i] | 0xFF00
            i += 1
        if flags & 1:
            if i >= len(src):
                break
            c = src[i]
            i += 1
            out.append(c)
            ring[r] = c
            r = (r + 1) & (N - 1)
        else:
            if i + 1 >= len(src):
                break
            a, b = src[i], src[i + 1]
            i += 2
            pos, ln = a | ((b & 0xF0) << 4), (b & 0x0F) + 3
            for k in range(ln):
                if len(out) >= out_size:
                    break
                c = ring[(pos + k) & (N - 1)]
                out.append(c)
                ring[r] = c
                r = (r + 1) & (N - 1)
    return bytes(out)


def read_pre(data):
    count = struct.unpack_from('<I', data, 8)[0]
    p, out = 12, []
    for _ in range(count):
        dsz, csz, nlen = struct.unpack_from('<III', data, p)
        p += 12
        name = data[p:p + nlen].split(b'\0')[0].decode('latin1')
        p += nlen
        stored = csz or dsz
        blob = data[p:p + stored]
        p = (p + stored + 3) & ~3
        out.append((name, lzss_decode(blob, dsz) if csz else blob))
    return out


def cmd_extract(hed, wad, outdir):
    entries = read_hed(hed)
    total = 0
    with open(wad, 'rb') as f:
        for name, off, size in entries:
            if not name.lower().endswith('.pre'):
                continue
            f.seek(off)
            data = f.read(size)
            for ename, payload in read_pre(data):
                if not ename.lower().endswith('.qb'):
                    continue
                rel = ename.replace('\\', '/').lstrip('/')
                dst = os.path.join(outdir, os.path.splitext(os.path.basename(name))[0], rel)
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                with open(dst, 'wb') as o:
                    o.write(payload)
                total += 1
    print(f'{total} arquivos .qb extraidos para {outdir}')

# ---------------------------------------------------------------- QB

def checksum(name):
    """CRC-32 do nome em minusculas, sem a inversao final do CRC-32 padrao."""
    return (zlib.crc32(name.lower().encode('latin1')) ^ 0xFFFFFFFF) & 0xFFFFFFFF


SIMPLE = {
    0x01: '\n', 0x03: '{', 0x04: '}', 0x05: '[', 0x06: ']', 0x07: '=', 0x08: '.', 0x09: ',', 0x0A: '-', 0x0B: '+',
    0x0C: '/', 0x0D: '*', 0x0E: '(', 0x0F: ')', 0x11: '==', 0x12: '<', 0x13: '<=', 0x14: '>', 0x15: '>=',
    0x20: 'begin', 0x21: 'repeat', 0x22: 'break', 0x23: 'script', 0x24: 'endscript', 0x25: 'if', 0x26: 'else',
    0x27: 'elseif', 0x28: 'endif', 0x29: 'return', 0x2C: '<...>', 0x2D: '$', 0x30: 'RandomRange', 0x32: 'OR', 0x33: 'AND', 0x39: 'NOT',
    0x3C: 'switch', 0x3D: 'endswitch', 0x3E: 'case', 0x3F: 'default', 0x42: ':',
}
INDENT_IN = {0x20, 0x23, 0x25, 0x26, 0x27, 0x3C, 0x3E, 0x3F}
INDENT_OUT = {0x21, 0x24, 0x26, 0x27, 0x28, 0x3D, 0x3E, 0x3F}


def tokenize(d):
    """Mesmos tamanhos de tokenizeQb (src/host/disc_overlay.cpp). Devolve [(tipo, inicio, fim)]."""
    toks, p = [], 0
    while p < len(d):
        t, s = d[p], p
        p += 1
        if t in (0x1B, 0x1C):
            p += 4 + struct.unpack_from('<I', d, p)[0]
        elif t == 0x2B:
            p += 4
            p = d.index(b'\0', p) + 1
        elif t in (0x2F, 0x37, 0x40, 0x41):
            p += 4 + 4 * struct.unpack_from('<I', d, p)[0]
        elif t in (0x02, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x2E):
            p += 4
        elif t == 0x1E:
            p += 12
        elif t == 0x1F:
            p += 8
        elif not (t <= 0x15 or 0x20 <= t <= 0x2A or t in (0x2C, 0x2D) or 0x30 <= t <= 0x36 or 0x38 <= t <= 0x3F or t == 0x42):
            raise ValueError(f'token desconhecido 0x{t:02X} em 0x{s:X}')
        if p > len(d):
            raise ValueError(f'token 0x{t:02X} em 0x{s:X} passa do fim')
        toks.append((t, s, p))
        if t == 0x00:
            break
    return toks


def names_of(d, toks):
    """Pares (checksum, nome) dos tokens 0x2B, com a conferencia do checksum."""
    out = []
    for t, s, e in toks:
        if t == 0x2B:
            crc = struct.unpack_from('<I', d, s + 1)[0]
            name = d[s + 5:e - 1].decode('latin1')
            out.append((crc, name, checksum(name) == crc))
    return out


def fmt_float(v):
    s = repr(float(v))
    return s[:-2] if s.endswith('.0') else s


def decompile(d, toks, names):
    lines, cur, depth, opened = [], [], 0, 0

    def flush():
        # a linha que abre um bloco (script Nome, if X, begin) fica inteira; o recuo vale a partir da seguinte
        nonlocal cur, depth, opened
        text = ' '.join(cur).strip()
        if text:
            lines.append('    ' * max(depth, 0) + text)
        cur = []
        depth += opened
        opened = 0

    for t, s, e in toks:
        if t == 0x00:
            break
        if t in (0x01, 0x02):
            flush()
            continue
        if t == 0x2B:
            continue
        if t in INDENT_OUT:
            flush()
            depth -= 1
        if t in SIMPLE:
            cur.append(SIMPLE[t])
        elif t == 0x16:
            crc = struct.unpack_from('<I', d, s + 1)[0]
            nm = names.get(crc)
            cur.append(nm if nm and nm.replace('_', '').isalnum() else (f'#"{nm}"' if nm else f'#0x{crc:08x}'))
        elif t in (0x17, 0x18):
            v = struct.unpack_from('<i', d, s + 1)[0]
            cur.append(str(v) if t == 0x17 else f'0x{v & 0xFFFFFFFF:x}')
        elif t == 0x1A:
            cur.append(fmt_float(struct.unpack_from('<f', d, s + 1)[0]))
        elif t in (0x1B, 0x1C):
            n = struct.unpack_from('<I', d, s + 1)[0]
            txt = d[s + 5:s + 5 + n].split(b'\0')[0].decode('latin1').replace('\\', '\\\\').replace('"', '\\"')
            cur.append(('"' if t == 0x1B else "'") + txt + ('"' if t == 0x1B else "'"))
        elif t == 0x1E:
            cur.append('(%s)' % ', '.join(fmt_float(x) for x in struct.unpack_from('<3f', d, s + 1)))
        elif t == 0x1F:
            cur.append('(%s)' % ', '.join(fmt_float(x) for x in struct.unpack_from('<2f', d, s + 1)))
        elif t == 0x2E:
            pass  # salto relativo do else/elseif compilado; nao aparece na fonte
        elif t in (0x2F, 0x37, 0x40, 0x41):
            n = struct.unpack_from('<I', d, s + 1)[0]
            cur.append({0x2F: 'Random', 0x37: 'Random2', 0x40: 'RandomNoRepeat', 0x41: 'RandomPermute'}[t] + f'<{n}>')
        else:
            cur.append(f'<tok:{t:02X}>')
        if t in INDENT_IN:
            opened += 1
    flush()
    return '\n'.join(lines) + '\n'


def walk_qb(root):
    for base, _, files in os.walk(root):
        for f in sorted(files):
            if f.lower().endswith('.qb'):
                yield os.path.join(base, f)


def cmd_names(root, out_tsv, quiet=False):
    allnames, bad, files, failed = {}, 0, 0, []
    for path in walk_qb(root):
        d = open(path, 'rb').read()
        try:
            toks = tokenize(d)
        except ValueError as ex:
            failed.append(f'{path}: {ex}')
            continue
        files += 1
        for crc, name, ok in names_of(d, toks):
            bad += not ok
            allnames.setdefault(crc, name)
    with open(out_tsv, 'w', encoding='utf-8', newline='\n') as o:
        for crc in sorted(allnames):
            o.write(f'{crc:08x}\t{allnames[crc]}\n')
    if not quiet:
        print(f'{files} arquivos, {len(allnames)} nomes, {bad} checksums que nao conferem, {len(failed)} arquivos rejeitados')
        for f in failed[:20]:
            print('  ' + f)
    return allnames


def cmd_decompile(root, outdir):
    os.makedirs(outdir, exist_ok=True)
    names = cmd_names(root, os.path.join(outdir, 'names.tsv'), quiet=True)
    files = unknown = 0
    unresolved = 0
    for path in walk_qb(root):
        d = open(path, 'rb').read()
        try:
            toks = tokenize(d)
        except ValueError as ex:
            print(f'rejeitado {path}: {ex}')
            continue
        text = decompile(d, toks, names)
        unknown += text.count('<tok:')
        unresolved += text.count('#0x')
        dst = os.path.join(outdir, os.path.relpath(path, root))[:-3] + '.q'
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        with open(dst, 'w', encoding='utf-8', newline='\n') as o:
            o.write(text)
        files += 1
    print(f'{files} scripts decompilados em {outdir}; {len(names)} nomes; {unresolved} checksums sem nome; '
          f'{unknown} tokens sem significado conferido')


def main(argv):
    if len(argv) == 5 and argv[1] == 'extract':
        cmd_extract(argv[2], argv[3], argv[4])
    elif len(argv) == 4 and argv[1] == 'decompile':
        cmd_decompile(argv[2], argv[3])
    elif len(argv) == 4 and argv[1] == 'names':
        cmd_names(argv[2], argv[3])
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
