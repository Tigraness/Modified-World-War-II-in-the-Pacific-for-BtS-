"""Models France's ARL 44 heavy tank from photographs and its published measures (10.53 m long with the gun, 3.40 m wide,
3.20 m high), paints it, and puts it on the skeleton of the 1939 mod's Tiger, so that the Tiger's animations drive it.
Original work for this mod: no part of it comes from another game.

python arl44.py tiger.nif out_folder     (needs PyFFI, numpy, scipy, Pillow, xatlas)
"""
import io, os, sys, time
if not hasattr(time, 'clock'): time.clock = time.perf_counter   # PyFFI is older than Python 3.8
import numpy as np, xatlas
from PIL import Image
from pyffi.formats.nif import NifFormat as N
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ddswrite
NIF, OUT = sys.argv[1:3]
SIZE, SCALE, BACK = 512, 27.0, 9.0                       # texture size; metres to game units; hull moved back, turret over its bone
MAXV = 2400                                              # most vertices in one mesh piece (see split_panhard.py)
MATS = ['paint', 'track', 'dark', 'steel', 'glass', 'louvre', 'rubber', 'flag']
PAINT = {'paint': (84, 90, 54), 'track': (86, 66, 52), 'dark': (24, 24, 20), 'steel': (62, 62, 54), 'glass': (196, 196, 180),
         'louvre': (42, 45, 32), 'rubber': (46, 45, 42), 'flag': (176, 34, 34)}
HULL, TURRET, GUN = 0, 1, 2

# ---- modelling, in metres: x to the tank's left, front at -y, ground at z = 0 ----
parts = []                                               # (vertices, faces, material, bone, kind)
def add(v, f, mat='paint', bone=HULL, kind='one'):
    "Adds a closed solid; its faces are turned outward by the sign of its volume."
    v = np.array(v, float); t = [(p[0], p[i], p[i + 1]) for p in f for i in range(1, len(p) - 1)]
    a, b, c = (v[[q[k] for q in t]] for k in range(3)); o = v.mean(0)
    if (np.cross(a - o, b - o) * (c - o)).sum() < 0: t = [(q[0], q[2], q[1]) for q in t]
    parts.append((v, np.array(t), MATS.index(mat), bone, kind))
def loft(rings, caps=(True, True), **kw):
    "Skin over rings of equally many points."
    n = len(rings[0]); f = [(i * n + k, i * n + (k + 1) % n, (i + 1) * n + (k + 1) % n, (i + 1) * n + k) for i in range(len(rings) - 1) for k in range(n)]
    if caps[0]: f.append(tuple(range(n))[::-1])
    if caps[1]: f.append(tuple((len(rings) - 1) * n + k for k in range(n)))
    add(np.concatenate(rings), f, **kw)
def box(c, s, **kw):
    x, y, z = np.array(s) / 2; c = np.array(c)
    loft([c + np.array([(-x, -y, h), (x, -y, h), (x, y, h), (-x, y, h)]) for h in (-z, z)], **kw)
def tube(axis, rings, n=10, turn=0., **kw):
    "Rings (centre, radius) of n points around an axis: 0 = x, 1 = y, 2 = z."
    a = np.arange(n) * 2 * np.pi / n + turn; u, w = [(1, 2), (0, 2), (0, 1)][axis]; R = []
    for c, r in rings:
        p = np.tile(np.array(c, float), (n, 1)); p[:, u] += np.cos(a) * r; p[:, w] += np.sin(a) * r; R.append(p)
    loft(R, **kw)
def bar(a, b, w, h=None, **kw):
    "Straight bar between two points."
    a, b = np.array(a, float), np.array(b, float); d = b - a; d /= np.linalg.norm(d)
    s = np.cross(d, (0, 0, 1.) if abs(d[2]) < .95 else (0, 1., 0)); s /= np.linalg.norm(s); u = np.cross(s, d); h = h or w
    loft([p + np.array([s * x * w / 2 + u * z * h / 2 for x, z in ((-1, -1), (1, -1), (1, 1), (-1, 1))]) for p in (a, b)], **kw)
def slab(poly, x0, x1, **kw):
    "Side-view outline (y, z) drawn out from x0 to x1."
    loft([[(x, y, z) for y, z in poly] for x in (x0, x1)], **kw)

