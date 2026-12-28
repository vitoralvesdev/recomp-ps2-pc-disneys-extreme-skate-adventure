"""Confere offline, na saida do disc_overlay_offline_test, se cada modelo do mod citado nos scripts esta nos pacotes que o
jogo carrega (menu e fase). Modelo citado e ausente trava o carregamento.

Uso: python -I validar.py <saida-do-teste> [dante cj]
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'disneys-extreme-skate-adventure-cj-skater', 'ferramentas'))
from prelib import pre_bytes

out, tags = sys.argv[1], sys.argv[2:] or ['dante']
read = lambda n: {e.lower(): d for e, _, d in pre_bytes(open(os.path.join(out, n), 'rb').read())}
tricks = read('qb.pre')['scripts\\disneytricks.qb'].lower()
bad = 0
for tag in tags:
    for part in ('', 'board'):
        ref = ('models/%s/%s%s.skin' % (tag, tag, part)).encode()
        if ref not in tricks:
            print('FALHA %s nao citado nos scripts' % ref.decode()); bad += 1
    for pre in ('anims_kid.pre', 'skateshopped.pre'):
        names = read(pre)
        for part in ('', 'board'):
            for ext in ('skin', 'tex', 'cas'):
                n = 'models\\%s\\%s%s.%s.ps2' % (tag, tag, part, ext)
                if n not in names:
                    print('FALHA %s sem %s' % (pre, n)); bad += 1
print('RESULTADO:', 'tudo certo' if not bad else '%d falha(s)' % bad)
sys.exit(1 if bad else 0)
