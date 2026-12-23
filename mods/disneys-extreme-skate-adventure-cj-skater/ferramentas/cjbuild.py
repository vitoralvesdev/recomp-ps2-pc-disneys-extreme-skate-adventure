"""Conversor do modelo do CJ (OBJ) para o formato do jogo (.skin.ps2 + .tex.ps2 + .cas.ps2).

Rode de dentro da pasta de trabalho (python -I <este arquivo>), com:
  cj_src/CJ 3D Model/cj.obj e PNG Textures/{head,torso,jeans,sneaker}.png   (modelo que o usuario forneceu)
  skin/models_boy_boy.skin.ps2                                               (extrair_boy.py)
Grava cjout/cj.{skin,tex,cas}.ps2, que vao em mods/cj/models/cj/. O modelo e a textura sao da Rockstar:
nada disso entra no repositorio. Formato e medicoes: docs/historico-tecnico.md.
"""
import sys, struct, os, numpy as np
sys.path.insert(0, '.')
from cjfit import *
from skinlib import parse_skin
from qbx import ck
from PIL import Image
from scipy.spatial import cKDTree

OUT = 'cjout/'
os.makedirs(OUT, exist_ok=True)
MAXV = 780            # vertices per mesh (boy has 870, woody 784)

V, VT, F = load_obj()
vg = {}
for g, f in F:
    for t in f: vg.setdefault(t[0] - 1, g)
Q = fit_all(V, vg)

# ---------------- bracos do Kid ----------------
# O braco do modelo original (pose A, malha grande) nao serve no esqueleto do Kid. Seus triangulos sao descartados; os bracos
# (mangas, antebracos e maos) vem da malha do proprio Kid (mesmos ossos e pesos), com a pele recolorida para a do CJ.
def _is_arm(vi): return False   # o braco e o do proprio CJ (cjfit.arm_pose); nada e descartado
new_tris = []; base_i = len(V); vt_i = 0

# ---------------- weights from boy ----------------
B = parse_skin(open('skin/models_boy_boy.skin.ps2', 'rb').read())
bpos = []; bw = []; bb = []
for m in B['meshes'][:9]:
    for v in m.verts:
        if sum(v['w']) > 0.5:
            bpos.append(v['pos']); bw.append(v['w']); bb.append(v['b'])
bpos = np.array(bpos)
tree = cKDTree(bpos)

def weights_for(p):
    dist, idx = tree.query(p, k=3)
    acc = {}
    for dd, i in zip(dist, idx):
        wt = 1.0 / (dd + 0.25)
        for b, w in zip(bb[i], bw[i]):
            if w > 0: acc[b] = acc.get(b, 0.0) + w * wt
    items = sorted(acc.items(), key=lambda kv: -kv[1])[:3]
    s = sum(w for _, w in items)
    items = [(b, w / s) for b, w in items]
    while len(items) < 3: items.append((0, 0.0))
    return items

# ---------------- normals ----------------
tris = []   # (group, [(vi,vti)x3])
for g, f in F:
    for k in range(1, len(f) - 1):
        tt = [f[0], f[k], f[k + 1]]
        if g == 'torso' and False: continue
        tris.append((g, tt))
for t in new_tris:
    tris.append(('torso', [(base_i + i + 1, vt_i, 0) for i in t]))
vn = np.zeros_like(Q)
for g, t in tris:
    a, b, c = [Q[x[0] - 1] for x in t]
    n = np.cross(b - a, c - a)
    for x in t: vn[x[0] - 1] += n
nl = np.linalg.norm(vn, axis=1); nl[nl == 0] = 1
vn = vn / nl[:, None]
cen = Q.mean(0)
# outward check
agree = np.mean([np.dot(vn[i], Q[i] - np.array([0, Q[i][1], 0])) > 0 for i in range(len(Q)) if abs(Q[i][0]) < 8 and 30 < Q[i][1] < 55])
flipn = agree < 0.5
print('normals outward fraction (torso test):', agree, 'flip' if flipn else 'ok')
if flipn: vn = -vn
# vertex order: raw cross must point INWARD (clockwise seen from outside) -> compare with vn
def order_tri(t):
    a, b, c = [Q[x[0] - 1] for x in t]
    n = np.cross(b - a, c - a)
    vsum = sum(vn[x[0] - 1] for x in t)
    return t if n @ vsum < 0 else [t[0], t[2], t[1]]

