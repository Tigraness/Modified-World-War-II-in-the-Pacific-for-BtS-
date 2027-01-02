"""Viet Minh promotion button (build 37): the red WW2 button background (from the Kukri button, its knives painted out) with a gold star."""
import sys, math, random
import numpy as np
from PIL import Image, ImageDraw
import os
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'art'))
import ddswrite
src = Image.open(os.path.join(ROOT, 'Assets/Art/Interface/Buttons/Promotions/WW2_Red_kukri.dds')).convert('RGBA')
a = np.asarray(src).copy()
# red texture sample: left strip of the inner panel
strip = a[8:56, 6:11].reshape(-1, 4)
strip = strip[(strip[:, 0] > 110) & (strip[:, 1] < 0.3 * strip[:, 0]) & (strip[:, 2] < 0.3 * strip[:, 0])]
random.seed(7)
for y in range(8, 57):
    for x in range(8, 57):
        r, g, b, al = a[y, x]
        if not (int(r) > 110 and int(g) < 0.3 * int(r) and int(b) < 0.3 * int(r)):
            a[y, x] = strip[random.randrange(len(strip))]
im = Image.fromarray(a)
# gold star, 4x supersampled
S = 4
big = Image.new('RGBA', (64 * S, 64 * S), (0, 0, 0, 0))
d = ImageDraw.Draw(big)
cx, cy, R = 32 * S, 33 * S, 21 * S
def star(R, cx, cy):
    pts = []
    for i in range(10):
        ang = -math.pi / 2 + i * math.pi / 5
        rr = R if i % 2 == 0 else R * 0.382
        pts.append((cx + rr * math.cos(ang), cy + rr * math.sin(ang)))
    return pts
d.polygon(star(R + 2.5 * S, cx, cy + 1.5 * S), fill=(40, 10, 5, 170))      # shadow
d.polygon(star(R + 1.5 * S, cx, cy), fill=(90, 45, 5, 255))                # dark outline
d.polygon(star(R, cx, cy), fill=(236, 178, 40, 255))                        # gold
# bevel: lighter upper-left half of each point
pts = star(R, cx, cy)
for i in range(0, 10, 2):
    tip = pts[i]; inner = pts[(i + 1) % 10]
    d.polygon([tip, inner, (cx, cy)], fill=(252, 214, 96, 255))
big = big.resize((64, 64), Image.LANCZOS)
im.alpha_composite(big)
OUT = os.path.join(ROOT, 'Assets/Art/Interface/Buttons/Promotions/WW2_Red_viet_minh.dds')
ddswrite.save(im, OUT, 'DXT3')
print(OUT)
