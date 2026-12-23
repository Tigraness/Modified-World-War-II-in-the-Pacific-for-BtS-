"""Paints Britain's Lend-Lease Stuart, Matilda and Churchill in one family camouflage: the old Churchill's grey-green with
the old Matilda's sand and brown, toned down. The Matilda keeps its own pattern and only changes shade. Models and animations are copied from the plain originals, whose files stay
as they are. The tanks carry the marks of the British originals: the white number on the hull side (Matilda, Churchill),
the yellow disc with a white 1 on the nose and the red arrowheads on the turret (Churchill). Then it draws the buttons of
all three from their models, in one view and on one background.
usage (from the mod folder): python tools/art/british_tanks.py"""
import os, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
import ddswrite, nif, r3

A = 'Assets/Art/Units/'
US, STUART = A + 'America/M3A1_Stuart', A + 'Britain/Stuart_LendLease'
PLAIN, CHURCHILL = A + 'Britain/tank_churchill', A + 'Britain/Churchill_Camo'
BRIGHT, MATILDA = r3.ci('Assets', 'Art/Units/Britain/Matilda'), A + 'Britain/Matilda_Camo'
BUTTONS = 'Assets/Art/Interface/Buttons/Units/'
GREEN, SAND, BROWN = np.array([84, 92, 72.]), np.array([176, 150, 78.]), np.array([98, 66, 54.])
N = 256

def copy(src, dst, skip):
    os.makedirs(dst, exist_ok=True)
    for f in os.listdir(src):
        if f not in skip: shutil.copyfile(os.path.join(src, f), os.path.join(dst, f))

def read(p): return np.asarray(Image.open(p).convert('RGB')).astype(float)

def positions(model):
    """Where on the tank each texel lies, so the camouflage bands run on over the seams of the texture."""
    pos = np.full((N, N, 3), np.nan)
    for q in nif.shapes(nif.parse(model)[0]):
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
    return pos

def camo(tex, pos, size, shade):
    """The skin repainted. size: model units per Stuart unit on the map; shade: brightness of the old paint."""
    x, y, z = np.moveaxis(np.nan_to_num(pos) * size, 2, 0)
    band = (y + .55 * x + .5 * z + 7 * np.sin(x / 13) + 5 * np.sin(z / 9 + y / 21)) / 62 % 1
    paint = np.where((band < .27)[..., None], SAND, np.where(((band > .52) & (band < .75))[..., None], BROWN, GREEN))
    paint[np.isnan(pos[..., 0])] = GREEN
    paint = np.stack([np.asarray(Image.fromarray(paint[..., i].astype('uint8')).filter(ImageFilter.GaussianBlur(.6)))
                      for i in range(3)], 2)
    lum = tex @ [.3, .59, .11]
    return np.clip(paint * (np.clip(lum / shade, 0, 1.6)[..., None] ** .8), 0, 255)

# --- Lend-Lease Stuart
OLD_MARKS = [(232, 100, 247, 118), (232, 186, 247, 204)]  # yellow triangles on the American skin, painted over
NUMBERS = [(93, 137, 102, 142), (117, 205, 127, 212)]     # its hull numbers stay
DISC = (54, 57)                                           # nose plate (mirrored on the texture)
ARROWS = [(236, 128), (236, 176)]                         # turret sides; up on the tank is left on the texture
copy(US, STUART, ['m3a1_stuart.dds'])
tex = read(US + '/M3A1 Stuart.dds')
new = camo(tex, positions(STUART + '/M3A1 Animated.nif'), 1, 78)
keep = np.zeros((N, N), bool)
keep[:29, :106] = keep[:14] = True                                          # wheels and track
keep |= (tex[..., 0] > 1.6 * tex[..., 1]) & (tex[..., 0] > 90)              # red plates
new[keep] = tex[keep]
for x0, y0, x1, y1 in OLD_MARKS:
    new[y0:y1, x0:x1] = np.median(new[y0:y1, [x0 - 1, x1]], axis=1)[:, None]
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
ddswrite.save(big.resize((N, N), Image.BOX), STUART + '/M3A1 Stuart.dds', 'DXT1')

# --- Churchill: its own marks stay
copy(PLAIN, CHURCHILL, ['mk_iv_churchill.dds', 'churchill_old.dds'])
tex = read(PLAIN + '/churchill.dds')
pos = positions(CHURCHILL + '/churchill.nif')
on = ~np.isnan(pos[..., 0])
new = camo(tex, pos, .446 / .493, np.median((tex @ [.3, .59, .11])[on]))
r, g, b = np.moveaxis(tex, 2, 0)
keep = np.zeros((N, N), bool)
keep[227:, :212] = keep[172:195, :112] = True                               # wheels and track
keep[28:46, :20] = True                                                     # tools on the rear deck
keep |= (r > 1.6 * g) & (r > 90) | (r > 150) & (b < .6 * r)                 # red arrowheads, yellow disc
keep[104:120, 66:74] |= tex[104:120, 66:74].min(2) > 85                     # the white 1
keep[212:222, 55:85] |= tex[212:222, 55:85].min(2) > 115                    # number on the side
new[keep] = tex[keep]
ddswrite.save(Image.fromarray(new.astype('uint8')), CHURCHILL + '/churchill.dds', 'DXT3')

