"""64 x 64 button of a ground unit in the look of the mod's 1939 vehicle buttons: pale sky, blue hills, dry grass, blue steel frame.
python unit_button.py model.nif <a 1939 button for the frame, e.g. Truck/opel_blitz.dds> out.dds yaw pitch width [centre height]"""
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ddswrite, r3
nifp, frame, out, yaw, pitch, width = sys.argv[1:7]; cy = float(sys.argv[7]) if len(sys.argv) > 7 else 140; Z = 256
old = Image.open(frame).convert('RGBA'); fr = old.resize((Z, Z), Image.BICUBIC); rng = np.random.RandomState(3)
def cloud(n, b): return np.asarray(Image.fromarray((rng.rand(n, n) * 255).astype(np.uint8)).resize((Z, Z), Image.BICUBIC).filter(ImageFilter.GaussianBlur(b))) / 255. - .5
y = np.arange(Z)[:, None] / Z; x = np.arange(Z) / Z; sky = np.array((236, 240, 243.)) * (1 - y[..., None]) + np.array((196, 218, 230.)) * y[..., None] + cloud(7, 6)[..., None] * 26
hill = .30 - .10 * np.sin(x * 3.1 + .2) - .025 * np.sin(x * 11) - .012 * np.sin(x * 29); im = np.where((y > hill)[..., None], np.array((138, 176, 196.)) + cloud(22, 2)[..., None] * 34, sky)
g = np.array((168, 140, 62.)) + cloud(60, .8)[..., None] * 70 + cloud(9, 5)[..., None] * 40; g = g * (1.05 - .35 * y[..., None]); im = np.where((y > .50 + .012 * np.sin(x * 9))[..., None], g, im)
inner = Image.new('L', (Z, Z), 0); ImageDraw.Draw(inner).rounded_rectangle([15, 14, 238, 238], 26, fill=255); fr.paste(Image.fromarray(im.clip(0, 255).astype(np.uint8)), (0, 0), inner)
m = r3.render(r3.load(nifp), yaw=float(yaw), pitch=float(pitch), ppu=7, light=(-.35, -.6, .7)); m = m.crop(m.getbbox()); w = int(width); m = m.resize((w, m.height * w // m.width), Image.LANCZOS); m = Image.fromarray(np.dstack([(np.asarray(m)[..., :3] * 1.25 + 6).clip(0, 255), np.asarray(m)[..., 3]]).astype(np.uint8))
lay = Image.new('RGBA', (Z, Z)); sh = Image.new('L', (Z, Z), 0); b = cy + m.height / 2; ImageDraw.Draw(sh).ellipse([128 - w * .46, b - w * .17, 128 + w * .46, b + w * .03], fill=130); sh = sh.filter(ImageFilter.GaussianBlur(7))
lay.paste((30, 26, 14, 255), (0, 0, Z, Z), sh); q = Image.new('RGBA', (Z, Z)); q.paste(m, ((Z - w) // 2, int(cy - m.height / 2))); lay.alpha_composite(q)
lay.putalpha(Image.fromarray(np.minimum(np.asarray(lay)[..., 3], np.asarray(inner)))); fr.alpha_composite(lay)
r = fr.convert('RGB').resize((64, 64), Image.LANCZOS); a = np.dstack([np.asarray(r), np.asarray(old)[..., 3]]); ddswrite.save(Image.fromarray(a.astype(np.uint8)), out, 'DXT3')
