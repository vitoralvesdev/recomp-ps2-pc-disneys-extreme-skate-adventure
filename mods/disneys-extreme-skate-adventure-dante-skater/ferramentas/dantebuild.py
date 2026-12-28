"""Converte o modelo fornecido pelo usuario (OBJ em pose T + PNGs) para dante.skin/tex/cas.ps2.

Uso: python -I dantebuild.py <pasta-do-obj> <pasta-das-texturas> <pasta-de-trabalho> <saida> <jogo-extraido>
<pasta-de-trabalho> e a do extrair_boy.py do mod do CJ (skin/models_boy_boy.skin.ps2: esqueleto e pesos do Kid).
Aproveita o que o mod do CJ ensinou: pernas inclinadas em reta (sem arquear), bracos do proprio modelo,
texturas PSMT8 sem mipmap e normais suaves. Tamanho limitado ao do corpo do CJ (que carrega no jogo) e prancha
propria: a do Kid nao esta nos pacotes do menu.
"""
import sys, os, struct, heapq
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'disneys-extreme-skate-adventure-cj-skater', 'ferramentas'))
import numpy as np
from PIL import Image
from scipy.spatial import cKDTree
from skinlib import parse_skin
from qbx import ck
from prelib import load

OBJ_DIR, TEX_DIR, WORK, OUT, GAME = sys.argv[1:6]
MAXV = 780
TARGET_TRIS = 3600
SCALE = 36.3
ARM_Y, ARM_Z = 58.9, 0.54           # eixo do braco no esqueleto do Kid / altura do braco no modelo
SWORD = 'Material13'                # espada nas costas: rigida no osso do peito
COAT = ('Material1', 'Material2')   # sobretudo: nao pode rasgar entre as duas pernas

# ---------------- OBJ ----------------
V, VT, faces = [], [], []           # faces: [material, [v], [vt]]
mtl, textures, cur = {}, {}, None
for l in open(os.path.join(OBJ_DIR, 'DMC1 DANTE.mtl')):
    p = l.split()
    if not p: continue
    if p[0] == 'newmtl': cur = p[1]
    elif p[0] == 'map_Kd': textures[cur] = p[1]
for l in open(os.path.join(OBJ_DIR, 'DMC1 DANTE.obj')):
    p = l.split()
    if not p: continue
    if p[0] == 'v': V.append([float(x) for x in p[1:4]])
    elif p[0] == 'vt': VT.append((float(p[1]), float(p[2])))
    elif p[0] == 'usemtl': cur = p[1]
    elif p[0] == 'f':
        c = [x.split('/') for x in p[1:]]
        for k in range(1, len(c) - 1):
            t = (c[0], c[k], c[k + 1])
            faces.append([cur, [int(x[0]) - 1 for x in t], [int(x[1]) - 1 if len(x) > 1 and x[1] else -1 for x in t]])
V = np.array(V)
P = np.stack([V[:, 0], V[:, 2], -V[:, 1]], 1)     # OBJ Z-up, frente -Y  ->  jogo Y-up, frente +Z

def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3 - 2 * t)

# ---------------- solda por (material, posicao) ----------------
weld, pos, mat_of = {}, [], []
for f in faces:
    for k in range(3):
        key = (f[0], tuple(np.round(P[f[1][k]], 5)))
        if key not in weld:
            weld[key] = len(pos); pos.append(P[f[1][k]]); mat_of.append(f[0])
        f[1][k] = weld[key]
    f[2] = [VT[i] if i >= 0 else (0.0, 0.0) for i in f[2]]
pos = np.array(pos)
faces = [f for f in faces if len(set(f[1])) == 3]

# ---------------- simplificacao (quadricas, colapso de aresta) ----------------
def plane_q(n, p):
    v = np.append(n, -n @ p)
    return np.outer(v, v)

def normal(a, b, c):
    n = np.cross(b - a, c - a); l = np.linalg.norm(n)
    return n / l if l > 1e-12 else None

vf = [set() for _ in pos]
Q = np.zeros((len(pos), 4, 4))
edges = {}
for i, f in enumerate(faces):
    n = normal(*pos[f[1]])
    for k in range(3):
        vf[f[1][k]].add(i)
        if n is not None: Q[f[1][k]] += plane_q(n, pos[f[1][k]])
        edges.setdefault(tuple(sorted((f[1][k], f[1][(k + 1) % 3]))), []).append(i)
