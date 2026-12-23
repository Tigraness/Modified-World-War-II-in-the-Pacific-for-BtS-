"""Builds the green glow of the Fallout feature (build 32) and its two textures.
Usage, from the mod folder: python tools/art/fallout_glow.py
Two shapes, 4 thin sheets, no animation and no light source, so it costs next to nothing to draw:
 - a green stain just above the ground (normal transparency, so it also shows on snow and sand);
 - three sheets of glowing haze above it (additive), which city buildings stick out of.
Block layout copied from Assets/Art/Terrain/Features/WW2Mines, alpha flags from models already in the mod.
Tile size in model units: 180 (PLOT_SIZE). Brighter or paler: GLOW and STAIN_ALPHA."""
import os
import struct
import numpy as np
from PIL import Image
import ddswrite

OUT = 'Assets/Art/Terrain/Features/WW2Fallout/'
GLOW = (16, 78, 18)            # colour one haze sheet adds at its brightest
STAIN, STAIN_ALPHA = (52, 190, 40), 150
SHEETS = ((13., 84., 0.), (26., 70., 2.1), (40., 52., 4.2))  # height, half width, turn of each haze sheet
# See-through parts are drawn from the farthest to the nearest, by the centre of the bounding sphere stored in the file, and
# most city buildings and streets count as see-through. With its true centre, low in the middle of the tile, the glow was
# drawn first and the city painted over it. A sphere centred this much higher makes the glow the last thing drawn on its
# tile; only the order changes, tall buildings still stick out of the haze.
SORT_LIFT = 250.

def s(t): return struct.pack('<I', len(t)) + t.encode()
def net(name=''): return s(name) + struct.pack('<Ii', 0, -1)
def refs(a): return struct.pack('<I%di' % len(a), len(a), *a)
def av(name, props):
    return net(name) + struct.pack('<H3f9f1f', 16, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1) + refs(props) + struct.pack('<i', -1)

def sheet(z, half, turn, dome, n=8):
    """Square sheet of n x n cells, highest in the middle, faces up."""
    g = np.linspace(-1, 1, n + 1)
    x, y = [a.ravel() for a in np.meshgrid(g, g)]
    r = np.minimum(1, np.hypot(x, y))
    c, d = np.cos(turn), np.sin(turn)
    v = np.c_[(x * c - y * d) * half, (x * d + y * c) * half, z + dome * (1 - r * r)]
    uv = np.c_[(x + 1) / 2, (1 - y) / 2]
    i = (np.arange(n)[:, None] * (n + 1) + np.arange(n)).ravel()
    t = np.r_[np.c_[i, i + 1, i + n + 2], np.c_[i, i + n + 2, i + n + 1]]
    return v, uv, t

def data(parts):
    v, uv, t, k = [], [], [], 0
    for a, b, c in parts: v.append(a); uv.append(b); t.append(c + k); k += len(a)
    v, uv, t = np.concatenate(v), np.concatenate(uv), np.concatenate(t)
    mid = (v.min(0) + v.max(0)) / 2 + [0, 0, SORT_LIFT]; rad = np.linalg.norm(v - mid, axis=1).max()
    nrm = np.tile([0., 0., 1.], (len(v), 1))
    return (struct.pack('<iHBBB', 0, len(v), 0, 0, 1) + v.astype('<f4').tobytes() + struct.pack('<HB', 1, 1)
            + nrm.astype('<f4').tobytes() + struct.pack('<4fB', *mid, rad, 0) + uv.astype('<f4').tobytes()
            + struct.pack('<HiHIB', 0x4000, -1, len(t), 3 * len(t), 1) + t.astype('<u2').tobytes() + struct.pack('<H', 0))

def shape(first, name, tex, alpha, parts):
    """7 blocks: shape, material, alpha, depth (tested, not written), texturing, texture, geometry."""
    p = first
    return [('NiTriShape', av(name, [p + 1, p + 2, p + 3, p + 4]) + struct.pack('<iiB', p + 6, -1, 0)),
            # shines by itself (emissive), so it looks the same day and night
            ('NiMaterialProperty', net(name) + struct.pack('<14f', 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 1)),
            ('NiAlphaProperty', net() + struct.pack('<HB', alpha, 0)),
            ('NiZBufferProperty', net() + struct.pack('<HI', 13, 3)),
            ('NiTexturingProperty', net() + struct.pack('<IIBiIIIB', 2, 7, 1, p + 5, 3, 2, 0, 0) + bytes(6) + struct.pack('<I', 0)),
            ('NiSourceTexture', net() + b'\1' + s(tex) + struct.pack('<iIIIBB', -1, 6, 1, 3, 1, 0)),
            ('NiTriShapeData', data(parts))]

def write_nif(path):
    b = [('NiNode', av('Scene Root', [1, 2]) + refs([3, 10]) + refs([])),
         ('NiVertexColorProperty', net() + struct.pack('<HII', 1, 0, 1)),
         ('NiZBufferProperty', net() + struct.pack('<HI', 15, 3))]
    b += shape(3, 'WW2FalloutStain', 'ww2_fallout_stain.dds', 237, [sheet(4., 88., 0., 6.)])   # 237: blend by alpha
    b += shape(10, 'WW2FalloutGlow', 'ww2_fallout_glow.dds', 4097, [sheet(z, h, a, 8.) for z, h, a in SHEETS])  # 4097: add
    types = list(dict.fromkeys(t for t, _ in b))
    f = b'Gamebryo File Format, Version 20.0.0.4\n' + struct.pack('<IBII', 0x14000004, 1, 0, len(b))
    f += struct.pack('<H', len(types)) + b''.join(s(t) for t in types)
    f += struct.pack('<%dH' % len(b), *[types.index(t) for t, _ in b]) + struct.pack('<I', 0)
    open(path, 'wb').write(f + b''.join(d for _, d in b) + refs([0]))

def clouds(n, seed):
    """Soft cloud pattern, 0 to 1."""
    rng = np.random.RandomState(seed); a = np.zeros((n, n))
    for cells, w in ((4, 1.), (8, .55), (16, .3), (32, .15)):
        im = Image.fromarray(rng.rand(cells, cells).astype('f4'), 'F').resize((n, n), Image.BICUBIC)
        a += w * np.asarray(im)
    return np.clip((a - np.percentile(a, 2)) / (np.percentile(a, 98) - np.percentile(a, 2)), 0, 1)

def textures(n=256):
    g = (np.arange(n) + .5) / n * 2 - 1
    r = np.hypot(*np.meshgrid(g, g))
    def fall(a, b, c):  # ragged, cloudy patch: 1 inside, 0 before the rim
        t = np.clip((b - r - .25 * (1 - c)) / (b - a), 0, 1); return t * t * (3 - 2 * t)
    c = clouds(n, 7)
    k = fall(.1, .97, c) * (.15 + .85 * c)
    glow = np.dstack([k * c for c in GLOW] + [np.full((n, n), 255.)])
    c = clouds(n, 3)
    m = fall(.3, .97, c) * (.4 + .6 * c) * STAIN_ALPHA
    stain = np.dstack([np.full((n, n), float(c)) for c in STAIN] + [m])
    im = lambda a: Image.fromarray(np.clip(a + .5, 0, 255).astype('u1'), 'RGBA')
    ddswrite.save(im(glow), OUT + 'ww2_fallout_glow.dds', 'DXT1')
    ddswrite.save(im(stain), OUT + 'ww2_fallout_stain.dds', 'DXT3')

if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    textures(); write_nif(OUT + 'ww2_fallout.nif')
