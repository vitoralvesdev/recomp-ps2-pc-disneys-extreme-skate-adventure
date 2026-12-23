"""Valida os .pre que o overlay do mod do CJ produz (saida do disc_overlay_offline_test), sem abrir o jogo.
Uso: python -I validar_saida.py <pasta-saida> <pasta-extraida-do-jogo>
Confere: todos os .qb tokenizam ate o 0x00 final; perfil/aparencia/array/ped/script de animacao presentes e
coerentes; arquivos do corpo e animacoes dentro dos .pre; foto igual ao foto.bin; cada .pre mantem cabecalho e contagem."""
import struct, sys, os

def crc(name):
    c = 0xFFFFFFFF
    for ch in name.lower().encode('latin1'):
        c ^= ch
        for _ in range(8):
            c = (c >> 1) ^ (0xEDB88320 if c & 1 else 0)
    return c

def lz(src, n):
    N, F = 4096, 18
    ring = bytearray(N); r = N - F; out = bytearray(); i = 0; fl = 0
    while len(out) < n and i < len(src):
        fl >>= 1
        if not fl & 0x100:
            fl = src[i] | 0xFF00; i += 1
        if fl & 1:
            c = src[i]; i += 1; out.append(c); ring[r] = c; r = (r + 1) & (N - 1)
        else:
            a, b = src[i], src[i + 1]; i += 2
            pos = a | ((b & 0xF0) << 4)
            for k in range((b & 15) + 3):
                if len(out) >= n: break
                c = ring[(pos + k) & (N - 1)]; out.append(c); ring[r] = c; r = (r + 1) & (N - 1)
    return bytes(out)

def parse_pre(b):
    total, ver, magic, n = struct.unpack_from('<IHHI', b, 0)
    assert magic == 0xABCD, 'cabecalho do .pre invalido'
    p = 12; out = {}
    for _ in range(n):
        dsz, csz, nl = struct.unpack_from('<3I', b, p); p += 12
        name = b[p:p + nl].split(b'\0')[0].decode('latin1'); p += nl
        st = csz or dsz; blob = b[p:p + st]; p = (p + st + 3) & ~3
        out[name.lower()] = blob if not csz else lz(blob, dsz)
    assert p <= len(b) + 3, 'entradas passam do fim do .pre'
    return out

def tokens(d):
    p = 0; out = []
    while p < len(d):
        t = d[p]; s = p; p += 1
        if t in (0x1B, 0x1C):
            n = struct.unpack_from('<I', d, p)[0]; p += 4 + n
        elif t == 0x2B:
            p += 4
            while d[p]: p += 1
            p += 1
        elif t in (0x2F, 0x37, 0x40, 0x41):
            n = struct.unpack_from('<I', d, p)[0]; p += 4 + 4 * n
        elif t in (2, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x2E):
            p += 4
        elif t == 0x1E: p += 12
        elif t == 0x1F: p += 8
        out.append((t, s))
        if t == 0: break
    assert out and out[-1][0] == 0 and p == len(d), 'QB nao termina no 0x00 final'
    return out

def name(n): return b'\x16' + struct.pack('<I', crc(n))

res = []
def check(ok, msg):
    res.append(ok); print(('OK   ' if ok else 'FALHA'), msg)

out_dir, game = sys.argv[1], sys.argv[-1]
etapa = 3  # o mod e sempre aplicado por inteiro
mod = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FOTO = os.path.exists(os.path.join(mod, 'foto_na_faixa.txt'))
pres = {f.lower(): parse_pre(open(os.path.join(out_dir, f), 'rb').read()) for f in os.listdir(out_dir) if f.endswith('.pre')}
for pn, files in pres.items():
    for fn, data in files.items():
        if fn.endswith('.qb'):
            try: tokens(data)
            except Exception as e: check(False, f'{pn}:{fn} tokeniza ({e})'); continue
    check(True, f'{pn}: {len(files)} entradas, todos os .qb tokenizam')

