"""Geometry of the Air Transport airfield: a small WWII transport airfield with a twin-engine transport of the
C-47 / DC-3 kind (built by both sides in the war: the Douglas C-47 and the licence-built Showa / Nakajima L2D),
an arched hangar, a control tower and cargo. No national markings, so it fits every nation.

Model units = NIF units (art fScale 2.64 like the Airbase). x along the runway, y back (+y = away from the camera),
z up, ground z = 0. build(variant) -> dict(obj=(V, T, UV), ground=(V, T, UV), shadow=(V, T)) where UV is in texture
space (0..1, v = 0 top). Texture 512 x 512: top half = the ground seen from above, bottom half = material patches."""
import numpy as np

X0, X1, Y0, Y1 = -74.0, 74.0, -39.0, 35.0          # ground area = top half of the texture
TEX = 512
GROUND_Z = 0.6

# material patches in the bottom half, pixel rectangles (x, y, w, h) in the 512 x 512 image
P = {}
def _row(y, names, widths):
    x = 0
    for n, w in zip(names, widths): P[n] = (x, y, w, 64); x += w
_row(256, ['fuselage', 'wing_top', 'wing_bottom', 'metal', 'tire'], [256, 64, 64, 64, 64])
_row(320, ['hangar_wall', 'hangar_roof', 'hangar_front', 'tower_wall', 'glass', 'roof_dark', 'concrete'], [64, 64, 128, 64, 64, 64, 64])
_row(384, ['crate', 'drum', 'tarp', 'truck', 'sock', 'pole', 'tent', 'tent_front'], [64] * 8)
_row(448, ['prop', 'cowl', 'door_dark', 'tail', 'truck_cab', 'grass_side', 'drum_top', 'spare'], [64] * 8)

def uv(mat, s, t):
    "s, t in 0..1 inside the patch (t = 0 bottom, 1 top) -> texture uv, 2 px margin."
    x, y, w, h = P[mat]; s = np.clip(np.asarray(s, float), 0, 1); t = np.clip(np.asarray(t, float), 0, 1)
    m = 2.0
    return np.c_[(x + m + s * (w - 2 * m)) / TEX, (y + m + (1 - t) * (h - 2 * m)) / TEX]

class Mesh:
    def __init__(s): s.V, s.T, s.UV = [], [], []; s.n = 0
    def add(s, v, t, uvs):
        v = np.asarray(v, float).reshape(-1, 3); s.V.append(v); s.T.append(np.asarray(t, int).reshape(-1, 3) + s.n)
        s.UV.append(np.asarray(uvs, float).reshape(-1, 2)); s.n += len(v)
    def extend(s, other, R=None, off=(0, 0, 0)):
        V, T, UV = other.arrays()
        if R is not None: V = V @ np.asarray(R).T
        s.add(V + np.asarray(off), T, UV)
    def arrays(s):
        if not s.V: return np.zeros((0, 3)), np.zeros((0, 3), int), np.zeros((0, 2))
        return np.vstack(s.V), np.vstack(s.T), np.vstack(s.UV)

def rotz(deg):
    a = np.radians(deg); return np.array([[np.cos(a), -np.sin(a), 0], [np.sin(a), np.cos(a), 0], [0, 0, 1]])
def roty(deg):
    a = np.radians(deg); return np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]])

def quad(M, a, b, c, d, mat, st=((0, 0), (1, 0), (1, 1), (0, 1))):
    st = np.array(st, float); M.add([a, b, c, d], [(0, 1, 2), (0, 2, 3)], uv(mat, st[:, 0], st[:, 1]))

def box(M, c, size, mat, top=None, bottom=False, side_mats=None, tile=None):
    "Axis-aligned box. side_mats: (front -y, right +x, back +y, left -x). tile: (s, t) repeats are not possible in an atlas, so patches stretch."
    cx, cy, cz = c; sx, sy, sz = np.array(size, float) / 2
    x0, x1, y0, y1, z0, z1 = cx - sx, cx + sx, cy - sy, cy + sy, cz - sz, cz + sz
    sm = side_mats or (mat, mat, mat, mat)
    quad(M, (x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1), sm[0])
    quad(M, (x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1), sm[1])
    quad(M, (x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1), sm[2])
    quad(M, (x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1), sm[3])
    quad(M, (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), top or mat)
    if bottom: quad(M, (x0, y1, z0), (x1, y1, z0), (x1, y0, z0), (x0, y0, z0), mat)

