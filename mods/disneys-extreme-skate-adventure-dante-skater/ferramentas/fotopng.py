"""Converte uma imagem (PNG/JPG) na foto 64x64 da selecao de personagem do CJ.
Uso: python -I fotopng.py <imagem> <foto.bin> [previa.png]
A imagem inteira e reduzida para 64x64 (o jogo a estica de volta para o formato largo da moldura).
foto.bin = CLUT RGBA8 de 256 cores (1024 bytes, alfa 0x80) + 64x64 indices de baixo para cima (4096 bytes)."""
import sys, struct, numpy as np
from PIL import Image
src, out = sys.argv[1], sys.argv[2]
img = Image.open(src).convert('RGB').resize((64, 64), Image.LANCZOS)
q = img.quantize(256, method=Image.MEDIANCUT, dither=Image.NONE)
pal = q.getpalette()[:768]; pal += [0] * (768 - len(pal))
clut = b''.join(struct.pack('<I', pal[3*i] | pal[3*i+1] << 8 | pal[3*i+2] << 16 | 0x80 << 24) for i in range(256))
idx = np.array(q).reshape(64, 64)[::-1]
open(out, 'wb').write(clut + idx.tobytes())
if len(sys.argv) > 3:
    img.resize((256, 256), Image.NEAREST).save(sys.argv[3])