# hull: nose, 45-degree glacis, flat deck, engine deck falling to the undercut tail
side = [(-2.35, .45), (-3.12, .98), (-3.05, 1.12), (-1.98, 2.08), (.95, 2.08), (3.40, 1.66), (3.52, 1.42), (3.05, .50)]
slab(side, -1.12, 1.12)
slab([(-1.90, 1.86), (-1.86, 2.07), (.95, 2.07), (3.12, 1.70), (3.05, 1.60), (.9, 1.95)], -1.24, 1.24)     # deck edge beside the tracks
tube(2, [((0, -.02, 2.05), 1.06), ((0, -.02, 2.13), 1.04)], 20)                                          # turret ring
for x in (-.62, .62):                                    # headlights, tow eyes, engine grilles
    tube(1, [((x, -2.42, 1.86), .085), ((x, -2.25, 1.86), .07)], 8, mat='glass')
    box((x, -3.10, 1.0), (.10, .22, .20)); box((x, 3.52, 1.05), (.10, .24, .20))
bar((-.42, -2.95, 1.25), (-.05, -2.16, 1.97), .05, mat='steel'); bar((.42, -2.95, 1.25), (.05, -2.16, 1.97), .05, mat='steel')   # gun rest, folded
bar((-.30, -2.66, 1.52), (.30, -2.66, 1.52), .04, mat='steel')
def deck(y): return 2.08 - (y - .95) * .42 / 2.45
for x0, x1, y0, y1 in ((-.95, -.30, 1.25, 2.15), (.30, .95, 1.25, 2.15), (-.95, .95, 2.35, 3.15)):
    loft([[(x0, y0, deck(y0) + h), (x1, y0, deck(y0) + h), (x1, y1, deck(y1) + h), (x0, y1, deck(y1) + h)] for h in (-.02, .035)], mat='louvre')
box((-.02, 1.75, deck(1.75) + .03), (.46, .80, .06))

# running gear of one side; the other side is its mirror image
P = []                                                   # track line: idler, ground, sprocket
def arc(c, r, a0, a1, n): P.extend((c[0] + r * np.cos(t), c[1] + r * np.sin(t)) for t in np.radians(np.linspace(a0, a1, n)))
arc((-2.86, 1.44), .50, 90, 214, 9); arc((-1.55, 1.10), 1.04, 234, 270, 5); P.append((2.0, .06)); arc((2.86, .98), .63, 292, 432, 10)
P += [(2.2, 1.77), (1.2, 1.90), (-.6, 1.96)]
P = np.array(P); L = np.r_[0, np.cumsum(np.linalg.norm(np.roll(P, -1, 0) - P, axis=1))]; Q = np.vstack([P, P[:1]])
LINKS = 60; IN, OUTX = 1.13, 1.67
def at(s): return np.array([np.interp(s % L[-1], L, Q[:, k]) for k in (0, 1)])
for k in range(LINKS):                                   # one link: plate with the fat rounded grouser of the Char B1's track
    a, b = at((k - .5) * L[-1] / LINKS), at((k + .5) * L[-1] / LINKS); m = (a + b) / 2; d = (b - a) / np.linalg.norm(b - a)
    o = np.array([d[1], -d[0]])                        # outward
    h = np.linalg.norm(b - a) / 2
    prof = [(-h * 1.03, -.02), (h * 1.03, -.02), (h * .62, .075), (-h * .62, .075)]
    R = []
    for x, q in ((IN, .75), (IN + .07, 1), (OUTX - .07, 1), (OUTX, .75)):
        R.append([(x, *(m + d * u * (q if v > 0 else 1) + o * v * (q if v > 0 else 1))) for u, v in prof])
    loft(R, mat='track', kind='link')
