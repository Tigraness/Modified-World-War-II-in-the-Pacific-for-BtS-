"""Puts the 1939 mod's Light Tank I (M3A1 Stuart), Medium Tank I (Panzer IV with skirts), Heavy Tank (Tiger) and 40 mm
Bofors into this mod as the generic Light, Medium and Heavy Tank and the Flak gun. The German crosses on the two German
tanks are painted out, because the generic tanks belong to China, Siam, the Netherlands and India.
usage: python tools/art/generic_tanks.py "<1939 mod>/Assets/Art/units" """
import os, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image
import ddswrite

SRC = sys.argv[1]
DST = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'Assets', 'Art', 'Units', 'Generic')
# our folder, his folder, first letters of the files that his model uses
SETS = [('LightTankM3', 'american/m3a1_stuart', ('m3',)),
        ('MediumTankIV', 'german/pzkpfw_iv', ('pzkpfw',)),
        ('HeavyTankVI', 'german/pzkpfw_vi_tiger', ('pzkpfw',)),
        ('Bofors', 'swedish/bofors_40_mm_l_60', ('lightaa', 'brown_01'))]
# texture: (x0, y0, x1, y1 of the cross, dx, dy to the clean paint that covers it)
CROSSES = {'MediumTankIV/pzkpfw iv.dds': [(67, 150, 81, 164, -15, 0), (183, 172, 197, 185, 0, 0), (69, 87, 79, 97, -11, 0)],
           'HeavyTankVI/pzkpfw vi.dds': [(76, 3, 89, 15, 15, 0)]}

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
