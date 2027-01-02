"""Insurgents promotion button (build 37): the red WW2 button background (as the Viet Minh button) with two crossed rifles."""
import sys, math, random
import numpy as np
from PIL import Image, ImageDraw
import os
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'art'))
import ddswrite
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'Assets/Art/Interface/Buttons/Promotions/WW2_Red_insurgent.dds')
src = Image.open(os.path.join(ROOT, 'Assets/Art/Interface/Buttons/Promotions/WW2_Red_kukri.dds')).convert('RGBA')
a = np.asarray(src).copy()
strip = a[8:56, 6:11].reshape(-1, 4)
strip = strip[(strip[:, 0] > 110) & (strip[:, 1] < 0.3 * strip[:, 0]) & (strip[:, 2] < 0.3 * strip[:, 0])]
random.seed(11)
for y in range(8, 57):
    for x in range(8, 57):
        r, g, b, al = a[y, x]
        if not (int(r) > 110 and int(g) < 0.3 * int(r) and int(b) < 0.3 * int(r)):
            a[y, x] = strip[random.randrange(len(strip))]
im = Image.fromarray(a)
S = 4
big = Image.new('RGBA', (64 * S, 64 * S), (0, 0, 0, 0))
d = ImageDraw.Draw(big)

def rifle(flip):
    # a rifle along the diagonal from lower-left (butt) to upper-right (muzzle); flip mirrors it left-right
    def P(u, v):
        # u along the rifle 0..1, v across (pixels, +down-left side)
        x0, y0, x1, y1 = 14, 52, 52, 12
        if flip:
            x0, x1 = 64 - x0, 64 - x1
        L = math.hypot(x1 - x0, y1 - y0)
        ux, uy = (x1 - x0) / L, (y1 - y0) / L
        nx, ny = -uy, ux
        v = v * 1.5
        return ((x0 + ux * u * L + nx * v) * S, (y0 + uy * u * L + ny * v) * S)
    parts = []
    # stock (wood): wide at the butt
    parts.append(([P(0.00, -3.4), P(0.30, -1.8), P(0.30, 1.8), P(0.00, 3.6)], (150, 92, 40, 255)))
    # fore-end wood
    parts.append(([P(0.30, -1.6), P(0.70, -1.2), P(0.70, 1.2), P(0.30, 1.6)], (172, 110, 50, 255)))
    # barrel (steel)
    parts.append(([P(0.66, -0.8), P(1.00, -0.6), P(1.00, 0.6), P(0.66, 0.8)], (150, 150, 160, 255)))
    # bolt handle
    parts.append(([P(0.34, 1.4), P(0.37, 1.4), P(0.37, 4.2), P(0.34, 4.2)], (150, 150, 160, 255)))
    return parts

for flip in (False, True):
    for (poly, col) in rifle(flip):
        sh = [(x + 1.5 * S, y + 1.5 * S) for (x, y) in poly]
        d.polygon(sh, fill=(40, 10, 5, 150))
    for (poly, col) in rifle(flip):
        d.polygon(poly, fill=col, outline=(25, 15, 8, 255))
# a small gold band where they cross
d.ellipse([29 * S, 29 * S, 35 * S, 35 * S], fill=(236, 178, 40, 255), outline=(90, 45, 5, 255))
big = big.resize((64, 64), Image.LANCZOS)
im.alpha_composite(big)
base = os.path.splitext(OUT)[0]
im.resize((256, 256), Image.NEAREST).save(base + '_preview.png')
ddswrite.save(im, OUT, 'DXT3')
print(Image.open(OUT).size)