slab([tuple(q) for q in P], 1.12, 1.24, mat='dark', kind='side')                                            # hull wall behind the wheels, right up to the track
skirt = [(-2.98, 1.74), (-3.00, 1.10), (-1.25, .30), (2.20, .30), (2.08, 1.60), (1.35, 1.72), (-.6, 1.80)]
loft([[(x, y, z) for y, z in skirt] for x in (1.14, 1.66)] + [[(1.70, y + .03 * np.sign(-.4 - y), z + .03 * np.sign(1. - z)) for y, z in skirt]], kind='side')
for c, r in (((-2.86, 1.44), .43), ((2.86, .98), .55)):  # idler and sprocket: rim, dish, hub
    tube(0, [((1.20, *c), r), ((1.58, *c), r), ((1.58, *c), r * .80), ((1.51, *c), r * .74), ((1.51, *c), r * .34), ((1.62, *c), r * .26)], 14, kind='side')
for y in np.linspace(-1.55, 2.15, 9): tube(0, [((1.22, y, .23), .16), ((1.60, y, .23), .16)], 8, turn=.39, mat='rubber', kind='side')
for y, z in ((-1.0, 1.12), (.55, 1.12)): box((1.71, y, z), (.05, .12, .16), mat='dark', kind='side')          # mud slots
for y in (-.55, .45, 1.45): tube(0, [((1.69, y, .52), .085), ((1.74, y, .52), .06)], 8, kind='side')
g = [(-.75, 2.13), (.95, 2.10), (2.3, 1.93), (3.25, 1.70)]                                                   # plate over the track
slab(g + [(y, z + .035) for y, z in g[::-1]], 1.08, 1.68, kind='side')
for y in (1.25, 1.65, 2.05, 2.45): box((1.36, y, deck(y) + .14), (.40, .28, .13), mat='louvre', kind='side')  # exhaust and louvres
bar((1.60, .95, 2.24), (1.60, 2.75, 1.96), .045, kind='side'); bar((1.60, .95, 2.24), (1.60, .95, 2.10), .045, kind='side')
bar((1.60, 2.75, 1.96), (1.60, 2.75, 1.80), .045, kind='side'); box((1.36, -.15, 2.24), (.42, .80, .17), kind='side')

# turret: cast front, welded sides leaning inward, long bustle hanging over the engine deck
base = [(.55, -1.42, 2.13), (.93, -1.02, 2.13), (1.06, -.20, 2.13), (1.04, .78, 2.14), (.97, 1.90, 2.32)]
mid = [(.52, -1.40, 2.50), (.86, -1.00, 2.52), (.98, -.20, 2.52), (.96, .78, 2.52), (.91, 1.90, 2.56)]
roof = [(.42, -1.20, 2.82), (.70, -.88, 2.88), (.80, -.20, 2.90), (.79, .78, 2.88), (.79, 1.82, 2.86)]
def both(r): return [p for p in r] + [(-x, y, z) for x, y, z in r[::-1]]
loft([both(base), both(mid), both(roof)], bone=TURRET)
tube(2, [((.34, .42, 2.86), .37), ((.34, .42, 3.05), .35), ((.34, .42, 3.05), .27), ((.34, .42, 3.13), .20)], 12, bone=TURRET)   # cupola
for a in np.arange(6) * np.pi / 3 + .3: box((.34 + .36 * np.cos(a), .42 + .36 * np.sin(a), 2.99), (.11, .11, .08), mat='dark', bone=TURRET)
tube(2, [((-.36, -.05, 2.86), .30), ((-.36, -.05, 2.945), .28)], 12, bone=TURRET); box((-.36, .27, 2.93), (.24, .06, .05), mat='steel', bone=TURRET)
tube(2, [((.0, -.78, 2.84), .13), ((.0, -.78, 2.95), .11)], 8, bone=TURRET)
for s in (1, -1):
    for z in (2.40, 2.52, 2.64): tube(1, [((s * (1.10 - (z - 2.4) * .3), .62, z), .05), ((s * (1.10 - (z - 2.4) * .3), .67, z), .062), ((s * (1.10 - (z - 2.4) * .3), 1.03, z), .062), ((s * (1.10 - (z - 2.4) * .3), 1.08, z), .05)], 6, bone=TURRET)   # three tubes
    bar((s * .72, 1.86, 2.72), (s * .72, 2.06, 2.56), .035, mat='steel', bone=TURRET); bar((s * .72, 2.06, 2.56), (s * .72, 1.95, 2.42), .035, mat='steel', bone=TURRET)
    box((s * .86, -.93, 2.72), (.07, .12, .07), bone=TURRET); box((s * .80, 1.55, 2.78), (.06, .12, .07), bone=TURRET)
