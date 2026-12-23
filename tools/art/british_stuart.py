"""Paints the Lend-Lease Stuart (UNIT_BRITISH_STUART) in British colours: the Churchill's grey-green with the Matilda's sand
and brown toned down to it, with the marks of those two tanks: the white
number on the hull side (both), the yellow disc with a white 1 on the nose and the red arrowheads on the turret (Churchill). The model and animations
are copied from the American Stuart; only the texture and the button are new.
usage (from the mod folder): python tools/art/british_stuart.py"""
import os, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
import ddswrite, nif

US = 'Assets/Art/Units/America/M3A1_Stuart'
UK = 'Assets/Art/Units/Britain/Stuart_LendLease'
TEX = 'M3A1 Stuart.dds'
BUTTON = 'Assets/Art/Interface/Buttons/Units/lend_lease_stuart.dds'
GREEN, SAND, BROWN = np.array([84, 92, 72.]), np.array([176, 150, 78.]), np.array([98, 66, 54.])
N = 256
# texel boxes of the yellow triangles on the American skin, painted over; its hull numbers stay
OLD_MARKS = [(232, 100, 247, 118), (232, 186, 247, 204)]
NUMBERS = [(93, 137, 102, 142), (117, 205, 127, 212)]
DISC = (54, 57)                          # nose plate (mirrored on the texture)
ARROWS = [(236, 128), (236, 176)]        # rear half of the turret sides; up on the tank is left on the texture

os.makedirs(UK, exist_ok=True)
for f in os.listdir(US):
    if f != 'm3a1_stuart.dds':
        shutil.copyfile(os.path.join(US, f), os.path.join(UK, f))
MODEL = os.path.join(UK, 'M3A1 Animated.nif')
tex = np.asarray(Image.open(os.path.join(US, TEX)).convert('RGB')).astype(float)

# where on the tank each texel lies, so the camouflage bands run on over the seams of the texture
pos = np.full((N, N, 3), np.nan)
for q in nif.shapes(nif.parse(MODEL)[0]):
    if q['hidden'] or q['tris'] is None: continue
    for t in q['tris']:
        uv, w = q['uv'][t] * N, q['w'][t]
        lo, hi = np.floor(uv.min(0)).astype(int) - 1, np.ceil(uv.max(0)).astype(int) + 1
        X, Y = np.meshgrid(np.arange(lo[0], hi[0] + 1) + .5, np.arange(lo[1], hi[1] + 1) + .5)
        e1, e2 = uv[1] - uv[0], uv[2] - uv[0]; d = e1[0] * e2[1] - e1[1] * e2[0]
        if abs(d) < 1e-6: continue
        b = ((X - uv[0, 0]) * e2[1] - (Y - uv[0, 1]) * e2[0]) / d
        c = (e1[0] * (Y - uv[0, 1]) - e1[1] * (X - uv[0, 0])) / d
        m = (b > -.08) & (c > -.08) & (b + c < 1.08)
        p = w[0] + b[..., None] * (w[1] - w[0]) + c[..., None] * (w[2] - w[0])
        pos[Y[m].astype(int) % N, X[m].astype(int) % N] = p[m]
x, y, z = np.moveaxis(np.nan_to_num(pos), 2, 0)
band = (y + .55 * x + .5 * z + 7 * np.sin(x / 13) + 5 * np.sin(z / 9 + y / 21)) / 62 % 1
paint = np.where((band < .27)[..., None], SAND, np.where(((band > .52) & (band < .75))[..., None], BROWN, GREEN))
paint[np.isnan(pos[..., 0])] = GREEN
paint = np.stack([np.asarray(Image.fromarray(paint[..., i].astype('uint8')).filter(ImageFilter.GaussianBlur(.6))) for i in range(3)], 2)
lum = tex @ [.3, .59, .11]
new = np.clip(paint * (np.clip(lum / 78, 0, 1.6)[..., None] ** .8), 0, 255)
keep = np.zeros((N, N), bool)
keep[:29, :106] = keep[:14] = True                                         # wheels and track
keep |= (tex[..., 0] > 1.6 * tex[..., 1]) & (tex[..., 0] > 90)              # rear lights
new[keep] = tex[keep]

def blank(a, x0, y0, x1, y1):  # the old triangle or number goes: use the shade around it
    a[y0:y1, x0:x1] = np.median(a[y0:y1, [x0 - 1, x1]], axis=1)[:, None]
for x0, y0, x1, y1 in OLD_MARKS: blank(new, x0, y0, x1, y1)
for x0, y0, x1, y1 in NUMBERS:
    t = tex[y0:y1, x0:x1]; m = t.min(2) > 95
    new[y0:y1, x0:x1][m] = np.clip(t[m] * 1.25, 0, 255)
big = Image.fromarray(new.astype('uint8')).resize((N * 8, N * 8), Image.NEAREST); d = ImageDraw.Draw(big)
x, y = DISC
d.ellipse([8 * (x - 4.5), 8 * (y - 4.5), 8 * (x + 4.5), 8 * (y + 4.5)], fill=(226, 196, 60))
d.polygon([(8 * x, 8 * (y - 2.2)), (8 * (x + 2.4), 8 * (y + 1.8)), (8 * (x - 2.4), 8 * (y + 1.8))], fill=(40, 40, 34))
d.rectangle([8 * (x - 9.6), 8 * (y - 4), 8 * (x - 8), 8 * (y + 4)], fill=(214, 212, 200))
for x, y in ARROWS:
    for k in (0, 5):
        d.polygon([(8 * (x + k + u), 8 * (y + v)) for u, v in ((0, 0), (4, -3.2), (3.2, 0), (4, 3.2))], fill=(214, 62, 36))
ddswrite.save(big.resize((N, N), Image.BOX), os.path.join(UK, TEX), 'DXT1')

# button: the same colours over the hull and turret of the American Stuart's button
b = np.asarray(Image.open(os.path.join(US, 'm3a1_stuart.dds')).convert('RGBA')).astype(float)
area = Image.new('L', (512, 512), 0)
ImageDraw.Draw(area).polygon([(8 * u, 8 * v) for u, v in (
    (4, 29), (12.5, 29), (13, 17), (16, 15.5), (31, 15.5), (36, 23), (38, 31), (50, 35), (59, 44), (58, 49), (51, 50),
    (42, 46), (36, 40), (4, 37))], fill=255)
area = np.asarray(area.resize((64, 64), Image.BOX)) / 255.
area[(b[..., 2] > b[..., 1] + 8) & (b[..., :3].sum(2) > 380)] = 0          # sky
v, u = np.mgrid[:64, :64]
band = (u + .8 * v + 1.5 * np.sin(v / 4)) / 21 % 1
paint = np.where((band < .3)[..., None], SAND * 1.15, np.where(((band > .55) & (band < .8))[..., None], BROWN * 1.2, GREEN * 1.25))
bl = b[..., :3] @ [.3, .59, .11]
bl[19:29, 19:29] = np.minimum(bl[19:29, 19:29], 135)                      # the yellow triangle
col = np.clip(paint * (np.clip(bl / 115, 0, 1.5)[..., None] ** .9), 0, 255)
b[..., :3] += (col - b[..., :3]) * area[..., None]
ddswrite.save(Image.fromarray(b.astype('uint8')), BUTTON, 'DXT3')