for (a, b), fs in edges.items():          # borda aberta: plano perpendicular segura o contorno
    if len(fs) != 1: continue
    n = normal(*pos[faces[fs[0]][1]])
    if n is None: continue
    m = np.cross(pos[b] - pos[a], n); l = np.linalg.norm(m)
    if l < 1e-12: continue
    for x in (a, b): Q[x] += 20.0 * plane_q(m / l, pos[a])

def cost(u, v):
    h = np.append(pos[v], 1.0)
    return float(h @ (Q[u] + Q[v]) @ h) + 1e-7 * float(np.sum((pos[u] - pos[v]) ** 2))

heap = []
for a, b in edges:
    heapq.heappush(heap, (cost(a, b), a, b)); heapq.heappush(heap, (cost(b, a), b, a))
alive = len(faces); dead = [False] * len(faces); gone = [False] * len(pos)
while heap and alive > TARGET_TRIS:
    c, u, v = heapq.heappop(heap)
    if gone[u] or gone[v]: continue
    shared = vf[u] & vf[v]
    if not shared: continue
    nc = cost(u, v)
    if nc > c + 1e-12:
        heapq.heappush(heap, (nc, u, v)); continue
    uvmap = {}                             # UV de u -> UV de v na mesma ilha; fora dela o colapso rasgaria a textura
    for i in shared:
        f = faces[i]; uvmap[f[2][f[1].index(u)]] = f[2][f[1].index(v)]
    ok = True
    for i in vf[u] - shared:
        f = faces[i]; k = f[1].index(u)
        if f[2][k] not in uvmap: ok = False; break
        new = list(f[1]); new[k] = v
        a, b = normal(*pos[f[1]]), normal(*pos[new])
        if b is None or (a is not None and a @ b < 0.2): ok = False; break
    if not ok: continue
    for i in shared:
        dead[i] = True; alive -= 1
        for x in faces[i][1]: vf[x].discard(i)
    for i in list(vf[u]):
        f = faces[i]; k = f[1].index(u)
        f[1][k] = v; f[2][k] = uvmap[f[2][k]]; vf[v].add(i)
    vf[u] = set(); gone[u] = True; Q[v] += Q[u]
    for i in vf[v]:
        for x in faces[i][1]:
            if x != v:
                heapq.heappush(heap, (cost(v, x), v, x)); heapq.heappush(heap, (cost(x, v), x, v))
faces = [f for i, f in enumerate(faces) if not dead[i]]
used = sorted({x for f in faces for x in f[1]})
print('triangulos', len(faces), 'vertices', len(used))

# ---------------- ajuste ao esqueleto do Kid ----------------
LEG_KID = np.polyfit([8, 16, 28, 44], [16.6, 13.4, 9.3, 4.2], 1)
def model_leg_line():
    pts = np.array([(y, abs(x)) for (x, y, z), m in zip(pos * SCALE + [0, ARM_Y - ARM_Z * SCALE, 0], mat_of) if m == 'Material6' and y < 40])
    return np.polyfit(pts[:, 0], pts[:, 1], 1)
LEG_MODEL = model_leg_line()

def fit(p, mat):
    x, y, z = p * SCALE + [0.0, ARM_Y - ARM_Z * SCALE, 0.0]
    ax, side = abs(x), 1.0 if x >= 0 else -1.0
    if mat == SWORD:
        return np.array([x, y, z])
    if y > 45 and ax > 7:                      # braco: estica ate o comprimento do esqueleto
        ax = float(np.interp(ax, [7, 26.1, 32.2], [7, 35.8, 43.4]))
    if y < 44:                                 # pernas: inclina em reta ate o eixo aberto do Kid
        yy = max(y, 6.0)
        d = np.polyval(LEG_KID, yy) - np.polyval(LEG_MODEL, yy)
        d *= 1.0 - float(smooth(36.0, 44.0, y))
        ax = max(0.0, ax + d * float(smooth(0.0, 2.5, ax)))
    x = side * ax
    w = float(smooth(62.5, 65.0, y)) if ax < 8 else 0.0
    if w > 0:                                  # cabeca um pouco maior, para a camera do jogo
        piv = np.array([0.0, 63.0, 0.0]); h = piv + (np.array([x, y, z]) - piv) * 1.3
        x, y, z = np.array([x, y, z]) * (1 - w) + h * w
    return np.array([x, y, z])

Pg = np.zeros_like(pos)
for i in used: Pg[i] = fit(pos[i], mat_of[i])

# ---------------- pesos do Kid ----------------
B = parse_skin(open(os.path.join(WORK, 'skin', 'models_boy_boy.skin.ps2'), 'rb').read())
ref = [(v['pos'], v['w'], v['b']) for m in B['meshes'][:9] for v in m.verts if sum(v['w']) > 0.5]
tree = cKDTree(np.array([r[0] for r in ref]))

