import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import r3
from PIL import Image
nifp, tex, out = sys.argv[1], sys.argv[2], sys.argv[3]
views = [(0, 0), (90, 0), (35, 30), (215, 30), (-35, 25), (0, 89)]
rows = []
for texover in (None, {'m4a3.dds': tex}):
    parts = r3.load(nifp, texover)
    ims = [r3.render(parts, yaw=y, pitch=p, ppu=2) for y, p in views]
    rows.append(ims)
W = sum(max(r[i].width for r in rows) for i in range(len(views))) + 10 * len(views)
H = sum(max(im.height for im in r) for r in rows) + 20
sheet = Image.new('RGBA', (W, H), (58, 88, 133, 255)); y = 0
for r in rows:
    x = 0
    for i, im in enumerate(r):
        sheet.alpha_composite(im, (x, y)); x += max(rr[i].width for rr in rows) + 10
    y += max(im.height for im in r) + 20
sheet.save(out); print(sheet.size)
