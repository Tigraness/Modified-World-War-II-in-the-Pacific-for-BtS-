"""Paints the Naval Air Station texture: top half = the island seen from straight above (with baked shadows),
bottom half = small patches for walls, tanks, trees and piers."""
import os as _os
REPO = _os.path.abspath(_os.path.join(_os.path.dirname(_os.path.abspath(__file__)), '..', '..', '..'))
import numpy as np
from PIL import Image, ImageFilter, ImageDraw
import nas_geo as G

def raster(P, shape):
    "Yields triangle index, pixel rows, cols and barycentric weights for 2D triangles P (n,3,2) in pixel units."
    H, W = shape
    for k, (a, b, c) in enumerate(P):
        d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
        if abs(d) < 1e-9: continue
        x0, x1 = int(max(min(a[0], b[0], c[0]), 0)), int(min(max(a[0], b[0], c[0]) + 1, W))
        y0, y1 = int(max(min(a[1], b[1], c[1]), 0)), int(min(max(a[1], b[1], c[1]) + 1, H))
        if x1 <= x0 or y1 <= y0: continue
        X, Y = np.meshgrid(np.arange(x0, x1) + .5, np.arange(y0, y1) + .5)
        u = ((b[1] - c[1]) * (X - c[0]) + (c[0] - b[0]) * (Y - c[1])) / d
        w = ((c[1] - a[1]) * (X - c[0]) + (a[0] - c[0]) * (Y - c[1])) / d
        m = (u >= -1e-4) & (w >= -1e-4) & (u + w <= 1.0001)
        if m.any(): yield k, Y[m].astype(int), X[m].astype(int), np.stack([u[m], w[m], 1 - u[m] - w[m]], 1)

def smooth_noise(H, W, cell, seed):
    r = np.random.RandomState(seed); g = r.rand(int(H / cell) + 3, int(W / cell) + 3)
    im = Image.fromarray((g * 255).astype(np.uint8)).resize((int((W / cell + 3) * cell), int((H / cell + 3) * cell)), Image.BICUBIC)
    return np.asarray(im, float)[:H, :W] / 255 - .5

def hexc(*c): return np.array(c, float)

PAL = dict(
    grass=hexc(150, 142, 98), grass2=hexc(118, 124, 72), soil=hexc(152, 110, 78), lawn=hexc(96, 138, 62),
    sand=hexc(205, 190, 152), wet=hexc(150, 140, 112), concrete=hexc(196, 191, 176), runway=hexc(168, 163, 150),
    road=hexc(176, 170, 155), canopy=hexc(46, 82, 44), canopy2=hexc(70, 108, 52),
    roof_white=hexc(214, 210, 196), roof_grey=hexc(150, 148, 140), roof_red=hexc(146, 82, 62), roof_dark=hexc(92, 88, 80),
    shallow=hexc(94, 152, 160), ocean=hexc(47, 88, 116), fleck=hexc(112, 150, 182), fleck_white=hexc(192, 212, 230), tank=hexc(210, 210, 204), plane=hexc(96, 102, 110))

