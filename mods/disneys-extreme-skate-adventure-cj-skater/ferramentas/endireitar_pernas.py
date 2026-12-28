"""Endireita as pernas de um cj.skin.ps2 ja convertido (nao precisa do modelo original).

A conversao misturava rotacao e deslocamento ao longo da perna e deixava as duas arqueadas na pose de repouso. Aqui essa
rotacao e desfeita (inversa numerica da formula de cjfit), o que devolve a perna reta do modelo, e so entao cada fatia e
deslocada em x ate o eixo (reta) da perna do Kid. Entre o tornozelo e a coxa a secao vira um tubo liso de calca
centrado nos ossos (textura mantida, normais refeitas), e os pesos da perna
seguem o perfil por altura do Kid (mesmas transicoes de quadril, joelho e tornozelo); o resto e o vizinho mais proximo. Rode uma vez sobre o skin arqueado.
Uso: python -I endireitar_pernas.py <boy.skin.ps2> <cj.skin.ps2 de entrada> <cj.skin.ps2 de saida>
(boy.skin.ps2: ver extrair_boy.py)
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from scipy.spatial import cKDTree
from skinlib import parse_skin
from qbx import ck

FOOT_Y, FULL_Y, HIP_Y = 8.0, 32.0, 44.0   # abaixo de FOOT_Y o sapato anda inteiro; entre FULL_Y e HIP_Y o efeito some


def centers(pts, sg, ys):
    """Meio (min+max)/2 de |x| da perna do lado sg em cada altura."""
    out = []
    for y in ys:
        m = (pts[:, 0] * sg > 0.6) & (np.abs(pts[:, 1] - y) < 2.0)
        x = np.abs(pts[m, 0])
        out.append((x.min() + x.max()) / 2 if len(x) > 2 else np.nan)
    out = np.array(out)
    ok = ~np.isnan(out)
    return np.interp(ys, ys[ok], out[ok])


def bowed(x, y, px, shoe):
    """A transformacao antiga das pernas (cjfit.fit) sobre um ponto ja remapeado em altura: x=|x| do modelo com sinal."""
    py, ay = 44.4, float(np.interp(8.0, [0.0, 44.0], [2.5, 44.4]))
    ang = np.arctan2(16.6 - 4.2, py - ay)
    c, s = np.cos(ang), np.sin(ang)
    sd = float(np.clip(x / 1.2, -1, 1))
    wpos = 0.5 + 0.5 * sd
    ft = smooth(ay + 1.0, ay + 22.0, y)
    out = []
    for sg in (1.0, -1.0):
        q = np.array([sg * x, y])
        rot = lambda v: np.array([px + c * (v[0] - px) - s * (v[1] - py), py + s * (v[0] - px) + c * (v[1] - py)])
        a = np.array([px, ay])
        o = (q + rot(a) - a) * (1 - ft) + rot(q) * ft
        if not shoe:
            k = smooth(py - 16.0, py + 1.0, y)
            o = q * k + o * (1 - k)
        out.append((sg * o[0], o[1]))
    return np.array(out[0]) * wpos + np.array(out[1]) * (1 - wpos)


def smooth(a, b, x):
    t = float(np.clip((x - a) / (b - a), 0.0, 1.0))
    return t * t * (3 - 2 * t)


def unbow(x, y, shoe, px=3.0):
    """(x, y) original de um vertice arqueado, por Newton."""
    goal = np.array([x, y])
    p = goal - [np.sign(x) * np.interp(y, [4.0, 44.0], [11.0, 0.0]), np.interp(y, [4.0, 20.0], [2.0, 0.0])]
    for _ in range(40):
        e = bowed(p[0], p[1], px, shoe) - goal
        if np.abs(e).max() < 1e-4:
            break
        j = np.column_stack([(bowed(*(p + d), px, shoe) - bowed(*(p - d), px, shoe)) / 2e-3 for d in np.eye(2) * 1e-3])
        step = np.linalg.lstsq(j, e, rcond=None)[0]
        p = p - np.clip(step, -2, 2)
    return p, float(np.abs(bowed(p[0], p[1], px, shoe) - goal).max())


def main():
    boy = parse_skin(open(sys.argv[1], 'rb').read())
    data = bytearray(open(sys.argv[2], 'rb').read())
    cj = parse_skin(bytes(data))
    bv = [v for m in boy['meshes'][:9] for v in m.verts if sum(v['w']) > 0.5]
    bpos = np.array([v['pos'] for v in bv])
    tree = cKDTree(bpos)
    shoe_tex = ck('cj_sneaker')
    shoe_mats = {w[0] for _, w in cj['mats'] if w[2] == shoe_tex}
    worst = 0.0
    for m in cj['meshes']:
        shoe = m.hdr[9] in shoe_mats
        for v in m.verts:
            x, y, z = v['pos']
            if y < HIP_Y and abs(x) < 26 and y > 0:
                (x, y), err = unbow(x, y, shoe)
                worst = max(worst, err)
                v['pos'] = (float(x), float(y), z)
    print('erro maximo da inversa: %.4f' % worst)
    cpos = np.array([v['pos'] for m in cj['meshes'] for v in m.verts])
    legs = lambda p: p[(p[:, 1] < HIP_Y) & (np.abs(p[:, 0]) < 26)]
    ys = np.arange(FOOT_Y, HIP_Y - 3, 2.0)
    delta = {}
    for sg in (1.0, -1.0):
        kid = centers(legs(bpos), sg, ys)
        fit = np.polyval(np.polyfit(ys[ys <= FULL_Y], kid[ys <= FULL_Y], 1), ys)   # o eixo do Kid como reta
        delta[sg] = fit - centers(legs(cpos), sg, ys)

    def weights_for(p):
        dist, idx = tree.query(p, k=3)
        acc = {}
        for dd, i in zip(dist, idx):
            for b, w in zip(bv[i]['b'], bv[i]['w']):
                if w > 0:
                    acc[b] = acc.get(b, 0.0) + w / (dd + 0.25)
        items = sorted(acc.items(), key=lambda kv: -kv[1])[:3]
        s = sum(w for _, w in items)
        items = [(b, w / s) for b, w in items]
        return items + [(0, 0.0)] * (3 - len(items))

    # perfil de pesos do Kid por altura, por lado: media dos vertices de cada fatia
    py_ = np.arange(10.0, 37.0, 2.0)
    profile = {}
    for sg in (1.0, -1.0):
        rows = []
        for yy in py_:
            acc, n = {}, 0
            for v in bv:
                if abs(v['pos'][1] - yy) < 1.5 and 0.6 < v['pos'][0] * sg < 26:
                    n += 1
                    for b, w in zip(v['b'], v['w']):
                        if w > 0:
                            acc[b] = acc.get(b, 0.0) + w
            rows.append({b: w / n for b, w in acc.items()})
        profile[sg] = rows

    def leg_weights(p):
        x, y, z = p
        near = dict((b, w) for b, w in weights_for(p) if w > 0)
        sg = 1.0 if x >= 0 else -1.0
        # quanto do perfil vale: nada no sapato nem no quadril/cavalo
        a = smooth(9.0, 12.0, y) * (1.0 - smooth(30.0, 36.0, y))
        if y > 24.0:
            a *= float(np.clip((abs(x) - 0.6) / 3.0, 0, 1))
        rows = profile[sg]
        acc = {}
        for b in set().union(*rows):
            w = float(np.interp(y, py_, [r.get(b, 0.0) for r in rows]))
            acc[b] = acc.get(b, 0.0) + a * w
        for b, w in near.items():
            acc[b] = acc.get(b, 0.0) + (1 - a) * w
        items = sorted(acc.items(), key=lambda kv: -kv[1])[:3]
        s = sum(w for _, w in items)
        items = [(b, w / s) for b, w in items if w > 0]
        return items + [(0, 0.0)] * (3 - len(items))

    def shear(x, y):
        if y >= HIP_Y or abs(x) >= 26:
            return x
        sg = 1.0 if x >= 0 else -1.0
        w = smooth(0.0, 1.0, (HIP_Y - y) / (HIP_Y - FULL_Y))
        if y > FULL_Y - 8:
            w *= float(np.clip(abs(x) / 3.0, 0, 1))      # o meio do cavalo nao abre
        return x + sg * w * float(np.interp(max(y, FOOT_Y), ys, delta[sg]))

    straight = np.array([(shear(x, y), y, z) for x, y, z in cpos])

    # tubo da calca: eixo nos ossos do Kid (quadril, joelho, tornozelo) e raios por altura
    ax_y = [11.0, 25.0, 35.0]
    ax_x, ax_z = [16.1, 9.6, 5.4], [-1.0, 0.2, -0.8]
    r_y = [6.0, 9.0, 12.0, 17.0, 22.0, 27.0, 32.0]
    r_x = [3.7, 3.5, 3.4, 3.3, 3.5, 3.9, 4.4]
    r_z = [4.2, 3.8, 3.6, 3.5, 3.7, 4.1, 4.9]

    sect = {}
    zy = np.arange(6.5, 34.0, 2.5)
    for sg in (1.0, -1.0):
        rows = []
        for yy in zy:
            q = straight[(straight[:, 0] * sg > 0.6) & (np.abs(straight[:, 0]) < 26) & (np.abs(straight[:, 1] - yy) < 2.5)]
            x = np.abs(q[:, 0]) - np.interp(q[:, 1], ax_y, ax_x)          # sem a inclinacao da perna
            rows.append(((x.min() + x.max()) / 2, max(np.ptp(x) / 2, 1.0),
                         (q[:, 2].min() + q[:, 2].max()) / 2, max(np.ptp(q[:, 2]) / 2, 1.0)))
        sect[sg] = np.array(rows)

    def tube(x, y, z, sg):
        """Ponto levado para o tubo, no mesmo angulo em que estava em torno da perna."""
        cx, hx, cz, hz = (float(np.interp(y, zy, sect[sg][:, c])) for c in range(4))
        u = (abs(x) - float(np.interp(y, ax_y, ax_x)) - cx) / hx
        v = (z - cz) / hz
        n = max(float(np.hypot(u, v)), 0.35)
        a = 0.85 * smooth(5.0, 7.5, y) * (1.0 - smooth(27.0, 34.0, y))
        if y > 24.0:
            a *= float(np.clip((abs(x) - 0.6) / 3.0, 0, 1))
        nx = float(np.interp(y, ax_y, ax_x)) + float(np.interp(y, r_y, r_x)) * u / n / 0.94     # 0.94 = cos da inclinacao
        nz = float(np.interp(y, ax_y, ax_z)) + float(np.interp(y, r_y, r_z)) * v / n
        return x + a * (sg * nx - x), z + a * (nz - z)

    def renormal(m, pos, changed):
        """Normais suaves (por posicao) dos vertices mexidos, no mesmo sentido da normal antiga."""
        acc = {}
        key = lambda q: tuple(np.round(q, 3))
        for i in range(2, len(pos)):
            if m.verts[i]['fl'] & 0x8000:
                continue
            a, b, c = (np.array(pos[k]) for k in (i - 2, i - 1, i))
            n = np.cross(b - a, c - a)
            for k in (i - 2, i - 1, i):
                old = np.array(m.verts[k]['nrm'])
                acc[key(pos[k])] = acc.get(key(pos[k]), 0) + (n if n @ old >= 0 else -n)
        for i in changed:
            n = acc.get(key(pos[i]))
            if n is not None and np.linalg.norm(n) > 0:
                struct.pack_into('<3f', data, m.off + 0x58 + 64 * i + 12, *(n / np.linalg.norm(n)))

    moved = []
    for m in cj['meshes']:
        pos, changed = [], []
        shoe = m.hdr[9] in shoe_mats
        for i, v in enumerate(m.verts):
            x, y, z = v['pos']
            at = m.off + 0x58 + 64 * i
            if y < HIP_Y and abs(x) < 26:
                sg = 1.0 if x >= 0 else -1.0
                x = shear(x, y)
                struct.pack_into('<2f', data, at + 48, x, y)
                if not shoe:
                    x, z = tube(x, y, z, sg)
                struct.pack_into('<f', data, at + 48, x)
                struct.pack_into('<f', data, at + 56, z)
                items = leg_weights((x, y, z))
                struct.pack_into('<3f3I', data, at + 24, *[w_ for _, w_ in items], *[b for b, _ in items])
            pos.append((x, y, z))
            if not shoe and 5.0 < y < 34.0 and abs(x) < 26:
                changed.append(i)
        renormal(m, pos, changed)
        moved.append(np.array(pos))

    allpos = np.vstack(moved)
    mc = (allpos.min(0) + allpos.max(0)) / 2
    mh = (allpos.max(0) - allpos.min(0)) / 2
    mr = float(np.max(np.linalg.norm(allpos - mc, axis=1)))
    for m, pos in zip(cj['meshes'], moved):
        lo, hi = pos.min(0), pos.max(0)
        c = (lo + hi) / 2
        rad = float(np.max(np.linalg.norm(pos - c, axis=1)))
        struct.pack_into('<4f', data, m.off + 20, *mc, mr)
        struct.pack_into('<10f', data, m.off + 44, *mh, *((hi - lo) / 2), *c, rad)
    open(sys.argv[3], 'wb').write(data)
    print('ok, %d bytes' % len(data))


if __name__ == '__main__':
    main()
