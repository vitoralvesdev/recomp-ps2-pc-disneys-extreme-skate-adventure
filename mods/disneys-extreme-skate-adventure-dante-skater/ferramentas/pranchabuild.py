"""Gera a prancha propria deste mod (danteboard.skin/tex/cas.ps2).

Uso: python pranchabuild.py <jogo-extraido> <saida> [previa.png]

A forma e a da prancha do Kid (models/boy/boyboard, em skaterparts.pre); a arte (lixa, desenho de baixo e rodas) e
propria, desenhada aqui. Os checksums do dicionario e das texturas tambem sao proprios: com os do Kid, pranchas
carregadas juntas dividiriam as mesmas texturas.
"""
import os
import random
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from PIL import Image, ImageDraw, ImageFont
from prelib import load
from qbx import ck

TAG = 'dante'
W, H = 256, 512  # desenhado em 4x e reduzido para 64x128


def font(size):
    return ImageFont.truetype(os.path.join(os.environ.get('WINDIR', r'C:\Windows'), 'Fonts', 'impact.ttf'), size)


def vertical_text(img, text, size, fill, outline):
    """Escreve `text` ao longo da prancha, no centro."""
    layer = Image.new('RGBA', (H, W), (0, 0, 0, 0))
    ImageDraw.Draw(layer).text((H // 2, W // 2), text, font=font(size), fill=fill, anchor='mm', stroke_width=7,
                               stroke_fill=outline)
    img.alpha_composite(layer.rotate(90, expand=True))


def art_dante():
    """Asas prateadas sobre preto, com faixas vermelhas."""
    img = Image.new('RGBA', (W, H), (14, 12, 16, 255))
    d = ImageDraw.Draw(img)
    for offset, color in ((0, (150, 14, 26, 255)), (40, (210, 30, 40, 255))):
        d.polygon([(0, 30 + offset), (W, 130 + offset), (W, 158 + offset), (0, 58 + offset)], fill=color)
        d.polygon([(0, 440 - offset), (W, 340 - offset), (W, 368 - offset), (0, 468 - offset)], fill=color)
    silver, shade = (214, 218, 228, 255), (120, 126, 140, 255)
    for side in (-1, 1):
        for i in range(6):
            y = 196 + i * 27
            tip = 128 + side * (118 - i * 13)
            d.polygon([(128 + side * 10, y), (tip, y - 46), (tip - side * 16, y - 8), (128 + side * 10, y + 24)],
                      fill=silver if i % 2 == 0 else shade)
    d.polygon([(128, 130), (152, 190), (135, 190), (135, 372), (128, 402), (121, 372), (121, 190), (104, 190)],
              fill=silver, outline=(20, 18, 22, 255))
    vertical_text(img, 'DANTE', 92, (225, 34, 44, 255), (255, 255, 255, 255))
    return img, (150, 14, 26), (222, 40, 48)


def grip(edge, mark):
    """Lixa preta com borda na cor do personagem; os parafusos ficam onde os da prancha do Kid ficam."""
    rng = random.Random(7)
    img = Image.new('RGB', (64, 128), edge)
    noise = Image.new('RGB', (64, 128))
    noise.putdata([(v, v, v) for v in (rng.randint(18, 62) for _ in range(64 * 128))])
    mask = Image.new('L', (W, H), 0)
    ImageDraw.Draw(mask).rounded_rectangle([10, 10, W - 11, H - 11], radius=88, fill=255)
    img.paste(noise, (0, 0), mask.resize((64, 128), Image.LANCZOS))
    d = ImageDraw.Draw(img)
    d.line([(8, 64), (55, 64)], fill=mark, width=3)
    for y in (24, 32, 94, 103):
        for x in (23, 40):
            d.ellipse([x - 2, y - 2, x + 1, y + 1], fill=(205, 205, 205))
    return img


def paletted(img):
    """Paleta de 256 cores RGBA (alfa 0x80 = opaco no GS) seguida dos indices."""
    q = img.convert('RGB').quantize(256)
    pal = (q.getpalette() or [])[:768]
    pal += [0] * (768 - len(pal))
    return b''.join(bytes(pal[i:i + 3]) + b'\x80' for i in range(0, 768, 3)) + q.tobytes()


def records(tex):
    p = 0x1c
    out = []
    for k in range(struct.unpack_from('<I', tex, 8)[0]):
        checksum, lw, lh, psm = struct.unpack_from('<4I', tex, p)
        data = p + (36 if k == 0 else 32)
        out.append((p, data, checksum, 1 << lw, 1 << lh, psm))
        p = data + (1024 + (1 << lw) * (1 << lh) if psm == 0x13 else (1 << lw) * (1 << lh) * 3)
    assert p == len(tex), 'formato de textura inesperado'
    return out


def build(game, out_dir, preview=None):
    tag = TAG
    parts = {n.lower(): d for n, _, d in load(game, '\\pre\\skaterparts.pre')}
    skin, tex, cas = (bytearray(parts['models\\boy\\boyboard.%s.ps2' % e]) for e in ('skin', 'tex', 'cas'))
    under, edge, wheel = art_dante()
    recs = records(tex)
    assert [(r[3], r[4], r[5]) for r in recs] == [(32, 32, 0x13), (32, 32, 1), (64, 128, 0x13), (64, 128, 0x13)]

    def put(rec, payload):
        tex[rec[1]:rec[1] + len(payload)] = payload

    # rodas: o cinza do Kid passa para a cor do personagem (o miolo escuro e os brilhos continuam)
    pal = bytearray(tex[recs[0][1]:recs[0][1] + 1024])
    for i in range(0, 1024, 4):
        light = sum(pal[i:i + 3]) / 3
        if 90 <= light <= 215:
            pal[i:i + 3] = bytes(min(255, int(c * light / 150)) for c in wheel)
    put(recs[0], pal)
    put(recs[2], paletted(grip(edge, wheel)))
    # arte do usuario (prancha.png na pasta do mod), se houver, no lugar do desenho por codigo; ela entra em 128x256,
    # o dobro da original, para os textos continuarem legiveis
    art = os.path.join(HERE, '..', 'prancha.png')
    size = (64, 128)
    if os.path.isfile(art):
        under, size = Image.open(art).convert('RGBA'), (128, 256)
    last = recs[3]
    tex[last[1]:] = paletted(under.resize(size, Image.LANCZOS))  # e o ultimo registro: pode mudar de tamanho
    struct.pack_into('<2I', tex, last[0] + 4, size[0].bit_length() - 1, size[1].bit_length() - 1)

    # checksums proprios no dicionario e nas texturas, trocados tambem nas referencias do modelo
    renames = [(struct.unpack_from('<I', tex, 0x0c)[0], ck(tag + 'board_tex'))]
    renames += [(r[2], ck('%sboard_%d' % (tag, k))) for k, r in enumerate(recs)]
    struct.pack_into('<I', tex, 0x0c, renames[0][1])
    for r, (_, new) in zip(recs, renames[1:]):
        struct.pack_into('<I', tex, r[0], new)
    for old, new in renames:
        a, b = struct.pack('<I', old), struct.pack('<I', new)
        found = 0
        i = skin.find(a)
        while i >= 0:
            skin[i:i + 4] = b
            found += 1
            i = skin.find(a, i + 4)
        print('checksum %08x -> %08x: %d referencia(s) no modelo' % (old, new, found))

    os.makedirs(out_dir, exist_ok=True)
    for ext, data in (('skin', skin), ('tex', tex), ('cas', cas)):
        with open(os.path.join(out_dir, '%sboard.%s.ps2' % (tag, ext)), 'wb') as f:
            f.write(data)
    if preview:
        sheet = Image.new('RGB', (540, 512), (60, 60, 60))
        sheet.paste(grip(edge, wheel).resize((W, H), Image.NEAREST), (0, 0))
        sheet.paste(under.resize(size, Image.LANCZOS).resize((W, H), Image.NEAREST), (W + 20, 0))
        sheet.save(preview)


if __name__ == '__main__':
    build(*sys.argv[1:4])
