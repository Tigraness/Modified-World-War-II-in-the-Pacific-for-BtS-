"""Art for the Early Helicopter bundle (build 32), from the 1939 mod's files.
1. drache.dds: paints the German crosses, swastikas and letters out of the Fa 223 texture (the unit is every nation's).
2. Buttons for the Ka-1 and for the Early Helicopters tech: the models seen from the side on the 1939 mod's sky button.

python heli_art.py <1939 fa_223_drache folder> <1939 Buttons folder>     (run from the repo root; needs numpy, Pillow)
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image
from PIL import ImageDraw, ImageFilter
import ddswrite, nif, r3
src, btn = sys.argv[1], sys.argv[2]
U = 'Assets/Art/Units/'; B = 'Assets/Art/Interface/Buttons/WW2/'

a = np.asarray(Image.open(src + '/drache.dds').convert('RGB')).astype(float).copy()
for x0, y0, x1, y1 in ((114, 84, 234, 118), (26, 144, 146, 176), (39, 44, 80, 82), (179, 179, 220, 217)):
    left, right = a[y0:y1, x0 - 3:x0].mean(1)[:, None], a[y0:y1, x1:x1 + 3].mean(1)[:, None]   # keeps the ribs in the skin
    f = np.linspace(0, 1, x1 - x0)[None, :, None]
    a[y0:y1, x0:x1] = left * (1 - f) + right * f + np.random.RandomState(1).normal(0, 3, (y1 - y0, x1 - x0, 1))
ddswrite.save(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)), U + 'Generic/EarlyHelicopter/drache.dds', 'DXT1')

def parts(folder, name):
    out = []
    for q in nif.shapes(nif.parse(folder + name)[0]):
        if q['hidden'] or 'DIE' in q['chain']: continue
        t = [t for t in q['tex'] if t[0] == 'decal0'] or [t for t in q['tex'] if t[0] == 'base']
        im = np.asarray(Image.open(r3.ci(folder, os.path.basename(t[0][1]))).convert('RGBA')).astype(np.float32) / 255
        if t[0][0] == 'decal0':                                      # see-through parts show the nation's colour
            k = im[..., 3:]; im = np.concatenate([im[..., :3] * k + np.array([.30, .34, .22]) * (1 - k), np.ones_like(k)], 2)
        out.append(dict(w=q['w'], tris=q['tris'][(q['tris'] < len(q['w'])).all(1)], uv=q['uv'], img=im))
    return out

sky = Image.open(btn + '/units/sikorsky_h5.dds').convert('RGBA').resize((256, 256), Image.LANCZOS)
frame = sky.copy(); s = np.asarray(sky).astype(float)
col = np.median(s[22:60, 30:110, :3].reshape(-1, 3), 0)              # a clean sky, lighter towards the ground
inner = Image.new('L', (256, 256), 0)
ImageDraw.Draw(inner).rounded_rectangle([19, 17, 236, 234], 24, fill=255)
g = np.clip(col + np.linspace(-14, 34, 256)[:, None, None], 0, 255) * np.ones((256, 256, 3))
cloud = np.asarray(Image.fromarray((np.random.RandomState(5).rand(10, 10) * 255).astype(np.uint8)).resize((256, 256), Image.BICUBIC).filter(ImageFilter.GaussianBlur(6))) / 255.
g = np.clip(g + (cloud[..., None] - .5) * 40, 0, 255)
frame.paste(Image.fromarray(g.astype(np.uint8)), (0, 0), inner)
def button(p, yaw, pitch, out, width=250):
    m = r3.render(p, yaw=yaw, pitch=pitch, ppu=6); m = m.crop(m.getbbox()); m = m.resize((width, max(1, m.height * width // m.width)), Image.LANCZOS)
    im = frame.copy(); lay = Image.new('RGBA', im.size); lay.alpha_composite(m, (max(0, (256 - width) // 2), max(0, 128 - m.height // 2)))
    lay.putalpha(Image.fromarray(np.minimum(np.asarray(lay)[..., 3], np.asarray(inner))))
    im.alpha_composite(lay); im = im.resize((64, 64), Image.LANCZOS); im.save('/tmp/' + os.path.basename(out)[:-4] + '.png'); ddswrite.save(im, out, 'DXT3')
os.makedirs(B, exist_ok=True)
button(parts(U + 'Japan/Ka1/', 'ka1.nif'), 60, 8, B + 'Ka1.dds', 214)
button(parts(U + 'America/SikorskyR5/', 'sikorsky_h_5_generic.nif'), 125, 12, B + 'EarlyHelicopters.dds', 214)
