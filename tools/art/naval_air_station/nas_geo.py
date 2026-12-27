"""Geometry of the Naval Air Station island: a flat, Ford Island-like island with a runway, hangars, buildings, trees,
fuel tanks and piers. Model units = NIF units (fScale 0.8 in game). x across (+x = "north" shore), y along, z up,
z = 0 is the waterline. Returns vertices, triangles, per-triangle kind, and per-vertex UVs."""
import numpy as np
from scipy.spatial import Delaunay

rng = np.random.RandomState(1941)
PLATEAU = 3.4                                # land height
COAST_Z = 1.2                                # height of the shore line
FRINGE = 6.0                                 # width of the skirt outside the shore, painted in the map's own sea colour
X0, X1, Y0, Y1 = -50.0, 50.0, -98.0, 98.0    # area of the top-down texture (top half of the image)

# ---- outline (y along the island, x across) ----
RAW = [(85, 2), (78, 22), (66, 30), (45, 31), (20, 33), (0, 30), (-20, 32), (-40, 36), (-58, 37), (-72, 32),
       (-82, 22), (-86, 6), (-85, -10), (-80, -24), (-70, -36), (-56, -40), (-44, -36), (-30, -30),
       (-10, -27), (15, -28), (40, -27), (60, -24), (74, -18), (82, -8)]
def outline(n_iter=3):
    p = np.array([(x, y) for y, x in RAW], float)
    for _ in range(n_iter):                                           # Chaikin smoothing
        q = np.roll(p, -1, 0); p = np.stack([.75 * p + .25 * q, .25 * p + .75 * q], 1).reshape(-1, 2)
    # a little ragged noise along the shore
    t = np.linspace(0, 2 * np.pi, len(p), endpoint=False)
    nrm = shore_normals(p)
    wob = .9 * np.sin(7 * t + 1) + .6 * np.sin(13 * t + 2) + .4 * np.sin(23 * t + .5)
    return p + nrm * wob[:, None]
def shore_normals(p):
    d = np.roll(p, -1, 0) - np.roll(p, 1, 0); n = np.c_[d[:, 1], -d[:, 0]]
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    if area(p) < 0: n = -n
    return n                                                          # outward for counter-clockwise outline
def area(p): return .5 * np.sum(p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1])

SHORE = outline()
if area(SHORE) < 0: SHORE = SHORE[::-1].copy()

def inside(pts, poly=None):
    poly = SHORE if poly is None else poly
    x, y = pts[:, 0][:, None], pts[:, 1][:, None]; a = poly[None]; b = np.roll(poly, -1, 0)[None]
    c = ((a[..., 1] > y) != (b[..., 1] > y)) & (x < (b[..., 0] - a[..., 0]) * (y - a[..., 1]) / (b[..., 1] - a[..., 1] + 1e-12) + a[..., 0])
    return c.sum(1) % 2 == 1
def sdist(pts):
    "Signed distance to the shore: negative inland."
    a = SHORE[None]; b = np.roll(SHORE, -1, 0)[None]; p = pts[:, None]
    ab = b - a; t = np.clip(((p - a) * ab).sum(-1) / (ab * ab).sum(-1), 0, 1)
    d = np.linalg.norm(p - (a + ab * t[..., None]), axis=-1).min(1)
    return np.where(inside(pts), -d, d)

def noise2(x, y, cell, seed):
    r = np.random.RandomState(seed); G = r.rand(40, 40)
    qx, qy = x / cell + 20, y / cell + 20; ix, iy = np.floor(qx).astype(int), np.floor(qy).astype(int)
    fx, fy = qx - ix, qy - iy; fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    g = lambda i, j: G[(ix + i) % 40, (iy + j) % 40]
    return (g(0, 0) * (1 - fx) * (1 - fy) + g(1, 0) * fx * (1 - fy) + g(0, 1) * (1 - fx) * fy + g(1, 1) * fx * fy) - .5

