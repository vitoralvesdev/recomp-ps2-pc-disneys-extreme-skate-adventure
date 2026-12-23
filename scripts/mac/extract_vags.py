"""Extract the sound effects (VAG) from the player's SKATE4.WAD into assets/source/wad.

Does on macOS the part of Preparar-Dados-Nativos.ps1 that the audio converter needs; that script
uses a Windows-only unpacker. The WAD is indexed by SKATE4.HED and holds .pre packages (version
0xABCD0002), whose entries may be LZSS compressed.
"""
from pathlib import Path, PurePosixPath
import struct, sys


def lzss(data, size):
    ring = bytearray(b' ' * 4096)
    at, write, flags, out = 0, 4096 - 18, 0, bytearray()
    while len(out) < size:
        flags >>= 1
        if not flags & 0x100:
            flags = data[at] | 0xff00
            at += 1
        if flags & 1:
            chunk = data[at:at + 1]
            at += 1
            out += chunk
            ring[write] = chunk[0]
            write = (write + 1) & 0xfff
        else:
            low, high = data[at], data[at + 1]
            at += 2
            start = low | (high & 0xf0) << 4
            for i in range((high & 0x0f) + 3):
                byte = ring[(start + i) & 0xfff]
                out.append(byte)
                ring[write] = byte
                write = (write + 1) & 0xfff
    return bytes(out[:size])


def wad_entries(hed):
    b = hed.read_bytes()
    at = 0
    while at + 8 <= len(b):
        offset, size = struct.unpack_from('<II', b, at)
        if offset == 0xffffffff:
            break
        end = b.index(b'\0', at + 8)
        yield b[at + 8:end].decode('ascii').replace('\\', '/').strip('/'), offset, size
        at = (end + 4) & ~3


def pre_entries(data):
    _, version, count = struct.unpack_from('<III', data)
    if version != 0xabcd0002:
        raise ValueError(f'Unsupported PRE version {version:#x}')
    at = 12
    for _ in range(count):
        size, packed, length = struct.unpack_from('<III', data, at)
        at += 12
        name = data[at:at + length].split(b'\0')[0].decode('latin1').replace('\\', '/').strip('/')
        at += length
        stored = packed or size
        yield name, size, packed, data[at:at + stored]
        at += (stored + 3) & ~3


def main():
    root = Path(__file__).resolve().parents[2]
    game = root / 'original/extracted'
    output = root / 'assets/source/wad/SKATE4/pre'
    count = 0
    with (game / 'SKATE4.WAD').open('rb') as wad:
        for package, offset, size in wad_entries(game / 'SKATE4.HED'):
            if not package.lower().endswith('.pre'):
                continue
            wad.seek(offset)
            for name, raw_size, packed, data in pre_entries(wad.read(size)):
                if not name.lower().endswith('.vag'):
                    continue
                relative = PurePosixPath(PurePosixPath(package).stem, name)
                if '..' in relative.parts:
                    raise ValueError(f'Unsafe path in {package}: {name}')
                if packed:
                    data = lzss(data, raw_size)
                if len(data) != raw_size or data[:4] != b'VAGp':
                    raise ValueError(f'Bad VAG in {package}: {name}')
                target = output / relative
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(data)
                count += 1
    if not count:
        raise ValueError('No VAG found in SKATE4.WAD')
    print(f'{count} VAG files extracted to {output.relative_to(root)}')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, IndexError, struct.error) as ex:
        sys.exit(f'error: {ex}')