def cyl(M, a, b, r, mat, n=10, caps=(True, True), cap_mat=None, r2=None, smooth=True):
    a = np.array(a, float); b = np.array(b, float); d = b - a; h = np.linalg.norm(d); d /= h
    e1 = np.cross(d, (0, 0, 1) if abs(d[2]) < .9 else (1, 0, 0)); e1 /= np.linalg.norm(e1); e2 = np.cross(d, e1)
    r2 = r if r2 is None else r2; ang = np.linspace(0, 2 * np.pi, n + 1)
    lo = np.array([a + r * (np.cos(t) * e1 + np.sin(t) * e2) for t in ang]); hi = np.array([b + r2 * (np.cos(t) * e1 + np.sin(t) * e2) for t in ang])
    if smooth:
        V = np.vstack([lo, hi]); s = np.r_[ang, ang] / (2 * np.pi); t = np.r_[np.zeros(n + 1), np.ones(n + 1)]
        T = [(i, i + 1, n + 1 + i + 1) for i in range(n)] + [(i, n + 1 + i + 1, n + 1 + i) for i in range(n)]
        M.add(V, T, uv(mat, s, t))
    else:
        for i in range(n): quad(M, lo[i], lo[i + 1], hi[i + 1], hi[i], mat)
    cm = cap_mat or mat
    for c, rg, up in ((a, lo[:-1], False), (b, hi[:-1], True)):
        if not (caps[1] if up else caps[0]): continue
        V = np.vstack([rg, [c]]); ss = np.r_[.5 + .5 * np.cos(ang[:-1]), .5]; tt = np.r_[.5 + .5 * np.sin(ang[:-1]), .5]
        T = [(i, (i + 1) % n, n) for i in range(n)] if up else [((i + 1) % n, i, n) for i in range(n)]
        M.add(V, T, uv(cm, ss, tt))

def plate(M, pts_top, thick, mat_top, mat_bot, edge_mat=None, up=(0, 0, 1)):
    "A flat convex polygon with thickness: wings, tailplanes, fin. The face towards `up` gets mat_top."
    pts = np.array(pts_top, float); n = len(pts)
    nrm = np.cross(pts[1] - pts[0], pts[2] - pts[0]); nrm /= np.linalg.norm(nrm)
    if nrm @ np.asarray(up, float) < 0: pts = pts[::-1].copy(); nrm = -nrm
    top = pts + nrm * thick / 2; bot = pts - nrm * thick / 2
    # planar uv over the polygon's bounding box in its own plane
    e1 = pts[1] - pts[0]; e1 /= np.linalg.norm(e1); e2 = np.cross(nrm, e1)
    s = (pts - pts[0]) @ e1; t = (pts - pts[0]) @ e2; s = (s - s.min()) / np.ptp(s); t = (t - t.min()) / max(np.ptp(t), 1e-6)
    M.add(top, [(0, i, i + 1) for i in range(1, n - 1)], uv(mat_top, s, t))
    M.add(bot, [(0, i + 1, i) for i in range(1, n - 1)], uv(mat_bot, s, t))
    em = edge_mat or mat_bot
    for i in range(n):
        j = (i + 1) % n; quad(M, bot[i], bot[j], top[j], top[i], em)

