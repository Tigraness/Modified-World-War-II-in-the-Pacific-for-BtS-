"""School button (build 35): the School model (the 1939 mod's brick town hall) seen from the clock-tower corner on a sky,
in the mod's rounded button frame. Tigran, 28 Dec 2026: the open book is the History of WWII button, so the School
gets its own. Writes Assets/Art/Interface/Buttons/Buildings/School.dds (64 px, DXT1) and a preview PNG."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'art'))
import numpy as np
from PIL import Image
import r3, ddswrite

def frame(img64):
    "Rounded dark frame like the mod's other buttons (same as naval_air_station/button.py), transparent corners."
    a = np.asarray(img64.convert('RGBA')).copy(); H, W = a.shape[:2]
    yy, xx = np.mgrid[0:H, 0:W] + .5; r = 9.0
    cx = np.clip(xx, r, W - r); cy = np.clip(yy, r, H - r); d = np.hypot(xx - cx, yy - cy)
    a[..., 3] = (np.clip(r - d + .5, 0, 1) * 255).astype(np.uint8)
    edge = (d > r - 3.2) & (d <= r + .5)
    a[edge, :3] = (a[edge, :3] * .08 + np.array([44, 44, 54]) * .92).astype(np.uint8)
    hl = (d > r - 4.2) & (d <= r - 3.2); a[hl, :3] = (a[hl, :3] * .5 + np.array([150, 150, 160]) * .5).astype(np.uint8)
    return Image.fromarray(a, 'RGBA')

parts = [p for p in r3.load(REPO + '/Assets/Art/Structures/Buildings/School/school.nif') if p['img'] is not None and 'shadow' not in p['name'].lower()]
im = r3.render(parts, yaw=int(sys.argv[1]) if len(sys.argv) > 1 else 35, pitch=int(sys.argv[2]) if len(sys.argv) > 2 else -25, ppu=8)
im = im.crop(im.getbbox())
S = 256; bg = np.zeros((S, S, 3)); t = np.linspace(0, 1, S)[:, None]
bg[:] = (np.array([118, 160, 205]) * (1 - t) + np.array([196, 214, 228]) * t)[:, None, :][:, 0][:, None, :]
bg[int(S * .78):] = (92, 120, 70)
canvas = Image.fromarray(bg.astype(np.uint8)).convert('RGBA')
im.thumbnail((int(S * .92), int(S * .86)), Image.LANCZOS)
canvas.alpha_composite(im, ((S - im.width) // 2, int(S * .90) - im.height))
btn = frame(canvas.resize((64, 64), Image.LANCZOS))
flat = Image.new('RGBA', btn.size, (0, 0, 0, 0)); flat.alpha_composite(btn)
ddswrite.save(flat, REPO + '/Assets/Art/Interface/Buttons/Buildings/School.dds', 'DXT1')
out = sys.argv[3] if len(sys.argv) > 3 else 'school_button.png'
prev = Image.new('RGBA', (300, 230), (24, 26, 30, 255)); prev.alpha_composite(btn.resize((192, 192), Image.NEAREST), (10, 20)); prev.alpha_composite(btn, (220, 84))
prev.save(out)
