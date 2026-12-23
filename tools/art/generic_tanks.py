"""Puts tanks and the 40 mm Bofors of the 1939 mod into this mod: the generic Light, Medium and Heavy Tank, the Flak gun,
and the Chi-Nu, Ha-Go, T-34-85 and Pershing. The German crosses on the generic tanks are painted out, because those belong
to China, Siam, the Netherlands and India. The Pershing gets white stars instead of a team colour disc.
usage: python tools/art/generic_tanks.py "<1939 mod>/Assets/Art/units" """
import os, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image, ImageDraw
import ddswrite

SRC = sys.argv[1]
DST = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'Assets', 'Art', 'Units')
# our folder, his folder, first letters of the files that his model uses
SETS = [('Generic/LightTankM3', 'american/m3a1_stuart', ('m3',)),
        ('Generic/MediumTankIV', 'german/pzkpfw_iv', ('pzkpfw',)),
        ('Generic/HeavyTankVI', 'german/pzkpfw_vi_tiger', ('pzkpfw',)),
        ('Generic/Bofors', 'swedish/bofors_40_mm_l_60', ('lightaa', 'brown_01')),
        ('Japan/ChiNu1939', 'japanese/chi_nu', ('chi',)),
        ('Japan/HaGo1939', 'japanese/ha_go', ('ha',)),
        ('Russia/T34_85_1939', 'soviet/t_34_85', ('t34',)),
        ('America/M26_1939', 'american/m26_pershing', ('m26',))]
# texture: (x0, y0, x1, y1 of the cross, dx, dy to the clean paint that covers it)
CROSSES = {'Generic/MediumTankIV/pzkpfw iv.dds': [(67, 150, 81, 164, -15, 0), (183, 172, 197, 185, 0, 0), (69, 87, 79, 97, -11, 0)],
           'Generic/HeavyTankVI/pzkpfw vi.dds': [(76, 3, 89, 15, 15, 0)]}

# white stars on the Pershing: centre, radius, direction of the first point in degrees
STARS = [(231, 74.5, 11, 0), (182, 59, 11, 0)]

for ours, his, keep in SETS:
    os.makedirs(os.path.join(DST, ours), exist_ok=True)
    for f in os.listdir(os.path.join(SRC, his)):
        if f.lower().startswith(keep):
            shutil.copyfile(os.path.join(SRC, his, f), os.path.join(DST, ours, f))
for rel, boxes in CROSSES.items():
    p = os.path.join(DST, *rel.split('/'))
    a = np.asarray(Image.open(p).convert('RGBA')).copy()
    src = a.copy()
    for x0, y0, x1, y1, dx, dy in boxes:
        if dx or dy:
            a[y0:y1, x0:x1] = src[y0 + dy:y1 + dy, x0 + dx:x1 + dx]
        else:  # small cross on a crowded plate: each row runs smoothly from its left to its right edge
            t = np.linspace(0, 1, x1 - x0)[:, None]
            for y in range(y0, y1):
                a[y, x0:x1] = src[y, x0 - 1] * (1 - t) + src[y, x1] * t
    ddswrite.save(Image.fromarray(a), p, 'DXT1')

# Pershing: transparent texels show the player's colour. Close them, then paint the stars.
p = os.path.join(DST, 'America', 'M26_1939', 'm26.dds')
im = Image.open(p).convert('RGBA')
a = np.asarray(im).copy()
for x0, y0, x1, y1, dx in ((216, 60, 246, 89, 0), (205, 238, 216, 256, -14)):  # turret disc, ring on the gun
    a[y0:y1, x0:x1] = a[89:89 + y1 - y0, x0:x1] if dx == 0 else a[y0:y1, x0 + dx:x1 + dx]
a[..., 3] = 255
im = Image.fromarray(a)
big = im.resize((2048, 2048), Image.NEAREST)
star = Image.new('L', big.size, 0)
for cx, cy, r, turn in STARS:
    pts = [(8 * (cx + q * np.cos(t)), 8 * (cy + q * np.sin(t))) for k in range(10)
           for q, t in [(r if k % 2 == 0 else r * .382, np.radians(turn + 36 * k))]]
    ImageDraw.Draw(star).polygon(pts, fill=225)
star = star.resize(im.size, Image.BOX)
im.paste((205, 205, 198, 255), (0, 0), star)
ddswrite.save(im, p, 'DXT3')