# ---------------------------------------------------------------- the transport
def transport(door_open=False, size=0.85):
    """Twin-engine transport, nose along +x, sitting on its tailwheel (nose up). Length about 30 units.
    Shape follows the C-47 / DC-3 family in general proportions; drawn from scratch, no markings."""
    M = Mesh(); L = 30.0; DZ = 2.6                                    # DZ lifts the fuselage clear of the wheels
    # fuselage: sections along x (0 = tail tip, 1 = nose), radius and centre height
    tab = [(0.00, .25, 3.2), (.06, .55, 2.95), (.15, 1.05, 2.55), (.30, 1.6, 2.15), (.45, 1.95, 2.0), (.60, 2.05, 2.0),
           (.75, 2.05, 2.0), (.85, 1.95, 2.05), (.91, 1.75, 2.0), (.95, 1.45, 1.95), (.98, 1.0, 1.85), (1.0, .35, 1.8)]
    k = np.array(tab); ns = 14; nr = 14
    xs = np.linspace(0, 1, ns); rad = np.interp(xs, k[:, 0], k[:, 1]); zc = np.interp(xs, k[:, 0], k[:, 2]) + DZ
    ang = np.linspace(0, 2 * np.pi, nr + 1)                          # 0 = bottom, going up the left (+y) side
    V, S, Tt = [], [], []
    for i, x in enumerate(xs):
        for a in ang:
            ry = rad[i] * 1.07; rz = rad[i] * 1.16                    # a little taller than wide
            V.append((x * L - L / 2, ry * np.sin(a), zc[i] - rz * np.cos(a))); S.append(x); Tt.append(a / (2 * np.pi))
    T = []
    for i in range(ns - 1):
        for j in range(nr):
            a0 = i * (nr + 1) + j; a1 = a0 + nr + 1
            T += [(a0, a1, a1 + 1), (a0, a1 + 1, a0 + 1)]
    T = [(a, c, b) for a, b, c in T]                                  # outward winding
    M.add(V, T, uv('fuselage', np.array(S), 1 - np.array(Tt)))
    # wings: low wing, slight dihedral, tapered
    xr = .60 * L - L / 2                                              # leading edge at the root
    root, tip, span = 6.6, 2.4, 22.5
    for side in (1, -1):
        zr = zc[7] - 1.5
        pts = [(xr, side * 1.6, zr), (xr - root, side * 1.6, zr), (xr - 2.6 - tip, side * span, zr + 1.6), (xr - 2.6, side * span, zr + 1.6)]
        if side < 0: pts = pts[::-1]
        plate(M, pts, .7, 'wing_top', 'wing_bottom', edge_mat='cowl')
        # engine nacelle and propeller
        ey = side * 7.0; ez = zr + .9
        cyl(M, (xr - 4.8, ey, ez - .1), (xr + 1.0, ey, ez), 1.15, 'cowl', n=10, caps=(True, False), r2=1.35)
        cyl(M, (xr + 1.0, ey, ez), (xr + 2.4, ey, ez), 1.35, 'cowl', n=10, caps=(False, True), cap_mat='metal', r2=1.2)
        cyl(M, (xr + 2.4, ey, ez), (xr + 3.0, ey, ez), .45, 'metal', n=6, r2=.15)
        for b in range(3):                                            # three-blade propeller
            a = np.radians(30 + 120 * b); d = np.array([0, np.cos(a), np.sin(a)])
            c = np.array([xr + 2.6, ey, ez]) + d * 2.1
            e = np.cross(d, (1, 0, 0)) * .32
            quad(M, c - d * 1.9 - e, c - d * 1.9 + e, c + d * 1.9 + e, c + d * 1.9 - e, 'prop')
            quad(M, c - d * 1.9 + e, c - d * 1.9 - e, c + d * 1.9 - e, c + d * 1.9 + e, 'prop')
        # main wheel and leg under the nacelle
        cyl(M, (xr - 1.0, ey - .45, .95), (xr - 1.0, ey + .45, .95), .95, 'tire', n=10)
        box(M, (xr - 1.0, ey, (.95 + ez) / 2), (.4, .3, ez - .95), 'metal')
    # tailplane, fin, rudder
    xt = -L / 2 + 1.0
    for side in (1, -1):
        pts = [(xt + 4.2, side * .6, 3.15 + DZ), (xt, side * .6, 3.3 + DZ), (xt + .6, side * 7.6, 3.4 + DZ), (xt + 2.8, side * 7.6, 3.4 + DZ)]
        if side < 0: pts = pts[::-1]
        plate(M, pts, .4, 'wing_top', 'wing_bottom', edge_mat='cowl')
    plate(M, [(xt + 5.5, 0, 3.6 + DZ), (xt + 3.0, 0, 8.6 + DZ), (xt + .4, 0, 8.9 + DZ), (xt - .7, 0, 3.4 + DZ)], .45, 'tail', 'tail', edge_mat='tail', up=(0, 1, 0))
    cyl(M, (xt + 1.6, -.25, 3.5), (xt + 1.6, .25, 3.5), .55, 'tire', n=8)        # tailwheel
    box(M, (xt + 1.7, 0, 4.3), (.3, .25, 1.6), 'metal')
    if door_open:                                                     # open cargo door on the left side, aft
        x0, x1 = -L / 2 + .27 * L, -L / 2 + .37 * L
        za, zb, yd = 3.3, 6.0, 2.02
        quad(M, (x1, yd, za), (x0, yd, za), (x0, yd, zb), (x1, yd, zb), 'door_dark')
        quad(M, (x0, yd, za), (x0 - .3, yd + 2.4, za), (x0 - .3, yd + 2.4, zb), (x0, yd, zb), 'wing_top')
        quad(M, (x0 - .3, yd + 2.4, za), (x0, yd, za), (x0, yd, zb), (x0 - .3, yd + 2.4, zb), 'wing_top')
    # sit on the tailwheel: nose up about 9 degrees around the main wheels
    V, T, UV = M.arrays(); piv = np.array([xr - 1.0, 0, 0.0])          # main wheels touch the ground here
    tail = np.array([xt + 1.6, 0, 3.5 - .55])                         # bottom of the tailwheel
    th = -np.degrees(np.arcsin(tail[2] / np.linalg.norm((tail - piv)[[0, 2]])))   # pitch so both touch the ground
    V = (V - piv) @ roty(th).T + piv
    V[:, 2] -= V[:, 2].min()                                          # wheels on the ground
    V *= size                                                          # overall size (length about 25.5)
    out = Mesh(); out.add(V, T, UV); return out