dt = pres['qb.pre']['scripts\\disneytricks.qb']
check(dt.count(name('appearance_cj') + b'\x07') >= 1, 'appearance_cj definido')
check(dt.count(name('CJBody')) >= 1, 'CJBody na tabela de corpos')
check((b'models/cj/cj.skin' in dt) == (etapa >= 3), 'corpo da aparencia: ' + ('models/cj/cj.skin' if etapa >= 3 else 'corpo do Kid'))
if etapa >= 2:
    sh = pres['skateshop.pre']
    sc = sh['levels\\skateshop\\skateshop_scripts.qb']; st = sh['levels\\skateshop\\skateshop.qb']
    check(sc.count(name('TRG_Ped_CJ')) == 1 and sc.count(name('TRG_Ped_Woody')) == 1, 'array da roleta: Woody no lugar + CJ acrescentado (1 cada)')
    check(sc.count(b'\x25\x0e' + name('disney_skater') + b'\x14\x17\x0d\x00\x00\x00\x0f') == (2 if (etapa >= 3 and FOTO) else 0), 'troca da face (CJ) so no modo experimental foto_na_faixa.txt')
    scn = pres.get('skateshopscn.pre', {})
    geom = scn.get('levels\\skateshop\\skateshop.geom.ps2')
    # com o tambor de 15 cartoes as contas de angulo usam o tamanho real da lista (15); sem ele, "$ array_size = 14" local
    n14 = sc.count(b'\x2d' + name('array_size') + b'\x07\x17\x0e\x00\x00\x00')
    check(n14 == (0 if geom else 3) and sc.count(name('cj_strip_size')) == 0, 'contas de angulo: ' + ('tamanho real (15) com o tambor novo' if geom else 'array_size = 14 sem o tambor novo'))
    if geom:
        import math
        u = lambda o: struct.unpack_from('<I', geom, o)[0]
        f4 = lambda o: struct.unpack_from('<f', geom, o)[0]
        B = 0x10
        check(len(geom) == 134224 + 0x60 + 0xe0 + 0x420 * 2 + 0x60, f'geom.ps2: tamanho ({len(geom)})')
        grp = None; seen = set(); stack = [B + u(B)]
        while stack and grp is None:
            n = stack.pop()
            while n and n not in seen and n + 0x60 <= len(geom):
                seen.add(n)
                if u(n + 0x30) == 0xaeffa246 and (u(n + 0x1c) & 7) == 5: grp = n; break
                if not (u(n + 0x1c) & 2) and u(n + 0x20) != 0xffffffff: stack.append(B + u(n + 0x20))
                n = 0 if u(n + 0x28) == 0xffffffff else B + u(n + 0x28)
        chain = []; n = B + u(grp + 0x20) if grp else 0
        while n and n + 0x60 <= len(geom) and len(chain) < 64:
            chain.append(n); s = u(n + 0x28); n = 0 if s == 0xffffffff else B + s
        cards = []
        for n in chain:
            P = B + u(n + 0x20); k = geom.find(bytes([9, 0x80, 4, 0x6d]), P, P + 0xe0)
            if k < 0: continue
            vs = [struct.unpack_from('<hhhh', geom, k + 4 + 8 * i) for i in range(4)]
            cx, cz = f4(n), f4(n + 8)
            psi = math.degrees(math.atan2(cz, cx)); R = math.hypot(cx, cz)
            hw = math.hypot(vs[0][0], vs[0][2]) / 16
            tau = math.degrees(math.atan2(vs[0][2], vs[0][0]))
            # v1 = -v0, v2 tem o mesmo (x,z) de v0, v3 o de v1; carta tangente: v0 a +90 graus do centro
            ok = vs[1][0] == -vs[0][0] and vs[1][2] == -vs[0][2] and vs[2][0] == vs[0][0] and vs[3][2] == vs[1][2]
            cards.append((n, psi, R, hw, (tau - psi + 180) % 360 - 180, ok))
        check(len(cards) == 15, f'15 cartoes na cadeia do movie_strip ({len(cards)})')
        check(all(c[5] for c in cards), 'vertices de cada cartao simetricos (v1=-v0, v2/v3 repetem x,z)')
        check(all(abs(c[4] - 90) < 1.0 for c in cards), 'cada cartao e tangente ao anel (v0 a +90 graus do centro)')
        check(all(abs(c[3] - c[2] * math.tan(math.pi / 15)) < 0.1 for c in cards), 'largura do cartao = 2*R*tan(pi/15)')
        ps = sorted(c[1] for c in cards)
        gaps = [(ps[(i + 1) % 15] - ps[i]) % 360 for i in range(15)]
        check(all(abs(g - 24) < 0.5 for g in gaps), 'cartoes a 24 graus um do outro (menor e maior folga: %.2f, %.2f)' % (min(gaps), max(gaps)))
        # anel de fundo (bordas de filme): 15 paineis de 4 vertices = 60, cantos a 24 graus, mesmo apotema que o original
        # anel de fundo (bordas de filme): 15 paineis de 4 vertices = 60 em DOIS pacotes (8 + 7 paineis); o VU1 nao aceitou um unico pacote de 60
        rings = [n for n in chain if u(n + 0x20) != 0xffffffff and u(B + u(n + 0x20)) & 0xffff > 13]  # cartoes tem QWC 13
        check(len(rings) == 2, 'anel de fundo em 2 nos (%d)' % len(rings))
        pv = []; ok = True; counts = []
        for n in rings:
            P = B + u(n + 0x20)
            ph = [o for o in range(P, P + 16 + 16 * (u(P) & 0xffff), 4) if (u(o) & 0xff00ffff) == 0x6d008009]
            if len(ph) != 1: ok = False; continue
            c = (u(ph[0]) >> 16) & 0xff; counts.append(c)
            size = 16 + 16 * (u(P) & 0xffff)
            gif = [o for o in range(P, P + 0x80, 4) if u(o) == (0x34c08000 | c) and u(o + 4) == 0x302e403c]
            ok = ok and len(gif) == 1 and u(gif[0] + 12) == 3 * c and u(P + size - 16) == 0x14000008 and geom[P + size - 12:P + size] == bytes(12)
            ok = ok and ph[0] + 4 + 8 * c + 32 <= P + size + 16
            pv += [struct.unpack_from('<4h', geom, ph[0] + 4 + 8 * i) for i in range(c)]
        check(ok and counts == [56, 56] and len(pv) == 112, 'anel: dois pacotes de 56 vertices (o VU1 so aceita esse formato), QWC, tag GIF (NLOOP, w=3n) e MSCAL 8 conferem')
        if ok and len(pv) == 112:
            deg = pv[56 + 4:]
            check(all(v[0] == deg[0][0] and v[1] == deg[0][1] and v[2] == deg[0][2] for v in deg), 'anel: 13 paineis do segundo pacote degenerados (vertices no mesmo ponto)')
            pv = pv[:56] + pv[56:60]
            rs = [math.hypot(v[0], v[2]) / 16 for v in pv]
            tops = [v for v in pv if v[1] > 0]
            ang = [math.degrees(math.atan2(pv[4 * s][2], pv[4 * s][0])) for s in range(15)]
            d = [(ang[(i + 1) % 15] - ang[i]) % 360 for i in range(15)]
            check(max(rs) - min(rs) < 0.2 and abs(sum(rs) / 60 - 88.15) < 0.3, 'anel: raio %.2f (apotema do original preservado)' % (sum(rs) / 60))
            check(all(abs(x - 336) < 0.5 for x in d) and len(tops) == 30, 'anel: 15 cantos, cada painel 24 graus (decrescente), 30 vertices no topo')
            check(all(pv[4 * s + 1][0] == pv[4 * ((s + 1) % 15)][0] and pv[4 * s + 1][2] == pv[4 * ((s + 1) % 15)][2] for s in range(15)), 'anel: cada painel termina onde o proximo comeca')
        keys = [u(c[0] + 0x2c) for c in cards]
        front = [c for c in cards if keys.count(u(c[0] + 0x2c)) == 1]
        check(len(front) == 1 and abs(front[0][1] - 0.2) < 1.0, 'cartao do indice 6 (outro banco de texturas) continua em psi ~ 0,2 graus')
        last = chain[-1]
        check(u(last + 0x28) == 0xffffffff and u(last + 0x20) + B + 0xe0 + 0x420 * 2 + 0x60 == len(geom), 'cartao novo e o ultimo da cadeia, com o pacote antes dos pacotes e do no do anel novo no fim do arquivo')
        # foto propria: o cartao novo usa o slot da bola de basquete (TBP 0x3a20, CBP 0x3fb1) e os pixels dessa textura sao a foto do CJ
        tex0 = struct.unpack_from('<Q', geom, B + u(last + 0x20) + 0x40)[0]
        fotof = os.path.join(mod, 'foto.bin')
        if os.path.exists(fotof):
            check((tex0 & 0x3fff) == 0x3a20 and ((tex0 >> 37) & 0x3fff) == 0x3fb1, 'cartao novo: TEX0 aponta para o slot 0x3a20/0x3fb1 (%x/%x)' % (tex0 & 0x3fff, (tex0 >> 37) & 0x3fff))
            tex = scn.get('levels\\skateshop\\skateshop.tex.ps2')
            foto = open(fotof, 'rb').read()
            hit = [o for o in range(0x144000, len(tex) - 5152, 16) if struct.unpack_from('<4I', tex, o) == (0x5e53c668, 6, 6, 0x13)] if tex else []
            check(len(hit) == 1 and tex[hit[0] + 32:hit[0] + 32 + 5120] == foto, 'textura 0x5e53c668 (slot 0x3a20) regravada com foto.bin')
    check(st.count(name('TRG_Ped_CJ')) == 1, 'ped TRG_Ped_CJ no palco')
