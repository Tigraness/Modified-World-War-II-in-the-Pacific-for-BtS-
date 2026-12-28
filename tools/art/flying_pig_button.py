"""Button for the Flying Pig (build 35): the model from flying_pig.py seen from the side, in the sky frame of the Ka-1 button.

python flying_pig_button.py <folder with flying_pig.nif and flying_pig.dds> <out .dds>     (run from the repo root; numpy, Pillow)
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
import ddswrite, nif, r3
folder, out = sys.argv[1], sys.argv[2]

parts = []
for q in nif.shapes(nif.parse(folder + '/flying_pig.nif')[0]):
    if q['hidden'] or 'DIE' in q['chain'] or q['tris'] is None: continue
    t = [t for t in q['tex'] if t[0] == 'decal0'] or [t for t in q['tex'] if t[0] == 'base']
    im = np.asarray(Image.open(r3.ci(folder, os.path.basename(t[0][1]))).convert('RGBA')).astype(np.float32) / 255
    if t[0][0] == 'decal0':                                          # the scarf shows a nation's colour: a neutral red here
        k = im[..., 3:]; im = np.concatenate([im[..., :3] * k + np.array([.72, .14, .14]) * (1 - k), np.ones_like(k)], 2)
    parts.append(dict(w=q['w'], tris=q['tris'][(q['tris'] < len(q['w'])).all(1)], uv=q['uv'], img=im))

old = Image.open('Assets/Art/Interface/Buttons/WW2/Ka1.dds').convert('RGBA')
frame = old.resize((256, 256), Image.BICUBIC); s = np.asarray(old).astype(float)
col = np.median(s[5:15, 8:28, :3].reshape(-1, 3), 0)                 # the Ka-1 button's clean sky
inner = Image.new('L', (256, 256), 0)
ImageDraw.Draw(inner).rounded_rectangle([19, 17, 236, 234], 24, fill=255)
g = np.clip(col + np.linspace(-14, 30, 256)[:, None, None], 0, 255) * np.ones((256, 256, 3))
cloud = np.asarray(Image.fromarray((np.random.RandomState(5).rand(10, 10) * 255).astype(np.uint8)).resize((256, 256), Image.BICUBIC).filter(ImageFilter.GaussianBlur(6))) / 255.
g = np.clip(g + (cloud[..., None] - .5) * 40, 0, 255)
frame.paste(Image.fromarray(g.astype(np.uint8)), (0, 0), inner)

m = r3.render(parts, yaw=55, pitch=14, ppu=8); m = m.crop(m.getbbox())
width = 220; m = m.resize((width, m.height * width // m.width), Image.LANCZOS)
lay = Image.new('RGBA', frame.size); lay.alpha_composite(m, ((256 - width) // 2, 132 - m.height // 2))
lay.putalpha(Image.fromarray(np.minimum(np.asarray(lay)[..., 3], np.asarray(inner))))
frame.alpha_composite(lay)
im = frame.resize((64, 64), Image.LANCZOS); im.save('/tmp/' + os.path.basename(out)[:-4] + '.png'); ddswrite.save(im, out, 'DXT3')
