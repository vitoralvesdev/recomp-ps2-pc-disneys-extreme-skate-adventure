"""Names the functions in an ee-profile.txt written by the DISNEY_EE_PROFILE sampler (src/host/ee_sampler.h).

Usage: python scripts/Resolver-Perfil-EE.py ee-profile.txt build/port/DisneySkateRuntime.map [top]

The main executable is resolved with the linker map; other modules (ntdll, the OpenGL driver, ...) are reported by file
name only. The map must come from the same link as the executable that was profiled.
"""
import bisect
import collections
import re
import sys


def read_map(path):
    preferred = None
    symbols = []
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            m = re.match(r"\s*Preferred load address is ([0-9a-fA-F]+)", line)
            if m:
                preferred = int(m.group(1), 16)
                continue
            # " 0001:00012340       name       0000000140013340 f   obj.obj"
            m = re.match(r"\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+(\S+)\s+([0-9a-fA-F]{16})\s+(?:f\s+)?(?:i\s+)?(\S+)", line)
            if m:
                symbols.append((int(m.group(2), 16), m.group(1)))
    if preferred is None:
        sys.exit("map has no 'Preferred load address'")
    symbols.sort()
    return preferred, [s[0] for s in symbols], [s[1] for s in symbols]


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    profile, mapfile = sys.argv[1], sys.argv[2]
    top = int(sys.argv[3]) if len(sys.argv) > 3 else 40
    preferred, addresses, names = read_map(mapfile)

    modules = {}
    samples = 0
    by_symbol = collections.Counter()
    by_module = collections.Counter()
    guest = collections.Counter()
    with open(profile, encoding="utf-8", errors="replace") as f:
        for line in f:
            parts = line.split()
            if not parts:
                continue
            if parts[0].startswith("samples="):
                samples = int(parts[0].split("=")[1])
            elif parts[0] == "module":
                modules[int(parts[1])] = line.split(None, 3)[3].strip()
            elif parts[0] == "host":
                module, offset, count = int(parts[1]), int(parts[2], 16) << 4, int(parts[3])
                name = modules.get(module, "(outside any module)")
                by_module[name] += count
                if module == 0 or name.lower().endswith("disneyskateruntime.exe"):
                    i = bisect.bisect_right(addresses, preferred + offset) - 1
                    by_symbol[names[i] if i >= 0 else "?"] += count
            elif parts[0] == "guest":
                guest[int(parts[1], 16)] += int(parts[2])
    total = sum(by_module.values()) or 1
    print(f"samples={samples}")
    print("\n== by module")
    for name, count in by_module.most_common(15):
        print(f"{100.0 * count / total:6.2f}%  {count:8d}  {name}")
    print("\n== functions of the executable")
    for name, count in by_symbol.most_common(top):
        print(f"{100.0 * count / total:6.2f}%  {count:8d}  {name}")
    if guest:
        print("\n== guest PC (16-byte buckets)")
        for pc, count in guest.most_common(top):
            print(f"{pc:08x}  {count}")


if __name__ == "__main__":
    main()
