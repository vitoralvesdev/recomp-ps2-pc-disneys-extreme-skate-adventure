#!/usr/bin/env python3
"""Percorre cadeias DMA do VIF1 numa dump de RDRAM e conta tags, VIFcodes e formatos de UNPACK.

Offline: nao abre o jogo. O jogo dispara o VIF1 com CHCR=0x145 (cadeia com TTE), TADR lido de
*(0x346b34)+0x18/+0x1c (decompilacao do bloco 0x15a4c0).
Uso: python scripts/vif1_chain_stats.py <session-final.ram> [...]
"""
import collections, struct, sys

NAMES = {0x00:'NOP',0x01:'STCYCL',0x02:'OFFSET',0x03:'BASE',0x04:'ITOP',0x05:'STMOD',0x06:'MSKPATH3',0x07:'MARK',
         0x10:'FLUSHE',0x11:'FLUSH',0x13:'FLUSHA',0x14:'MSCAL',0x15:'MSCALF',0x17:'MSCNT',0x20:'STMASK',
         0x30:'STROW',0x31:'STCOL',0x4A:'MPG',0x50:'DIRECT',0x51:'DIRECTHL'}

def walk(ram, first):
    u32 = lambda a: struct.unpack_from('<I', ram, a)[0]
    stream, stack, tags, at = bytearray(), [], [], first & 0x1ffffff
    while at + 16 <= len(ram) and len(tags) < 65536:
        lo, addr = u32(at), u32(at + 4) & 0x1ffffff
        qwc, kind = lo & 0xffff, (lo >> 28) & 7
        stream += ram[at + 8:at + 16]
        data = addr if kind in (0, 3, 4) else at + 16
        if data + qwc * 16 > len(ram):
            return None
        stream += ram[data:data + qwc * 16]
        tags.append((kind, qwc))
        if kind in (0, 7): return bytes(stream), tags, True
        if kind == 1: at = at + 16 + qwc * 16
        elif kind == 2: at = addr
        elif kind in (3, 4): at += 16
        elif kind == 5: stack.append(data + qwc * 16); at = addr
        elif kind == 6:
            if not stack: return bytes(stream), tags, True
            at = stack.pop()
    return bytes(stream), tags, False

def parse(stream, c):
    i, cl, wl, mode = 0, 1, 1, 0
    while i + 4 <= len(stream):
        code = struct.unpack_from('<I', stream, i)[0]; i += 4
        cmd, num, imm = (code >> 24) & 0x7f, (code >> 16) & 0xff, code & 0xffff
        if cmd >= 0x60:
            vn, vl, m = (cmd >> 2) & 3, cmd & 3, (cmd >> 4) & 1
            n = num or 256
            elem = 2 if (vl == 3) else ((32 >> vl) // 8) * (vn + 1)
            src = n if cl >= wl else cl * (n // wl) + min(n % wl, cl)
            size = (elem * src + 3) & ~3
            if i + size > len(stream): c['err'] += 1; return
            name = 'V4-5' if (vn == 3 and vl == 3) else ('S-%d' % (32 >> vl) if vn == 0 else 'V%d-%d' % (vn + 1, 32 >> vl))
            key = (name, 'masked' if m else 'plain', 'mode%d' % mode, 'cl=wl' if cl == wl else ('skip' if cl > wl else 'fill'),
                   'usn' if imm & 0x4000 else 'sgn')
            c['unpack'][key][0] += 1; c['unpack'][key][1] += n
            i += size
            continue
        c['code'][NAMES.get(cmd, 'cmd%02x' % cmd)] += 1
        if cmd == 0x01: cl, wl = imm & 0xff, (imm >> 8) & 0xff
        elif cmd == 0x05: mode = imm & 3
        elif cmd == 0x20: i += 4
        elif cmd in (0x30, 0x31): i += 16
        elif cmd == 0x4A: i += (num or 256) * 8
        elif cmd in (0x50, 0x51):
            q = imm or 65536; c['direct_qw'] += q; i += q * 16

def main():
    u = lambda ram, a: struct.unpack_from('<I', ram, a & 0x1ffffff)[0]
    for path in sys.argv[1:]:
        ram = open(path, 'rb').read()
        frame = u(ram, 0x346b34)
        for label, first in (('list+0x18', u(ram, frame + 0x18)), ('list+0x1c', u(ram, frame + 0x1c))):
            r = walk(ram, first) if first else None
            if r is None: print(path, label, hex(first), 'cadeia invalida'); continue
            stream, tags, ended = r
            c = {'code': collections.Counter(), 'unpack': collections.defaultdict(lambda: [0, 0]), 'direct_qw': 0, 'err': 0}
            parse(stream, c)
            print(f'== {path} {label} tadr={first:#x} fim={ended} tags={len(tags)} bytes={len(stream)} erros={c["err"]}')
            print('  tags por tipo', dict(collections.Counter(k for k, _ in tags)), 'qwc medio %.1f' % (sum(q for _, q in tags) / len(tags)))
            print('  vifcodes', dict(c['code'].most_common()), 'direct_qw', c['direct_qw'])
            for k, v in sorted(c['unpack'].items(), key=lambda kv: -kv[1][1])[:10]:
                print('  unpack %-40s comandos=%d vetores=%d' % (' '.join(k), v[0], v[1]))

if __name__ == '__main__':
    main()