# ---------------- materials / chunks ----------------
GROUP_TEX = {'head': ('head', 128, 128), 'torso': ('torso', 256, 256), 'legs': ('jeans', 128, 256), 'shoes': ('sneaker', 64, 64), 'armA': ('armA', 64, 64), 'armB': ('armB', 64, 64)}
tex_ck = {g: ck('cj_' + GROUP_TEX[g][0]) for g in GROUP_TEX}
DICT_CK = ck('cj_tex')
TEXFILE = {'head': 'head.png', 'torso': 'upper body.png', 'jeans': 'legs.png', 'sneaker': 'shoes.png'}
chunks = []          # (group, [tris])
for g in ('head', 'torso', 'legs', 'shoes'):
    cur = []
    for gg, t in tris:
        if gg != g: continue
        cur.append(order_tri(t))
        if len(cur) * 3 >= MAXV - 2:
            chunks.append((g, cur)); cur = []
    if cur: chunks.append((g, cur))
ARM_DY, ARM_DX = -2.8, 2.0
KID_ARMS = []       # malhas do boy.skin: manga D, manga E, antebracos+maos
for mi, g in KID_ARMS: chunks.append((g, None))
print('chunks', [(g, (len(c) * 3 if c else 0)) for g, c in chunks])
mat_ck = [ck('cj_mat_%d' % i) for i in range(len(chunks))]

def f32(x): return struct.pack('<f', float(x))
def u32(x): return struct.pack('<I', x & 0xffffffff)

meshes = []
allpos = []
for ci, (g, ts) in enumerate(chunks):
    verts = []
    if ts is None:                       # malha do Kid copiada como esta (tiras, UV, normais e pesos do boy.skin)
        km = B['meshes'][KID_ARMS[ci - (len(chunks) - len(KID_ARMS))][0]]
        for v in km.verts:
            its = [(bb_, ww_) for bb_, ww_ in zip(v['b'], v['w'])]
            pp = np.array(v['pos'][:3], float)
            pp[1] += ARM_DY; pp[0] -= np.sign(pp[0]) * ARM_DX                 # alinha a saida do braco com a cava da regata do CJ
            verts.append(dict(uv=tuple(v['uv']), nrm=np.array(v['nrm']), pos=pp, items=its, fl=v['fl']))
            allpos.append(pp)
        meshes.append((ci, g, verts)); continue
    for t in ts:
        for k, (vi, vti, *_r) in enumerate(t):
            p = Q[vi - 1]
            uv = VT[vti - 1] if vti > 0 else np.array([0.0, 0.0])
            items = weights_for(p)
            verts.append(dict(uv=(uv[0], 1.0 - uv[1]), nrm=vn[vi - 1], pos=p, items=items, fl=(0x8000 if k < 2 else 0)))
            allpos.append(p)
    meshes.append((ci, g, verts))
allpos = np.array(allpos)
mn = allpos.min(0); mx = allpos.max(0)
mc = (mn + mx) / 2; mh = (mx - mn) / 2
mr = np.max(np.linalg.norm(allpos - mc, axis=1))

# ---------------- write skin ----------------
out = bytearray()
out += u32(3) + u32(4) + u32(1) + u32(len(chunks))
for ci, (g, ts) in enumerate(chunks):
    rec = [mat_ck[ci], 0, tex_ck[g], DICT_CK, 36, 26] + [0] * 12 + [1, 4, 0xc1000000]
    assert len(rec) == 21
    out += b''.join(u32(x) for x in rec)
out += u32(1) + u32(len(chunks)) + u32(DICT_CK) + u32(len(chunks))
for ci, g, verts in meshes:
    pos = np.array([v['pos'] for v in verts])
    lo = pos.min(0); hi = pos.max(0); c = (lo + hi) / 2; h = (hi - lo) / 2
    rad = float(np.max(np.linalg.norm(pos - c, axis=1)))
    hdr = [0x485b2eed, 0, 0x4b189680, 0, 0]
    out += b''.join(u32(x) for x in hdr)
    out += f32(mc[0]) + f32(mc[1]) + f32(mc[2]) + f32(mr)
    out += u32(mat_ck[ci]) + u32(0x80002097)
    out += f32(mh[0]) + f32(mh[1]) + f32(mh[2])
    out += f32(h[0]) + f32(h[1]) + f32(h[2])
    out += f32(c[0]) + f32(c[1]) + f32(c[2]) + f32(rad)
    out += u32(len(verts))
    for v in verts:
        (b0, w0), (b1, w1), (b2, w2) = v['items']
        out += f32(v['uv'][0]) + f32(v['uv'][1]) + u32(0x80808080)
        out += f32(v['nrm'][0]) + f32(v['nrm'][1]) + f32(v['nrm'][2])
        out += f32(w0) + f32(w1) + f32(w2) + u32(b0) + u32(b1) + u32(b2)
        out += f32(v['pos'][0]) + f32(v['pos'][1]) + f32(v['pos'][2]) + u32(v['fl'])