bar((-.72, 2.06, 2.56), (.72, 2.06, 2.56), .03, mat='steel', bone=TURRET); box((0, 1.93, 2.56), (.70, .10, .28), bone=TURRET)
bar((-.72, 1.45, 2.80), (-.72, 1.45, 3.75), .022, mat='dark', bone=TURRET)                                 # aerial

# the Panhard's round flag, as a thin plate of its own on each side, the same size on the map as there
FLAGR = 4.06 / SCALE; corner = [np.array(q) for q in (mid[2], mid[3], roof[2])]
fn = np.cross(corner[1] - corner[0], corner[2] - corner[0]); fn /= np.linalg.norm(fn); fn *= np.sign(fn[0])
fup = np.array([0, 0, 1.]) - fn * fn[2]; fup /= np.linalg.norm(fup)
FLAGC = corner[0] + fn * .02 + np.array([0, .30, 0]) + fup * .185
for s in (1, -1):
    m, (nn, uu) = np.array([s, 1, 1]), (fn * (s, 1, 1), fup * (s, 1, 1)); ri = np.cross(uu, nn)
    ring = [ri * np.cos(a) * FLAGR + uu * np.sin(a) * FLAGR for a in np.arange(20) * np.pi / 10]
    loft([[FLAGC * m - nn * .04 + q for q in ring], [FLAGC * m + q for q in ring]], caps=(False, True), mat='flag', bone=TURRET, kind='flag')

# gun: boxy mantlet, long barrel with its collar, two-chamber muzzle brake
def sq(y, w, z0, z1, c): return [(x, y, z) for x, z in ((-w + c, z0), (w - c, z0), (w, z0 + c), (w, z1 - c), (w - c, z1), (-w + c, z1), (-w, z1 - c), (-w, z0 + c))]
loft([sq(-1.20, .52, 2.18, 2.78, .10), sq(-1.55, .52, 2.18, 2.78, .10), sq(-1.72, .40, 2.27, 2.68, .11)], bone=GUN)
Z = 2.47; tube(1, [((0, y, Z), r) for y, r in ((-1.66, .25), (-1.80, .235), (-1.90, .165), (-3.4, .145), (-5.65, .115), (-5.72, .165), (-6.12, .165), (-6.24, .10), (-6.34, .10))], 10, bone=GUN)
for y in (-6.40, -6.62, -6.84): tube(1, [((0, y + .05, Z), .15), ((0, y - .05, Z), .15)], 10, bone=GUN)
tube(1, [((0, -6.34, Z), .085), ((0, -6.86, Z), .085)], 6, mat='dark', bone=GUN)
for z in (-.12, .12): box((0, -6.62, Z + z), (.10, .5, .045), bone=GUN)
tube(1, [((0, -6.88, Z), .10), ((0, -6.90, Z), .095)], 10, mat='dark', bone=GUN)

# ---- normals: smooth within 40 degrees, hard beyond ----
def shade(v, t):
    fn = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]); ar = np.linalg.norm(fn, axis=1); ok = ar > 1e-9; t, fn, ar = t[ok], fn[ok], ar[ok]
    u = fn / ar[:, None]; out = {}; V, NO, T = [], [], []
    key = [tuple(x) for x in v.round(5)]; near = {}
    for i, q in enumerate(t):
        for c in q: near.setdefault(key[c], []).append(i)
    for i, q in enumerate(t):
        r = []
        for c in q:
            s = [j for j in near[key[c]] if u[j] @ u[i] > .766]; n = fn[s].sum(0); n /= np.linalg.norm(n)
            k = key[c] + tuple(n.round(3))
            if k not in out: out[k] = len(V); V.append(v[c]); NO.append(n)
            r.append(out[k])
        T.append(r)
    return np.array(V), np.array(NO), np.array(T)
def place(v): return v * SCALE + np.array([0, BACK, 0])

