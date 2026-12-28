#!/usr/bin/env python3
"""Generate the EE, VU0, VU1 and IOP C++ sources of the port from the user's own game disc.

usage: python scripts/Gerar-Codigo-Jogo.py --iso "original/<game>.iso"

The tools must be built first (the recompiler comes from tools/PS2Recomp):
    cmake -S tools/aot -B build/aot-tools -DCMAKE_BUILD_TYPE=Release
    cmake --build build/aot-tools --config Release
    cmake -S tools/PS2Recomp -B build/recompiler -DCMAKE_BUILD_TYPE=Release -DPS2X_BUILD_STUDIO=OFF -DPS2X_BUILD_TEST=OFF -DPS2X_BUILD_RUNTIME=OFF
    cmake --build build/recompiler --config Release --target ps2_recomp

Nothing generated here may be committed: it is a translation of the game's own code. An EE tree that
already exists is left alone unless --force is given.
"""
import argparse
import hashlib
import os
import re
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
# Start of the kernel block in .data that the game relocates.
KERNEL_BLOCK = 0x303910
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


def extract_disc(iso_path, target):
    """Copy every file of the disc into `target`, the game folder the port reads at run time."""
    with iso_path.open('rb') as iso:
        iso.seek(16 * SECTOR)
        volume = iso.read(SECTOR)
        if volume[1:6] != b'CD001':
            raise SystemExit('The file is not an ISO 9660 image.')
        pending = [(target, struct.unpack_from('<I', volume, 158)[0], struct.unpack_from('<I', volume, 166)[0])]
        count = 0
        while pending:
            folder, extent, length = pending.pop()
            folder.mkdir(parents=True, exist_ok=True)
            for name, is_dir, child, size in list(iso_entries(iso, extent, length)):
                if name in ('.', '..') or '/' in name or '\\' in name:
                    raise SystemExit(f'Unexpected name on the disc: {name!r}')
                if is_dir:
                    pending.append((folder / name, child, size))
                    continue
                output = folder / name
                count += 1
                if output.is_file() and output.stat().st_size == size:
                    continue
                iso.seek(child * SECTOR)
                with output.open('wb') as stream:
                    while size:
                        block = iso.read(min(size, 1 << 22))
                        if not block:
                            raise SystemExit(f'The image ends inside {name}.')
                        stream.write(block)
                        size -= len(block)
    return count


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
    raise SystemExit(f'{exe} not found in {build_dir}. Build the tools first.')


def mark_code(elf, address):
    """A copy of the executable where the section and segment holding `address` count as code.

    The kernel block the game copies to low memory at run time lives in .data, so the recompiler
    would otherwise skip its functions.
    """
    image = bytearray(elf)
    shoff = struct.unpack_from('<I', image, 32)[0]
    shentsize, shnum = struct.unpack_from('<HH', image, 46)
    for index in range(shnum):
        header = shoff + index * shentsize
        base, size = struct.unpack_from('<I', image, header + 12)[0], struct.unpack_from('<I', image, header + 20)[0]
        if base and base <= address < base + size:
            struct.pack_into('<I', image, header + 8, struct.unpack_from('<I', image, header + 8)[0] | 4)
    phoff = struct.unpack_from('<I', image, 28)[0]
    phentsize, phnum = struct.unpack_from('<HH', image, 42)
    for index in range(phnum):
        header = phoff + index * phentsize
        struct.pack_into('<I', image, header + 24, struct.unpack_from('<I', image, header + 24)[0] | 1)
    return bytes(image)


def script(name, *arguments):
    subprocess.run([sys.executable, ROOT / 'scripts' / name, *arguments], check=True, cwd=ROOT)


def recompile(recompiler, work, name, template, paths):
    """Run ps2_recomp with a copy of recomp/<template> pointing at `paths`."""
    # The recompiler only takes paths relative to its working directory when the project path has accents.
    config = (ROOT / 'recomp' / template).read_text(encoding='utf-8-sig')
    for key, value in paths.items():
        config, count = re.subn(rf'(?m)^{key} = .*$', f'{key} = "{value}"', config)
        if count != 1:
            raise SystemExit(f'recomp/{template}: "{key}" not found')
    (work / f'{name}.toml').write_text(config, encoding='utf-8', newline='\n')
    log = work / f'{name}.log'
    with log.open('wb') as stream:
        code = subprocess.run([recompiler, (work / f'{name}.toml').relative_to(ROOT).as_posix()], cwd=ROOT,
                              stdout=stream, stderr=subprocess.STDOUT).returncode
    if code:
        sys.stderr.write(log.read_text(encoding='utf-8', errors='replace')[-4000:])
        raise SystemExit(f'ps2_recomp failed with exit code {code}')


