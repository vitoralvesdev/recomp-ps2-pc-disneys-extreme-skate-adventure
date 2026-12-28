#!/usr/bin/env python3
"""Ferramenta dos idiomas de Disney's Extreme Skate Adventure (SLUS_206.07).

Le os arquivos do jogo extraidos da ISO do proprio usuario (SKATE4.HED/SKATE4.WAD) e:

  extrair  -> lista as strings dos scripts QB de qb.pre (TSV para tradutores)
  glifos   -> gera as receitas de glifos acentuados para as fontes (.fnt.ps2)
  conferir -> confere um arquivo de traducao contra as strings originais

Nada do jogo e gravado no repositorio: as receitas guardam so codigos de caractere, coordenadas,
mascaras de 1 bit e indices de paleta; o runtime aplica a receita sobre a fonte original.

Uso:
  python -I idiomas.py extrair  <pasta-extraida> <saida.tsv>
  python -I idiomas.py glifos   <pasta-extraida> <pasta-receitas> [--previa <pasta>]
  python -I idiomas.py conferir <pasta-extraida> <traducao.tsv>
"""
import argparse
import collections
import math
import os
import struct
import sys
import zlib

SECTOR = 2048


# --------------------------------------------------------------------------- HED / WAD / PRE
def read_hed(path):
    data = open(path, 'rb').read()
    entries, p = [], 0
    while p + 8 <= len(data):
        off, size = struct.unpack_from('<II', data, p)
        if off == 0xFFFFFFFF:
            break
        end = data.index(b'\0', p + 8)
        name = data[p + 8:end].decode('latin1')
        entries.append((name, off, size))
        p = (end + 1 + 3) & ~3
    return entries


def lzss_decode(src, out_len):
    n, f = 4096, 18
    ring = bytearray(n)
    r = n - f
    out = bytearray()
    i = flags = 0
    while len(out) < out_len and i < len(src):
        flags >>= 1
        if not flags & 0x100:
            flags = src[i] | 0xFF00
            i += 1
        if flags & 1:
            c = src[i]; i += 1
            out.append(c); ring[r] = c; r = (r + 1) & (n - 1)
        else:
            a, b = src[i], src[i + 1]; i += 2
            pos = a | ((b & 0xF0) << 4)
            for k in range((b & 0x0F) + 3):
                c = ring[(pos + k) & (n - 1)]
                out.append(c); ring[r] = c; r = (r + 1) & (n - 1)
    return bytes(out)


def read_pre(data):
    _total, _ver, _magic, count = struct.unpack_from('<IHHI', data, 0)
    p, files = 12, []
    for _ in range(count):
        dsz, csz, nlen = struct.unpack_from('<III', data, p)
        p += 12
        name = data[p:p + nlen].split(b'\0')[0].decode('latin1')
        p += nlen
        blob = data[p:p + (csz or dsz)]
        p = (p + (csz or dsz) + 3) & ~3
        files.append((name, lzss_decode(blob, dsz) if csz else bytes(blob)))
    return files


class Game:
    def __init__(self, root):
        self.root = root
        self.entries = {n.lower(): (o, s) for n, o, s in read_hed(os.path.join(root, 'SKATE4.HED'))}
        self.wad = os.path.join(root, 'SKATE4.WAD')

    def entry(self, name):
        off, size = self.entries[name.lower()]
        with open(self.wad, 'rb') as w:
            w.seek(off)
            return w.read(size)

    def pre(self, name):
        return read_pre(self.entry(name))


# --------------------------------------------------------------------------- QB
QB_FIXED = {0x02: 4, 0x16: 4, 0x17: 4, 0x18: 4, 0x19: 4, 0x1A: 4, 0x1E: 12, 0x1F: 8, 0x2E: 4}
QB_NOARG = set(range(0x00, 0x16)) | {0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A,
                                      0x2C, 0x2D, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x38,
                                      0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x42}
QB_RANDOM = {0x2F, 0x37, 0x40, 0x41}


def qb_tokens(d):
    p = 0
    while p < len(d):
        t, s = d[p], p
        p += 1
        if t in (0x1B, 0x1C):
            n, = struct.unpack_from('<I', d, p)
            p += 4 + n
            yield s, t, d[s + 5:p - 1]
        elif t == 0x2B:
            e = d.index(b'\0', p + 4)
            p = e + 1
            yield s, t, None
        elif t in QB_RANDOM:
            n, = struct.unpack_from('<I', d, p)
            p += 4 + 4 * n
            yield s, t, n
        elif t in QB_FIXED:
            p += QB_FIXED[t]
            yield s, t, None
        elif t in QB_NOARG:
            yield s, t, None
            if t == 0:
                return
        else:
            raise ValueError('token QB desconhecido 0x%02X em 0x%X' % (t, s))


def qb_strings(game):
    """(arquivo, indice, bytes) de cada string (tokens 0x1B e 0x1C) de qb.pre."""
    out = []
    for name, data in game.pre('\\pre\\qb.pre'):
        if not name.lower().endswith('.qb'):
            continue
        k = 0
        for _s, t, a in qb_tokens(data):
            if t in (0x1B, 0x1C):
                out.append((name, k, a))
                k += 1
    return out


def esc(text):
    return text.replace('\\', '\\\\').replace('\t', '\\t').replace('\n', '\\n').replace('\r', '\\r')


def unesc(text):
    out, i = [], 0
    while i < len(text):
        c = text[i]
        if c == '\\' and i + 1 < len(text):
            nxt = text[i + 1]
            out.append({'t': '\t', 'n': '\n', 'r': '\r', '\\': '\\'}.get(nxt, '\\' + nxt))
            i += 2
        else:
            out.append(c)
            i += 1
    return ''.join(out)


def cmd_extrair(args):
    game = Game(args.pasta)
    seen = collections.OrderedDict()
    for name, _k, raw in qb_strings(game):
        text = raw.decode('cp1252', errors='replace')
        seen.setdefault(text, []).append(name)
    with open(args.saida, 'w', encoding='utf-8', newline='\n') as f:
        f.write('# original\tarquivos\n')
        for text, files in seen.items():
            f.write('%s\t%s\n' % (esc(text), ','.join(sorted(set(files)))))
    print('%d strings distintas gravadas em %s' % (len(seen), args.saida))


PREF_NAMES = ('ui_string', 'string', 'pref_string', 'default_string')
OPTION_FILES = ('gameoptions.qb', 'net.qb', 'netoptions.qb', 'netmessages.qb')


