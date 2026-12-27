"""Paints the Air Transport texture (512 x 512, RGBA): top half = the airfield ground seen from straight above with
baked shadows and a soft edge (alpha), bottom half = opaque material patches for the plane, hangar, tower and cargo."""
import numpy as np
from PIL import Image, ImageFilter, ImageDraw
import at_geo as G

SUN = np.array([.45, -.35, .82]); SUN = SUN / np.linalg.norm(SUN)      # towards the sun (the game's light: front right)

def smooth_noise(H, W, cell, seed):
    r = np.random.RandomState(seed); g = r.rand(int(H / cell) + 3, int(W / cell) + 3)
    im = Image.fromarray((g * 255).astype(np.uint8)).resize((int((W / cell + 3) * cell), int((H / cell + 3) * cell)), Image.BICUBIC)
    return np.asarray(im, float)[:H, :W] / 255 - .5

def raster(P, shape):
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
        if m.any(): yield k, Y[m].astype(int), X[m].astype(int)

C = lambda *c: np.array(c, float)
PAL = dict(grass=C(112, 118, 68), grass2=C(136, 128, 80), dirt=C(150, 128, 92), concrete=C(178, 174, 162), joint=C(140, 137, 128),
           white=C(228, 226, 214), tyre=C(96, 94, 88), steel=C(112, 112, 96), steel2=C(100, 101, 87), apron=C(170, 166, 154))