def pad(items):
    items = sorted(items, key=lambda kv: -kv[1])[:3]
    s = sum(w for _, w in items)
    items = [(b, w / s) for b, w in items]
    return items + [(0, 0.0)] * (3 - len(items))

def weights_for(p, mat):
    x, y, z = p
    if mat == SWORD: return pad([(3, 1.0)])
    if mat in COAT and y < 44:
        a = 0.6 * float(smooth(44.0, 30.0, y) * smooth(0.0, 6.0, abs(x)))
        return pad([(1, 1.0 - a), (41 if x >= 0 else 34, a)])
    dist, idx = tree.query(p, k=4)
    acc = {}
    for d, i in zip(dist, idx):
        for b, w in zip(ref[i][2], ref[i][1]):
            if w > 0: acc[b] = acc.get(b, 0.0) + w / (d + 0.25)
    return pad(list(acc.items()))

W = {i: weights_for(Pg[i], mat_of[i]) for i in used}

# normais suaves pela posicao (soldando materiais diferentes)
acc = {}
key = {i: tuple(np.round(Pg[i], 2)) for i in used}
for f in faces:
    a, b, c = Pg[f[1]]
    n = np.cross(b - a, c - a)
    for i in f[1]: acc[key[i]] = acc.get(key[i], 0) + n
vn = {i: acc[key[i]] / (np.linalg.norm(acc[key[i]]) or 1.0) for i in used}

# ---------------- tiras ----------------
def stripify(fs):
    corner = [[(f[1][k], f[2][k]) for k in range(3)] for f in fs]
    ed = {}
    for i, c in enumerate(corner):
        for k in range(3): ed.setdefault(frozenset((c[k], c[(k + 1) % 3])), []).append(i)
    done = [False] * len(fs); strips = []
    free = lambda i: sum(not done[j] for k in range(3) for j in ed[frozenset((corner[i][k], corner[i][(k + 1) % 3]))] if j != i)
    for s in sorted(range(len(fs)), key=free):
        if done[s]: continue
        done[s] = True
        c = corner[s]
        best = None
        for r in range(3):
            st = [c[r], c[(r + 1) % 3], c[(r + 2) % 3]]; taken = []
            while len(st) < 200:
                nxt = next((j for j in ed.get(frozenset(st[-2:]), []) if not done[j] and j not in taken), None)
                if nxt is None: break
                rest = [x for x in corner[nxt] if x not in st[-2:]]
                if len(rest) != 1: break
                taken.append(nxt); st.append(rest[0])
            if best is None or len(st) > len(best[0]): best = (st, taken)
        for j in best[1]: done[j] = True
        strips.append(best[0])
    return strips

# ---------------- texturas ----------------
FILES = {n.lower()[:-4]: n for n in os.listdir(TEX_DIR) if n.lower().endswith('.png')}
def tex_name(mat):
    n = textures[mat].lower()
    return n if n in FILES else 'inner_diff'        # o arquivo nao traz "slow_shirt" (8 triangulos)
# Dois atlas 256x256 (o CJ usa 4 texturas e ~123 KB): textura -> (atlas, x, y, lado)
CELLS = {'slow_coat': (0, 0, 0, 128), 'slow_coat_2': (0, 128, 0, 128), 'face_diff': (0, 0, 128, 128), 'pants_d': (0, 128, 128, 128),
         'body_d': (1, 0, 0, 128)}
free = [(x, y) for y in range(0, 256, 64) for x in range(0, 256, 64) if not (x < 128 and y < 128)]
for n in sorted({tex_name(f[0]) for f in faces}):
    if n not in CELLS: CELLS[n] = (1, *free.pop(0), 64)
DICT_CK = ck('dante_tex')

u32 = lambda x: struct.pack('<I', x & 0xffffffff)
f32 = lambda *xs: struct.pack('<%df' % len(xs), *[float(x) for x in xs])

atlas = [Image.new('RGBA', (256, 256), (0, 0, 0, 255)) for _ in range(2)]
for n, (a_, x, y, size) in CELLS.items():
    atlas[a_].paste(Image.open(os.path.join(TEX_DIR, FILES[n])).convert('RGBA').resize((size, size), Image.LANCZOS), (x, y))
