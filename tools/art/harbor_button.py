"""Button for the Harbor (build 36): its own model (LargeShipyard.nif) on the water, in the frame of the Shipyard button.

python tools/art/harbor_button.py [preview.png]     (run from the repo root; numpy, Pillow)
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter
import ddswrite, r3
B = 'Assets/Art/Interface/Buttons/Buildings/'
N = 512
YAW, PITCH, WIDTH, MID = 45, 45, 440, 260     # seen from the crane side, the ship in the dock clear of the cranes
old = Image.open(B + 'shipyard.dds').convert('RGBA')
inner = Image.new('L', (N, N), 0)
ImageDraw.Draw(inner).rounded_rectangle([33, 33, 472, 470], 52, fill=255)

# painted evening sky over a green-blue sea
rs = np.random.RandomState(7)
def noise(w, h, blur):
    n = Image.fromarray((rs.rand(h, w) * 255).astype(np.uint8)).resize((N, N), Image.BICUBIC).filter(ImageFilter.GaussianBlur(blur))
    return np.asarray(n).astype(float)[..., None] / 255 - .5
y = np.arange(N)[:, None, None] / float(N); hz = .30
sky = np.array([92, 128, 172]) + (np.array([246, 214, 160]) - np.array([92, 128, 172])) * np.clip(y / hz, 0, 1)
sea = np.array([70, 128, 142]) + (np.array([18, 58, 88]) - np.array([70, 128, 142])) * np.clip((y - hz) / (1 - hz), 0, 1)
g = np.where(y < hz, sky + noise(6, 14, 8) * 70, sea + noise(12, 60, 2) * 60) * np.ones((N, N, 3))
bg = Image.fromarray(np.clip(g, 0, 255).astype(np.uint8)).convert('RGBA')

m = r3.render(r3.load('Assets/Art/Structures/Buildings/Large_Shipyard/LargeShipyard.nif'), yaw=YAW, pitch=PITCH, ppu=7)
m = m.crop(m.getbbox()); w = WIDTH; m = m.resize((w, m.height * w // m.width), Image.LANCZOS)
a = m.getchannel('A'); m = ImageEnhance.Contrast(ImageEnhance.Brightness(m.convert('RGB')).enhance(1.25)).enhance(1.15); m.putalpha(a)
x, top = 252 - WIDTH // 2, MID - m.height // 2
shade = Image.new('RGBA', m.size, (6, 24, 40, 0)); shade.putalpha(a.point(lambda v: v * 150 // 255))
lay = Image.new('RGBA', (N, N)); lay.alpha_composite(shade, (x, top + 20)); bg.alpha_composite(lay.filter(ImageFilter.GaussianBlur(9)))
bg.alpha_composite(m, (x, top))
pic = bg.convert('RGB').resize((64, 64), Image.LANCZOS).filter(ImageFilter.UnsharpMask(1, 60, 0))
im = old.copy(); im.paste(pic, (0, 0), inner.resize((64, 64), Image.LANCZOS))   # the frame's own pixels stay untouched
ddswrite.save(im, B + 'WW2_Harbor.dds', 'DXT3')
if len(sys.argv) > 1: im.save(sys.argv[1])