# models to unwrap once: every one-off part, one side's running gear, a single link
prot, inst = [], []                                      # (V, NO, T, MAT, BONE); (index, V, NO, flip)
link = None
for v, t, m, b, kind in parts:
    V, NO, T = shade(place(v), t)
    if kind == 'link':
        if link is None: link = len(prot); prot.append((V, NO, T, m, b))
        i = link; ref = prot[link]
        assert len(v) == 16                              # every link has the same corners in the same order
    else: i = len(prot); prot.append((V, NO, T, m, b))
    inst.append((i, v, kind, t))
off = np.cumsum([0] + [len(p[0]) for p in prot])
Va = np.vstack([p[0] for p in prot]); Na = np.vstack([p[1] for p in prot]); Ta = np.vstack([p[2] + o for p, o in zip(prot, off)])
Ma = np.concatenate([np.full(len(p[2]), p[3]) for p in prot]); Pa = np.concatenate([np.full(len(p[2]), i) for i, p in enumerate(prot)])

Vx = Va.copy(); fl = np.isin(np.searchsorted(off, np.arange(len(Va)), 'right') - 1, [i for i, p in enumerate(prot) if p[3] == MATS.index('flag')])
Vx[fl] *= 3.                                             # the flags get three times the texels
atl = xatlas.Atlas(); atl.add_mesh(Vx.astype(np.float32), Ta.astype(np.uint32), Na.astype(np.float32))
po = xatlas.PackOptions(); po.resolution = SIZE; po.padding = 2; po.create_image = False
atl.generate(pack_options=po); vm, T2, UV = atl[0]; T2 = T2.astype(int)
print('atlas', atl.width, atl.height, 'charts', atl.chart_count, 'pages', atl.atlas_count, 'use', round(atl.utilization, 2)); assert atl.atlas_count == 1
SV, SN = Va[vm], Na[vm]
vpart = np.searchsorted(off, vm, 'right') - 1; tpart = Pa

# ---- the whole tank: every instance, with the shared texture places ----
FV, FN, FU, FT, FB, FM = [], [], [], [], [], []; n0 = 0
def emit(V, NO, U, T, b, m, flip=False):
    global n0
    if flip: V, NO, T = V * (-1, 1, 1), NO * (-1, 1, 1), T[:, ::-1]
    FV.append(V); FN.append(NO); FU.append(U); FT.append(T + n0); FB.append(np.full(len(V), b)); FM.append(np.full(len(T), m)); n0 += len(V)
v0 = next(v for v, t, m, b, k in parts if k == 'link')
def frame(v):                                            # a link's own axes, from its plate
    w = place(v); o = w.mean(0); e = w[1] - w[0]; e /= np.linalg.norm(e); return o, np.stack([(1., 0, 0), e, np.cross((1., 0, 0), e)])
o0, F0 = frame(v0)
for i, v, kind, t in inst:
    vs = np.flatnonzero(vpart == i); re = -np.ones(len(vm), int); re[vs] = np.arange(len(vs)); T = re[T2[tpart == i]]; V, NO = SV[vs], SN[vs]
    if kind == 'link': o, F = frame(v); V, NO = (V - o0) @ F0.T @ F + o, NO @ F0.T @ F
    for fl in ((False, True) if kind in ('side', 'link') else (False,)): emit(V, NO, UV[vs], T, prot[i][4], prot[i][3], fl)
FV, FN, FU, FT, FB, FM = np.vstack(FV), np.vstack(FN), np.vstack(FU), np.vstack(FT), np.concatenate(FB), np.concatenate(FM)
print(len(FV), 'vertices', len(FT), 'triangles', FV.min(0).round(1), FV.max(0).round(1))

# ---- where each texel lies on the model ----
pos = np.zeros((SIZE, SIZE, 3)); nor = np.zeros((SIZE, SIZE, 3)); mat = np.full((SIZE, SIZE), -1); px = UV * SIZE
def raster(P, shape, grow):
    "Yields the pixels and barycentric weights of each triangle."
    H, W = shape
    for k, (a, b, c) in enumerate(P):
        d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
        if abs(d) < 1e-9: continue
        x0, x1 = int(max(min(a[0], b[0], c[0]) - grow, 0)), int(min(max(a[0], b[0], c[0]) + grow + 1, W))
        y0, y1 = int(max(min(a[1], b[1], c[1]) - grow, 0)), int(min(max(a[1], b[1], c[1]) + grow + 1, H))
        if x1 <= x0 or y1 <= y0: continue
        X, Y = np.meshgrid(np.arange(x0, x1) + .5, np.arange(y0, y1) + .5)
        u = ((b[1] - c[1]) * (X - c[0]) + (c[0] - b[0]) * (Y - c[1])) / d
        w = ((c[1] - a[1]) * (X - c[0]) + (a[0] - c[0]) * (Y - c[1])) / d
        m = (u >= -1e-4) & (w >= -1e-4) & (u + w <= 1.0001)
        if m.any(): yield k, Y[m].astype(int), X[m].astype(int), np.stack([u[m], w[m], 1 - u[m] - w[m]], 1)