def ground(L, obj, S=2):
    W, H = 512 * S, 256 * S; ppu = W / (G.X1 - G.X0)
    xs = G.X0 + (np.arange(W) + .5) / ppu; ys = G.Y1 - (np.arange(H) + .5) / ppu
    X, Y = np.meshgrid(xs, ys)
    n = lambda cell, seed: smooth_noise(H, W, cell * S, seed)
    mix = np.clip(.5 + 1.4 * n(20, 1) + .6 * n(6, 2), 0, 1)[..., None]
    img = PAL['grass'] * (1 - mix) + PAL['grass2'] * mix
    img *= (1 + .10 * n(3, 3)[..., None] + .05 * (np.random.RandomState(4).rand(H, W)[..., None] - .5))
    def rect(x0, x1, y0, y1): return (X >= x0) & (X <= x1) & (Y >= y0) & (Y <= y1)
    ry0, ry1 = G.RUNWAY_Y; rx0, rx1 = -68.0, 68.0
    run = rect(rx0, rx1, ry0, ry1)
    # dusty verges along the strip
    verge = rect(rx0 - 2, rx1 + 2, ry0 - 2.2, ry1 + 2.2) & ~run
    img[verge] = img[verge] * .55 + PAL['dirt'] * .45
    if L['runway'] == 'concrete':
        c = PAL['concrete'] * (1 + .05 * n(8, 5)[..., None] + .03 * (np.random.RandomState(6).rand(H, W)[..., None] - .5))
        img[run] = c[run]
        jx = (np.abs(((X - rx0) / 8.0) % 1 - .5) > .485) | (np.abs(((Y - ry0) / 5.0) % 1 - .5) > .48)
        img[run & jx] = img[run & jx] * .80
        cy = (ry0 + ry1) / 2
        dash = rect(rx0 + 12, rx1 - 12, cy - .35, cy + .35) & ((((X - rx0) / 7.0) % 1) < .55)
        img[dash] = PAL['white']
        for e in (rx0, rx1):                                          # threshold stripes at both ends
            s = 1 if e == rx0 else -1
            for k in range(6):
                yy = ry0 + 2.2 + k * (ry1 - ry0 - 4.4) / 5.5
                m = rect(min(e + s * 2.0, e + s * 8.0), max(e + s * 2.0, e + s * 8.0), yy, yy + 1.4); img[m] = PAL['white']
        edge = run & ~rect(rx0 + .7, rx1 - .7, ry0 + .7, ry1 - .7); img[edge] = PAL['white'] * .92
    else:                                                             # pierced steel plank matting
        stripes = (((X - rx0) / 1.1) % 1 < .5)
        c = np.where(stripes[..., None], PAL['steel'], PAL['steel2']) * (1 + .06 * n(10, 8)[..., None])
        holes = ((((X - rx0) / 1.1) % 1 - .75) ** 2 * 6 + (((Y / 1.4) % 1) - .5) ** 2 < .03)
        c[holes] = c[holes] * .7 + PAL['dirt'] * .3 * 0
        img[run] = c[run]
        rim = run & ~rect(rx0 + .5, rx1 - .5, ry0 + .5, ry1 - .5); img[rim] = PAL['steel2'] * .8
    # taxiway and apron in front of the hangar / at the parked plane
    paved = PAL['apron'] if L['runway'] == 'concrete' else PAL['steel']
    aprons = []
    if L['hangar']:
        hx, hy = L['hangar']; aprons += [(hx - 26, hx + 26, ry1, hy - 12)]
    if L['variant'] == 'B':
        aprons += [(-34, 14, ry1, 13)]
    if L['variant'] == 'C':
        aprons += [(-56, -4, ry1, 9)]
    if L['tower']:
        tx, ty = L['tower']; aprons += [(tx - 8, tx + 8, ty - 8, ty + 8)]
    for x0, x1, y0, y1 in aprons:
        m = rect(x0, x1, y0, y1)
        cc = paved * (1 + .05 * n(7, 9)[..., None])
        if L['runway'] != 'concrete': cc = np.where((((X - x0) / 1.1) % 1 < .5)[..., None], PAL['steel'], PAL['steel2'])
        img[m] = cc[m]
        if L['runway'] == 'concrete':
            j = m & ((np.abs(((X - x0) / 6.0) % 1 - .5) > .485) | (np.abs(((Y - y0) / 6.0) % 1 - .5) > .485)); img[j] *= .84
    # dirt tracks: truck path in B, foot paths
    if L['truck']:
        tx, ty, _ = L['truck']
        m = rect(tx - 30, tx + 6, ty - 3, ty + 3) & ~run; img[m] = img[m] * .5 + PAL['dirt'] * .5
    # ---- baked shadows: every object triangle projected along the sun onto the ground ----
    V, T, _ = obj
    g = G.GROUND_Z; Vp = V - SUN[None] * ((V[:, 2] - g) / SUN[2])[:, None]
    P2 = np.c_[(Vp[:, 0] - G.X0) * ppu, (G.Y1 - Vp[:, 1]) * ppu][T]
    sh = np.zeros((H, W))
    for k, r, c in raster(P2, (H, W)): sh[r, c] = 1
    shi = Image.fromarray((sh * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.8 * S))
    sh = np.asarray(shi, float) / 255
    # contact darkening right under objects (footprints)
    P3 = np.c_[(V[:, 0] - G.X0) * ppu, (G.Y1 - V[:, 1]) * ppu][T]
    low = V[T, 2].min(1) < g + 1.0
    fp = np.zeros((H, W))
    for k, r, c in raster(P3[low], (H, W)): fp[r, c] = 1
    fp = np.asarray(Image.fromarray((fp * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(2.0 * S)), float) / 255
    img *= (1 - .45 * sh - .18 * fp * (1 - sh))[..., None]
    # ---- soft edge: alpha fades over the outer few units, a bit irregular ----
    d = np.minimum.reduce([X - G.X0, G.X1 - X, Y - G.Y0, G.Y1 - Y])
    d = d + 2.0 * n(9, 11)
    a = np.clip((d - 1.0) / 6.0, 0, 1)
    a = np.where(run | verge, np.clip((d + 1.0) / 2.5, 0, 1), a)       # the strip runs nearly to the edge
    paved_m = run | verge
    for x0, x1, y0, y1 in aprons: paved_m |= rect(x0, x1, y0, y1)
    if L['truck']: paved_m |= rect(tx - 30, tx + 6, ty - 3, ty + 3)
    grass_a = np.where(paved_m, 1.0, np.maximum(.72, .80 * sh + .25 * fp))   # grass lets the map's own ground through a little
    a = a * grass_a
    out = np.dstack([np.clip(img, 0, 255), a * 255]).astype(np.uint8)
    return Image.fromarray(out, 'RGBA').resize((512, 256), Image.LANCZOS)

def patches():
    im = np.zeros((256, 512, 3)); r = np.random.RandomState(7)
    def put(name, fn):
        x, y, w, h = G.P[name]; y -= 256
        yy, xx = np.mgrid[0:h, 0:w]; s = (xx + .5) / w; t = 1 - (yy + .5) / h
        im[y:y + h, x:x + w] = np.clip(fn(s, t, r.rand(h, w)), 0, 255)
    od, odl, grey, cowl = C(86, 86, 56), C(98, 97, 64), C(132, 134, 130), C(66, 66, 46)
    def lerp(a, b, m): return a * (1 - m[..., None]) + b * m[..., None]
    def fuselage(s, t, z):
        belly = np.clip((np.abs(t - .5) - .30 + .015 * np.sin(s * 40)) * 40, 0, 1)
        c = lerp(od * (1 + .05 * (z[..., None] - .5)), grey, belly)
        panel = (np.abs((s * 14) % 1 - .5) > .47) & (belly < .5); c[panel] *= .88
        for tc in (.315, .685):                                       # cabin windows both sides
            win = (np.abs(t - tc) < .035) & (s > .36) & (s < .80) & (((s - .36) / .055) % 1 < .5)
            c[win] = C(34, 40, 44)
        cock = (s > .905) & (s < .955) & (np.abs(t - .5) < .13) & (np.abs(t - .5) > .015)
        c[cock] = C(40, 50, 56)
        side = (s > .905) & (s < .94) & ((np.abs(t - .37) < .04) | (np.abs(t - .63) < .04)); c[side] = C(40, 50, 56)
        door = (s > .27) & (s < .37) & (t > .60) & (t < .78)
        edge = door & ((np.abs(s - .27) < .004) | (np.abs(s - .37) < .004) | (np.abs(t - .6) < .006) | (np.abs(t - .78) < .006))
        c[edge] *= .6
        c[s > .985] = cowl                                            # nose cap
        return c
    put('fuselage', fuselage)
    put('wing_top', lambda s, t, z: od * (1 + .05 * (z[..., None] - .5)) * np.where(((np.abs((s * 5) % 1 - .5) > .46) | (np.abs((t * 3) % 1 - .5) > .46))[..., None], .88, 1))
    put('wing_bottom', lambda s, t, z: grey * (1 + .04 * (z[..., None] - .5)))
    put('tail', lambda s, t, z: od * np.where((np.abs(s - .45) < .02)[..., None], .8, 1) * (1 + .05 * (z[..., None] - .5)))
    put('metal', lambda s, t, z: C(150, 150, 146) * (1 + .1 * (z[..., None] - .5)))
    put('tire', lambda s, t, z: np.where((np.hypot(s - .5, t - .5) < .22)[..., None], C(110, 110, 104), C(30, 30, 30)))
    put('cowl', lambda s, t, z: cowl * (1 + .06 * (z[..., None] - .5)))
    put('prop', lambda s, t, z: C(30, 30, 30) + 0 * z[..., None])
    put('door_dark', lambda s, t, z: C(26, 26, 24) + 10 * z[..., None])
    wall = C(118, 122, 108)
    put('hangar_wall', lambda s, t, z: wall * (1 + .10 * np.sin(s * 2 * np.pi * 16)[..., None] + .04 * (z[..., None] - .5)) * np.where((t < .12)[..., None], .75, 1))
    put('hangar_roof', lambda s, t, z: C(126, 124, 116) * (1 + .10 * np.sin(t * 2 * np.pi * 14)[..., None] + .05 * (z[..., None] - .5)) * (1 - .1 * np.clip(.5 - np.abs(s - .5), 0, .5)[..., None] * 0))
    def front(s, t, z):
        c = wall * (1 + .08 * np.sin(s * 2 * np.pi * 40)[..., None]) * (1 + .04 * (z[..., None] - .5))
        door = (np.abs(s - .5) < .40) & (t > .16) & (t < .74)
        c[door] = C(96, 104, 92) * (1 + .03 * (z[door][:, None] - .5))
        pan = door & ((((s - .1) / .1) % 1) < .05); c[pan] *= .75
        gap = (np.abs(s - .5) < .07) & (t > .16) & (t < .74); c[gap] = C(22, 22, 20)
        rail = (np.abs(s - .5) < .41) & (np.abs(t - .75) < .012); c[rail] *= .6
        win = (t > .80) & (t < .86) & (np.abs(s - .5) < .22) & (((s - .28) / .055) % 1 < .6); c[win] = C(50, 60, 66)
        c[t < .16] *= .72                                             # below ground and the sill
        return c
    put('hangar_front', front)
    def tw(s, t, z):
        c = C(206, 200, 182) * (1 + .04 * (z[..., None] - .5))
        for t0, t1 in ((.36, .48), (.68, .80)):
            w = (t > t0) & (t < t1) & (((s - .08) / .21) % 1 < .62) & (s > .08) & (s < .92); c[w] = C(52, 62, 70)
        c[t < .25] *= .80
        return c
    put('tower_wall', tw)
    put('glass', lambda s, t, z: np.where(((((s * 5) % 1) < .12) | (t < .14) | (t > .9))[..., None], C(210, 206, 190), C(58, 84, 94) * (1 + .25 * t[..., None])))
    put('roof_dark', lambda s, t, z: C(72, 72, 68) * (1 + .06 * (z[..., None] - .5)))
    put('concrete', lambda s, t, z: C(170, 168, 160) * (1 + .06 * (z[..., None] - .5)))
    def crate(s, t, z):
        c = C(150, 118, 70) * (1 + .08 * (z[..., None] - .5))
        c[(np.abs((t * 4) % 1 - .5) > .45)] *= .78
        fr = (s < .1) | (s > .9) | (t < .1) | (t > .9) | (np.abs(s - t) < .06); c[fr] = C(122, 94, 56)
        return c
    put('crate', crate)
    put('drum', lambda s, t, z: C(88, 92, 60) * np.where(((np.abs(t - .33) < .04) | (np.abs(t - .66) < .04))[..., None], .75, 1) * (1 + .05 * (z[..., None] - .5)))
    put('drum_top', lambda s, t, z: C(92, 96, 64) * np.where((np.abs(np.hypot(s - .5, t - .5) - .40) < .05)[..., None], .7, 1))
    put('tarp', lambda s, t, z: C(122, 118, 86) * (1 + .06 * (z[..., None] - .5)) * np.where((np.abs((s * 6) % 1 - .5) > .46)[..., None], .85, 1))
    put('truck', lambda s, t, z: C(80, 82, 54) * (1 + .05 * (z[..., None] - .5)))
    put('truck_cab', lambda s, t, z: np.where(((t > .55) & (t < .85) & (np.abs(s - .5) < .40))[..., None], C(40, 46, 50), C(80, 82, 54)))
    put('sock', lambda s, t, z: np.where(((t * 5).astype(int) % 2 == 0)[..., None], C(214, 210, 200), C(186, 62, 44)))
    put('pole', lambda s, t, z: C(200, 200, 194) + 0 * z[..., None])
    canvas = C(140, 132, 94)
    put('tent', lambda s, t, z: canvas * (1 + .05 * (z[..., None] - .5)) * np.where((np.abs((s * 5) % 1 - .5) > .47)[..., None], .84, 1))
    put('tent_front', lambda s, t, z: np.where(((np.abs(s - .5) < .16 * (1 - t) + .02) & (t < .55))[..., None], C(36, 34, 28), canvas))
    put('grass_side', lambda s, t, z: PAL['grass'] + 0 * z[..., None])
    put('spare', lambda s, t, z: C(128, 128, 128) + 0 * z[..., None])
    a = np.full((256, 512, 1), 255.)
    return Image.fromarray(np.concatenate([im, a], 2).astype(np.uint8), 'RGBA')

def paint(variant):
    b = G.build(variant)
    top = ground(b['layout'], b['obj']); bot = patches()
    out = Image.new('RGBA', (512, 512)); out.paste(top, (0, 0)); out.paste(bot, (0, 256))
    return out, b