if etapa >= 3:
    check(st.count(name('animload_cjped') + b'\x01') >= 1 and st.count(b'\x23' + name('animload_cjped')) == 1, 'script animload_cjped definido e chamado')
    check(sc.count(name('cj_photo.png')) == 0 and sc.count(b'cj_photo.png\x00') == (1 if FOTO else 0), 'script da faixa: cj_photo.png so no modo experimental')
    anims = [k for k in sh if k.startswith('.\\anims\\cjped\\')]
    check(len(anims) == 5, f'5 animacoes do Kid no skateshop.pre ({len(anims)})')
    cjtex = open(os.path.join(mod, 'models', 'cj', 'cj.tex.ps2.foto' if FOTO else 'cj.tex.ps2'), 'rb').read()
    foto = open(os.path.join(mod, 'foto.bin'), 'rb').read()
    key = struct.pack('<I', 0x3168fa04) + struct.pack('<III', 6, 6, 0x13)
    at = cjtex.find(key)
    check((struct.unpack_from('<3I', cjtex, 0) == (4, 1, 5) and at >= 0 and cjtex[at + 32:at + 32 + 5120] == foto) if FOTO else (struct.unpack_from('<3I', cjtex, 0) == (4, 1, 4)), 'cj.tex.ps2 do corpo (4 texturas do CJ, bracos incluidos; a variante da foto continua com as 4 antigas + foto)')
    ped = pres['skateshopped.pre']
    for pn in ('skateshopped.pre', 'anims_kid.pre'):
        for leaf in ('cj.skin.ps2', 'cj.tex.ps2', 'cj.cas.ps2', 'cjboard.skin.ps2', 'cjboard.tex.ps2', 'cjboard.cas.ps2'):
            want = open(os.path.join(mod, 'models', 'cj', leaf), 'rb').read()
            check(pres[pn].get('models\\cj\\' + leaf) == want, f'{pn}: models\\cj\\{leaf} identico ao gerado')
    bl = pres['qb.pre']['scripts\\bails.qb']
    check(bl.count(name('cj_voice_bail')) == 2, 'bails.qb: cj_voice_bail chamado e definido')
print('RESULTADO:', 'tudo certo' if all(res) else 'HA FALHAS')
sys.exit(0 if all(res) else 1)
