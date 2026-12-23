#!/usr/bin/env python3
"""Generate the VU0, VU1 and IOP C++ sources of the port from the user's own game disc.

usage: python scripts/Gerar-Codigo-Jogo.py --iso "original/<game>.iso"

The tools must be built first:
    cmake -S tools/aot -B build/aot-tools
    cmake --build build/aot-tools --config Release

Nothing generated here may be committed: it is a translation of the game's own code. The EE code
(src/generated-ghidra) is not produced by this script.
"""
import argparse
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SECTOR = 2048
ELF_NAME = 'SLUS_206.07'
IOP_MODULES = ['SIO2MAN', 'PADMAN', 'LIBSD', 'SDRDRV', 'MCMAN', 'MCSERV', 'EZPCM']

# Where the microprograms live inside the US executable: file offsets of the VIF MPG tags.
# The FNV-1a hash of each assembled 16 KB image is checked, so another executable fails here.
VU_IMAGES = {
    'vu0': (0xA71F9755E12AF1B2, [0x1F73A4, 0x1F7BAC]),
    'vu1': (0x87BD03B7FADB25F4, [0x1F7D24, 0x1F852C, 0x1F8D34, 0x1F953C, 0x1F9D44, 0x1FA54C]),
}
# Code blocks per function: 32 keeps the VU1 functions small enough for the compiler to optimise.
VU_BLOCK_PAIRS = {'vu0': 128, 'vu1': 32}
VU_OPTIONS = ('VU1_RECOMP_VU0_EXACT', 'VU1_RECOMP_EXACT_FMAC', 'VU1_RECOMP_NORM_LOADS',
              'VU1_RECOMP_ALL_READY', 'VU1_RECOMP_STICKY')


