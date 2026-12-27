"""Map art for the Hit Movies and Hit Singles resources: small gilded monuments on a granite plinth, in place of the
stock wheat model that Beyond the Sword gives these two resources (they were never meant to be placed on the map).
Hit Movies: a 1930s film camera with two reels on a tripod. Hit Singles: a 1930s broadcast microphone on its stand.
Original work for this mod.

python monuments.py out_folder        (needs PyFFI 2.2.3, numpy, Pillow)
"""
import io, os, sys, time
if not hasattr(time, 'clock'): time.clock = time.perf_counter
import numpy as np
from PIL import Image
from pyffi.formats.nif import NifFormat as N
HERE = os.path.dirname(os.path.abspath(__file__)); REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'art'))
import ddswrite

TEX = 'hit_monuments.dds'
SLOTS = ['gold', 'gold_dark', 'granite', 'plaque', 'grille', 'reel', 'glass', 'stone']   # 4 x 2 patches of 64 px

def slot_uv(name, s, t):
    i = SLOTS.index(name); u0, v0 = (i % 4) * .25, (i // 4) * .5; mu, mv = 3 / 256, 3 / 128   # texture is 256 x 128
    return np.c_[u0 + mu + np.asarray(s, float) * (.25 - 2 * mu), v0 + mv + (1 - np.asarray(t, float)) * (.5 - 2 * mv)]

class Mesh:
    def __init__(s): s.V, s.T, s.UV = [], [], []; s.n = 0
    def add(s, v, t, uv):
        s.V.append(np.asarray(v, float)); s.T.append(np.asarray(t, int) + s.n); s.UV.append(np.asarray(uv, float)); s.n += len(v)
    def arrays(s): return np.vstack(s.V), np.vstack(s.T), np.vstack(s.UV)

def box(M, c, size, mat, top=None):
    "Axis-aligned box, faces outward; bottom left open (it stands on something)."
    cx, cy, cz = c; sx, sy, sz = np.array(size) / 2
    x0, x1, y0, y1, z0, z1 = cx - sx, cx + sx, cy - sy, cy + sy, cz - sz, cz + sz
    quads = [[(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)], [(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)],
             [(x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1)], [(x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1)]]
    for q in quads: M.add(q, [(0, 1, 2), (0, 2, 3)], slot_uv(mat, [0, 1, 1, 0], [0, 0, 1, 1]))
    M.add([(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)], [(0, 1, 2), (0, 2, 3)], slot_uv(top or mat, [0, 1, 1, 0], [0, 0, 1, 1]))

def frame(a, b):
    "Unit vectors for a cylinder along a -> b."
    d = np.array(b, float) - np.array(a, float); h = np.linalg.norm(d); d /= h
    e1 = np.cross(d, (0, 0, 1) if abs(d[2]) < .9 else (1, 0, 0)); e1 /= np.linalg.norm(e1); e2 = np.cross(d, e1)
    return d, h, e1, e2

def cyl(M, a, b, r, mat, n=12, caps=(True, True), cap_mat=None, r2=None):
    d, h, e1, e2 = frame(a, b); r2 = r if r2 is None else r2; a = np.array(a, float)
    ang = np.linspace(0, 2 * np.pi, n, endpoint=False)
    ring = lambda base, rr: np.array([base + rr * (np.cos(t) * e1 + np.sin(t) * e2) for t in ang])
    lo, hi = ring(a, r), ring(a + d * h, r2)
    for i in range(n):
        j = (i + 1) % n
        M.add([lo[i], lo[j], hi[j], hi[i]], [(0, 1, 2), (0, 2, 3)], slot_uv(mat, [i / n, (i + 1) / n, (i + 1) / n, i / n], [0, 0, 1, 1]))
    cm = cap_mat or mat
    for base, rg, up in ((a, lo, False), (a + d * h, hi, True)):
        if not (caps[1] if up else caps[0]): continue
        v = np.vstack([rg, [base]]); uv = slot_uv(cm, np.r_[.5 + .5 * np.cos(ang), .5], np.r_[.5 + .5 * np.sin(ang), .5])
        t = [(i, (i + 1) % n, n) for i in range(n)] if up else [((i + 1) % n, i, n) for i in range(n)]
        M.add(v, t, uv)

def ellipsoid(M, c, r, mat, nlat=8, nlon=14):
    c = np.array(c, float); V, UV, T = [], [], []
    for i in range(nlat + 1):
        th = np.pi * i / nlat
        for j in range(nlon + 1):
            ph = 2 * np.pi * j / nlon
            V.append(c + np.array(r) * (np.sin(th) * np.cos(ph), np.sin(th) * np.sin(ph), np.cos(th)))
            UV.append((j / nlon, 1 - i / nlat))
    for i in range(nlat):
        for j in range(nlon):
            a, b = i * (nlon + 1) + j, (i + 1) * (nlon + 1) + j
            T += [(a, b, b + 1), (a, b + 1, a + 1)]
    UV = np.array(UV); M.add(V, T, slot_uv(mat, UV[:, 0], UV[:, 1]))

def plinth(M):
    box(M, (0, 0, -1.5), (30, 30, 9), 'granite')                    # step, partly in the ground for slopes
    box(M, (0, 0, 7), (22, 22, 8), 'granite', top='stone')
    box(M, (0, -11.05, 7.2), (14, .3, 3.6), 'plaque')                # gilded plaque on the front
    box(M, (0, 0, 12.6), (24, 24, 3.2), 'granite', top='stone')     # cornice
    return 14.2                                                     # height of the top

def turned(fn, deg):
    "Builds with fn into a fresh mesh and turns it about the vertical axis."
    M = Mesh(); fn(M); V, T, UV = M.arrays(); a = np.radians(deg)
    R = np.array([[np.cos(a), -np.sin(a), 0], [np.sin(a), np.cos(a), 0], [0, 0, 1]]); return V @ R.T, T, UV

def movies():
    M = Mesh(); z = plinth(M)
    V, T, UV = turned(lambda m: camera(m, z), 40)                    # seen three-quarter from the usual camera
    M.add(V, T, UV); return M.arrays()

def camera(M, z):
    top = np.array([0, 0, z + 17])                                  # tripod head
    for a in np.radians([90, 210, 330]):                            # three legs
        foot = np.array([8 * np.cos(a), 8 * np.sin(a), z]); cyl(M, foot, top, .7, 'gold_dark', n=6, r2=.45)
    cyl(M, (0, 0, z), (0, 0, z + .8), 9.5, 'gold_dark', n=16, cap_mat='gold')   # round base plate
    body = top + (0, 0, 4.2)
    box(M, body, (7.5, 13, 8), 'gold')                               # camera body
    box(M, body + (4.0, 0, 0), (.6, 6, 4), 'gold_dark')              # side door
    cyl(M, body + (0, -6.5, 0), body + (0, -12.5, 0), 2.1, 'gold_dark', n=12, cap_mat='glass', r2=2.5)   # lens hood
    cyl(M, body + (0, -12.5, 0), body + (0, -13.1, 0), 2.6, 'gold', n=12, cap_mat='glass')
    for dy in (3.6, -3.2):                                          # two film reels on top
        c = body + (0, dy, 4 + 5.2)
        cyl(M, c + (-1.1, 0, 0), c + (1.1, 0, 0), 5.4, 'gold', n=18, cap_mat='reel')
        box(M, body + (0, dy, 4.9), (1.2, 1.6, 1.8), 'gold_dark')
    box(M, body + (0, 8, -1.5), (1.4, 4, 1.4), 'gold_dark')          # crank handle

def singles():
    M = Mesh(); z = plinth(M)
    cyl(M, (0, 0, z), (0, 0, z + 1.4), 7.5, 'gold_dark', n=18, cap_mat='gold')  # round foot
    cyl(M, (0, 0, z + 1.4), (0, 0, z + 17), 1.0, 'gold', n=10, caps=(False, True))   # stand
    c = np.array([0, 0, z + 27.5])
    box(M, (0, 0, z + 18.2), (3.4, 2.4, 2.4), 'gold_dark')          # yoke base
    for sx in (-7.6, 7.6):                                          # the two arms of the yoke
        cyl(M, (sx * .45, 0, z + 18.2), (sx, 0, z + 22.0), .55, 'gold_dark', n=6, caps=(False, False))
        cyl(M, (sx, 0, z + 22.0), (sx, 0, c[2]), .55, 'gold_dark', n=6, caps=(False, True))
    n = 16; ang = np.linspace(0, 2 * np.pi, n, endpoint=False)    # ring frame round the capsule
    pts = [c + (7.6 * np.cos(a), 0, 10.5 * np.sin(a)) for a in ang]
    for i in range(n): cyl(M, pts[i], pts[(i + 1) % n], .7, 'gold', n=6, caps=(False, False))
    ellipsoid(M, c, (5.6, 3.0, 8.6), 'grille')                      # the capsule, front grille
    return M.arrays()

def paint():
    S = 64; img = np.zeros((128, 256, 3)); r = np.random.RandomState(3)
    yy, xx = np.mgrid[0:S, 0:S] / (S - 1)
    def put(name, c):
        i = SLOTS.index(name); x0, y0 = (i % 4) * S, (i // 4) * S; img[y0:y0 + S, x0:x0 + S] = np.clip(c, 0, 255)
    gold = np.array([212, 168, 72]); dark = np.array([150, 112, 46])
    shine = (1 + .25 * np.sin(xx * 9) * np.cos(yy * 3) + .06 * (r.rand(S, S) - .5))[..., None]
    put('gold', gold * shine)
    put('gold_dark', dark * (1 + .08 * (r.rand(S, S)[..., None] - .5)))
    gran = np.array([62, 60, 66]) * (1 + .22 * (r.rand(S, S)[..., None] - .5)); put('granite', gran)
    pl = np.broadcast_to(gold, (S, S, 3)).copy(); lines = (np.abs(((yy * 4) % 1) - .5) < .12) & (np.abs(xx - .5) < .38)
    pl[lines] = dark * .8; put('plaque', pl)
    gr = np.broadcast_to(gold * .95, (S, S, 3)).copy(); gr[(np.abs(((yy * 14) % 1) - .5) < .2)] = dark * .7; put('grille', gr)
    rr = np.hypot(xx - .5, yy - .5) * 2; th = np.arctan2(yy - .5, xx - .5)
    reel = np.broadcast_to(gold, (S, S, 3)).copy(); holes = (rr > .3) & (rr < .82) & (np.cos(th * 5) > .55)
    reel[holes] = dark * .45; reel[rr < .14] = dark; reel[rr > .9] = dark; put('reel', reel)
    put('glass', np.broadcast_to(np.array([40, 52, 64]), (S, S, 3)) * (1 + .4 * (1 - rr[..., None]).clip(0, 1)))
    put('stone', np.array([88, 84, 90]) * (1 + .18 * (r.rand(S, S)[..., None] - .5)))
    return Image.fromarray(img.astype(np.uint8)).resize((256, 128), Image.NEAREST).convert('RGBA')

def vnormals(V, T):
    f = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); n = np.zeros_like(V)
    for k in range(3): np.add.at(n, T[:, k], f)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)

