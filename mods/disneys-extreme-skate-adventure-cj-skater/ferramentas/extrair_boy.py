"""Extrai do jogo original os arquivos que o conversor usa como referencia (nao ficam no repositorio).

Uso: python -I extrair_boy.py <pasta-extraida-do-jogo> <pasta-de-trabalho>
Grava <pasta-de-trabalho>/skin/models_boy_boy.skin.ps2 (esqueleto/pesos do Kid).
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from prelib import load

root, work = sys.argv[1], sys.argv[2]
os.makedirs(os.path.join(work, 'skin'), exist_ok=True)
for name, _size, data in load(root, '\\pre\\skaterparts.pre'):
    if name.lower() == 'models\\boy\\boy.skin.ps2':
        open(os.path.join(work, 'skin', 'models_boy_boy.skin.ps2'), 'wb').write(data)
        print('ok', len(data))
