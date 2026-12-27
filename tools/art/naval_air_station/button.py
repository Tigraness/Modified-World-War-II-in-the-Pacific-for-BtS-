import os as _os
REPO = _os.path.abspath(_os.path.join(_os.path.dirname(_os.path.abspath(__file__)), '..', '..', '..'))
import numpy as np
from PIL import Image, ImageDraw
import nas_render as R, previews as PV, sheet as SH

def sky_sea(size):
    W, H = size; a = np.zeros((H, W, 3))
    t = np.linspace(0, 1, H)[:, None]
    a[:] = (np.array([46, 104, 128]) * (1 - t) + np.array([28, 70, 92]) * t)[:, None, :][:, 0][:, None, :] if False else 0
    sea = R.water(size, 11, base=(36, 96, 118)); return sea

def frame(img64):
    "Rounded dark frame like the mod's other unit buttons, with transparent corners."
    a = np.asarray(img64.convert('RGBA')).copy(); H, W = a.shape[:2]
    yy, xx = np.mgrid[0:H, 0:W] + .5; r = 9.0
    cx = np.clip(xx, r, W - r); cy = np.clip(yy, r, H - r); d = np.hypot(xx - cx, yy - cy)
    a[..., 3] = (np.clip(r - d + .5, 0, 1) * 255).astype(np.uint8)
    edge = (d > r - 3.2) & (d <= r + .5)
    a[edge, :3] = (a[edge, :3] * .08 + np.array([44, 44, 54]) * .92).astype(np.uint8)
    hl = (d > r - 4.2) & (d <= r - 3.2); a[hl, :3] = (a[hl, :3] * .5 + np.array([150, 150, 160]) * .5).astype(np.uint8)
    return Image.fromarray(a, 'RGBA')

def make(variant):
    parts, _ = PV.island_parts(variant)
    big = R.render(parts, yaw=-24, elev=34, ppu=2.7, size=(256, 256), bg=sky_sea((256, 256)), center=(-14, 6, 0), ss=2)
    return frame(big.resize((64, 64), Image.LANCZOS)), big

if __name__ == '__main__':
    old = Image.open(REPO + '/Assets/Art/Interface/Buttons/Units/improved_carrier.dds').convert('RGBA')
    bA, bigA = make('A'); bB, bigB = make('B'); bA.save('button_A.png'); bB.save('button_B.png')
    sheet = Image.new('RGB', (760, 330), (24, 26, 30))
    for i, (im, t) in enumerate([(old, 'Now'), (bA, 'New, runway A'), (bB, 'New, runway B')]):
        x = 20 + i * 250; big = im.resize((192, 192), Image.NEAREST)
        sheet.paste(big, (x, 60), big); sheet.paste(im, (x + 64, 262), im); SH.label(sheet, t, (x, 16), 20)
    sheet.save('sheet_5_button.png')