def blocked_strings(game):
    """Textos que o jogo grava nas preferencias (memory card) ou compara em scripts.

    - valor de `ui_string`/`string`/`pref_string`/`default_string = "..."`;
    - qualquer string numa linha de `if`/`elseif`;
    - todas as strings das listas de opcoes (gameoptions e rede), copiadas para as preferencias.
    """
    files = [(n, d) for n, d in game.pre('\\pre\\qb.pre') if n.lower().endswith('.qb')]
    names = {}
    for _n, d in files:
        for s, t, _a in qb_tokens(d):
            if t == 0x2B:
                e = d.index(b'\0', s + 5)
                names[struct.unpack_from('<I', d, s + 1)[0]] = d[s + 5:e].decode('latin1').lower()
    pref = {k for k, v in names.items() if v in PREF_NAMES}
    out = set()
    for n, d in files:
        toks = list(qb_tokens(d))
        option_file = n.lower().split('\\')[-1] in OPTION_FILES
        in_if = False
        for i, (s, t, a) in enumerate(toks):
            if t in (0x01, 0x02):
                in_if = False
            elif t in (0x25, 0x27):
                in_if = True
            elif t in (0x1B, 0x1C):
                text = a.decode('cp1252', errors='replace')
                if option_file or in_if:
                    out.add(text)
                elif i >= 2 and toks[i - 1][1] == 0x07 and toks[i - 2][1] == 0x16 and \
                        struct.unpack_from('<I', d, toks[i - 2][0] + 1)[0] in pref:
                    out.add(text)
    return sorted(x for x in out if x.strip())


def cmd_bloqueio(args):
    keys = blocked_strings(Game(args.pasta))
    with open(args.saida, 'w', encoding='utf-8', newline='\n') as f:
        f.write('# Textos que o jogo grava nas preferencias (e no memory card) ou compara em scripts.\n')
        f.write('# O runtime ignora qualquer traducao destes textos, global ou restrita a um arquivo.\n')
        f.write('# Gerado por: idiomas.py bloqueio.\n')
        for k in keys:
            f.write(esc(k) + '\n')
    print('%d textos bloqueados gravados em %s' % (len(keys), args.saida))


def read_blocklist(path):
    if not os.path.exists(path):
        return set()
    return {unesc(l.rstrip('\n')) for l in open(path, encoding='utf-8-sig') if l.strip() and not l.startswith('#')}


def read_translation(path):
    rows = []
    for ln, line in enumerate(open(path, encoding='utf-8-sig'), 1):
        line = line.rstrip('\n').rstrip('\r')
        if not line or line.startswith('#'):
            continue
        cols = line.split('\t')
        if len(cols) < 2:
            raise ValueError('%s:%d: esperado original<TAB>traducao' % (path, ln))
        rows.append((ln, unesc(cols[0]), unesc(cols[1]), cols[2] if len(cols) > 2 else ''))
    return rows


# --------------------------------------------------------------------------- escritas nao latinas
# Espelho de src/host/disc_overlay_escrita.inl: o codigo do idioma (nome do .tsv) decide a codificacao.
# (letra, forma isolada, quantidade de formas: 1, 2 = +final, 4 = +inicial e medial)
ARABIC = {c: (f, n) for c, f, n in (
    (0x621, 0xFE80, 1), (0x622, 0xFE81, 2), (0x623, 0xFE83, 2), (0x624, 0xFE85, 2), (0x625, 0xFE87, 2),
    (0x626, 0xFE89, 4), (0x627, 0xFE8D, 2), (0x628, 0xFE8F, 4), (0x629, 0xFE93, 2), (0x62A, 0xFE95, 4),
    (0x62B, 0xFE99, 4), (0x62C, 0xFE9D, 4), (0x62D, 0xFEA1, 4), (0x62E, 0xFEA5, 4), (0x62F, 0xFEA9, 2),
    (0x630, 0xFEAB, 2), (0x631, 0xFEAD, 2), (0x632, 0xFEAF, 2), (0x633, 0xFEB1, 4), (0x634, 0xFEB5, 4),
    (0x635, 0xFEB9, 4), (0x636, 0xFEBD, 4), (0x637, 0xFEC1, 4), (0x638, 0xFEC5, 4), (0x639, 0xFEC9, 4),
    (0x63A, 0xFECD, 4), (0x641, 0xFED1, 4), (0x642, 0xFED5, 4), (0x643, 0xFED9, 4), (0x644, 0xFEDD, 4),
    (0x645, 0xFEE1, 4), (0x646, 0xFEE5, 4), (0x647, 0xFEE9, 4), (0x648, 0xFEED, 2), (0x649, 0xFEEF, 2),
    (0x64A, 0xFEF1, 4))}
LAM_ALEF = {0x622: 0xFEF5, 0x623: 0xFEF7, 0x625: 0xFEF9, 0x627: 0xFEFB}


def shape_arabic(text):
    cps = [ord(c) for c in text if not 0x64B <= ord(c) <= 0x65F]
    out, joins_next, i = [], False, 0
    while i < len(cps):
        letter = ARABIC.get(cps[i])
        if not letter:
            out.append(cps[i])
            joins_next = False
            i += 1
            continue
        isolated, forms = letter
        join_prev = joins_next and forms >= 2
        if cps[i] == 0x644 and i + 1 < len(cps) and cps[i + 1] in LAM_ALEF:
            out.append(LAM_ALEF[cps[i + 1]] + (1 if join_prev else 0))
            joins_next = False
            i += 2
            continue
        following = ARABIC.get(cps[i + 1]) if i + 1 < len(cps) else None
        join_next = forms == 4 and following is not None and following[1] >= 2
        out.append(isolated + (3 if join_prev and join_next else 2 if join_next else 1 if join_prev else 0))
        joins_next = join_next
        i += 1
    return out


