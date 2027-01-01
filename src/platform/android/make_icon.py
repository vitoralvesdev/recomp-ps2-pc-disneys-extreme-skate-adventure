# The app icon is the launcher's own: the 256 px PNG inside src/launcher/logo.ico, as a resource folder.
# usage: make_icon.py <logo.ico> <res folder>
import pathlib
import struct
import sys

data = pathlib.Path(sys.argv[1]).read_bytes()
for i in range(struct.unpack_from('<H', data, 4)[0]):
    size, offset = struct.unpack_from('<II', data, 14 + 16 * i)
    png = data[offset:offset + size]
    if data[6 + 16 * i] == 0 and png.startswith(b'\x89PNG'):  # 0 means 256
        target = pathlib.Path(sys.argv[2]) / 'mipmap-xxxhdpi'
        target.mkdir(parents=True, exist_ok=True)
        (target / 'ic_launcher.png').write_bytes(png)
        sys.exit(0)
sys.exit('no 256 px PNG in ' + sys.argv[1])