# ---------------------------------------------------------------- buildings and props
def hangar(M, cx, cy, w=44.0, d=26.0, h=15.0, wall=4.0, n=10):
    "Arched-roof hangar, doors facing -y (the runway). w along x, d along y."
    xs = [cx - w / 2 + w * (.5 - .5 * np.cos(np.pi * i / n)) for i in range(n + 1)]
    zs = [wall + (h - wall) * np.sin(np.pi * i / n) for i in range(n + 1)]
    y0, y1 = cy - d / 2, cy + d / 2
    for i in range(n):                                                # roof strips, front to back
        quad(M, (xs[i], y0, zs[i]), (xs[i + 1], y0, zs[i + 1]), (xs[i + 1], y1, zs[i + 1]), (xs[i], y1, zs[i]), 'hangar_roof',
             st=((i / n, 0), ((i + 1) / n, 0), ((i + 1) / n, 1), (i / n, 1)))
    xa, xb = cx - w / 2, cx + w / 2
    quad(M, (xa, y1, -3), (xa, y0, -3), (xa, y0, wall), (xa, y1, wall), 'hangar_wall')
    quad(M, (xb, y0, -3), (xb, y1, -3), (xb, y1, wall), (xb, y0, wall), 'hangar_wall')
    for y, front in ((y0, True), (y1, False)):                         # gable ends, fan from the bottom centre
        pts = [(xa, y, -3)] + [(xs[i], y, zs[i]) for i in range(n + 1)] + [(xb, y, -3)]
        c = (cx, y, -3); V = [c] + pts
        s = [(p[0] - xa) / w for p in V]; t = [(p[2] + 3) / (h + 3) for p in V]
        T = [(0, i, i + 1) for i in range(1, len(pts))]
        if front: T = [(0, j, i) for _, i, j in T]
        M.add(V, T, uv('hangar_front' if front else 'hangar_wall', s, t))

