"""Converte os arquivos de audio e video que VOCE fornece para os formatos do mod. Precisa do ffmpeg no PATH.

Uso: python -I preparar_midia.py [--musica ARQ] [--video ARQ] [--falas ARQ [--cortes 0.5-1.8,3-4.2]] [--saida PASTA]

--musica  -> musica/dante.wav (tela de selecao)
--video   -> video/dante.pss  (apresentacao; recorte central 4:3, faixa de audio muda como no jogo)
--falas   -> vozes/dante_bail01.. e dante_trick01.. (cortadas nos silencios, ou nos tempos de --cortes)
"""
import argparse, os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
MUX = os.path.join(HERE, '..', '..', 'disneys-extreme-skate-adventure-cj-skater', 'ferramentas', 'mux_audio_pss.py')
MAX_LINES = 24

ap = argparse.ArgumentParser()
ap.add_argument('--musica'); ap.add_argument('--video'); ap.add_argument('--falas'); ap.add_argument('--cortes')
ap.add_argument('--saida', default=os.path.join(HERE, '..'))
a = ap.parse_args()

def ffmpeg(*args):
    subprocess.run(['ffmpeg', '-y', '-v', 'error', *args], check=True)

def out(*parts):
    path = os.path.join(a.saida, *parts)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    return path

def cuts_from_silence(path):
    log = subprocess.run(['ffmpeg', '-i', path, '-vn', '-af', 'silencedetect=noise=-32dB:d=0.25', '-f', 'null', '-'],
                         capture_output=True, text=True, errors='replace').stderr
    h, m, s = re.search(r'Duration: (\d+):(\d+):([\d.]+)', log).groups()
    total = int(h) * 3600 + int(m) * 60 + float(s)
    starts = [float(x) for x in re.findall(r'silence_start: (-?[\d.]+)', log)]
    ends = [float(x) for x in re.findall(r'silence_end: ([\d.]+)', log)]
    speech, pos = [], 0.0
    for i, st in enumerate(starts):
        speech.append((pos, st)); pos = ends[i] if i < len(ends) else total
    speech.append((pos, total))
    return [(max(0.0, x - 0.05), y + 0.1) for x, y in speech if 0.35 <= y - x <= 5.0]

if a.musica:
    ffmpeg('-i', a.musica, '-vn', '-ac', '2', '-ar', '44100', '-c:a', 'pcm_s16le', out('musica', 'dante.wav'))
    print('musica/dante.wav')
if a.video:
    with tempfile.TemporaryDirectory() as tmp:
        only = os.path.join(tmp, 'video.pss')
        ffmpeg('-i', a.video, '-an', '-vf', "crop='min(iw,ih*4/3)':'min(ih,iw*3/4)',scale=256:256:flags=lanczos", '-aspect', '4:3', '-r', '30000/1001',
               '-c:v', 'mpeg2video', '-b:v', '2000k', '-maxrate', '2500k', '-bufsize', '1800k', '-pix_fmt', 'yuv420p', '-f', 'vob', only)
        subprocess.run([sys.executable, '-I', MUX, only, out('video', 'dante.pss')], check=True)
    print('video/dante.pss')
if a.falas:
    cuts = [tuple(map(float, c.split('-'))) for c in a.cortes.split(',')] if a.cortes else cuts_from_silence(a.falas)
    for i, (x, y) in enumerate(cuts[:MAX_LINES]):          # alterna queda e manobra
        name = 'dante_%s%02d.wav' % (('bail', 'trick')[i % 2], i // 2 + 1)
        ffmpeg('-ss', '%.3f' % x, '-t', '%.3f' % (y - x), '-i', a.falas, '-vn', '-ac', '1', '-ar', '44100', '-c:a', 'pcm_s16le', out('vozes', name))
    print('vozes:', min(len(cuts), MAX_LINES), 'falas')
