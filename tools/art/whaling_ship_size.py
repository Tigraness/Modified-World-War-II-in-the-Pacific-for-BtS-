"""Makes the ship of the stock industrial Whaling Boats larger, leaving its floats and the whale alone: the scale of the bone
BoneShipHull is set in the model and in its four animations, the ship is raised to keep its waterline and moved outward to
stay clear of the whale, and its ripples grow with it. Everything else in the stock files stays byte for byte.

python whaling_ship_size.py stock_folder out_folder [scale]     (needs PyFFI; stock_folder: Whalingboat_Modern from Assets0-2.fpk)
"""
import io, os, struct, sys, time
if not hasattr(time, 'clock'): time.clock = time.perf_counter   # PyFFI is older than Python 3.8
from pyffi.formats.nif import NifFormat as N
SRC, OUT = sys.argv[1:3]; K = float(sys.argv[3]) if len(sys.argv) > 3 else 1.38
MOVE = (8., 7.)                                          # outward, in game units
os.makedirs(OUT, exist_ok=True)
files = {f.lower(): os.path.join(SRC, f) for f in os.listdir(SRC)}
for k in ('Default', 'Normal', 'NotWorked', 'Worked'):
    name = 'Whalingboat_Modern_MD_%s.kf' % k
    d = N.Data(); d.read(io.BytesIO(open(files[name.lower()], 'rb').read())); n = 0
    for c in d.roots[0].controlled_blocks:
        nm = c.node_name or c.string_palette.palette.palette[c.node_name_offset:].split(b'\0')[0]
        if nm != b'BoneShipHull': continue
        i = c.interpolator; assert i.data.translations.num_keys == 0; n += 1
        z = i.translation.z; i.translation.x += MOVE[0]; i.translation.y += MOVE[1]; i.translation.z = z * K   # water is z = 0
        i.scale *= K
        for q in i.data.scales.keys: q.value *= K
    assert n == 1, name
    b = io.BytesIO(); d.write(b); open(os.path.join(OUT, name), 'wb').write(b.getvalue())
raw = bytearray(open(files['whalingboat_modern.nif'], 'rb').read())
def transform(name):                                     # file offset of a node's translation; the scale is 48 bytes on
    key = struct.pack('<I', len(name)) + name; assert raw.count(key) == 1, name
    p = raw.index(key) + len(key); p += 4 + 4 * struct.unpack_from('<I', raw, p)[0] + 4 + 2
    assert struct.unpack_from('<f', raw, p + 48)[0] == 1.0; return p
p = transform(b'BoneShipHull'); x, y, z = struct.unpack_from('<3f', raw, p)
struct.pack_into('<3f', raw, p, x, y, z * K); struct.pack_into('<f', raw, p + 48, K)
p = transform(b'waves'); x, y, z = struct.unpack_from('<3f', raw, p); cx, cy = 40.05, 40.61   # ripples, around the ship
struct.pack_into('<3f', raw, p, cx + MOVE[0] - K * (cx - x), cy + MOVE[1] - K * (cy - y), z); struct.pack_into('<f', raw, p + 48, K)
open(os.path.join(OUT, 'Whalingboat_Modern.nif'), 'wb').write(raw)
