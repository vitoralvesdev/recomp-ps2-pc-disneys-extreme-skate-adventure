"""Gera a foto 64x64 do CJ para a faixa da selecao (Woody ocupa a face; ver docs/mod-cj.md).
Uso (na pasta de trabalho, depois do cjbuild.py): python -I cjphoto.py  -> cjout/foto.bin (CLUT RGBA8 + 64x64 indices, de baixo para cima)"""
import sys, numpy as np, struct
sys.path.insert(0, '.')
from render import load, render
from PIL import Image
P, T, mat = load('cj')
P['meshes'] = P['meshes'][:3]            # as malhas da cabeca vem primeiro
render(P, T, mat, 0, W=320, H=320, out='cj_head_raw.png')
im = np.array(Image.open('cj_head_raw.png').convert('RGB')).astype(int)
bg = (im == 40).all(-1)
ys, xs = np.mgrid[0:320, 0:320]
grad = np.stack([30 + ys // 8, 80 + ys // 5, 30 + ys // 8], -1)     # fundo verde (Grove Street)
out = np.where(bg[..., None], grad, im).astype(np.uint8)
out = np.pad(out, ((0, 0), (40, 0), (0, 0)), mode='edge')
img = Image.fromarray(out).crop((23, 10, 323, 310)).resize((64, 64), Image.LANCZOS)
q = img.quantize(256, method=Image.MEDIANCUT, dither=Image.NONE)
pal = q.getpalette()[:768]; pal += [0] * (768 - len(pal))
clut = b''.join(struct.pack('<I', pal[3*i] | pal[3*i+1] << 8 | pal[3*i+2] << 16 | 0x80 << 24) for i in range(256))
idx = np.array(q).reshape(64, 64)[::-1]
open('cjout/foto.bin', 'wb').write(clut + idx.tobytes())
img.resize((256, 256), Image.NEAREST).save('cj_photo_preview.png')