def paint(variant='A', S=2):
    V, T, K, UV = G.build()
    W, H = 512 * S, 256 * S                                            # top-down area (cols along y, rows along x)
    ppu = W / (G.Y1 - G.Y0)
    col = np.arange(W) + .5; row = np.arange(H) + .5
    gy = G.Y0 + col / W * (G.Y1 - G.Y0); gx = G.X1 - row / H * (G.X1 - G.X0)
    X, Y = np.meshgrid(gx, gy, indexing='ij')                          # (H, W)
    pts = np.c_[X.ravel(), Y.ravel()]
    D = np.concatenate([G.sdist(pts[i:i + 8000]) for i in range(0, len(pts), 8000)]).reshape(H, W)

    # ---- top-down raster of the mesh: height, kind, triangle ----
    to_px = lambda v: np.c_[(v[:, 1] - G.Y0) * ppu, (G.X1 - v[:, 0]) * ppu]
    Hm = np.full((H, W), -1.0); Km = np.full((H, W), '', object); Tm = np.full((H, W), -1)
    P2 = to_px(V)[T]
    for k, r, c, w in raster(P2, (H, W)):
        z = w @ V[T[k], 2]; m = z > Hm[r, c]
        Hm[r[m], c[m]] = z[m]; Km[r[m], c[m]] = K[k]; Tm[r[m], c[m]] = k
    Hm[Hm < 0] = 0

    n = lambda cell, seed: smooth_noise(H, W, cell * S, seed)
    img = np.zeros((H, W, 3))
    # ---- ground ----
    mix = np.clip(.5 + 1.6 * n(22, 1) + .8 * n(7, 2), 0, 1)
    img[:] = PAL['grass'] * (1 - mix[..., None]) + PAL['grass2'] * mix[..., None]
    soil = np.clip(1.8 * n(16, 3) + .7 * n(5, 4) - .15, 0, 1)
    img = img * (1 - soil[..., None]) + PAL['soil'] * soil[..., None]
    west = np.clip((-62 - Y) / 10, 0, 1)                              # green lawn and forest floor at the west end
    img = img * (1 - west[..., None]) + (PAL['lawn'] * (1 + .25 * n(4, 5)[..., None])) * west[..., None]
    img *= (1 + .12 * n(2, 6) + .08 * n(1, 7))[..., None]
    shore = np.clip(1 - (-D) / 2.4, 0, 1) * (D <= 0)                    # beach
    img = img * (1 - shore[..., None]) + PAL['sand'] * shore[..., None]
    wet = np.clip(1 - (-D) / .7, 0, 1) * (D <= 0); img = img * (1 - wet[..., None] * .6) + PAL['wet'] * wet[..., None] * .6

    def rect(x0, x1, y0, y1, c, soft=.25, a=1.0):
        m = np.clip(np.minimum.reduce([X - x0, x1 - X, Y - y0, y1 - Y]) / soft + .5, 0, 1) * a
        img[:] = img * (1 - m[..., None]) + np.broadcast_to(c, img.shape) * m[..., None]
        return m
    # roads
    for x0, x1, y0, y1 in [(14.8, 16.2, -54, 72), (22.0, 23.2, -46, 62), (-2, -0.6, -72, -50), (-16, -14.6, -56, -36),
                           (14.8, 31, -48.5, -47), (14.8, 31, 61, 62.5), (-16, 16, 71, 72.4), (-30, 16, -40.5, -39), (-17, -15.5, 47, 64)]:
        rect(x0, x1, y0, y1, PAL['road'] * (1 + .06 * n(3, 8)[..., None]))
    for y in np.arange(-44, 62, 9.0) - 2.2: rect(16, 30, y, y + 1.1, PAL['road'], a=.85)
    # apron and taxiway
    ax0, ax1, ay0, ay1 = G.APRON
    rect(ax0, ax1, ay0, ay1, PAL['concrete'] * (1 + .07 * n(6, 9)[..., None] + .04 * n(1.5, 10)[..., None]))
    for y0, y1 in [(-28, -27), (-12, -11), (4, 5), (20, 21), (36, 37), (52, 53)]:   # expansion joints
        rect(ax0, ax1, y0, y1, PAL['concrete'] * .9, a=.5)
    for h in G.HANGARS: rect(h[0] - .5, h[1] + 1.5, h[2] - 1.2, h[3] + 1.2, PAL['concrete'] * .97)
    # runway
    rw = G.RUNWAY; rx0, rx1 = rw['x'] - rw['w'] / 2, rw['x'] + rw['w'] / 2
    if variant == 'B':                                                 # the old carrier deck, laid on the island
        deck = np.asarray(Image.open(REPO + '/Assets/Art/Units/Russia/WW2CV/p71.dds').convert('RGB'), float)[:, 7:41]
        dh, dw = deck.shape[:2]
        sel = (X > rx0) & (X < rx1) & (Y > rw['y0']) & (Y < rw['y1'])
        u = ((X - rx0) / (rx1 - rx0) * (dw - 1)).clip(0, dw - 1); v = ((rw['y1'] - Y) / (rw['y1'] - rw['y0']) * (dh - 1)).clip(0, dh - 1)
        u0, v0 = np.floor(u).astype(int), np.floor(v).astype(int); fu, fv = (u - u0)[..., None], (v - v0)[..., None]
        u1, v1 = np.minimum(u0 + 1, dw - 1), np.minimum(v0 + 1, dh - 1)
        samp = deck[v0, u0] * (1 - fu) * (1 - fv) + deck[v0, u1] * fu * (1 - fv) + deck[v1, u0] * (1 - fu) * fv + deck[v1, u1] * fu * fv
        dark = samp.sum(-1) < 60                                       # the elevator notches are black: plain deck there
        samp[dark] = np.median(deck.reshape(-1, 3), 0)
        m = rect(rx0, rx1, rw['y0'], rw['y1'], PAL['runway'])
        img[sel] = samp[sel]
        rect(rx0 - .6, rx0, rw['y0'], rw['y1'], PAL['concrete'] * .8); rect(rx1, rx1 + .6, rw['y0'], rw['y1'], PAL['concrete'] * .8)
    else:
        m = rect(rx0, rx1, rw['y0'], rw['y1'], PAL['runway'] * (1 + .05 * n(5, 11)[..., None] + .03 * n(1, 12)[..., None]))
        wear = np.exp(-((X - rw['x']) / 2.6) ** 2) * (np.clip(.4 + 2 * n(3, 13), 0, 1))
        for y0, y1 in [(rw['y0'] + 4, rw['y0'] + 26), (rw['y1'] - 26, rw['y1'] - 4)]:     # tyre marks at both ends
            z = ((Y > y0) & (Y < y1)) * wear * (1 - np.abs((Y - (y0 + y1) / 2) / ((y1 - y0) / 2)))
            img[:] = img * (1 - .45 * z[..., None]) + hexc(70, 66, 60) * .45 * z[..., None]
        white = hexc(226, 224, 214)
        for y in np.arange(rw['y0'] + 12, rw['y1'] - 10, 7.0): rect(rw['x'] - .3, rw['x'] + .3, y, y + 3.6, white, soft=.15)
        rect(rx0 + .5, rx0 + .9, rw['y0'] + 1, rw['y1'] - 1, white, soft=.15); rect(rx1 - .9, rx1 - .5, rw['y0'] + 1, rw['y1'] - 1, white, soft=.15)
        for ye in (rw['y0'] + 2, rw['y1'] - 6):                         # threshold bars
            for k in range(6):
                xx = rx0 + 1.5 + k * 2.1; rect(xx, xx + 1.2, ye, ye + 4, white, soft=.15)
    # painted planes on the apron: neutral grey, with a small shadow
    def plane(x, y, ang):
        ca, sa = np.cos(ang), np.sin(ang)
        lx = (X - x) * ca + (Y - y) * sa; ly = -(X - x) * sa + (Y - y) * ca  # ly along the fuselage
        body = (np.abs(lx) < .28) & (np.abs(ly) < 1.25)
        wing = (np.abs(ly - .25) < .32) & (np.abs(lx) < 1.6)
        tail = (np.abs(ly + 1.05) < .18) & (np.abs(lx) < .65)
        return body | wing | tail
    for i, (x, y) in enumerate([(-6.0, y) for y in (-22, -15, -8, 9, 16, 30, 44)] + [(-11.5, y) for y in (-1, 24, 58)]):
        sh = plane(x - .45, y + .45, np.pi / 2 if i < 7 else 0)
        img[sh] *= .72
        img[plane(x, y, np.pi / 2 if i < 7 else 0)] = PAL['plane'] * (1 + .05 * (i % 3))

    # ---- roofs, tanks, trees, piers from the raster ----
    tri_rgb = {}
    rects = G.BARRACKS + G.HOUSES + [G.TOWER]
    def roof_color(k):
        c = V[T[k]].mean(0); i = [j for j, b in enumerate(rects) if b[0] - .1 <= c[0] <= b[1] + .1 and b[2] - .1 <= c[1] <= b[3] + .1]
        h = (i[0] * 7 + 3) % 10 if i else 0
        if i and rects[i[0]] is G.TOWER: h = 0
        return PAL['roof_white'] if h < 5 else PAL['roof_grey'] if h < 8 else PAL['roof_red']
    for kind in ('building_roof', 'tower_roof'):
        sel = Km == kind
        if sel.any():
            cs = np.array([roof_color(k) for k in Tm[sel]]); img[sel] = cs * (1 + .05 * n(1, 14)[sel][:, None])
    sel = Km == 'hangar_roof'; img[sel] = PAL['roof_dark'] * (1 + .08 * n(1.2, 15)[sel][:, None])
    sel = Km == 'tank_roof'; img[sel] = PAL['tank']
    sel = Km == 'pier_top'; img[sel] = PAL['concrete'] * .9
    sel = Km == 'tree'
    canopy = PAL['canopy'] * (1 + .35 * n(1.3, 16)[..., None] + .2 * n(.6, 17)[..., None])
    img[sel] = canopy[sel]
    # forest floor under the trees: dark green blobs between them
    under = np.clip(2.2 * n(6, 18) + .9 * west - .55, 0, 1) * west * (D < -3)
    img = img * (1 - under[..., None] * .8) + canopy * under[..., None] * .8

    # ---- baked light: sun shadows and soft occlusion from the height raster ----
    L = np.array([.42, -.30, .86]); L /= np.linalg.norm(L)           # sun from the north-east, fairly high
    dxy = np.array([L[0], L[1]]) / np.linalg.norm(L[:2]); rise = L[2] / np.linalg.norm(L[:2])
    shadow = np.zeros((H, W)); R, C = np.indices((H, W))
    for s in np.arange(1, 14 * S):                                    # march toward the sun (in pixels)
        dist = s / ppu
        rr = (R - dxy[0] * s).round().astype(int).clip(0, H - 1)       # +x is up the image (row decreases)
        cc = (C + dxy[1] * s).round().astype(int).clip(0, W - 1)
        shadow = np.maximum(shadow, np.clip((Hm[rr, cc] - Hm - dist * rise) * 2.5, 0, 1))
    ao = np.zeros((H, W))
    for a in np.linspace(0, 2 * np.pi, 8, endpoint=False):
        occ = np.zeros((H, W))
        for s in (2, 4, 7, 11):
            ss = s * S; rr = (R + np.sin(a) * ss).round().astype(int).clip(0, H - 1); cc = (C + np.cos(a) * ss).round().astype(int).clip(0, W - 1)
            occ = np.maximum(occ, np.clip((Hm[rr, cc] - Hm) / (ss / ppu) * 1.2, 0, 1))
        ao += occ / 8
    shadow = np.asarray(Image.fromarray((shadow * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.8 * S)), float) / 255
    light = (1 - .42 * shadow) * (1 - .35 * ao)
    land = D <= 0
    img[land] *= light[land][:, None]

    # ---- shallow-water skirt ----
    sea = ~land
    t = np.clip(D / G.FRINGE, 0, 1)
    # the map's sea, sampled from Tigran's screenshot off Yokosuka (27 Dec 2026): median (47, 88, 116), light flecks
    # about (90, 130, 158); in his next screenshot the flat part of the rim drew as (28, 73, 108) beside sea of 22-47, 60-84, 101-121
    ocean = PAL['ocean'] * (1 + .06 * n(3, 20)[..., None])
    # the sea's light flecks (Tigran, 27 Dec 2026: "sprinkle that across the rim"): short dashes lying along the island,
    # as on the map's water in his screenshots: 3 to 7 tiles-units long, 1 to 2 deep, light blue to near white,
    # covering about a quarter of the rim
    fl = Image.new('L', (W, H), 0); dr = ImageDraw.Draw(fl); fr = np.random.RandomState(1945)
    k = ppu / .64                                                     # texture pixels per world unit (art scale 0.64)
    for _ in range(int(W * H / (k * k * 28))):
        cx, cy = fr.uniform(0, W), fr.uniform(0, H); L = fr.uniform(3, 7) * k; h = fr.uniform(.9, 2.0) * k * .82
        dr.ellipse([cx - L / 2, cy - h / 2, cx + L / 2, cy + h / 2], fill=int(fr.uniform(130, 255)))
    fleck = np.asarray(fl.filter(ImageFilter.GaussianBlur(.5 * S)), float) / 255
    tint = np.clip(.5 + 1.5 * n(2, 24), 0, 1)[..., None]               # some flecks nearly white, some pale blue
    fc = PAL['fleck'] * (1 - tint) + PAL['fleck_white'] * tint
    ocean = ocean * (1 - fleck[..., None]) + fc * fleck[..., None]
    # no lighter shallow band any more: in the game it showed as a pale ring round the island (Tigran, 27 Dec 2026)
    wc = ocean
    img[sea] = wc[sea] * light[sea][:, None]
    for kind in ('pier', 'pier_top'):
        s2 = (Km == kind) & sea; img[s2] = PAL['concrete'] * .85
    # Civ4 paints the owner's colour wherever a unit texture is not fully opaque, so the texture has no alpha at all
    # (build 35: the first versions faded the rim out with alpha and showed a red band for Japan).
    wet_gloss = np.where(sea, .7, 0.0)
    top = np.dstack([img.clip(0, 255), np.full((H, W), 255)]).astype(np.uint8)
    top = Image.fromarray(top, 'RGBA').resize((512, 256), Image.LANCZOS)
    wet_gloss = np.asarray(Image.fromarray((wet_gloss * 255).astype(np.uint8)).resize((512, 256), Image.BILINEAR), float) / 255

    # ---- patches (bottom half) ----
    bot = np.zeros((256, 512, 4), np.uint8); bot[..., 3] = 255
    def patch(i, fn):
        y0 = (i // 4) * 128; x0 = (i % 4) * 128; yy, xx = np.mgrid[0:128, 0:128] / 127.0
        t = 1 - yy                                                     # t: 0 at the bottom, 1 at the top
        c = fn(xx, t); bot[y0:y0 + 128, x0:x0 + 128, :3] = c.clip(0, 255).astype(np.uint8)
    r = np.random.RandomState(5)
    def wall(base, xx, t, rows=(.30, .62), cols=5, win=hexc(54, 62, 70)):
        c = np.broadcast_to(base, xx.shape + (3,)).copy() * (1 + .06 * (r.rand(*xx.shape) - .5))[..., None]
        for rw_ in rows:
            m = (np.abs(t - rw_) < .09) & (np.abs(((xx * cols) % 1) - .5) < .26)
            c[m] = win
        c *= (.78 + .22 * np.clip(t / .15, 0, 1))[..., None]          # darker at the foot
        return c
    patch(0, lambda xx, t: wall(PAL['roof_white'] * .97, xx, t))
    patch(1, lambda xx, t: wall(hexc(196, 182, 156), xx, t, cols=4))
    def hangar(xx, t):
        c = np.broadcast_to(hexc(150, 150, 140), xx.shape + (3,)).copy()
        door = (np.abs(xx - .5) < .38) & (t < .62)
        c[door] = hexc(104, 108, 104); c[door & (np.abs(((xx * 12) % 1) - .5) > .44)] = hexc(76, 80, 78)
        c *= (.8 + .2 * np.clip(t / .12, 0, 1))[..., None]; return c
    patch(2, hangar); patch(3, hangar)
    def tank(xx, t):
        c = np.broadcast_to(PAL['tank'], xx.shape + (3,)).copy()
        c[np.abs(((xx * 4) % 1) - .5) > .47] *= .85; c *= (.8 + .2 * np.clip(t / .2, 0, 1))[..., None]; return c
    patch(4, tank)
    patch(5, lambda xx, t: (PAL['canopy'] * (1 + .45 * (r.rand(*xx.shape)[..., None] - .5)) * (.6 + .5 * t)[..., None]))
    def pier(xx, t):
        c = np.broadcast_to(PAL['concrete'] * .8, xx.shape + (3,)).copy(); c[t < .4] *= .55; c[t < .2] *= .6; return c
    patch(6, pier)
    def tower(xx, t):
        c = wall(PAL['roof_white'], xx, t, rows=(.4,), cols=3); band = t > .82; c[band] = hexc(60, 80, 96)
        c[band & (np.abs(((xx * 6) % 1) - .5) > .42)] = PAL['roof_white']; return c
    patch(7, tower)
    tex = Image.new('RGBA', (512, 512)); tex.paste(top, (0, 0)); tex.paste(Image.fromarray(bot, 'RGBA'), (0, 256))
    # gloss: water skirt and tank tops a little shiny, everything else dull
    gl = 90 * wet_gloss
    gloss = np.zeros((512, 512, 4), np.uint8); gloss[:256, :, 0] = gloss[:256, :, 1] = gloss[:256, :, 2] = gl; gloss[..., 3] = 255
    gloss = Image.fromarray(gloss, 'RGBA').resize((128, 128), Image.BILINEAR)
    return tex, gloss, (V, T, K, UV)

if __name__ == '__main__':
    import sys
    for v in sys.argv[1:] or ['A']:
        tex, gloss, _ = paint(v); tex.save(f'nas_{v}.png'); gloss.save(f'nas_gloss_{v}.png')