prt = np.full((SIZE, SIZE), -1)
for k, y, x, w in raster(px[T2], (SIZE, SIZE), 0):
    pos[y, x] = w @ SV[T2[k]]; nor[y, x] = w @ SN[T2[k]]; mat[y, x] = Ma[k]; prt[y, x] = Pa[k]
on = mat >= 0; Pp = pos[on]; Pn = nor[on]; Pn /= np.maximum(np.linalg.norm(Pn, axis=1, keepdims=True), 1e-9); Pm = mat[on]

# ---- soft shadow in corners: how much open sky each texel sees, from 60 directions ----
seen, tot = np.zeros(len(Pp)), np.zeros(len(Pp)); R = 320; C = np.array([0, -30., 40]); r = 165.0
for k in range(60):
    z = 1 - 1.55 * (k + .5) / 60; a = k * 2.39996; d = np.array([np.sqrt(1 - z * z) * np.cos(a), np.sqrt(1 - z * z) * np.sin(a), z])
    e1 = np.cross(d, (0, 0, 1) if abs(z) < .9 else (1, 0, 0)); e1 /= np.linalg.norm(e1); e2 = np.cross(d, e1); B = np.stack([e1, e2, d])
    q = (FV - C) @ B.T; s = np.c_[(q[:, :2] / r + 1) * R / 2, q[:, 2]]; zb = np.full((R, R), -1e9)
    for i, y, x, w in raster(s[FT][:, :, :2], (R, R), 0): zb[y, x] = np.maximum(zb[y, x], w @ s[FT[i], 2])
    h = (Pp - C + Pn * 1.1) @ B.T; ix = ((h[:, :2] / r + 1) * R / 2).astype(int).clip(0, R - 1)
    c = np.maximum(Pn @ d, 0) * (1.3 if z > 0 else .5); seen += c * (h[:, 2] > zb[ix[:, 1], ix[:, 0]] - 1.1); tot += c
ao = np.where(tot > 0, seen / np.maximum(tot, 1e-9), .4)

# ---- paint ----
rng = np.random.RandomState(44)
def noise(cell):
    "Smooth 3D noise read at every texel, so that it runs on across seams."
    G = rng.rand(64, 64, 64); q = Pp / cell + 20; i = np.floor(q).astype(int); fr = q - i; fr = fr * fr * (3 - 2 * fr); o = 0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                w = np.prod(np.where([dx, dy, dz], fr, 1 - fr), axis=1)
                o = o + w * G[(i[:, 0] + dx) % 64, (i[:, 1] + dy) % 64, (i[:, 2] + dz) % 64]
    return o - .5
c = np.array([PAINT[m] for m in MATS], float)[Pm]
c *= (1 + .22 * noise(14) + .20 * noise(4) + .16 * noise(1.2))[:, None]                        # uneven, worn paint
main = Pm == MATS.index('paint'); trk = Pm == MATS.index('track')
X, Y, Zp = Pp[:, 0] / SCALE, (Pp[:, 1] - BACK) / SCALE, Pp[:, 2] / SCALE                       # texels in metres
face = main & (np.abs(X) > 1.685) & (np.abs(Pn[:, 0]) > .7) & (Zp < 1.9)                       # the side armour's plate joints and bolts
def line(m, d, w=.020): c[m & (np.abs(d) < w)] *= .55
line(face, Zp - .66); line(face & (Zp > .66), Y + 1.45); line(face & (Zp > .66), Y - 1.25)
door = face & (Y > -.55) & (Y < .15) & (Zp > .82) & (Zp < 1.56); line(door, Y + .53); line(door, Y - .13); line(door, Zp - .84); line(door, Zp - 1.54)
for zz in (.40, .60, .74, 1.60):
    b = face & (np.hypot((Y + 9) % .42 - .21, Zp - zz) < .026); c[b] = c[b] * .6 + 40