# ---- layout (all in x, y) ----
RUNWAY = dict(x=6.0, y0=-50.0, y1=70.0, w=15.0)                     # main runway along the island
APRON = (-15.5, -1.0, -36.0, 66.0)                                  # x0, x1, y0, y1: taxiway and apron south of it
HANGARS = [(-25.5, -16.5, y, y + 12.5) for y in (-26, -10, 6, 22, 38)]          # big hangars along the south shore
TOWER = (-14.2, -11.0, 50.0, 53.2)
def barracks():
    out = []
    for y in np.arange(-44, 62, 9.0):
        for x0 in (17.2, 24.4):
            w = 4.8 + rng.rand() * 1.2; b = (x0, x0 + 4.0 + rng.rand() * .8, y, y + w)
            c = np.array([(b[0], b[2]), (b[1], b[2]), (b[1], b[3]), (b[0], b[3])])
            if sdist(c).max() < -2.5: out.append(b)
    for b in [(-22, -18.5, -46, -42.5), (-26, -22.5, -38, -34.5), (-20, -16.5, -54, -50.5), (-24, -20.5, 50, 53.5), (-22, -18.5, 58, 61.5)]:
        c = np.array([(b[0], b[2]), (b[1], b[2]), (b[1], b[3]), (b[0], b[3])])
        if sdist(c).max() < -2.5: out.append(b)
    return out
BARRACKS = barracks()
HOUSES = [(-14, -10.5, -60, -56.5), (-6, -2.5, -63, -59.5), (4, 7.5, -61, -57.5), (12, 15.5, -58, -54.5), (20, 23, -56, -52.5)]
TANKS = [(-6.0, 77.0, 3.2), (1.5, 78.5, 3.2), (-2.0, 71.5, 2.6)]   # x, y, radius
PIERS = [(30.0, 38.5, -12.0, -9.5), (30.5, 38.5, 26.0, 28.5), (-30.5, -26.0, -48.0, -6.0)]   # x0, x1, y0, y1
def trees():
    pts = []
    while len(pts) < 24:
        x, y = rng.uniform(-40, 40), rng.uniform(-90, -64)
        p = np.array([[x, y]])
        if sdist(p)[0] < -3.5 and all(np.hypot(x - a, y - b) > 4.2 for a, b, _ in pts):
            pts.append((x, y, rng.uniform(2.2, 3.4)))
    # a few along the north road
    for x, y in [(-20, -62), (-27, -50), (-30, -26) , (-8, 70), (10, 74), (20, 66)]:
        if sdist(np.array([[x, y]]))[0] < -3: pts.append((x, y, 2.0))
    return pts
TREES = trees()

def terrain_z(pts):
    d = sdist(pts); x, y = pts[:, 0], pts[:, 1]
    rel = PLATEAU + .35 * noise2(x, y, 18, 3) + .2 * noise2(x, y, 7, 4)
    on_rw = (np.abs(x - RUNWAY['x']) < RUNWAY['w'] / 2 + 3) & (y > RUNWAY['y0'] - 4) & (y < RUNWAY['y1'] + 4)
    on_ap = (x > APRON[0] - 12) & (x < APRON[1] + 2) & (y > APRON[2] - 4) & (y < APRON[3] + 4)
    rel = np.where(on_rw | on_ap, PLATEAU, rel)
    s = np.clip(-d / 4.5, 0, 1); s = s * s * (3 - 2 * s)
    land = COAST_Z + (rel - COAST_Z) * s
    sea = COAST_Z - (COAST_Z - .15) * np.clip(d / 2.5, 0, 1)         # skirt: down from the shore, then flat just above the water
    return np.where(d <= 0, land, sea)

# ---- mesh builder ----
class Mesh:
    def __init__(s): s.V, s.T, s.K, s.UV = [], [], [], []; s.n = 0
    def add(s, v, tris, kind, uv):
        v = np.asarray(v, float); s.V.append(v); s.UV.append(np.asarray(uv, float))
        s.T.append(np.asarray(tris, int) + s.n); s.K += [kind] * len(tris); s.n += len(v)
    def arrays(s): return np.vstack(s.V), np.vstack(s.T), np.array(s.K), np.vstack(s.UV)

def top_uv(v):
    v = np.asarray(v, float)
    return np.c_[(v[:, 1] - Y0) / (Y1 - Y0), .5 * (X1 - v[:, 0]) / (X1 - X0)]