out += u32(0)
open(OUT + 'cj.skin.ps2', 'wb').write(out)
print('skin bytes', len(out))

# ---------------- write tex ----------------
tex = bytearray()
order = ['head', 'torso', 'legs', 'shoes']
KID_TEX = {'armA': 0x40068258, 'armB': 0xf87a0f18}      # texturas de pele do boy.tex usadas pelas malhas dos bracos
CJ_SKIN = np.array([88.0, 56.0, 40.0])                    # cor media da pele do CJ (braco da textura original), antes do sombreamento
def kid_tex(ck_):
    t = open('skin/models_boy_boy.tex.ps2', 'rb').read()
    p = 0x1c
    for k in range(struct.unpack_from('<I', t, 8)[0]):
        c, lw_, lh_, psm, cf = struct.unpack_from('<5I', t, p); w_, h_ = 1 << lw_, 1 << lh_
        data = p + (36 if k == 0 else 32); pn = 256 if psm == 0x13 else 16; pb = pn * (2 if cf == 2 else 4)
        if c == ck_:
            pal = np.frombuffer(t, dtype='<u4', count=pn, offset=data)
            if psm == 0x13: idx = np.frombuffer(t, dtype=np.uint8, count=w_ * h_, offset=data + pb).copy()
            else:
                raw = np.frombuffer(t, dtype=np.uint8, count=w_ * h_ // 2, offset=data + pb); idx = np.empty(w_ * h_, np.uint8); idx[0::2] = raw & 15; idx[1::2] = raw >> 4
            return pal, idx, w_, h_
        p = data + pb + (w_ * h_ if psm == 0x13 else w_ * h_ // 2)
    raise KeyError(hex(ck_))
def recolor(pal, idx):
    rgb = np.array([[int(c) & 255, (int(c) >> 8) & 255, (int(c) >> 16) & 255] for c in pal], float)
    lum = rgb @ np.array([0.30, 0.59, 0.11])
    cnt = np.bincount(idx, minlength=len(pal)).astype(float)
    ref = (lum * cnt).sum() / cnt.sum()
    out = np.clip(CJ_SKIN[None, :] * (lum / ref)[:, None], 0, 255)
    return out.astype(int)
tex += u32(4) + u32(1) + u32(len(order)) + u32(DICT_CK) + u32(0) + u32(0) + u32(len(order))
for k, g in enumerate(order):
    name, w, h = GROUP_TEX[g]
    if g in KID_TEX:
        kp, kidx, w, h = kid_tex(KID_TEX[g])
        rc = recolor(kp, kidx)
        pal = [0] * 768
        for i_ in range(len(kp)): pal[3 * i_:3 * i_ + 3] = [int(x) for x in rc[i_]]
        qbytes = bytes(kidx)
    else:
        im = Image.open(BASE + TEXFILE[name]).convert('RGB')
        im = im.resize((w, h), Image.LANCZOS) if im.size != (w, h) else im
        q = im.quantize(256, method=Image.MEDIANCUT, dither=Image.NONE)
        pal = q.getpalette()[:768]
        pal += [0] * (768 - len(pal))
        qbytes = bytes(q.tobytes())
    lw = w.bit_length() - 1; lh = h.bit_length() - 1
    tex += u32(tex_ck[g]) + u32(lw) + u32(lh) + u32(0x13) + u32(0)
    tex += u32(0) * (4 if k == 0 else 3)
    for i in range(256):
        tex += struct.pack('<I', pal[3 * i] | (pal[3 * i + 1] << 8) | (pal[3 * i + 2] << 16) | (0x80 << 24))
    tex += qbytes
open(OUT + 'cj.tex.ps2', 'wb').write(tex)
open(OUT + 'cj.cas.ps2', 'wb').write(bytes.fromhex('020000000000000000000000'))
print('tex bytes', len(tex))