def tower(M, cx, cy):
    box(M, (cx, cy, 3.0), (9.0, 9.0, 12.0), 'tower_wall', top='roof_dark')          # two storeys, sunk 3 below ground
    box(M, (cx, cy, 10.8), (7.0, 7.0, 3.6), 'glass', top='roof_dark')               # glass cab
    box(M, (cx, cy, 12.9), (8.4, 8.4, .6), 'roof_dark')                             # roof slab
    box(M, (cx + 2.5, cy + 2.5, 16.0), (.35, .35, 5.6), 'pole')                     # radio mast
    box(M, (cx - 5.8, cy, 6.4), (2.6, 3.8, .3), 'roof_dark')                        # balcony

def windsock(M, x, y):
    cyl(M, (x, y, 0), (x, y, 10.0), .22, 'pole', n=5, caps=(False, True))
    cyl(M, (x + .1, y, 9.5), (x + 4.6, y - 1.2, 8.6), 1.0, 'sock', n=8, r2=.45, caps=(True, False))

def crates(M, x, y, layout):
    for dx, dy, dz, sx, sy, sz in layout: box(M, (x + dx, y + dy, dz + sz / 2), (sx, sy, sz), 'crate')

def drums(M, x, y, pts):
    for dx, dy in pts: cyl(M, (x + dx, y + dy, 0), (x + dx, y + dy, 2.4), .85, 'drum', n=8, caps=(False, True), cap_mat='drum_top')

def truck(M, cx, cy, deg):
    "Generic 2.5-ton cargo truck, tarp over the bed; built along +x, then turned."
    T = Mesh()
    box(T, (-2.2, 0, 2.6), (8.0, 4.4, 1.0), 'truck')                                 # bed floor and chassis
    box(T, (-2.2, 2.15, 3.8), (8.0, .2, 1.4), 'truck'); box(T, (-2.2, -2.15, 3.8), (8.0, .2, 1.4), 'truck')
    n = 6; xa, xb = -6.2, 1.8
    for i in range(n):                                                # tarp arch along the bed
        a0, a1 = np.pi * i / n, np.pi * (i + 1) / n
        p = lambda a, x: (x, 2.2 * np.cos(a), 4.0 + 2.0 * np.sin(a))
        quad(T, p(a0, xa), p(a1, xa), p(a1, xb), p(a0, xb), 'tarp')
    fan = [(xb, 2.2 * np.cos(np.pi * i / n), 4.0 + 2.0 * np.sin(np.pi * i / n)) for i in range(n + 1)]
    T.add([(xb, 0, 4.0)] + fan, [(0, i + 1, i + 2) for i in range(n)], uv('tarp', [.5] + [.5] * (n + 1), [0] + [1] * (n + 1)))
    box(T, (3.4, 0, 4.0), (2.4, 4.0, 2.6), 'truck_cab', top='truck')                  # cab
    box(T, (5.9, 0, 3.0), (2.6, 3.0, 1.8), 'truck')                                   # bonnet
    for x in (-4.6, -2.4, 5.4):
        for y in (2.0, -2.0):
            cyl(T, (x, y - .5 * np.sign(y), 1.1), (x, y + .5 * np.sign(y), 1.1), 1.1, 'tire', n=8)
    M.extend(T, rotz(deg), (cx, cy, 0))

def tent(M, cx, cy, w=20.0, d=12.0, h=7.0):
    "Canvas supply tent / shed, ridge along x."
    x0, x1, y0, y1 = cx - w / 2, cx + w / 2, cy - d / 2, cy + d / 2
    quad(M, (x0, y0, 0), (x1, y0, 0), (x1, cy, h), (x0, cy, h), 'tent')
    quad(M, (x1, y1, 0), (x0, y1, 0), (x0, cy, h), (x1, cy, h), 'tent')
    M.add([(x0, y1, 0), (x0, y0, 0), (x0, cy, h)], [(0, 1, 2)], uv('tent_front', [0, 1, .5], [0, 0, 1]))
    M.add([(x1, y0, 0), (x1, y1, 0), (x1, cy, h)], [(0, 1, 2)], uv('tent_front', [0, 1, .5], [0, 0, 1]))