class Encoder:
    """Texto do .tsv -> bytes do QB, conforme o idioma (cp1252, arabe, japones ou chines)."""

    def __init__(self, path):
        code = os.path.splitext(os.path.basename(path))[0].lower()
        self.script = code if code in ('ar', 'ja', 'zh-cn') else 'latin'
        self.limit = 128 if self.script == 'ar' else 32 * 96
        self.ids = {}

    def encode(self, text):
        if self.script == 'latin':
            return text.encode('cp1252')
        out = bytearray()
        for cp in shape_arabic(text) if self.script == 'ar' else map(ord, text):
            if cp < 0x7F:
                out.append(cp)
                continue
            if cp > 0xFFFF:
                raise ValueError('caractere fora do plano basico: %r' % chr(cp))
            n = self.ids.setdefault(cp, len(self.ids))
            if n >= self.limit:
                raise ValueError('mais de %d caracteres diferentes (%r)' % (self.limit, chr(cp)))
            if self.script == 'ar':
                out.append(0x80 + n)
            else:
                out += bytes((0x80 + n // 96, 0xA0 + n % 96))
        return bytes(out)


QUIT_GAME_FILE = 'levels\\skateshop\\skateshop_scripts.qb'
QUIT_GAME_STRINGS = ('Quit Game', 'QUIT?', 'Quit the game?', 'Cancel', 'Quit')


def add_quit_game(data):
    """Espelho de detail::addQuitGameOption (src/host/disc_overlay.cpp): opcao do port no menu principal."""
    def name(n):
        return b'\x16' + struct.pack('<I', zlib.crc32(n.lower().encode()) ^ 0xFFFFFFFF)

    def assign(n):
        return name(n) + b'\x07'

    def text(s):
        return b'\x1b' + struct.pack('<I', len(s) + 1) + s.encode('cp1252') + b'\0'

    def integer(v):
        return b'\x17' + struct.pack('<i', v)

    def button(label, action):
        return (b'\x03' + assign('font') + name('small') + assign('text') + text(label) +
                assign('pad_choose_script') + name(action) + b'\x04\x01')

    script = data.find(b'\x23' + name('create_main_menu'))
    variable = b'\x2d' + name('num_items')
    call = assign('num_items') + variable
    items = data.find(call, script) if script >= 0 else -1
    insert = data.find(b'\x25' + name('isTrue') + name('Bootstrap_Build'), items) if items >= 0 else -1
    after = data.find(name('main_menu_add_bootstrap_quit'), script) if script >= 0 else -1
    if min(items, insert, after) < 0 or insert > after or after - insert > 32:
        return None
    item = b''.join([
        name('main_menu_add_item'), b'\x03', assign('text'), text('Quit Game'), b'\x01',
        assign('pad_choose_script'), name('main_menu_exit'), b'\x01',
        assign('pad_choose_params'), b'\x03', assign('new_menu_script'), name('create_error_box'), b'\x01',
        assign('title'), text('QUIT?'), assign('text'), text('Quit the game?'), b'\x01',
        assign('pos'), b'\x1f', struct.pack('<ff', 310.0, 183.0),
        assign('just'), b'\x05', name('center'), name('center'), b'\x06\x01',
        assign('text_rgba'), b'\x05', integer(88), integer(105), integer(112), integer(128), b'\x06\x01',
        assign('pad_back_script'), name('create_main_menu'), b'\x01',
        assign('buttons'), b'\x05\x01',
        button('Cancel', 'create_main_menu'),
        button('Quit', 'go_to_xbox_dashboard'),
        b'\x06\x01\x04\x01',
        name('mark_first_input'), b'\x01\x04\x01'])
    out = bytearray(data)
    at = items + len(call) - len(variable)
    out[at:at + len(variable)] = integer(7) + b'\x01'
    out[insert:insert] = item
    return bytes(out)


# textos que o mod "players-co-op" cria em memoria (src/host/disc_overlay.cpp)
COOP_STRINGS = ('Multiplayer', 'MULTIPLAYER', 'CO-OP', 'Score Challenge', '25,000 points', '50,000 points',
                '100,000 points')


def cmd_conferir(args):
    game = Game(args.pasta)
    originals = collections.Counter(raw.decode('cp1252', errors='replace') for _n, _k, raw in qb_strings(game))
    bad = 0
    block = read_blocklist(os.path.join(os.path.dirname(os.path.abspath(args.traducao)), 'nao-traduzir.txt'))
    per_file = collections.defaultdict(set)
    for name, _k, raw in qb_strings(game):
        per_file[name.lower()].add(raw.decode('cp1252', errors='replace'))
    per_file[QUIT_GAME_FILE].update(QUIT_GAME_STRINGS)
    originals.update(QUIT_GAME_STRINGS)
    per_file['scripts\\gamemenu.qb'].update(COOP_STRINGS)
    originals.update(COOP_STRINGS)
    encoder = Encoder(args.traducao)
    for ln, src, dst, ctx in read_translation(args.traducao):
        if ctx and src not in per_file.get(ctx.lower(), ()):
            print('linha %d: original nao existe em %s: %r' % (ln, ctx, src))
            bad += 1
        elif src not in originals:
            print('linha %d: original nao existe em qb.pre: %r' % (ln, src))
            bad += 1
        if src in block and not ctx:
            print('linha %d: texto gravado nas preferencias ou comparado em script; sera ignorado: %r' % (ln, src))
            bad += 1
        try:
            encoder.encode(dst)
        except UnicodeEncodeError as e:
            print('linha %d: caractere sem codigo no jogo (cp1252): %r' % (ln, dst[e.start:e.end]))
            bad += 1
        except ValueError as e:
            print('linha %d: %s' % (ln, e))
            bad += 1
        for fmt in ('%s', '%d', '%i', '%c', '%x', '%f', '%n', '%b', '%t', '%g', '%j', '%p'):
            if src.count(fmt) != dst.count(fmt):
                print('linha %d: quantidade de %s diferente do original' % (ln, fmt))
                bad += 1
    if encoder.script != 'latin':
        print('%d caracteres diferentes (limite %d)' % (len(encoder.ids), encoder.limit))
    print('ok' if not bad else '%d problema(s)' % bad)
    return 1 if bad else 0


# --------------------------------------------------------------------------- fontes
class Font:
    def __init__(self, data):
        self.data = data
        n = struct.unpack_from('<I', data, 4)[0]
        self.chars = [list(struct.unpack_from('<hH', data, 16 + 4 * i)) for i in range(n)]
        p = 16 + 4 * n
        _tsz, self.w, self.h, bpp = struct.unpack_from('<IHHH', data, p)
        if bpp != 8:
            raise ValueError('fonte com %d bpp nao suportada' % bpp)
        self.pix = bytearray(data[p + 16:p + 16 + self.w * self.h])
        q = p + 16 + self.w * self.h
        self.pal = data[q:q + 1024]
        r = q + 1024
        cnt = struct.unpack_from('<I', data, r)[0]
        self.rects = [list(struct.unpack_from('<4H', data, r + 4 + 8 * i)) for i in range(cnt)]
        lum = []
        for i in range(256):
            j = csm(i)
            cr, cg, cb, ca = self.pal[4 * j:4 * j + 4]
            lum.append((cr * 299 + cg * 587 + cb * 114) // 1000 if ca else 0)
        self.lum = lum

    def index(self, code):
        for i, (_b, c) in enumerate(self.chars):
            if c == code:
                return i
        return None

    def glyph(self, code):
        i = self.index(code)
        if i is None:
            return None
        x, y, w, h = self.rects[i]
        rows = [bytes(self.pix[(y + r) * self.w + x:(y + r) * self.w + x + w]) for r in range(h)]
        return {'code': code, 'base': self.chars[i][0], 'w': w, 'h': h, 'rows': rows}


def csm(i):
    """Ordem CSM1 da CLUT de 8 bits do GS (troca os blocos 8..15 e 16..23 de cada 32)."""
    b = i & 0x18
    return (i & ~0x18) | (16 if b == 8 else 8 if b == 16 else b)


def fnv64(data):
    h = 0xCBF29CE484222325
    for c in data:
        h = ((h ^ c) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


# Diacriticos: doadores (acentuado, base) em cp1252.
TOP = {
    'til': [(0xD1, 0x4E), (0xF1, 0x6E), (0xD5, 0x4F), (0xC3, 0x41), (0xF5, 0x6F), (0xE3, 0x61)],
    'circ': [(0xCA, 0x45), (0xC2, 0x41), (0xD4, 0x4F), (0xDB, 0x55), (0xE2, 0x61), (0xEA, 0x65), (0xF4, 0x6F), (0xFB, 0x75)],
    'agudo': [(0xC9, 0x45), (0xC1, 0x41), (0xD3, 0x4F), (0xDA, 0x55), (0xE1, 0x61), (0xE9, 0x65), (0xF3, 0x6F), (0xFA, 0x75)],
    'grave': [(0xC8, 0x45), (0xC0, 0x41), (0xD9, 0x55), (0xE0, 0x61), (0xE8, 0x65), (0xF9, 0x75), (0xF2, 0x6F)],
    'trema': [(0xC4, 0x41), (0xD6, 0x4F), (0xDC, 0x55), (0xE4, 0x61), (0xEB, 0x65), (0xF6, 0x6F), (0xFC, 0x75)],
}
BOTTOM = {'cedilha': [(0xE7, 0x63), (0xC7, 0x43)]}
DOTLESS_I = 0x131  # pseudo-codigo: 'i' sem o pingo

TARGETS = {
    0xE3: (0x61, 'til'), 0xF5: (0x6F, 'til'), 0xC3: (0x41, 'til'), 0xD5: (0x4F, 'til'),
    0xF1: (0x6E, 'til'), 0xD1: (0x4E, 'til'),
    0xE1: (0x61, 'agudo'), 0xE9: (0x65, 'agudo'), 0xED: (DOTLESS_I, 'agudo'), 0xF3: (0x6F, 'agudo'), 0xFA: (0x75, 'agudo'),
    0xC1: (0x41, 'agudo'), 0xC9: (0x45, 'agudo'), 0xCD: (0x49, 'agudo'), 0xD3: (0x4F, 'agudo'), 0xDA: (0x55, 'agudo'),
    0xE2: (0x61, 'circ'), 0xEA: (0x65, 'circ'), 0xF4: (0x6F, 'circ'), 0xEE: (DOTLESS_I, 'circ'), 0xFB: (0x75, 'circ'),
    0xC2: (0x41, 'circ'), 0xCA: (0x45, 'circ'), 0xD4: (0x4F, 'circ'), 0xCE: (0x49, 'circ'), 0xDB: (0x55, 'circ'),
    0xE0: (0x61, 'grave'), 0xE8: (0x65, 'grave'), 0xF9: (0x75, 'grave'), 0xC0: (0x41, 'grave'), 0xC8: (0x45, 'grave'),
    0xD9: (0x55, 'grave'),
    0xEB: (0x65, 'trema'), 0xEF: (DOTLESS_I, 'trema'), 0xFC: (0x75, 'trema'), 0xCB: (0x45, 'trema'),
    0xCF: (0x49, 'trema'), 0xDC: (0x55, 'trema'),
    0xE7: (0x63, 'cedilha'), 0xC7: (0x43, 'cedilha'),
}


def is_upper(c):
    return 0x41 <= c <= 0x5A or 0xC0 <= c <= 0xDE


def components(pts):
    s, out = set(pts), []
    while s:
        st, comp = [s.pop()], []
        while st:
            y, x = st.pop()
            comp.append((y, x))
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    q = (y + dy, x + dx)
                    if q in s:
                        s.remove(q)
                        st.append(q)
        out.append(comp)
    return out


def bbox(pts):
    ys = [p[0] for p in pts]
    xs = [p[1] for p in pts]
    return min(xs), min(ys), max(xs) + 1, max(ys) + 1


class Mark:
    """Diacritico: lista de operacoes de copia relativas ao proprio retangulo da marca."""

    def __init__(self, w, h, shift, gap, ops, origem):
        self.w, self.h, self.shift, self.gap, self.ops, self.origem = w, h, shift, gap, ops, origem


def _mark_from_pixels(glyph, keep, body_box, top, origem):
    x0, y0, x1, y1 = bbox(list(keep))
    w, h = x1 - x0, y1 - y0
    mask = [[1 if (y, x) in keep else 0 for x in range(x0, x1)] for y in range(y0, y1)]
    bx0, by0, bx1, by1 = body_box
    gap = (by0 - y1) if top else (y0 - by1)
    shift = (x0 + x1) / 2 - (bx0 + bx1) / 2
    op = ('copia', glyph['code'], x0, y0, w, h, 0, 0, False, mask)
    return Mark(w, h, shift, gap, [op], origem)


def _valid(mark, base_pixels):
    if mark is None or mark.w < 3 or mark.h < 2:
        return False
    count = sum(sum(r) for r in mark.ops[0][9]) if mark.ops[0][0] == 'copia' else mark.w * mark.h
    return count >= max(6, base_pixels // 25)


def mark_by_fill(font, a, b, top):
    """Componentes do preenchimento claro; o contorno vai para o preenchimento mais proximo."""
    A = font.glyph(a)
    if not A:
        return None
    bright = lambda v: v != 0 and font.lum[v] >= 96
    h, w, rows = A['h'], A['w'], A['rows']
    fill = [(y, x) for y in range(h) for x in range(w) if bright(rows[y][x])]
    comps = components(fill)
    if len(comps) < 2:
        return None
    label = {}
    for k, c in enumerate(comps):
        for p in c:
            label[p] = k
    front = list(label)
    while front:
        nxt = []
        for (y, x) in front:
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    q = (y + dy, x + dx)
                    if 0 <= q[0] < h and 0 <= q[1] < w and q not in label and rows[q[0]][q[1]]:
                        label[q] = label[(y, x)]
                        comps[label[q]].append(q)
                        nxt.append(q)
        front = nxt
    body = max(comps, key=len)
    bb = bbox(body)
    mid = (bb[1] + bb[3]) / 2
    marks = []
    for c in comps:
        if c is body or len(c) < max(6, len(body) // 25):
            continue
        cy = (bbox(c)[1] + bbox(c)[3]) / 2
        if (cy < mid) if top else (cy > mid):
            marks.append(c)
    if not marks:
        return None
    keep = set(p for c in marks for p in c)
    mk = _mark_from_pixels(A, keep, bb, top, 'preenchimento %02X' % a)
    if mk.h > 0.6 * (bb[3] - bb[1]):
        return None
    return mk


def mark_by_difference(font, a, b, top):
    """Alinha a base dentro do glifo acentuado e fica com o que sobra."""
    A, B = font.glyph(a), font.glyph(b)
    if not A or not B:
        return None
    ha, wa, hb, wb = A['h'], A['w'], B['h'], B['w']
    an = [[1 if v else 0 for v in r] for r in A['rows']]
    bn = [[1 if v else 0 for v in r] for r in B['rows']]
    dy0 = A['base'] - B['base']
    best = None
    for dy in range(dy0 - 3, dy0 + 4):
        for dx in range(-3, 4):
            ox = dx + (wa - wb) // 2
            sc = 0
            for y in range(hb):
                ay = y + dy
                for x in range(wb):
                    if bn[y][x]:
                        ax = x + ox
                        sc += 1 if (0 <= ay < ha and 0 <= ax < wa and an[ay][ax]) else -1
            if best is None or sc > best[0]:
                best = (sc, dy, ox)
    _sc, dy, ox = best
    cover = [[0] * wa for _ in range(ha)]
    for y in range(hb):
        for x in range(wb):
            if bn[y][x]:
                for yy in range(y + dy - 1, y + dy + 2):
                    for xx in range(x + ox - 1, x + ox + 2):
                        if 0 <= yy < ha and 0 <= xx < wa:
                            cover[yy][xx] = 1
    btop, bbot = max(0, dy), min(ha, dy + hb)
    left = [(y, x) for y in range(ha) for x in range(wa) if an[y][x] and not cover[y][x]]
    base_px = sum(map(sum, bn))
    marks = []
    for c in components(left):
        cy = sum(p[0] for p in c) / len(c)
        side = cy < btop + (bbot - btop) * 0.35 if top else cy > btop + (bbot - btop) * 0.65
        if len(c) >= max(4, base_px // 40) and side:
            marks.append(c)
    if not marks:
        return None
    keep = set(p for c in marks for p in c)
    for (y, x) in list(keep):
        for yy in (y - 1, y, y + 1):
            for xx in (x - 1, x, x + 1):
                inside = (yy < btop) if top else (yy >= bbot)
                if 0 <= yy < ha and 0 <= xx < wa and an[yy][xx] and inside:
                    keep.add((yy, xx))
    return _mark_from_pixels(A, keep, (ox, btop, ox + wb, bbot), top, 'diferenca %02X-%02X' % (a, b))


def find_mark(font, kind, upper):
    top = kind in TOP
    pairs = sorted(TOP.get(kind) or BOTTOM.get(kind), key=lambda p: 0 if is_upper(p[0]) == upper else 1)
    for a, b in pairs:
        base = font.glyph(b)
        if not base or not font.glyph(a):
            continue
        base_px = sum(1 for r in base['rows'] for v in r if v)
        for method in (mark_by_difference, mark_by_fill):
            m = method(font, a, b, top)
            if _valid(m, base_px):
                return m
    return None


def mirrored(m):
    ops = []
    for op in m.ops:
        if op[0] == 'copia':
            k, code, sx, sy, w, h, dx, dy, flip, mask = op
            ops.append((k, code, sx, sy, w, h, m.w - dx - w, dy, not flip, [r[::-1] for r in mask]))
    return Mark(m.w, m.h, -m.shift, m.gap, ops, 'espelho de ' + m.origem)


def synth_tilde(font, upper):
    ref = find_mark(font, 'circ', upper) or find_mark(font, 'circ', not upper) or find_mark(font, 'trema', upper)
    if not ref:
        return None
    _k, code, sx, sy, w, h, _dx, _dy, _flip, mask = ref.ops[0]
    g = font.glyph(code)
    cnt = collections.Counter(g['rows'][sy + y][sx + x] for y in range(h) for x in range(w) if mask[y][x])
    fills = [v for v in cnt if font.lum[v] >= 96]
    edges = [v for v in cnt if font.lum[v] < 96]
    if not fills or not edges:
        return None
    fill = max(fills, key=lambda v: cnt[v])
    edge = max(edges, key=lambda v: cnt[v])
    W = max(w, 7)
    H = max(4, min(h, (W * 2) // 3))
    th = max(1, H // 3)
    grid = [[0] * W for _ in range(H)]
    for x in range(W):
        c = (H - th) / 2 - math.sin((x + 0.5) / W * 2 * math.pi) * (H - th) / 2
        for y in range(H):
            if c - 0.01 <= y < c + th:
                grid[y][x] = fill
    for y in range(H):
        for x in range(W):
            if grid[y][x] == 0 and any(0 <= y + dy < H and 0 <= x + dx < W and grid[y + dy][x + dx] == fill
                                       for dy in (-1, 0, 1) for dx in (-1, 0, 1)):
                grid[y][x] = edge
    return Mark(W, H, ref.shift, ref.gap, [('pixels', 0, 0, W, H, grid)], 'til sintetizado')


def comma_mark(font):
    g = font.glyph(0x2C)
    if not g:
        return None
    keep = set((y, x) for y in range(g['h']) for x in range(g['w']) if g['rows'][y][x])
    if not keep:
        return None
    return _mark_from_pixels(g, keep, (0, -1, g['w'], -1), False, 'virgula')


def choose_mark(font, kind, upper):
    m = find_mark(font, kind, upper)
    if m:
        return m
    if kind in ('agudo', 'grave'):
        other = find_mark(font, 'grave' if kind == 'agudo' else 'agudo', upper)
        if other:
            return mirrored(other)
    if kind == 'til':
        return synth_tilde(font, upper)
    if kind == 'cedilha':
        m = comma_mark(font)
        if m:
            m.gap = -1
        return m
    return None


def base_ops(font, code):
    """Operacao que copia a letra base inteira (ou o 'i' sem pingo)."""
    if code == DOTLESS_I:
        g = font.glyph(0x69)
        if not g:
            return None
        empty = [not any(r) for r in g['rows']]
        k = 0
        while k < g['h'] and empty[k]:
            k += 1
        while k < g['h'] and not empty[k]:
            k += 1
        while k < g['h'] and empty[k]:
            k += 1
        if k >= g['h']:
            k = 0
        return g, k
    g = font.glyph(code)
    return (g, 0) if g else None


def compose(font, target):
    base_code, kind = TARGETS[target]
    b = base_ops(font, base_code)
    if not b:
        return None
    g, cut = b
    mark = choose_mark(font, kind, is_upper(target))
    if not mark:
        return None
    bw, bh = g['w'], g['h'] - cut
    mx = int(round(bw / 2 + mark.shift - mark.w / 2))
    left = min(0, mx)
    W = max(bw, mx + mark.w) - left
    bx, mxx = -left, mx - left
    gap = max(-1, mark.gap)
    top = kind in TOP
    if top:
        gap = max(0, gap)
        my, by = 0, mark.h + gap
        H = mark.h + gap + bh
        base_row = g['base'] - cut + mark.h + gap
    else:
        by, my = 0, bh + gap
        H = max(bh, bh + gap + mark.h)
        base_row = g['base'] - cut
    ops = [('copia', g['code'], 0, cut, bw, bh, bx, by, False, None)]
    for op in mark.ops:
        if op[0] == 'copia':
            k, code, sx, sy, w, h, dx, dy, flip, mask = op
            ops.append((k, code, sx, sy, w, h, mxx + dx, my + dy, flip, mask))
        else:
            k, dx, dy, w, h, grid = op
            ops.append((k, mxx + dx, my + dy, w, h, grid))
    return {'code': target, 'base': base_row, 'w': W, 'h': H, 'ops': ops, 'origem': mark.origem}


def render(font, glyph):
    W, H = glyph['w'], glyph['h']
    canvas = [[0] * W for _ in range(H)]
    for op in glyph['ops']:
        if op[0] == 'copia':
            _k, code, sx, sy, w, h, dx, dy, flip, mask = op
            src = font.glyph(code)
            for y in range(h):
                for x in range(w):
                    if mask is not None and not mask[y][x]:
                        continue
                    v = src['rows'][sy + y][sx + (w - 1 - x if flip else x)]
                    if v and 0 <= dy + y < H and 0 <= dx + x < W:
                        canvas[dy + y][dx + x] = v
        else:
            _k, dx, dy, w, h, grid = op
            for y in range(h):
                for x in range(w):
                    if grid[y][x] and 0 <= dy + y < H and 0 <= dx + x < W:
                        canvas[dy + y][dx + x] = grid[y][x]
    return canvas


def pack(font, glyphs):
    """Primeiro encaixe livre (com 1 pixel de margem); estende a altura para 512 se precisar."""
    height = font.h
    while True:
        occ = bytearray(font.w * height)
        for x, y, w, h in font.rects:
            for yy in range(max(0, y - 1), min(height, y + h + 1)):
                occ[yy * font.w + max(0, x - 1):yy * font.w + min(font.w, x + w + 1)] = b'\1' * (min(font.w, x + w + 1) - max(0, x - 1))
        placed = []
        for g in glyphs:
            W, H = g['w'] + 2, g['h'] + 2
            spot = None
            for y in range(0, height - H + 1):
                row_ok = [all(not occ[(y + j) * font.w + x] for j in range(H)) for x in range(font.w)]
                run = 0
                for x in range(font.w):
                    run = run + 1 if row_ok[x] else 0
                    if run >= W:
                        spot = (x - W + 2, y + 1)
                        break
                if spot:
                    break
            if not spot:
                placed = None
                break
            placed.append(spot)
            x, y = spot
            for j in range(-1, g['h'] + 1):
                occ[(y + j) * font.w + x - 1:(y + j) * font.w + x + g['w'] + 1] = b'\1' * (g['w'] + 2)
        if placed is not None:
            return height, placed
        if height >= 512:
            return None
        height *= 2


def mask_hex(mask):
    out = []
    for r in mask:
        bits = ''.join('1' if v else '0' for v in r)
        bits += '0' * (-len(bits) % 4)
        out.append('%x' % int(bits, 2) if bits else '0')
        out[-1] = out[-1].rjust(len(bits) // 4, '0')
    return '.'.join(out)


def write_recipe(path, font_name, font, glyphs, height, spots, aliases=()):
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('# receita de glifos do mod idiomas (gerada por scripts/idiomas.py glifos)\n')
        f.write('fonte %s %016x %d\n' % (font_name, fnv64(font.data), len(font.data)))
        f.write('altura %d\n' % height)
        for g, (x, y) in zip(glyphs, spots):
            f.write('glifo %02x base=%d w=%d h=%d x=%d y=%d  # %s\n' % (g['code'], g['base'], g['w'], g['h'], x, y, g['origem']))
            for op in g['ops']:
                if op[0] == 'copia':
                    _k, code, sx, sy, w, h, dx, dy, flip, mask = op
                    f.write('  copia %02x %d %d %d %d %d %d%s%s\n' % (
                        code, sx, sy, w, h, dx, dy, ' espelho' if flip else '',
                        (' mascara ' + mask_hex(mask)) if mask is not None else ''))
                else:
                    _k, dx, dy, w, h, grid = op
                    f.write('  pixels %d %d %d %d %s\n' % (dx, dy, w, h, '.'.join(''.join('%02x' % v for v in r) for r in grid)))
        for code, base in aliases:
            f.write('apelido %02x %02x\n' % (code, base))


FONT_PRES = ['\\pre\\hubpanel.pre', '\\pre\\lionking.pre', '\\pre\\tarzan.pre', '\\pre\\toystory.pre']


def cmd_glifos(args):
    game = Game(args.pasta)
    os.makedirs(args.receitas, exist_ok=True)
    done = set()
    report = []
    for pre in FONT_PRES:
        for name, data in game.pre(pre):
            low = name.lower()
            if not low.endswith('.fnt.ps2') or '\\buttons\\' in low or '\\timer\\' in low:
                continue
            h = fnv64(data)
            if h in done:
                continue
            done.add(h)
            font = Font(data)
            have = {c for _b, c in font.chars}
            glyphs, missing = [], []
            for t in sorted(TARGETS):
                if t in have:
                    continue
                g = compose(font, t)
                (glyphs.append(g) if g else missing.append(t))
            packed = pack(font, glyphs) if glyphs else (font.h, [])
            if packed is None:
                report.append('%s: sem espaco no atlas' % name)
                continue
            height, spots = packed
            # sem doador: o caractere passa a usar o retangulo da letra base (nunca o glifo invalido)
            aliases = []
            for t in missing:
                base = TARGETS[t][0]
                base = 0x69 if base == DOTLESS_I else base
                if base in have:
                    aliases.append((t, base))
                elif 0x41 <= base <= 0x5A and base + 0x20 in have:
                    aliases.append((t, base + 0x20))
                elif 0x61 <= base <= 0x7A and base - 0x20 in have:
                    aliases.append((t, base - 0x20))
            out = os.path.join(args.receitas, '%016x.receita' % h)
            write_recipe(out, name, font, glyphs, height, spots, aliases)
            report.append('%s (%016x): %d glifos, altura %d, sem doador: %s' % (
                name, h, len(glyphs), height,
                ' '.join('U+%04X' % ord(bytes([c]).decode('cp1252')) for c in missing) or '-'))
            if args.previa:
                preview(font, glyphs, os.path.join(args.previa, '%016x.png' % h))
    print('\n'.join(report))


def preview(font, glyphs, path):
    try:
        from PIL import Image
    except ImportError:
        return
    if not glyphs:
        return
    W = sum(g['w'] + 3 for g in glyphs)
    H = max(g['h'] for g in glyphs)
    im = Image.new('RGB', (W, H), (255, 0, 255))
    x = 0
    for g in glyphs:
        for j, row in enumerate(render(font, g)):
            for i, v in enumerate(row):
                if v:
                    c = csm(v)
                    im.putpixel((x + i, j), tuple(font.pal[4 * c:4 * c + 3]))
        x += g['w'] + 3
    im.resize((W * 4, H * 4), Image.NEAREST).save(path)


# --------------------------------------------------------------------------- simulacao do runtime
# Espelha src/host/disc_overlay.cpp para validar offline o que o runtime vai servir.
def lzss_encode(data):
    n_ring, f_max, max_dist = 4096, 18, 4096 - 18
    n = len(data)
    head, prev = {}, [-1] * n
    out = bytearray()

    def insert(i):
        if i + 2 < n:
            key = data[i:i + 3]
            prev[i] = head.get(key, -1)
            head[key] = i

    i = 0
    while i < n:
        flag_pos = len(out)
        out.append(0)
        flags = 0
        for bit in range(8):
            if i >= n:
                break
            best_len = best_pos = 0
            if i + 2 < n:
                j, chain = head.get(data[i:i + 3], -1), 0
                while j >= 0 and i - j <= max_dist and chain < 256:
                    ln = 0
                    while ln < f_max and i + ln < n and data[j + ln] == data[i + ln]:
                        ln += 1
                    if ln > best_len:
                        best_len, best_pos = ln, j
                        if ln == f_max:
                            break
                    j, chain = prev[j], chain + 1
            if best_len >= 3:
                pos = (n_ring - f_max + best_pos) & (n_ring - 1)
                out += bytes([pos & 0xFF, ((pos >> 4) & 0xF0) | (best_len - 3)])
                for k in range(best_len):
                    insert(i + k)
                i += best_len
            else:
                flags |= 1 << bit
                out.append(data[i])
                insert(i)
                i += 1
        out[flag_pos] = flags
    return bytes(out)


def translate_qb(data, table):
    toks = list(qb_tokens(data))
    out = bytearray()
    new_pos, fixes, count = {}, [], 0
    for idx, (s, t, a) in enumerate(toks):
        new_pos[s] = len(out)
        if t in (0x1B, 0x1C) and a in table:
            rep = table[a]
            out += bytes([t]) + struct.pack('<I', len(rep) + 1) + rep + b'\0'
            count += 1
            continue
        end = toks[idx + 1][0] if idx + 1 < len(toks) else len(data)
        if t == 0x2E or t in QB_RANDOM:
            fixes.append((len(out), s, t))
        out += data[s:end]
    new_pos[len(data)] = len(out)
    if not count:
        return data, 0
    for ns, os_, t in fixes:
        if t == 0x2E:
            tgt = os_ + 5 + struct.unpack_from('<I', data, os_ + 1)[0]
            struct.pack_into('<I', out, ns + 1, new_pos[tgt] - (ns + 5))
        else:
            n = struct.unpack_from('<I', data, os_ + 1)[0]
            for k in range(n):
                f = 5 + 4 * k
                tgt = os_ + f + 4 + struct.unpack_from('<I', data, os_ + f)[0]
                struct.pack_into('<I', out, ns + f, new_pos[tgt] - (ns + f + 4))
    return bytes(out), count


def check_jumps(data):
    toks = list(qb_tokens(data))
    starts = {s for s, _t, _a in toks} | {len(data)}
    for s, t, a in toks:
        if t == 0x2E and s + 5 + struct.unpack_from('<I', data, s + 1)[0] not in starts:
            return 'salto 0x%X' % s
        if t in QB_RANDOM:
            for k in range(a):
                f = 5 + 4 * k
                if s + f + 4 + struct.unpack_from('<I', data, s + f)[0] not in starts:
                    return 'Random 0x%X' % s
    return None


def translation_tables(path):
    """Mesmas regras do runtime: entrada ignorada se o original estiver em
    texts/nao-traduzir.txt; entrada com arquivo (3a coluna) vale so naquele QB."""
    block = read_blocklist(os.path.join(os.path.dirname(os.path.abspath(path)), 'nao-traduzir.txt'))
    glob_, per = {}, {}
    encoder = Encoder(path)
    for _ln, src, dst, ctx in read_translation(path):
        if not dst:
            continue
        if src in block and not ctx:
            continue
        a, b = src.encode('cp1252'), encoder.encode(dst)
        if ctx:
            per.setdefault(ctx.lower(), {})[a] = b
        else:
            glob_[a] = b

    def table_for(name):
        table = dict(glob_)
        table.update(per.get(name.lower(), {}))
        return table
    return table_for


def cmd_simular(args):
    game = Game(args.pasta)
    table_for = translation_tables(args.traducao)
    files = game.pre('\\pre\\qb.pre')
    total, changed, problems = 0, 0, 0
    for name, data in files:
        if not name.lower().endswith('.qb'):
            continue
        table = table_for(name)
        new, n = translate_qb(data, table)
        if not n:
            continue
        total += n
        changed += 1
        err = check_jumps(new)
        packed = lzss_encode(new)
        if lzss_decode(packed, len(new)) != new:
            err = (err or '') + ' LZSS nao confere'
        got = [a for _s, t, a in qb_tokens(new) if t in (0x1B, 0x1C)]
        if sum(1 for v in got if v in table.values()) < n:
            err = (err or '') + ' strings nao encontradas'
        if err:
            problems += 1
            print('%s: %s' % (name, err))
    print('qb.pre: %d strings trocadas em %d arquivos, %d problema(s)' % (total, changed, problems))
    return 1 if problems else 0


def parse_recipe(path):
    glyphs, aliases, cur = [], [], None
    for line in open(path, encoding='utf-8'):
        w = line.split('#')[0].split()
        if not w:
            continue
        if w[0] == 'glifo':
            kv = dict(x.split('=') for x in w[2:])
            cur = {'code': int(w[1], 16), **{k: int(v) for k, v in kv.items()}}
            glyphs.append(cur)
        elif w[0] == 'apelido':
            aliases.append((int(w[1], 16), int(w[2], 16)))
    return glyphs, aliases


HUB_PANEL_MID_HASH = 0xF083E7DA4398EB6F


def align_panel_mid(data):
    """Espelho de detail::alignPanelMidFrame (src/host/disc_overlay.cpp): correcao de arte do port, sempre ligada."""
    head, w, h = 0x20 + 0x200, 256, 32
    px = bytearray(data[head:])
    for y in range(h):
        r = bytes(px[y * w:(y + 1) * w])
        px[y * w:(y + 1) * w] = r[:238] + r[237:238] * 2 + r[238:251] + r[253:256]
    return bytes(data[:head]) + bytes(px)


def cmd_comparar(args):
    """Compara os .pre gravados por tests/disc_overlay_offline_test com a simulacao em Python."""
    game = Game(args.pasta)
    problems = 0
    table_for = translation_tables(args.traducao)
    fonts = {p.lower() for p in FONT_PRES}
    for pre in sorted(game.entries):
        if not pre.endswith('.pre') or pre in fonts:
            continue
        files = game.pre(pre)
        # a opcao "Quit Game" entra antes da traducao, como no runtime
        source = {n: (add_quit_game(d) or d) if n.lower() == QUIT_GAME_FILE else d for n, d in files}
        expected = {n: (translate_qb(d, table_for(n))[0] if n.lower().endswith('.qb') else d)
                    for n, d in source.items()}
        changed = any(expected[n] != d for n, d in files)
        path = os.path.join(args.saida, pre.split('\\')[-1])
        if not os.path.exists(path):
            if changed:
                print('%s: a simulacao traduz este pacote, mas o runtime nao o serviu' % pre)
                problems += 1
            continue
        got = dict(read_pre(open(path, 'rb').read()))
        for n in expected:
            if got.get(n) != expected[n]:
                print('%s: %s difere da simulacao' % (pre, n))
                problems += 1
        print('%s: %d arquivos conferidos' % (pre, len(got)))
    recipes = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'fonts')
    latin = Encoder(args.traducao).script == 'latin'
    if not latin:
        print('fontes: desenhadas com as fontes do Windows em tempo de execucao; nao ha o que comparar aqui')
    for pre in FONT_PRES if latin else ():
        leaf = pre.split('\\')[-1]
        path = os.path.join(args.saida, leaf)
        if not os.path.exists(path):
            continue
        out = dict(read_pre(open(path, 'rb').read()))
        for name, data in game.pre(pre):
            if name.lower().endswith('level_repeat_mid.img.ps2') and name in out:
                want = align_panel_mid(data) if fnv64(data) == HUB_PANEL_MID_HASH else data
                if out[name] != want:
                    print('%s: correcao da moldura difere da simulacao' % name)
                    problems += 1
                continue
            if not name.lower().endswith('.fnt.ps2') or name not in out:
                continue
            rp = os.path.join(recipes, '%016x.receita' % fnv64(data))
            if not os.path.exists(rp):
                if out[name] != data:
                    print('%s: fonte sem receita foi alterada' % name)
                    problems += 1
                continue
            orig, new = Font(data), Font(out[name])
            glyphs, aliases = parse_recipe(rp)
            have = {c for _b, c in orig.chars}
            want = [g for g in glyphs if g['code'] not in have] + [a for a in aliases if a[0] not in have]
            if len(new.chars) != len(orig.chars) + len(want):
                print('%s: %d glifos, esperado %d' % (name, len(new.chars), len(orig.chars) + len(want)))
                problems += 1
                continue
            # recompoe cada glifo com a receita em Python e compara com o atlas gerado pelo C++
            recomposed = {}
            sim_font = Font(data)
            for t in sorted(TARGETS):
                if t in have:
                    continue
                g = compose(sim_font, t)
                if g:
                    recomposed[t] = render(sim_font, g)
            for g in glyphs:
                gi = new.index(g['code'])
                x, y, w, h = new.rects[gi]
                if (x, y, w, h) != (g['x'], g['y'], g['w'], g['h']) or new.chars[gi][0] != g['base']:
                    print('%s: glifo %02X fora da posicao' % (name, g['code']))
                    problems += 1
                    continue
                atlas = [list(new.pix[(y + j) * new.w + x:(y + j) * new.w + x + w]) for j in range(h)]
                if g['code'] in recomposed and atlas != recomposed[g['code']]:
                    print('%s: pixels do glifo %02X diferem' % (name, g['code']))
                    problems += 1
            if new.pix[:orig.w * orig.h] != orig.pix and any(
                    new.pix[i] != orig.pix[i] for i in range(orig.w * orig.h)
                    if not any(gx <= i % orig.w < gx + gw and gy <= i // orig.w < gy + gh
                               for gx, gy, gw, gh in ((g['x'], g['y'], g['w'], g['h']) for g in glyphs))):
                print('%s: pixels originais do atlas foram alterados' % name)
                problems += 1
            print('%s: %d glifos novos conferidos' % (name, len(want)))
    print('ok' if not problems else '%d problema(s)' % problems)
    return 1 if problems else 0


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    e = sub.add_parser('extrair')
    e.add_argument('pasta')
    e.add_argument('saida')
    g = sub.add_parser('glifos')
    g.add_argument('pasta')
    g.add_argument('receitas')
    g.add_argument('--previa')
    c = sub.add_parser('conferir')
    c.add_argument('pasta')
    c.add_argument('traducao')
    b = sub.add_parser('bloqueio')
    b.add_argument('pasta')
    b.add_argument('saida')
    s = sub.add_parser('simular')
    s.add_argument('pasta')
    s.add_argument('traducao')
    k = sub.add_parser('comparar')
    k.add_argument('pasta')
    k.add_argument('traducao')
    k.add_argument('saida')
    args = ap.parse_args(argv)
    return {'extrair': cmd_extrair, 'glifos': cmd_glifos, 'conferir': cmd_conferir,
            'simular': cmd_simular, 'comparar': cmd_comparar, 'bloqueio': cmd_bloqueio}[args.cmd](args) or 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