lou = Pm == MATS.index('louvre'); c[lou & ((Y * 9) % 1 < .45)] *= .45                          # grille slats
low = np.clip((26 - Pp[:, 2]) / 26, 0, 1) * (.75 + noise(5)); dust = np.clip(low * .55, 0, .5); dust[trk] = .12 + .12 * noise(2)[trk]
c = c * (1 - dust[:, None]) + np.array((126, 108, 78)) * dust[:, None]                         # road dust, thicker near the ground
chip = main & (noise(1.6) + noise(.8) > .52); c[chip] = c[chip] * .55 + 30                     # chipped spots
shadow = .42 + .66 * ao
o1 = (Pp - o0) @ F0.T; top = trk & (np.abs(o1[:, 2]) > 0)                                      # links share one skin: dark roots, worn crowns
out = np.sign((place(v0)[2] - place(v0)[1]) @ F0[2]) * o1[:, 2]; k = np.clip((out - out[trk].min()) / np.ptp(out[trk]), 0, 1)
shadow[trk] = (.45 + .75 * k)[trk]
c *= shadow[:, None]

# the flags: the Panhard's, as the game shows it (panhard_flag.py)
for s in (1, -1):
    pic = np.asarray(Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'panhard_flag_%s.png' % ('left' if s > 0 else 'right')))).astype(float)
    nn, uu = fn * (s, 1, 1), fup * (s, 1, 1); q = (Pp - place(FLAGC * (s, 1, 1))) / SCALE / FLAGR
    here = (Pm == MATS.index('flag')) & (Pp[:, 0] * s > 0); g = np.stack([q @ np.cross(uu, nn), -(q @ uu)], 1)[here]
    g /= np.maximum(np.linalg.norm(g, axis=1) / .97, 1)[:, None]                               # the rim takes the colour just inside it
    ix = ((g / 1.02 + 1) / 2 * len(pic)).astype(int); c[here] = pic[ix[:, 1], ix[:, 0], :3]; print('flag texels', here.sum())

img = np.zeros((SIZE, SIZE, 3)); img[on] = c; have = on.copy()
for _ in range(6):                                                                             # bleed past the seams
    s = np.zeros_like(img); n = np.zeros((SIZE, SIZE))
    for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        h = np.roll(have, (dy, dx), (0, 1)); s += np.roll(img, (dy, dx), (0, 1)) * h[..., None]; n += h
    new = ~have & (n > 0); img[new] = s[new] / n[new][:, None]; have |= new
img[~have] = np.array(PAINT['paint']) * .7
os.makedirs(OUT, exist_ok=True)
ddswrite.save(Image.fromarray(img.clip(0, 255).astype(np.uint8)).convert('RGBA'), os.path.join(OUT, 'arl44.dds'), 'DXT3')

# ---- put it on the Tiger's skeleton, in pieces of at most MAXV vertices, each on one bone ----
data = N.Data(); data.read(io.BytesIO(open(NIF, 'rb').read())); root = data.roots[0]
holder, old = [(b, c) for b in root.tree() if isinstance(b, N.NiNode) for c in b.children if isinstance(c, N.NiTriShape)][0]
assert len([b for b in root.tree() if isinstance(b, N.NiTriBasedGeom)]) == 1
si = old.skin_instance; sd = si.data; od = old.data; nb = si.num_bones
names = {b'Dummy_Tank_Body': HULL, b'Dummy_Tank_Turret': TURRET, b'Dummy_Tank_Cannon': GUN}
K = {}
for b, sk in zip(si.bones, sd.bone_list):                # vertex -> model at rest, the same for every bone
    if b.name in names: K[names[b.name]] = np.array((sk.get_transform() * b.get_transform(root)).as_list())