def generate_ee(recompiler, elf, output, recovered_output, work):
    """Recompile the game executable into `output` and apply the port's changes to it."""
    relative = work.relative_to(ROOT).as_posix()
    (work / ELF_NAME).write_bytes(elf)
    (work / 'recompile.elf').write_bytes(mark_code(elf, KERNEL_BLOCK))
    recompile(recompiler, work, 'ee', 'ghidra.toml', {'input': f'{relative}/recompile.elf', 'output': f'{relative}/ee',
                                                      'ghidra_output': 'recomp/functions.csv'})
    # A second pass without the function list provides the bodies the list does not cover.
    recompile(recompiler, work, 'initial', 'initial.toml',
              {'input': f'{relative}/{ELF_NAME}', 'output': f'{relative}/initial', 'ghidra_output': ''})
    script('prepare_recovered_functions.py', '--generated-initial', work / 'initial', '--output', recovered_output)
    generated = work / 'ee'
    script('prepare_guest_entries.py', '--elf', work / ELF_NAME, '--functions-csv', ROOT / 'recomp/functions.csv',
           '--generated-dir', generated, '--disjoint-functions', ROOT / 'recomp/recovered-functions.json',
           '--guest-output', work / 'guest_entries.cpp', '--report', work / 'switch-targets.json')
    script('Corrigir-Recompilado.py', '--generated-dir', generated)
    print(f'[ee] {publish(generated, output)} files')


def publish(source, target):
    """Replace the generated .cpp and .h files, leaving unchanged ones untouched so they are not rebuilt."""
    target.mkdir(parents=True, exist_ok=True)
    fresh = {f.name for f in source.iterdir() if f.suffix in ('.cpp', '.h')}
    for old in target.iterdir():
        if old.suffix in ('.cpp', '.h') and old.name not in fresh:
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
    parser.add_argument('--recompiler', type=Path, default=ROOT / 'build/recompiler/ps2xRecomp',
                        help='folder that holds the ps2_recomp executable')
    parser.add_argument('--ee-output', type=Path, default=ROOT / 'src/generated-ghidra')
    parser.add_argument('--recovered-output', type=Path, default=ROOT / 'src/recovered')
    parser.add_argument('--extract-to', type=Path, help='also copy the disc files to this folder')
    parser.add_argument('--batches-output', type=Path, help='unity batches folder (default: build/guest-batches,'
                        ' written only for the default EE folder)')
    parser.add_argument('--force', action='store_true', help='replace an existing EE tree')
    args = parser.parse_args()
    ee_output = args.ee_output.resolve()
    if args.extract_to:
        print(f'[disc] {extract_disc(args.iso, args.extract_to.resolve())} files in {args.extract_to}')
    needs_ee = args.force or not any(ee_output.glob('*.cpp'))
    recompiler = tool(args.recompiler.resolve(), 'ps2_recomp') if needs_ee else None
    vu_tool = tool(args.tools.resolve(), 'disney_vu_aot')
    iop_tool = tool(args.tools.resolve(), 'disney_prepare_iop')

    # Work inside the project: a tool in a low-integrity folder on Windows cannot write to %TEMP%.
    (ROOT / 'build').mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='aot-', dir=ROOT / 'build') as temporary:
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

    if needs_ee:
        with tempfile.TemporaryDirectory(prefix='ee-', dir=ROOT / 'build') as temporary:
            generate_ee(recompiler, elf, ee_output, args.recovered_output.resolve(), Path(temporary).resolve())
    else:
        print(f'[ee] {ee_output} already has code; use --force to rebuild it')
    # The batches include the EE tree by path: an EE tree elsewhere must not repoint the build's batches.
    if ee_output == ROOT / 'src/generated-ghidra' or args.batches_output:
        script('prepare_batches.py', '--generated-dir', ee_output, '--bridges', ROOT / 'recomp/host-bridges.json',
               '--output', args.batches_output or ROOT / 'build/guest-batches')
    print('Done. These files are derived from your game: keep them local.')


if __name__ == '__main__':
    main()
