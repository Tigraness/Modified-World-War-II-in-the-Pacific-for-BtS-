"""Gives the Char B1 bis and Char 2C the round French flag of the Panhard 178B, in the very shape it has there, in place of
the rectangular flag on their noses, and paints out the white square on the Char 2C's rear deck.
Reads the 1939 mod's 256 x 256 textures and doubles them, so that the small flag stays sharp.
usage: python tools/art/french_roundels.py "<1939 mod>/Assets/Art/units" """
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image
import ddswrite

SRC = os.path.join(sys.argv[1], 'french')
DST = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'Assets', 'Art', 'Units', 'France')
X0, X1, Y0, Y1, MID = 40, 57, 176, 189, 49              # the old flag with its blurred edge, in 256 x 256 texels
CX, CY, R = 49.0, 182.3, 7.4                            # flag centre in texels, radius in model units
SX, SY = 1.05, 1.43                                     # model units per texel on the nose plate
RED, WHITE, BLUE = (188, 35, 33), (232, 226, 214), (32, 60, 135)
# The Panhard's flag is a round disc, but its white and blue are whole texels of panhard178.dds, which lie askew on the
# turret. These are those texels, and how the disc's left flag, seen face on, maps to them (radius 4.06 model units).
TEXELS = ['...ww...',
          '.wwwwww.',
          'wwwwwwww',
          'wwwwwwww',
          'wwbbbbww',
          'wwbbbbww',
          'wwwbbwww',
          'wwwwwwww',
          '..wwwww.']
TX, TY = 192, 108                                       # texture position of the first texel above
AX, AY, AR = (1.143, -.765, 196.11), (.763, 1.14, 112.78), 4.06

for folder, his, fmt in (('CharB1', 'char_b1', 'DXT1'), ('Char2C', 'char_2c', 'DXT3')):
    im = Image.open(os.path.join(SRC, his, 'charbis.dds')).convert('RGBA'); assert im.size == (256, 256)
    a = np.asarray(im).copy(); src = a.copy()
    for x in range(X0, X1):                             # bare paint: each half continues the plate beside it
        a[Y0:Y1, x] = src[Y0:Y1, 39] if x < MID else src[Y0:Y1, 57 + (X1 - 1 - x) % 3]
    if folder == 'Char2C':                              # white square: the paint on its left runs over into that on its right
        for x in range(50, 68):
            t = np.clip((x - 55) / 7, 0, 1)
            a[22:41, x] = src[22:41, x - 11 if x < 60 else x - 20] * (1 - t) + src[22:41, x + 11 if x > 56 else x + 18] * t
    big = np.asarray(Image.fromarray(a).resize((512, 512), Image.BICUBIC)).astype(float)
    n = 8; g = (np.arange(512 * n) + .5) / (2 * n)      # 8 x 8 samples per texel
    right = (g[None, :] - CX) * SX * AR / R; up = -(g[:, None] - CY) * SY * AR / R
    tx = np.floor(AX[0] * right + AX[1] * up + AX[2] - TX).astype(int)
    ty = np.floor(AY[0] * right + AY[1] * up + AY[2] - TY).astype(int)
    disc = np.hypot(right, up) <= AR
    # Tigran, 26 Dec 2026: "make thosat blue circle a circle". The rings keep the Panhard flag's shares of red, white and
    # blue (37.5 / 52.2 / 10.2 per cent of the disc), now as true circles round the centre: blue out to 0.32 of the radius,
    # white to 0.79, red to the edge
    rr = np.hypot(right, up) / AR
    kind = np.where(~disc, ' ', np.where(rr <= .32, 'b', np.where(rr <= .79, 'w', '.')))
    out = big[..., :3] * (1 - disc.reshape(512, n, 512, n).mean((1, 3)))[..., None]
    for k, c in (('.', RED), ('w', WHITE), ('b', BLUE)):
        out += (kind == k).reshape(512, n, 512, n).mean((1, 3))[..., None] * np.array(c)
    big[..., :3] = out
    ddswrite.save(Image.fromarray(big.round().clip(0, 255).astype(np.uint8)), os.path.join(DST, folder, 'charbis.dds'), fmt)
    print(folder, 'done')
