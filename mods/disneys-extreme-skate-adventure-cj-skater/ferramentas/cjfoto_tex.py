"""Acrescenta a foto do CJ (foto.bin: CLUT RGBA8 1024 bytes + 64x64 indices) como 5a textura de models/cj/cj.tex.ps2.

A textura se chama "cj_photo.png" (checksum = crc32 do nome em minusculas * 2, como o jogo procura). So o CJ a carrega, entao a
faixa de fotos da selecao pode usa-la sem tocar em nenhuma textura dos outros personagens.
Uso: python -I cjfoto_tex.py <pasta do mod>
"""
import struct, sys, os

def crc(n):
    c = 0xFFFFFFFF
    for ch in n.lower().encode():
        c ^= ch
        for _ in range(8):
            c = (c >> 1) ^ (0xEDB88320 if c & 1 else 0)
    return c

root = sys.argv[1]
tex_path = os.path.join(root, 'models', 'cj', 'cj.tex.ps2.foto')  # variante experimental (foto_na_faixa.txt); cj.tex.ps2 fica so com as 4 texturas
foto = open(os.path.join(root, 'foto.bin'), 'rb').read()
assert len(foto) == 5120
base = os.path.join(root, 'models', 'cj', 'cj.tex.ps2')
d = bytearray(open(base, 'rb').read())
ver, banks, total = struct.unpack_from('<3I', d, 0)
assert (ver, banks, total) == (4, 1, 4)
# o ultimo registro (64x64 PSMT8) serve de modelo do cabecalho
p = 0x1C
recs = []
for k in range(total):
    h, lw, lh, psm = struct.unpack_from('<4I', d, p)
    ptr = (p + 0x27) & ~0xF
    size = (0x400 if psm == 0x13 else 0x40) + ((1 << lw) * (1 << lh) if psm == 0x13 else (1 << lw) * (1 << lh) // 2)
    recs.append((p, ptr, ptr + size))
    p = ptr + size
assert p == len(d), (p, len(d))
new = len(d)
while (new + 0x27) & ~0xF != new + 0x20:  # alinha para o cabecalho de 32 bytes
    d.append(0); new += 1
hdr = bytearray(d[recs[-1][0]:recs[-1][1]])  # cabecalho (ate a paleta) do ultimo registro
assert len(hdr) == 32 or len(hdr) == 36, len(hdr)
hdr = bytearray(32)
struct.pack_into('<IIII', hdr, 0, (crc('cj_photo.png') * 2) & 0xFFFFFFFF, 6, 6, 0x13)
d += hdr + foto
struct.pack_into('<I', d, 8, total + 1)
struct.pack_into('<I', d, 0x18, struct.unpack_from('<I', d, 0x18)[0] + 1)
open(tex_path, 'wb').write(d)
print('cj.tex.ps2:', len(d), 'bytes, 5 texturas; hash cj_photo.png =', hex((crc('cj_photo.png') * 2) & 0xFFFFFFFF))
