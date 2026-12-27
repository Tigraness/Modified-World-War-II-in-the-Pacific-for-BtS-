"""Takes the round French flag off both sides of the Panhard 178B as the game shows it: seen straight on, with its worn
colours and the soft edges of the texture filter. Tigran likes this flag best, so the Char B1 bis and the ARL 44 carry
the very same one (french_roundels.py, arl44.py), at the same size on the map.
Writes tools/art/panhard_flag_left.png and _right.png (128 x 128, clear outside the disc).
usage: python tools/art/panhard_flag.py      (needs numpy, Pillow)"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import numpy as np
from PIL import Image
import r3
RADIUS, N = 4.06, 128                                   # the disc's radius in model units; picture size
FOLDER = os.path.join(HERE, '..', '..', 'Assets', 'Art', 'Units', 'France', 'Panhard178')
tex = np.asarray(Image.open(os.path.join(FOLDER, 'panhard178.dds')).convert('RGB')).astype(float)
def sample(u, v):
    "Bilinear, as the graphics card reads it."
    H, W = tex.shape[:2]; x, y = u * W - .5, v * H - .5; i, j = np.floor(x).astype(int), np.floor(y).astype(int); f, g = (x - i)[..., None], (y - j)[..., None]
    t = lambda a, b: tex[b % H, a % W]
    return (t(i, j) * (1 - f) + t(i + 1, j) * f) * (1 - g) + (t(i, j + 1) * (1 - f) + t(i + 1, j + 1) * f) * g
parts = r3.load(os.path.join(FOLDER, 'panhard178.nif'))
for name, s in (('left', 1), ('right', -1)):
    c = np.array([s * 19.59, -17.02, 64.88]); P, U = [], []
    for p in parts:
        w = p['w'][p['tris']]; near = np.linalg.norm(w - c, axis=2).max(1) < RADIUS + .25
        P.append(w[near]); U.append(p['uv'][p['tris'][near]])
    P, U = np.concatenate(P), np.concatenate(U)
    n = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); big = n[np.abs(n[:, 0]) > .3 * np.abs(n).max()]
    nor = (big * np.sign(big[:, :1]) * s).sum(0); nor /= np.linalg.norm(nor)
    up = np.array([0, 0, 1.]) - nor * nor[2]; up /= np.linalg.norm(up); side = np.cross(up, nor)      # to the right, seen from outside
    g = ((np.arange(N) + .5) / N * 2 - 1) * RADIUS * 1.02; X, Y = np.meshgrid(g, -g)
    out = np.zeros((N, N, 4)); zb = np.full((N, N), -1e9)
    for q, uv in zip(P - c, U):
        x, y, z = q @ side, q @ up, q @ nor; d = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2])
        if abs(d) < 1e-6: continue
        a = ((y[1] - y[2]) * (X - x[2]) + (x[2] - x[1]) * (Y - y[2])) / d; b = ((y[2] - y[0]) * (X - x[2]) + (x[0] - x[2]) * (Y - y[2])) / d
        k = 1 - a - b; zz = a * z[0] + b * z[1] + k * z[2]; m = (a >= -1e-3) & (b >= -1e-3) & (k >= -1e-3) & (zz > zb)
        uu, vv = (a * uv[0, 0] + b * uv[1, 0] + k * uv[2, 0]), (a * uv[0, 1] + b * uv[1, 1] + k * uv[2, 1])
        out[m, :3] = sample(uu[m], vv[m]); out[m, 3] = 255; zb[m] = zz[m]
    out[np.hypot(X, Y) > RADIUS, 3] = 0
    print(name, 'normal', nor.round(2), 'covered', (out[..., 3] > 0).mean().round(3))
    Image.fromarray(out.round().clip(0, 255).astype(np.uint8)).save(os.path.join(HERE, 'panhard_flag_%s.png' % name))
