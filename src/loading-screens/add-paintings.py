# SPDX-License-Identifier: AGPL-3.0-or-later
# Writes paintings into slots of a loading screen texture file: add-paintings.py <in.wtd> <out.wtd>
# <slot>=<image>... Each image is stretched to its slot's size, as the slots hold 16:9 paintings
# squeezed into a square, and stored as DXT1 with no mipmaps, as the other paintings are.
import io, struct, sys, zlib
from PIL import Image

def textures(virtual):
    table, count = struct.unpack('<IH', virtual[0x18:0x1E])
    for i in range(count):
        at = struct.unpack('<I', virtual[(table & 0xFFFFFFF) + 4 * i:][:4])[0] & 0xFFFFFFF
        t = virtual[at:at + 0x50]
        name_at = struct.unpack('<I', t[0x14:0x18])[0] & 0xFFFFFFF
        name = virtual[name_at:virtual.index(b'\0', name_at)].decode().replace('pack:/', '').replace('.dds', '')
        w, h = struct.unpack('<HH', t[0x1C:0x20])
        yield name, w, h, t[0x20:0x24], t[0x27], struct.unpack('<I', t[0x48:0x4C])[0] & 0xFFFFFFF

raw = open(sys.argv[1], 'rb').read()
flags = struct.unpack('<I', raw[8:12])[0]
vsize = (flags & 0x7FF) << (((flags >> 11) & 0xF) + 8)
data = bytearray(zlib.decompressobj().decompress(raw[12:]))
slots = {name: (w, h, fmt, levels, vsize + at) for name, w, h, fmt, levels, at in textures(bytes(data[:vsize]))}
for arg in sys.argv[3:]:
    slot, path = arg.split('=', 1)
    w, h, fmt, levels, at = slots[slot]
    if fmt != b'DXT1' or levels != 1:
        sys.exit(f'{slot} is {fmt} with {levels} levels, not DXT1 with one')
    dds = io.BytesIO()
    Image.open(path).convert('RGB').resize((w, h), Image.LANCZOS).save(dds, 'DDS', pixel_format='DXT1')
    pixels = dds.getvalue()[128:128 + w * h // 2]
    data[at:at + len(pixels)] = pixels
    print(f'{slot}: {path}')
open(sys.argv[2], 'wb').write(raw[:12] + zlib.compress(bytes(data), 9))
