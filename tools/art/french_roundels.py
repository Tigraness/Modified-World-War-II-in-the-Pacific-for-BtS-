"""Gives the Char B1 bis and Char 2C the round French flag of the Panhard 178B, in the very shape it has there, in place of
the rectangular flag: on both sides of their turrets, none on the nose. Also paints out the white square on the Char 2C's rear deck.
Reads the 1939 mod's 256 x 256 textures and doubles them, so that the small flag stays sharp.
usage: python tools/art/french_roundels.py "<1939 mod>/Assets/Art/units" """
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image
import ddswrite

SRC = os.path.join(sys.argv[1], 'french')
DST = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'Assets', 'Art', 'Units', 'France')
X0, X1, Y0, Y1 = 40, 57, 176, 189              # the old flag with its blurred edge, in 256 x 256 texels
# Where the flags go: a plate's corners in model units, the same corners in texels, flag centre in texels, radius in model
# units. The turret plate is the slanted one in front, as on the Panhard; both sides share its texels, mirrored.
PLATES = [([(-19.5, -34.7, 56.0), (-9.6, -54.4, 56.0), (-6.3, -49.9, 71.2), (-13.2, -33.1, 76.1)],
           [(180.0, 46.8), (214.4, 46.8), (206.6, 20.2), (177.1, 11.7)], (194.0, 31.5), 6.2)]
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

def flag(img, corners, texels, centre, radius):
    "Paints the flag on one plate, upright and round as seen straight on."
    P, T = np.array(corners), np.array(texels)
    nor = np.cross(P[1] - P[0], P[2] - P[0]); nor /= np.linalg.norm(nor)
    if nor[1] > 0: nor = -nor                           # outward: the plate looks forward, towards -y
    up = np.array([0, 0, 1.]) - nor * nor[2]; up /= np.linalg.norm(up); side = np.cross(up, nor)
    M = np.linalg.lstsq(np.c_[T, np.ones(len(T))], np.c_[P @ side, P @ up], rcond=None)[0][:2]   # texels to plate
    n = 8; g = (np.arange(512 * n) + .5) / (2 * n)      # 8 x 8 samples per texel
    dx, dy = g[None, :] - centre[0], g[:, None] - centre[1]
    right, high = ((dx * M[0, k] + dy * M[1, k]) * AR / radius for k in (0, 1))
    tx = np.floor(AX[0] * right + AX[1] * high + AX[2] - TX).astype(int)
    ty = np.floor(AY[0] * right + AY[1] * high + AY[2] - TY).astype(int)
    disc = np.hypot(right, high) <= AR
    grid = np.pad(np.array([list(r) for r in TEXELS]), 1, constant_values='.')
    kind = np.where(disc, grid[(ty + 1).clip(0, 10), (tx + 1).clip(0, 9)], ' ')
    out = img * (1 - disc.reshape(512, n, 512, n).mean((1, 3)))[..., None]
    for k, c in (('.', RED), ('w', WHITE), ('b', BLUE)):
        out += (kind == k).reshape(512, n, 512, n).mean((1, 3))[..., None] * np.array(c)
    return out

for folder, his, fmt in (('CharB1', 'char_b1', 'DXT1'), ('Char2C', 'char_2c', 'DXT3')):
    im = Image.open(os.path.join(SRC, his, 'charbis.dds')).convert('RGBA'); assert im.size == (256, 256)
    a = np.asarray(im).copy(); src = a.copy()
    if folder == 'Char2C':                              # bare nose: the plain paint on its right, mirrored
        a[Y0:Y1, X0:X1] = src[Y0:Y1, X1:2 * X1 - X0][:, ::-1]
    else:                                               # green from above, sand from the right, and the dark line that
        for y in range(Y0, Y1):                         # parts them, from its end above the old flag to its end below
            mid = 53 - (y - Y0) * 7 / 12
            for x in range(X0, X1):
                a[y, x] = src[max(2 * Y0 - 3 - y, 165), min(x, 49)] if x < mid else src[y, min(2 * X1 - 1 - x, 61)]
                if abs(x - mid) < 1.3: a[y, x, :3] = (66, 73, 41)
    if folder == 'Char2C':                              # white square: the paint on its left runs over into that on its right
        for x in range(50, 68):
            t = np.clip((x - 55) / 7, 0, 1)
            a[22:41, x] = src[22:41, x - 11 if x < 60 else x - 20] * (1 - t) + src[22:41, x + 11 if x > 56 else x + 18] * t
    big = np.asarray(Image.fromarray(a).resize((512, 512), Image.BICUBIC)).astype(float)
    for plate in PLATES: big[..., :3] = flag(big[..., :3], *plate)
    ddswrite.save(Image.fromarray(big.round().clip(0, 255).astype(np.uint8)), os.path.join(DST, folder, 'charbis.dds'), fmt)
    print(folder, 'done')