assert len(K) == 3 and all(np.abs(K[b] - K[0]).max() < .02 for b in K), 'the bones do not agree at rest'
inv = np.linalg.inv(K[0]); LV = (np.c_[FV, np.ones(len(FV))] @ inv)[:, :3]; LN = FN @ inv[:3, :3]
if np.linalg.det(inv[:3, :3]) < 0: FT = FT[:, ::-1]
pieces = []
def cut(t):
    if len(np.unique(FT[t])) <= MAXV: pieces.append(t); return
    y = FV[FT[t]].mean(1)[:, 1]; m = np.median(y); cut(t[y <= m]); cut(t[y > m])
for b in range(3): cut(np.flatnonzero(FB[FT[:, 0]] == b))
for p in old.properties:
    if isinstance(p, N.NiTexturingProperty): p.base_texture.source.file_name = b'arl44.dds'
new = []
for k, p in enumerate(pieces):
    used = np.unique(FT[p]); re = -np.ones(len(FV), int); re[used] = np.arange(len(used)); bone = FB[used[0]]
    s = N.NiTriShape(); s.name = b'ARL44' + (b'_%d' % k if k else b''); s.flags = old.flags
    s.translation = old.translation; s.rotation = old.rotation; s.scale = old.scale
    s.num_properties = old.num_properties; s.properties.update_size()
    for i, pr in enumerate(old.properties): s.properties[i] = pr
    d = N.NiTriShapeData(); d.num_vertices = len(used); d.has_vertices = True; d.vertices.update_size()
    d.has_normals = True; d.normals.update_size(); d.num_uv_sets = 1; d.uv_sets.update_size(); d.consistency_flags = od.consistency_flags
    for i, vi in enumerate(used):
        d.vertices[i].x, d.vertices[i].y, d.vertices[i].z = map(float, LV[vi]); d.normals[i].x, d.normals[i].y, d.normals[i].z = map(float, LN[vi])
        d.uv_sets[0][i].u, d.uv_sets[0][i].v = map(float, FU[vi])
    d.set_triangles([tuple(map(int, re[t])) for t in FT[p]]); d.update_center_radius(); s.data = d
    ns = N.NiSkinInstance(); ns.skeleton_root = si.skeleton_root; ns.num_bones = nb; ns.bones.update_size()
    nd = N.NiSkinData(); nd.skin_transform = sd.skin_transform; nd.num_bones = nb; nd.has_vertex_weights = 1; nd.bone_list.update_size()
    for j, b in enumerate(si.bones):
        ns.bones[j] = b; o, n = sd.bone_list[j], nd.bone_list[j]; n.skin_transform = o.skin_transform
        n.num_vertices = len(used) if names.get(b.name) == bone else 0; n.vertex_weights.update_size()
        for i, w in enumerate(n.vertex_weights): w.index = i; w.weight = 1.0
        n.bounding_sphere_radius = 0.
        if n.num_vertices:                               # bounds of the piece, in the bone's own axes
            q = np.c_[LV[used], np.ones(len(used))] @ np.array(o.get_transform().as_list()); m = (q.min(0) + q.max(0)) / 2
            n.bounding_sphere_offset.x, n.bounding_sphere_offset.y, n.bounding_sphere_offset.z = map(float, m[:3])
            n.bounding_sphere_radius = float(np.linalg.norm(q[:, :3] - m[:3], axis=1).max())
    ns.data = nd; s.skin_instance = ns
    s.update_skin_partition(maxbonesperpartition=4, maxbonespervertex=4, stripify=False, padbones=True); new.append(s)
kids = [q for q in holder.children if q is not old] + new
holder.num_children = len(kids); holder.children.update_size()
for i, q in enumerate(kids): holder.children[i] = q
for q in root.tree():                                    # muzzle flash at the end of the new gun
    if isinstance(q, N.NiNode) and q.name == b'EFFECT_WEAPON_PANZER_FIRE':
        q.translation.x, q.translation.y, q.translation.z = 0., -6.9 * SCALE + BACK, Z * SCALE
b = io.BytesIO(); data.write(b); open(os.path.join(OUT, 'arl44.nif'), 'wb').write(b.getvalue())
chk = N.Data(); chk.read(io.BytesIO(b.getvalue()))
print('pieces', [(q.name.decode(), q.data.num_vertices, q.data.num_triangles) for q in chk.roots[0].tree() if isinstance(q, N.NiTriShape)])
