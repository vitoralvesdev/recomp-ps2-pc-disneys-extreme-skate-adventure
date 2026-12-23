"""Acrescenta a faixa de audio (private stream 1, PCM 48 kHz estereo, formato SShd/SSbd dos .PSS originais) a um .pss so de video.

Os videos originais (MOVIES\\*.PSS) trazem video (0xE0) e audio (0xBD, "FF A0 00 00" + SShd + SSbd + PCM16 little-endian com blocos de 512 bytes por canal).
O cj.pss gerado so tinha video; o jogo sincroniza os filmes pelo audio, entao este script intercala setores de audio (silencio, ou o WAV dado).
Uso: python -I mux_audio_pss.py <entrada-so-video.pss> <saida.pss> [audio.wav]   (WAV: PCM 16 bits, 48000 Hz, 1 ou 2 canais; senao, silencio)
"""
import struct, sys, wave

SECTOR = 2048
RATE, CH, BLOCK = 48000, 2, 512


def read_pts(pes, off):
    """PTS (90 kHz) de um PES MPEG-2 que comeca em off (00 00 01 sid len ...), ou None."""
    if pes[off + 6] & 0xC0 != 0x80:
        return None
    flags = pes[off + 7]
    if not flags & 0x80:
        return None
    b = pes[off + 9:off + 14]
    return (((b[0] >> 1) & 7) << 30) | (b[1] << 22) | ((b[2] >> 1) << 15) | (b[3] << 7) | (b[4] >> 1)


def pts_bytes(pts, marker=0x21):
    return bytes([marker | (((pts >> 30) & 7) << 1), (pts >> 22) & 0xFF, (((pts >> 15) & 0x7F) << 1) | 1, (pts >> 7) & 0xFF, ((pts & 0x7F) << 1) | 1])


def load_pcm(path, seconds):
    need = int(seconds * RATE) * CH * 2
    if not path:
        return bytes(need)
    w = wave.open(path, 'rb')
    assert w.getsampwidth() == 2 and w.getframerate() == RATE and w.getnchannels() in (1, 2), 'WAV precisa ser PCM16 48000 Hz mono/estereo'
    raw = w.readframes(w.getnframes())
    if w.getnchannels() == 1:
        raw = b''.join(raw[i:i + 2] * 2 for i in range(0, len(raw), 2))
    raw = raw[:need] + bytes(max(0, need - len(raw)))
    return raw


def interleave_blocks(pcm):
    """PCM16 estereo intercalado -> blocos de BLOCK bytes do canal esquerdo seguidos de BLOCK do direito (ordem do formato SShd)."""
    out = bytearray()
    step = BLOCK // 2  # amostras por bloco
    frame = 4
    nframes = len(pcm) // frame
    pos = 0
    while pos < nframes:
        n = min(step, nframes - pos)
        seg = pcm[pos * frame:(pos + n) * frame]
        left = b''.join(seg[i:i + 2] for i in range(0, len(seg), frame))
        right = b''.join(seg[i + 2:i + 4] for i in range(0, len(seg), frame))
        left += bytes(BLOCK - len(left)); right += bytes(BLOCK - len(right))
        out += left + right
        pos += n
    return bytes(out)


def main():
    src, dst = sys.argv[1], sys.argv[2]
    wav = sys.argv[3] if len(sys.argv) > 3 else None
    d = open(src, 'rb').read()
    if d.endswith(b'\x00\x00\x01\xb9'):
        d = d[:-4]
    assert len(d) % SECTOR == 0 and d[:4] == b'\x00\x00\x01\xba', 'entrada precisa ser setores de 2048 bytes com pack header'
    sectors = [d[i:i + SECTOR] for i in range(0, len(d), SECTOR)]
    if any(s.find(b'\x00\x00\x01\xbd') >= 0 for s in sectors[:200]):
        sys.exit('a entrada ja tem audio (0xBD); use o arquivo so de video')

    # PTS de cada setor de video (se o PES comeca nele)
    vpts = []
    last = None
    for s in sectors:
        i = s.find(b'\x00\x00\x01\xe0')
        p = read_pts(s, i) if i >= 0 else None
        if p is not None:
            last = p
        vpts.append(last)
    first, final = next(p for p in vpts if p is not None), max(p for p in vpts if p is not None)
    seconds = (final - first) / 90000.0 + 1.0
    pcm = interleave_blocks(load_pcm(wav, seconds))

    # cabecalho do pack de um setor de video (14 bytes + stuffing) reaproveitado nos setores de audio
    pack = sectors[0][:14 + (sectors[0][13] & 7)]
    header_len, lead = 10, int(0.5 * 90000)
    cap = SECTOR - len(pack) - 6 - 3 - header_len  # bytes de payload por pacote de audio (incluindo o prefixo FF A0 00 00)
    first_extra = 32 + 8  # SShd (32) + SSbd tag/tamanho (8) so no primeiro pacote
    # SShd: tag, tamanho(0x18), tipo(1 = little-endian), taxa, canais, bloco, 8 bytes de loop (FF*8)
    sshd = b'SShd' + struct.pack('<IIIII', 0x18, 1, RATE, CH, BLOCK) + b'\xff' * 8
    assert len(sshd) == 32
    ssbd = b'SSbd' + struct.pack('<I', len(pcm))

    def audio_sector(k, pos, pts):
        body = b'\xff\xa0\x00\x00'
        if k == 0:
            body += sshd + ssbd
        room = cap - len(body)
        chunk = pcm[pos:pos + room]
        body += chunk
        body += bytes(cap - len(body))
        pes = b'\x00\x00\x01\xbd' + struct.pack('>H', SECTOR - len(pack) - 6) + b'\x83\x80' + bytes([header_len]) + pts_bytes(pts) + b'\xff' * 5 + body
        # como nos originais: 5 bytes de stuffing no cabecalho e o payload (FF A0 00 00 ...) logo depois, vendo-se seis 0xFF seguidos
        sec = pack + pes
        assert len(sec) == SECTOR, len(sec)
        return sec, len(chunk)

    out = []
    apos, k = 0, 0
    for n, (s, p) in enumerate(zip(sectors, vpts)):
        target = (p - first) + lead if (p is not None and n >= 8) else 0  # os 8 primeiros setores sao so de video, como nos originais
        while apos < len(pcm) and (first + int(apos / (RATE * CH * 2) * 90000)) < first + target:
            apts = first + int(apos / (RATE * CH * 2) * 90000)
            sec, used = audio_sector(k, apos, apts)
            out.append(sec); apos += used; k += 1
        out.append(s)
    while apos < len(pcm):
        sec, used = audio_sector(k, apos, first + int(apos / (RATE * CH * 2) * 90000))
        out.append(sec); apos += used; k += 1
    open(dst, 'wb').write(b''.join(out) + b'\x00\x00\x01\xb9')
    print('setores de video %d, de audio %d, PCM %d bytes (%.1f s), saida %d bytes' % (len(sectors), k, len(pcm), len(pcm) / (RATE * CH * 2), len(b''.join(out)) + 4))


if __name__ == '__main__':
    main()
