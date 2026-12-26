"""Paints the round French flag of the Panhard 178B over the rectangular one on the noses of the Char B1 bis and Char 2C.
Works on the 1939 mod's 256 x 256 textures and doubles them, so that the small circle stays sharp.
usage: python tools/art/french_roundels.py     (does nothing to a texture that is already doubled)"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image
import ddswrite

DST = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'Assets', 'Art', 'Units', 'France')
X0, X1, Y0, Y1, MID = 40, 57, 176, 189, 49              # the old flag with its blurred edge, in 256 x 256 texels
CX, CY, R = 49.0, 182.3, 7.4                            # roundel centre in texels, radius in model units
SX, SY = 1.05, 1.43                                     # model units per texel on the nose plate
RINGS = [(1.0, (165, 36, 36)), (.76, (212, 210, 198)), (.38, (38, 62, 130))]   # the Panhard's red, white and blue

for folder, fmt in (('CharB1', 'DXT1'), ('Char2C', 'DXT3')):
    p = os.path.join(DST, folder, 'charbis.dds'); im = Image.open(p).convert('RGBA')
    if im.size != (256, 256): print(folder, 'already done'); continue
    a = np.asarray(im).copy(); src = a.copy()
    for x in range(X0, X1):                             # bare paint: each half continues the plate beside it
        a[Y0:Y1, x] = src[Y0:Y1, 39] if x < MID else src[Y0:Y1, 57 + (X1 - 1 - x) % 3]
    big = np.asarray(Image.fromarray(a).resize((512, 512), Image.BICUBIC)).astype(float)
    n = 8; g = (np.arange(512 * n) + .5) / (2 * n)      # 8 x 8 samples per texel for smooth edges
    d = np.hypot((g[None, :] - CX) * SX, (g[:, None] - CY) * SY) / R
    for r, c in RINGS:
        cover = (d <= r).reshape(512, n, 512, n).mean((1, 3))[..., None]
        big[..., :3] = big[..., :3] * (1 - cover) + np.array(c) * cover
    ddswrite.save(Image.fromarray(big.round().clip(0, 255).astype(np.uint8)), p, fmt); print(folder, 'done')