tex = bytearray(u32(4) + u32(1) + u32(2) + u32(DICT_CK) + u32(0) + u32(0) + u32(2))
for k, im in enumerate(atlas):
    clear = np.array(im)[:, :, 3] < 96
    q = im.convert('RGB').quantize(255, method=Image.MEDIANCUT, dither=Image.NONE)
    pal = q.getpalette()[:765]; pal += [0] * (765 - len(pal))
    idx = np.array(q, np.uint8); idx[clear] = 255
    tex += u32(ck('dante_atlas%d' % k)) + u32(8) + u32(8) + u32(0x13) + u32(0) + u32(0) * (4 if k == 0 else 3)
    for i in range(255):
        tex += u32(pal[3 * i] | (pal[3 * i + 1] << 8) | (pal[3 * i + 2] << 16) | 0x80000000)
    tex += u32(0) + idx.tobytes()

# UV original (com repeticao) -> celula do atlas; v cresce para baixo na imagem
def to_atlas(f):
    a_, x, y, size = CELLS[tex_name(f[0])]
    uv = np.array(f[2], float)
    uv -= np.floor(uv.mean(0))
    uv = np.clip(uv, 0.5 / size, 1.0 - 0.5 / size)
    return ['atlas%d' % a_, f[1], [((x + u * size) / 256.0, 1.0 - (y + (1.0 - v) * size) / 256.0) for u, v in uv]]
faces = [to_atlas(f) for f in faces]
mats = ['atlas0', 'atlas1']

# ---------------- malhas ----------------
meshes = []          # (material, [(corner, flag)])
for m in mats:
    cur = []
    for st in stripify([f for f in faces if f[0] == m]):
        if len(cur) + len(st) > MAXV:
            meshes.append((m, cur)); cur = []
        cur += [(c, 0x8000 if k < 2 else 0) for k, c in enumerate(st)]
    if cur: meshes.append((m, cur))

allpos = Pg[used]
mn, mx = allpos.min(0), allpos.max(0)
mc, mh = (mn + mx) / 2, (mx - mn) / 2
mr = np.max(np.linalg.norm(allpos - mc, axis=1))
out = bytearray(u32(3) + u32(4) + u32(1) + u32(len(meshes)))
mat_ck = [ck('dante_mat_%d' % i) for i in range(len(meshes))]
for i, (m, _) in enumerate(meshes):
    rec = [mat_ck[i], 0, ck('dante_' + m), DICT_CK, 36, 26] + [0] * 12 + [1, 4, 0xc1000000]
    out += b''.join(u32(x) for x in rec)
out += u32(1) + u32(len(meshes)) + u32(DICT_CK) + u32(len(meshes))
for i, (m, verts) in enumerate(meshes):
    p = np.array([Pg[c[0]] for c, _ in verts])
    lo, hi = p.min(0), p.max(0); c, h = (lo + hi) / 2, (hi - lo) / 2
    out += b''.join(u32(x) for x in (0x485b2eed, 0, 0x4b189680, 0, 0))
    out += f32(*mc, mr) + u32(mat_ck[i]) + u32(0x80002097) + f32(*mh) + f32(*h)
    out += f32(*c, np.max(np.linalg.norm(p - c, axis=1))) + u32(len(verts))
    for (vi, uv), fl in verts:
        (b0, w0), (b1, w1), (b2, w2) = W[vi]
        out += f32(uv[0], 1.0 - uv[1]) + u32(0x80808080) + f32(*vn[vi], w0, w1, w2)
        out += u32(b0) + u32(b1) + u32(b2) + f32(*Pg[vi]) + u32(fl)
out += u32(0)

os.makedirs(OUT, exist_ok=True)
open(os.path.join(OUT, 'dante.skin.ps2'), 'wb').write(out)
open(os.path.join(OUT, 'dante.tex.ps2'), 'wb').write(tex)
open(os.path.join(OUT, 'dante.cas.ps2'), 'wb').write(bytes.fromhex('020000000000000000000000'))
# prancha: copia da do Kid, com o nome do mod (o menu nao carrega skaterparts.pre)
board = {n.lower(): d for n, _, d in load(GAME, '\\pre\\skaterparts.pre')}
for part in ('skin', 'tex', 'cas'):
    open(os.path.join(OUT, 'danteboard.%s.ps2' % part), 'wb').write(board['models\\boy\\boyboard.%s.ps2' % part])
assert len(out) <= 400000 and len(tex) <= 135000, 'acima do tamanho do corpo do CJ'
print('malhas', len(meshes), 'vertices', sum(len(v) for _, v in meshes), 'texturas 2')
print('skin', len(out), 'tex', len(tex), 'caixa', mn.round(1), mx.round(1))
