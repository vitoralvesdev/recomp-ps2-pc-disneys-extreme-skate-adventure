#!/usr/bin/env python3
"""Lista as funcoes C que os scripts QB chamam (tabela de CFuncs do motor) no ELF SLUS_206.07.

Uso: python -I scripts/qb_cfuncs.py <SLUS_206.07> <saida.tsv> [names.tsv do qb_tool.py]

A tabela fica em .data: pares de 32 bits {ponteiro para o nome em .rodata, ponteiro para a funcao em .text}, achados a
partir de nomes conhecidos (IsCareerMode, PlaySound, WibbleVC). O script parte de um par conhecido e anda para tras e
para frente enquanto os pares continuarem validos. Com o names.tsv, marca quantos nomes os scripts do disco usam.
Saida: endereco_da_entrada, endereco_da_funcao, nome, checksum, usado_nos_scripts.
"""
import struct
import sys
import zlib


def sections(d):
    shoff = struct.unpack_from('<I', d, 0x20)[0]
    shn, shstr = struct.unpack_from('<HH', d, 0x30)
    sh = [struct.unpack_from('<10I', d, shoff + 40 * i) for i in range(shn)]
    so = sh[shstr][4]
    out = {}
    for s in sh:
        name = d[so + s[0]:d.index(b'\0', so + s[0])].decode()
        if s[3]:
            out[name] = (s[3], s[4], s[5])  # endereco, offset, tamanho
    return out


def main(argv):
    if len(argv) not in (3, 4):
        print(__doc__)
        return 2
    d = open(argv[1], 'rb').read()
    sec = sections(d)
    text, rodata, data = sec['.text'], sec['.rodata'], sec['.data']

    def inside(v, s):
        return s[0] <= v < s[0] + s[2]

    def word(v):
        return struct.unpack_from('<I', d, v - data[0] + data[1])[0]

    def cstr(v):
        o = v - rodata[0] + rodata[1]
        e = d.index(b'\0', o)
        return d[o:e]

    def valid(entry):
        if not inside(entry, data) or not inside(entry + 4, data):
            return False
        n, f = word(entry), word(entry + 4)
        if not (inside(n, rodata) and inside(f, text) and f % 4 == 0):
            return False
        s = cstr(n)
        return 0 < len(s) < 80 and all(32 < c < 127 for c in s)

    # ancora: a entrada que aponta para "PlaySound"
    anchor_name = sec['.rodata'][0] + d[rodata[1]:rodata[1] + rodata[2]].find(b'\0PlaySound\0') + 1
    anchor = None
    for v in range(data[0], data[0] + data[2] - 4, 4):
        if word(v) == anchor_name and valid(v):
            anchor = v
            break
    if anchor is None:
        print('par de PlaySound nao encontrado')
        return 1
    start = anchor
    while valid(start - 8):
        start -= 8
    end = anchor
    while valid(end + 8):
        end += 8

    used = set()
    if len(argv) == 4:
        for line in open(argv[3], encoding='utf-8'):
            crc, name = line.rstrip('\n').split('\t', 1)
            used.add(int(crc, 16))

    rows = []
    for v in range(start, end + 8, 8):
        name = cstr(word(v)).decode()
        crc = (zlib.crc32(name.lower().encode()) ^ 0xFFFFFFFF) & 0xFFFFFFFF
        rows.append((v, word(v + 4), name, crc, crc in used))
    with open(argv[2], 'w', encoding='utf-8', newline='\n') as o:
        o.write('entrada\tfuncao\tnome\tchecksum\tusado_nos_scripts\n')
        for v, f, name, crc, u in rows:
            o.write(f'{v:08x}\t{f:08x}\t{name}\t{crc:08x}\t{int(u)}\n')
    funcs = {f for _, f, _, _, _ in rows}
    print(f'tabela {start:08x}-{end + 8:08x}: {len(rows)} entradas, {len(funcs)} funcoes distintas'
          + (f', {sum(r[4] for r in rows)} nomes usados nos scripts do disco' if used else ''))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