def write_nif(V, T, UV, path):
    "Copies the static silk-tree resource NIF, keeps one unskinned mesh under MD NonAccum and puts the monument in it."
    data = N.Data(); data.read(io.BytesIO(open(os.path.join(REPO, 'Assets/Art/Terrain/Resources/Rubber/silk.nif'), 'rb').read()))
    root = data.roots[0]
    def set_children(node, kids):
        node.num_children = len(kids); node.children.update_size()
        for i, k in enumerate(kids): node.children[i] = k
    set_children(root, [c for c in root.children if c and c.name == b'MD'])
    md = root.children[0]; md.translation.x = md.translation.y = md.translation.z = 0
    md.controller = None                                            # no animation: the art define has no KFM
    nac = [c for c in md.children if c and c.name == b'MD NonAccum'][0]
    shape = [c for c in nac.children if c and c.name == b'SilkTreeTrunk01'][0]
    set_children(nac, [shape])
    shape.name = b'Monument'; shape.translation.x = shape.translation.y = shape.translation.z = 0
    shape.rotation.set_identity(); shape.scale = 1.0
    NO = vnormals(V, T); d = shape.data
    d.num_vertices = len(V); d.vertices.update_size(); d.has_normals = True; d.normals.update_size(); d.uv_sets.update_size()
    for i in range(len(V)):
        d.vertices[i].x, d.vertices[i].y, d.vertices[i].z = map(float, V[i])
        d.normals[i].x, d.normals[i].y, d.normals[i].z = map(float, NO[i])
        d.uv_sets[0][i].u, d.uv_sets[0][i].v = map(float, UV[i])
    d.num_match_groups = 0; d.match_groups.update_size()
    d.set_triangles([tuple(map(int, t)) for t in T]); d.update_center_radius()
    for p in shape.properties:
        if isinstance(p, N.NiTexturingProperty): p.base_texture.source.file_name = TEX.encode()
        if isinstance(p, N.NiMaterialProperty): p.specular_color.r = p.specular_color.g = p.specular_color.b = .35; p.glossiness = 20
    buf = io.BytesIO(); data.write(buf); open(path, 'wb').write(buf.getvalue())

if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'out'; os.makedirs(out, exist_ok=True)
    ddswrite.save(paint(), os.path.join(out, TEX), 'DXT1')
    for name, fn in (('hit_movies.nif', movies), ('hit_singles.nif', singles)):
        V, T, UV = fn(); write_nif(V, T, UV, os.path.join(out, name)); print(name, len(V), 'vertices', len(T), 'triangles', V.min(0).round(1), V.max(0).round(1))