# ---------------------------------------------------------------- layouts
RUNWAY_Y = (-30.0, -10.0)                                             # runway strip across the front
def layout(variant):
    "Positions shared by the painter (ground marks) and the mesh."
    L = dict(variant=variant)
    if variant == 'A':      # Skytrain rolling on a concrete runway; hangar, tower, windsock, fuel drums
        L['planes'] = [dict(x=6.0, y=-20.0, deg=0, door=False)]
        L['hangar'] = (-34.0, 18.0); L['tower'] = (40.0, 20.0); L['sock'] = (64.0, -6.0)
        L['drums'] = (-6.0, 15.0); L['crates'] = None; L['truck'] = None; L['tent'] = None
        L['runway'] = 'concrete'
    elif variant == 'B':    # loading for the front: steel-mat strip, Skytrain parked with door open, truck and crates
        L['planes'] = [dict(x=-10.0, y=2.0, deg=180, door=True)]
        L['hangar'] = None; L['tower'] = (52.0, 22.0); L['sock'] = (66.0, -8.0)
        L['tent'] = (-50.0, 24.0); L['truck'] = (-24.0, 15.0, 8); L['crates'] = (12.0, 18.0); L['drums'] = (30.0, 22.0)
        L['runway'] = 'steel'
    else:                   # C: busy field: one rolling on the runway, one parked at the hangar
        L['planes'] = [dict(x=30.0, y=-20.0, deg=0, door=False), dict(x=-28.0, y=0.0, deg=166, door=True)]
        L['hangar'] = (-32.0, 22.0); L['tower'] = (44.0, 22.0); L['sock'] = (66.0, -8.0)
        L['drums'] = (12.0, 22.0); L['crates'] = (0.0, 10.0); L['truck'] = None; L['tent'] = None
        L['runway'] = 'concrete'
    return L

CRATES = [(0, 0, 0, 3.2, 3.2, 2.6), (3.6, 0, 0, 3.2, 3.2, 2.6), (1.8, 0, 2.6, 3.2, 3.2, 2.4), (0, 3.6, 0, 3.0, 3.2, 2.4),
          (3.8, 3.8, 0, 2.6, 2.6, 2.2), (-3.8, 1.0, 0, 3.4, 4.6, 2.0)]
DRUMS = [(0, 0), (1.8, 0), (3.6, 0), (.9, 1.6), (2.7, 1.6), (5.6, .6)]

def build(variant):
    L = layout(variant); M = Mesh(); planes = Mesh()
    for p in L['planes']:
        planes.extend(transport(p['door']), rotz(p['deg']), (p['x'], p['y'], 0))
    if L['hangar']: hangar(M, *L['hangar'])
    if L['tower']: tower(M, *L['tower'])
    if L['sock']: windsock(M, *L['sock'])
    if L['drums']: drums(M, L['drums'][0], L['drums'][1], DRUMS)
    if L['crates']: crates(M, L['crates'][0], L['crates'][1], CRATES)
    if L['truck']: truck(M, *L['truck'])
    if L['tent']: tent(M, *L['tent'])
    M.extend(planes)
    V, T, UV = M.arrays(); V = V.copy(); V[:, 2] += GROUND_Z
    # ground: a grid so the painted texture maps straight down
    gx = np.linspace(X0, X1, 9); gy = np.linspace(Y0, Y1, 5)
    GV = np.array([(x, y, GROUND_Z) for y in gy for x in gx]); nx = len(gx)
    GT = []
    for j in range(len(gy) - 1):
        for i in range(nx - 1):
            a = j * nx + i; GT += [(a, a + 1, a + nx + 1), (a, a + nx + 1, a + nx)]
    GUV = np.c_[(GV[:, 0] - X0) / (X1 - X0), (Y1 - GV[:, 1]) / (Y1 - Y0) * .5]
    return dict(obj=(V, T, UV), ground=(GV, np.array(GT), GUV), layout=L)
