"""Turns the Helicopter Units category icon blue, like the other unit categories (build 32).
The 1939 mod's button is red. The blue cloth comes from this mod's own promotion buttons: for each pixel, the middle
value of those buttons that show cloth there. The gold helicopter, its shadow and the frame stay as they are.

python tools/art/heli_units_icon.py <red HelicopterUnits.dds>     (run from the repo root; needs numpy, Pillow)
"""
import os, sys, warnings
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image
import ddswrite

BUTTONS = 'Assets/Art/Interface/Buttons/'
BLUE = ('air_range1', 'air_range2', 'artillery_assault', 'blitz2', 'city_attack_1', 'city_attack_2', 'cluster_bombs',
        'garrison', 'kamikaze', 'Surprise')


def load(path):
    return np.asarray(Image.open(path).convert('RGBA')).astype(float)


icon = load(sys.argv[1])
cloth = np.stack([load(BUTTONS + 'Promotions/%s.dds' % name)[..., :3] for name in BLUE])
is_cloth = (cloth[..., 2] > cloth[..., 0] + 40) & (cloth[..., 2] > 100)
cloth[~is_cloth] = np.nan
fallback = np.nanmedian(cloth.reshape(-1, 3), axis=0)
with warnings.catch_warnings():
    warnings.simplefilter('ignore')                      # pixels where no button shows cloth: filled below
    cloth = np.nanmedian(cloth, axis=0)
cloth = np.where(np.isnan(cloth), fallback, cloth)

r, g, b = icon[..., 0], icon[..., 1], icon[..., 2]
red = (r > g + 25) & (r > b + 25)                        # cloth and gold; the grey frame is left alone
gold = np.clip((g / np.maximum(r, 1) - 0.25) / 0.35, 0, 1)
plain = np.median(r[red & (gold == 0)])
shade = np.clip(r / plain, 0, 1.15)[..., None]           # keeps the helicopter's shadow on the cloth
blue = np.clip(cloth * shade, 0, 255)
mixed = icon[..., :3] * gold[..., None] + blue * (1 - gold[..., None])
icon[..., :3] = np.where(red[..., None], mixed, icon[..., :3])
ddswrite.save(Image.fromarray(np.uint8(icon.round())), BUTTONS + 'WW2/HelicopterUnits.dds', 'DXT3')
