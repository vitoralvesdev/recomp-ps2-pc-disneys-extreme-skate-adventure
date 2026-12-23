"""Ajuste do modelo 'GTA SA - Carl Johnson' (ja em pose em T, esqueleto proprio) ao esqueleto do Kid do jogo.
Nada e girado: so (1) o braco e esticado ate o comprimento do esqueleto e levantado para a horizontal, (2) as pernas
sao alinhadas ao eixo das pernas do esqueleto, (3) a cabeca e ampliada de leve para a camera do jogo."""
import numpy as np

BASE = '../cj2_src/GTA SA - Carl Johnson/'

def load_obj():
    V = []; VT = []; F = []; cur = None
    for l in open(BASE + 'CarlJohnson-GTASA.obj', errors='replace'):
        t = l.split()
        if not t: continue
        if t[0] == 'v': V.append([float(x) for x in t[1:4]])
        elif t[0] == 'vt': VT.append([float(x) for x in t[1:3]])
        elif t[0] == 'usemtl': cur = t[1]
        elif t[0] == 'f' and cur in ('body_upper', 'head', 'legs', 'shoes'):
            F.append(({'body_upper': 'torso'}.get(cur, cur), [tuple(int(i) if i else 0 for i in x.split('/')) for x in t[1:]]))
    return np.array(V), np.array(VT), F

def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3 - 2 * t)

P = dict(
    arm_x0=8.0, arm_len_k=(43.4 - 8.0) / (35.6 - 8.0), arm_axis_y=58.9, arm_thick=1.22,
    head_s=1.4, head_piv=(0.0, 62.6, 0.8),
    kid_leg=[(8, 16.6), (12, 15.7), (16, 13.4), (20, 12.2), (24, 10.5), (28, 9.3), (32, 6.5), (36, 4.5), (44, 4.2)],
)
ARM_Y = None      # (|x|, y medio do braco) do modelo; preenchido por prepare()
LEG_C = None      # (y, x medio da perna) do modelo
YMAP = ([0.0, 44.0, 71.4], [2.5, 44.4, 71.8])

def prepare(V, groups):
    global ARM_Y, LEG_C
    arm = [(abs(p[0]), p[1]) for i, p in enumerate(V) if groups.get(i) == 'torso' and abs(p[0]) > 10 and p[1] > 50]
    arm = np.array(sorted(arm)); xs = np.arange(10, 36, 2.0); ys = []
    for x in xs:
        m = (arm[:, 0] >= x) & (arm[:, 0] < x + 2)
        ys.append(arm[m, 1].mean() if m.any() else np.nan)
    ys = np.array(ys); ok = ~np.isnan(ys)
    ARM_Y = (xs[ok] + 1.0, ys[ok])
    leg = np.array([(p[1], abs(p[0])) for i, p in enumerate(V) if groups.get(i) in ('legs', 'shoes') and abs(p[0]) > 0.5])
    ys2 = np.arange(0.0, 46.0, 3.0); cs = []
    for y in ys2:
        m = (leg[:, 0] >= y) & (leg[:, 0] < y + 3)
        cs.append(leg[m, 1].mean() if m.any() else np.nan)
    cs = np.array(cs); ok = ~np.isnan(cs)
    cf = np.polyfit(ys2[ok] + 1.5, cs[ok], 1)
    LEG_C = (ys2, np.polyval(cf, ys2 + 1.5))

def kid_c(y):
    k = np.array(P['kid_leg']); return np.interp(y, k[:, 0], k[:, 1])

def fit(p, grp):
    x0, y0, z0 = p
    ax = abs(x0); side = 1.0 if x0 >= 0 else -1.0
    y = float(np.interp(y0, YMAP[0], YMAP[1]))
    x = ax; z = z0
    # ---- braco: horizontaliza (sobe a ponta ate o eixo do esqueleto), estica e engrossa de leve
    wa = float(smooth(P['arm_x0'], P['arm_x0'] + 5.0, ax)) if (grp == 'torso' and y0 > 50.0) else 0.0
    if wa > 0:
        yc = float(np.interp(ax, ARM_Y[0], ARM_Y[1]))            # eixo do braco neste ponto (no modelo)
        xa = P['arm_x0'] + (ax - P['arm_x0']) * P['arm_len_k']
        ya = P['arm_axis_y'] + (y0 - yc) * P['arm_thick']
        za = 0.9 + (z0 - 0.9) * P['arm_thick']
        x, y, z = x * (1 - wa) + xa * wa, y * (1 - wa) + ya * wa, z * (1 - wa) + za * wa
    # ---- pernas e sapatos: cada perna gira como um bloco em torno do quadril ate o eixo do esqueleto (que as tem abertas);
    # perto do pe a rotacao vira so deslocamento, para o sapato ficar reto no chao.
    if grp in ('legs', 'shoes'):
        kc = np.array(P['kid_leg'])
        py = float(np.interp(44.0, YMAP[0], YMAP[1])); px = float(np.interp(44.0, LEG_C[0], LEG_C[1]))
        ay = float(np.interp(8.0, YMAP[0], YMAP[1]))
        ang = float(np.arctan2(kid_c(8.0) - kid_c(44.0), py - ay))
        sd = float(np.clip(x0 / 1.2, -1, 1)); wpos = 0.5 + 0.5 * sd
        outs = []
        for sg in (1.0, -1.0):
            q = np.array([sg * x0, y])
            c, s_ = np.cos(ang), np.sin(ang)
            def rot(v):
                d = v - np.array([px, py]); return np.array([px + c * d[0] - s_ * d[1], py + s_ * d[0] + c * d[1]])
            r = rot(q)
            a_ = np.array([px, ay]); tr = q + (rot(a_) - a_)
            ft = float(smooth(ay + 1.0, ay + 22.0, y))
            o = tr * (1 - ft) + r * ft
            if grp == 'legs': o = q * float(smooth(py - 16.0, py + 1.0, y)) + o * (1.0 - float(smooth(py - 16.0, py + 1.0, y)))
            outs.append((sg * o[0], o[1]))
        x_ = outs[0][0] * wpos + outs[1][0] * (1 - wpos); y_ = outs[0][1] * wpos + outs[1][1] * (1 - wpos)
        if grp == 'shoes': y_ += 0.0
        return np.array([x_, y_, z])
    # ---- cabeca e pescoco
    hw = 1.0 if grp == 'head' else float(smooth(60.0, 63.5, y0)) * (1.0 - float(smooth(4.5, 7.0, ax))) if grp == 'torso' else 0.0
    if hw > 0:
        piv = np.array([0.0, float(np.interp(P['head_piv'][1], YMAP[0], YMAP[1])), P['head_piv'][2]])
        s = P['head_s'] if grp == 'head' else 1.0 + (P['head_s'] - 1.0) * float(smooth(62.0, 66.0, y0))
        h = piv + np.array([ax * s, (y - piv[1]) * s, (z - piv[2]) * s])
        x, y, z = x * (1 - hw) + h[0] * hw, y * (1 - hw) + h[1] * hw, z * (1 - hw) + h[2] * hw
    return np.array([side * x, y, z])

def fit_all(V, groups):
    prepare(V, groups)
    return np.array([fit(p, groups.get(i, 'torso')) for i, p in enumerate(V)])