def fnv1a64(data):
    value = 14695981039346656037
    for byte in data:
        value = ((value ^ byte) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return value


def iso_entries(iso, extent, length):
    """Yield (name, is_dir, extent, size) of one ISO 9660 directory."""
    iso.seek(extent * SECTOR)
    data = iso.read(length)
    offset = 0
    while offset < len(data):
        size = data[offset]
        if size == 0:  # records do not cross sectors
            offset = (offset // SECTOR + 1) * SECTOR
            continue
        record = data[offset:offset + size]
        offset += size
        name = record[33:33 + record[32]]
        if name in (b'\x00', b'\x01'):
            continue
        yield (name.decode('ascii').split(';')[0].upper(), bool(record[25] & 2),
               struct.unpack_from('<I', record, 2)[0], struct.unpack_from('<I', record, 10)[0])


def read_iso_file(iso, path):
    iso.seek(16 * SECTOR)
    volume = iso.read(SECTOR)
    if volume[1:6] != b'CD001':
        raise SystemExit('The file is not an ISO 9660 image.')
    extent = struct.unpack_from('<I', volume, 158)[0]
    size = struct.unpack_from('<I', volume, 166)[0]
    for part in path.upper().split('/'):
        for name, _, child_extent, child_size in iso_entries(iso, extent, size):
            if name == part:
                extent, size = child_extent, child_size
                break
        else:
            raise SystemExit(f'{path} is not on this disc. Only the US release (SLUS-20607) is supported.')
    iso.seek(extent * SECTOR)
    return iso.read(size)


def vu_image(elf, unit):
    expected, tags = VU_IMAGES[unit]
    image = bytearray(16384)
    for offset in tags:
        word = struct.unpack_from('<I', elf, offset)[0]
        if (word >> 24) & 0x7F != 0x4A:
            raise SystemExit(f'No VU microprogram at 0x{offset:x}: unsupported executable.')
        length = (((word >> 16) & 0xFF) or 256) * 8
        address = (word & 0xFFFF) * 8
        image[address:address + length] = elf[offset + 4:offset + 4 + length]
    if fnv1a64(image) != expected:
        raise SystemExit(f'The {unit} microprogram differs from the supported one.')
    return bytes(image)


def tool(build_dir, name):
    exe = name + ('.exe' if os.name == 'nt' else '')
    for candidate in (build_dir / 'Release' / exe, build_dir / exe):
        if candidate.is_file():
            return candidate
    raise SystemExit(f'{exe} not found in {build_dir}. Build tools/aot first.')


def publish(source, target):
    """Replace the generated .cpp files, leaving unchanged ones untouched so they are not rebuilt."""
    target.mkdir(parents=True, exist_ok=True)
    fresh = {f.name for f in source.glob('*.cpp')}
    for old in target.glob('*.cpp'):
        if old.name not in fresh:
            old.unlink()
    for name in sorted(fresh):
        data = (source / name).read_bytes().replace(b'\r\n', b'\n')
        output = target / name
        if not output.is_file() or output.read_bytes().replace(b'\r\n', b'\n') != data:
            output.write_bytes(data)
    return len(fresh)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--iso', type=Path, required=True)
    parser.add_argument('--tools', type=Path, default=ROOT / 'build/aot-tools')
    parser.add_argument('--vu-output', type=Path, default=ROOT / 'native/original/vu/generated')
    parser.add_argument('--iop-output', type=Path, default=ROOT / 'native/original/iop/generated')
    args = parser.parse_args()
    vu_tool = tool(args.tools.resolve(), 'disney_vu_aot')
    iop_tool = tool(args.tools.resolve(), 'disney_prepare_iop')

    with tempfile.TemporaryDirectory(prefix='disney-aot-') as temporary:
        work = Path(temporary)
        (work / 'irx').mkdir()
        with args.iso.open('rb') as iso:
            elf = read_iso_file(iso, ELF_NAME)
            for module in IOP_MODULES:
                (work / 'irx' / f'{module}.IRX').write_bytes(read_iso_file(iso, f'IOP/{module}.IRX'))
        print(f'[disc] {ELF_NAME} sha256={hashlib.sha256(elf).hexdigest()}')

        env = dict(os.environ, **{name: '1' for name in VU_OPTIONS})
        for unit in VU_IMAGES:
            inputs, output = work / f'{unit}-in', work / f'{unit}-out'
            inputs.mkdir()
            (inputs / f'vu1_disney_{unit}.bin').write_bytes(vu_image(elf, unit))
            subprocess.run([vu_tool, inputs, output, str(VU_BLOCK_PAIRS[unit])], check=True, env=env)
            print(f'[{unit}] {publish(output, args.vu_output / unit)} files')

        hashes = [f'0x{VU_IMAGES[unit][0]:016X}ull' for unit in VU_IMAGES]
        lines = ['#include "ps2_vu1_impl.inl"']
        lines += [f'template<> VU1InterpreterAccess::StepResult VU1InterpreterAccess::runImage<{h}>'
                  '(VU1Interpreter&,const Vu1RunArgs&);' for h in hashes]
        lines.append('void registerGeneratedDisneyVuPrograms() {')
        lines += [f'    registerVu1CompiledProgram({h},&VU1InterpreterAccess::runImage<{h}>);' for h in hashes]
        lines.append('}')
        (work / 'registry').mkdir()
        (work / 'registry' / 'disney_vu_registry.cpp').write_text('\n'.join(lines) + '\n', newline='\n')
        shutil.copyfile(work / 'registry' / 'disney_vu_registry.cpp', args.vu_output / 'disney_vu_registry.cpp')

        subprocess.run([iop_tool, work / 'irx', work / 'iop-in'], check=True)
        subprocess.run([sys.executable, '-I', ROOT / 'tools/aot/iopn_gen.py', work / 'iop-in', work / 'iop-out'],
                       check=True)
        print(f'[iop] {publish(work / "iop-out", args.iop_output)} files')
    print('Done. These files are derived from your game: keep them local.')


if __name__ == '__main__':
    main()