# --- Matilda: its own pattern, each of the three paints moved to the family shade
os.makedirs(MATILDA, exist_ok=True)
shutil.copyfile(r3.ci(BRIGHT, 'matilda.nif'), MATILDA + '/matilda.nif')
tex = read(r3.ci(BRIGHT, 'matilda_tex.dds'))
blank = tex.min(2) > 215                                                    # bare white sheet: fill from its surroundings
while blank.any():
    p = np.pad(np.where(blank[..., None], 0, tex), ((1, 1), (1, 1), (0, 0))); w = np.pad(~blank, 1).astype(float)
    S = sum(p[1 + i:257 + i, 1 + j:257 + j] for i in (-1, 0, 1) for j in (-1, 0, 1))
    W = sum(w[1 + i:257 + i, 1 + j:257 + j] for i in (-1, 0, 1) for j in (-1, 0, 1))
    m = blank & (W > 0); tex[m] = S[m] / W[m][:, None]; blank &= ~m
old = np.array([[232, 200, 60], [128, 78, 70], [78, 104, 40.]])             # its yellow, brown and green
lum, own = tex @ [.3, .59, .11], old @ [.3, .59, .11]
hue = lambda c: c / (c.sum(-1, keepdims=True) + 12)
far = ((hue(tex)[:, :, None] - hue(old)[None, None]) ** 2).sum(3)
w = np.exp(-(far - far.min(2, keepdims=True)) / .0012); w /= w.sum(2, keepdims=True)
new = sum(w[..., k:k + 1] * c * np.clip(lum / own[k], 0, 1.5)[..., None] ** .9 for k, c in enumerate((SAND, BROWN, GREEN)))
grey = np.clip((tex.max(2) - tex.min(2)) / (tex.max(2) + 1) / .22, 0, 1)[..., None]   # tracks, grilles and shadows stay
new = new * grey + tex * (1 - grey)
ddswrite.save(Image.fromarray(np.clip(new, 0, 255).astype('uint8')), MATILDA + '/matilda_tex.dds', 'DXT1')

# --- buttons: same view, light, outline and background for all three; the frame is that of the other tank buttons
frame = np.asarray(Image.open(US + '/m3a1_stuart.dds').convert('RGBA'))
K = 4  # drawn four times larger, then reduced
base = Image.new('RGBA', (64, 64)); d = ImageDraw.Draw(base)
for v in range(64):
    t = min(1, max(0, (v - 5) / 22))
    c = tuple(int(p + (q - p) * t) for p, q in zip((226, 232, 238), (150, 184, 206)))
    if v > 31: c = tuple(int(p + (q - p) * min(1, (v - 31) / 26)) for p, q in zip((158, 132, 48), (126, 96, 26)))
    d.line((0, v, 63, v), fill=c + (255,))
hole = Image.new('L', (64 * K, 64 * K), 0)
ImageDraw.Draw(hole).rounded_rectangle([4.5 * K, 4.5 * K, 58 * K, 58 * K], 6 * K, fill=255)
hole = hole.resize((64, 64), Image.BOX)

def button(model, out, light, size):  # size: width in texels; the rear runs out of the frame
    im = r3.render(r3.load(model), yaw=66, pitch=12, ppu=12)
    w = size * K; h = im.height * w // im.width
    a = np.asarray(im.resize((w, h), Image.LANCZOS)).astype(float)
    a[..., :3] = np.clip(a[..., :3] * light, 0, 255)
    im = Image.fromarray(a.astype('uint8'))
    S = base.resize((64 * K, 64 * K), Image.BICUBIC); at = (59 * K - w, 57 * K - h)
    line = Image.new('L', S.size, 0); line.paste(im.getchannel('A'), at)
    S.paste((22, 22, 20, 255), (0, 0), line.filter(ImageFilter.MaxFilter(5)))
    S.paste(im, at, im)
    S = S.resize((64, 64), Image.LANCZOS).filter(ImageFilter.UnsharpMask(1, 25, 0))
    o = Image.fromarray(frame); o.paste(S, (0, 0), hole); o.putalpha(Image.fromarray(frame[..., 3]))
    ddswrite.save(o, out, 'DXT3')

button(STUART + '/M3A1 Animated.nif', BUTTONS + 'lend_lease_stuart.dds', 1.35, 66)
button(MATILDA + '/matilda.nif', BUTTONS + 'matilda.dds', 1.35, 78)
button(CHURCHILL + '/churchill.nif', BUTTONS + 'churchill_camo.dds', 1.35, 80)