# atlas patches in the bottom half: 4 x 2 patches of 128 x 128 px
PATCH = {'wall': 0, 'wall2': 1, 'hangar_door': 2, 'hangar_side': 3, 'tank': 4, 'tree': 5, 'pier': 6, 'tower': 7}
def patch_uv(name, s, t):
    "s, t in 0..1 across and up the patch."
    i = PATCH[name]; u0 = (i % 4) * .25; v0 = .5 + (i // 4) * .25; m = 2 / 512
    return np.c_[u0 + m + np.asarray(s) * (.25 - 2 * m), v0 + .25 - m - np.asarray(t) * (.25 - 2 * m)]

def build():
    rng.seed(77); M = Mesh()
    # terrain: rings along the shore plus an inland grid
    n = len(SHORE); nrm = shore_normals(SHORE)
    keep = np.arange(0, n, 3)
    rings = [SHORE[keep] + nrm[keep] * o for o in (FRINGE, 3.0)] + [SHORE] + [SHORE[keep] - nrm[keep] * o for o in (1.8, 4.6)]
    gx, gy = np.meshgrid(np.arange(-46, 47, 9.0), np.arange(-92, 93, 9.0))
    g = np.c_[gx.ravel(), gy.ravel()] + rng.uniform(-1.2, 1.2, (gx.size, 2)); g = g[sdist(g) < -6.5]
    # keep runway and apron edges flat and straight
    rw = RUNWAY; ex = [rw['x'] - rw['w'] / 2 - 1.5, rw['x'] + rw['w'] / 2 + 1.5]
    extra = [(x, y) for x in ex for y in np.arange(rw['y0'], rw['y1'] + 1, 10)]
    P = np.vstack(rings + [g, np.array(extra)])
    P = P[np.r_[np.ones(sum(len(r) for r in rings), bool), sdist(P[sum(len(r) for r in rings):]) < -6]]
    tri = Delaunay(P).simplices
    c = P[tri].mean(1); outer = rings[0]
    tri = tri[inside(c, outer)]
    a = P[tri]; sgn = (a[:, 1, 0] - a[:, 0, 0]) * (a[:, 2, 1] - a[:, 0, 1]) - (a[:, 1, 1] - a[:, 0, 1]) * (a[:, 2, 0] - a[:, 0, 0])
    tri[sgn < 0] = tri[sgn < 0][:, [0, 2, 1]]
    Z = terrain_z(P); V = np.c_[P, Z]
    # Delaunay gives counter-clockwise triangles in x, y: normals point up
    M.add(V, tri, 'terrain', top_uv(V))

    def box(x0, x1, y0, y1, h, wall='wall', roof='flat', base=PLATEAU, kind='building', ridge=0.0):
        b = base - .4; t = base + h
        c = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
        for i in range(4):
            (ax, ay), (bx, by) = c[i], c[(i + 1) % 4]
            v = [(ax, ay, b), (bx, by, b), (bx, by, t), (ax, ay, t)]
            M.add(v, [(0, 1, 2), (0, 2, 3)], kind, patch_uv(wall, [0, 1, 1, 0], [0, 0, 1, 1]))
        if roof == 'flat':
            v = [(x0, y0, t), (x1, y0, t), (x1, y1, t), (x0, y1, t)]
            M.add(v, [(0, 1, 2), (0, 2, 3)], kind + '_roof', top_uv(v))
        else:                                                         # gable, ridge along x (hangar depth)
            ym = (y0 + y1) / 2; r = t + ridge
            v = [(x0, y0, t), (x1, y0, t), (x1, ym, r), (x0, ym, r), (x0, y1, t), (x1, y1, t)]
            M.add(v, [(0, 1, 2), (0, 2, 3), (3, 2, 5), (3, 5, 4)], kind + '_roof', top_uv(v))
            for xe, flip in ((x0, True), (x1, False)):               # gable ends
                v = [(xe, y0, t), (xe, y1, t), (xe, ym, r)]
                M.add(v, [(0, 2, 1)] if flip else [(0, 1, 2)], kind, patch_uv(wall, [0, 1, .5], [.7, .7, 1]))
    for h in HANGARS: box(*h, 3.6, wall='hangar_door', roof='gable', ridge=1.5, kind='hangar')
    box(*TOWER, 7.5, wall='tower', kind='tower')
    for b in BARRACKS: box(*b, 1.7 + rng.rand() * .5, wall='wall' if rng.rand() < .6 else 'wall2')
    for b in HOUSES: box(*b, 1.5, wall='wall2', roof='gable', ridge=.9)
    for x0, x1, y0, y1 in PIERS:                                      # piers stand in the water at deck height 1.0
        b, t = -.6, 1.6; c = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
        for i in range(4):
            (ax, ay), (bx, by) = c[i], c[(i + 1) % 4]
            M.add([(ax, ay, b), (bx, by, b), (bx, by, t), (ax, ay, t)], [(0, 1, 2), (0, 2, 3)], 'pier', patch_uv('pier', [0, 1, 1, 0], [0, 0, 1, 1]))
        v = [(x0, y0, t), (x1, y0, t), (x1, y1, t), (x0, y1, t)]; M.add(v, [(0, 1, 2), (0, 2, 3)], 'pier_top', top_uv(v))
    for x, y, r in TANKS:                                             # fuel tanks
        k = 10; a = np.linspace(0, 2 * np.pi, k, endpoint=False); h = PLATEAU + 2.6
        ring_b = np.c_[x + r * np.cos(a), y + r * np.sin(a), np.full(k, PLATEAU - .3)]
        ring_t = np.c_[x + r * np.cos(a), y + r * np.sin(a), np.full(k, h)]
        for i in range(k):
            j = (i + 1) % k
            M.add([ring_b[i], ring_b[j], ring_t[j], ring_t[i]], [(0, 1, 2), (0, 2, 3)], 'tank', patch_uv('tank', [i / k, (i + 1) / k, (i + 1) / k, i / k], [0, 0, 1, 1]))
        top = np.vstack([ring_t, [(x, y, h + .5)]])
        M.add(top, [(i, (i + 1) % k, k) for i in range(k)], 'tank_roof', top_uv(top))
    for x, y, r in TREES:                                             # trees: low six-sided domes
        k = 5; a = np.linspace(0, 2 * np.pi, k, endpoint=False) + rng.rand(); z0 = terrain_z(np.array([[x, y]]))[0]
        hh = r * .95
        rr = r * (1 + .15 * rng.randn(k))
        mid = np.c_[x + rr * np.cos(a), y + rr * np.sin(a), np.full(k, z0 + hh * .45)]
        low = np.c_[x + .5 * rr * np.cos(a), y + .5 * rr * np.sin(a), np.full(k, z0 - .1)]
        top = np.array([[x + rng.randn() * .3, y + rng.randn() * .3, z0 + hh]])
        side = []
        for i in range(k):
            j = (i + 1) % k; side += [(i, j, k + j), (i, k + j, k + i)]
        M.add(np.vstack([low, mid]), side, 'tree', patch_uv('tree', np.r_[np.arange(k) % 2, np.arange(k) % 2], np.r_[np.zeros(k), np.full(k, .7)]))
        cone = np.vstack([mid, top])
        M.add(cone, [(i, (i + 1) % k, k) for i in range(k)], 'tree', top_uv(cone))
    V, T, K, UV = M.arrays()
    # make every triangle face outward/up: compare with direction from the local centre of its part
    return V, T, K, UV

def fix_winding(V, T, K):
    "Turns closed-part faces outward using face normal vs. vertical or outward direction."
    f = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]])
    return f

if __name__ == '__main__':
    V, T, K, UV = build()
    print(len(V), 'vertices', len(T), 'triangles'); import collections; print(collections.Counter(K))
    print(V.min(0).round(1), V.max(0).round(1))

def orient(V, T, N=None):
    """In the game a new unit faces south and NIF models face -y, so swap x and y (and the winding): the island then
    lies across the screen with the trees on the left and the hangars on the near side, as in the photos."""
    V2 = V[:, [1, 0, 2]].copy(); T2 = T[:, [0, 2, 1]].copy()
    return (V2, T2) if N is None else (V2, T2, N[:, [1, 0, 2]].copy())
