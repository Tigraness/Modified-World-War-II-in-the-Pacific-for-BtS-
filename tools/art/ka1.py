"""Builds the Kayaba Ka-1 autogiro (build 32). No Ka-1 model exists in the mod or in the 1939 mod, so this one is
made by script: the skeleton, main rotor and effects come from the 1939 mod's Sikorsky H-5 (so the stock Gunship
animations work), the body and its texture are drawn here. An autogiro has a propeller in the nose and no tail rotor.

python ka1.py sikorsky_h_5_generic.nif out_folder      (needs PyFFI, numpy, Pillow)
"""
import io, os, sys, time
if not hasattr(time, 'clock'): time.clock = time.perf_counter   # PyFFI is older than Python 3.8
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from pyffi.formats.nif import NifFormat as N
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ddswrite

src, out = sys.argv[1], sys.argv[2]
S = 256.0
V, UV, NO, T = [], [], [], []

def add(v, uv, tris, inside):
    "Adds one part; inside(point) gives a point behind the surface there, so every triangle can be turned outwards."
    v, uv = np.array(v, float), np.array(uv, float) / S
    n = np.zeros_like(v); good = []
    for a, b, d in tris:
        f = np.cross(v[b] - v[a], v[d] - v[a])
        if np.linalg.norm(f) < 1e-6: continue
        mid = (v[a] + v[b] + v[d]) / 3
        if np.dot(f, mid - inside(mid)) < 0: b, d, f = d, b, -f
        good.append((a, b, d)); n[a] += f; n[b] += f; n[d] += f
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    base = len(V)
    V.extend(v); UV.extend(uv); NO.extend(n); T.extend([(a + base, b + base, d + base) for a, b, d in good])

def lathe(st, box, seg=12):
    "Closed body along y. st = (y, half width, half height, centre z). box = texture rectangle (length, once around)."
    x0, y0, x1, y1 = box; ys = [s[0] for s in st]; v, uv, t = [], [], []
    for y, w, h, z in st:
        for k in range(seg + 1):
            a = 2 * np.pi * k / seg    # k = 0 is the belly
            v.append((w * np.sin(a), y, z - h * np.cos(a)))
            uv.append((x0 + (x1 - x0) * (y - ys[0]) / (ys[-1] - ys[0]), y0 + (y1 - y0) * k / seg))
    m = seg + 1
    for i in range(len(st) - 1):
        for k in range(seg):
            a = i * m + k; t += [(a, a + 1, a + m), (a + 1, a + m + 1, a + m)]
    add(v, uv, t, lambda p: np.array([0, p[1], np.interp(p[1], ys, [s[3] for s in st])]))

def slab(pts, thick, axis, box):
    "Flat plate: outline pts in the two other axes; thick = (position, half thickness) along axis."
    p = np.array(pts, float); o = [i for i in range(3) if i != axis]
    lo, hi = p.min(0), p.max(0); x0, y0, x1, y1 = box; n = len(p)
    ctr = np.zeros(3); ctr[o[0]], ctr[o[1]] = p.mean(0); ctr[axis] = thick[0]
    for s in (-1, 1):
        v = np.zeros((n, 3)); v[:, o[0]] = p[:, 0]; v[:, o[1]] = p[:, 1]; v[:, axis] = thick[0] + s * thick[1]
        q = (p - lo) / np.maximum(hi - lo, 1e-9)
        add(v, np.c_[x0 + q[:, 0] * (x1 - x0), y1 - q[:, 1] * (y1 - y0)], [(0, i, i + 1) for i in range(1, n - 1)], lambda m: ctr)
    for i in range(n):
        j = (i + 1) % n; v = np.zeros((4, 3))
        v[:, o[0]] = p[[i, j, j, i], 0]; v[:, o[1]] = p[[i, j, j, i], 1]
        v[:, axis] = thick[0] + thick[1] * np.array([-1, -1, 1, 1])
        add(v, [(x0 + 2, y0 + 2)] * 4, [(0, 1, 2), (0, 2, 3)], lambda m: ctr)

def bar(a, b, r, box, seg=4):
    "Strut from a to b."
    a, b = np.array(a, float), np.array(b, float); d = (b - a) / np.linalg.norm(b - a)
    u = np.cross(d, (1, 0, 0) if abs(d[0]) < .9 else (0, 1, 0)); u /= np.linalg.norm(u); w = np.cross(d, u)
    x0, y0, x1, y1 = box; v, uv = [], []
    for e, q in ((a, y0), (b, y1)):
        for k in range(seg + 1):
            g = 2 * np.pi * (k + .5) / seg
            v.append(e + r * (u * np.cos(g) + w * np.sin(g))); uv.append((x0 + (x1 - x0) * k / seg, q))
    m = seg + 1
    add(v, uv, [t for k in range(seg) for t in ((k, k + 1, k + m), (k + 1, k + m + 1, k + m))],
        lambda p: a + d * np.dot(p - a, d))

def wheel(c, r, w, seg=10):
    c = np.array(c, float); v, uv, t = [], [], []
    for s in (-1, 1):
        i0 = len(v); v.append(c + (s * w, 0, 0)); uv.append((208, 208))
        for k in range(seg + 1):
            g = 2 * np.pi * k / seg
            v.append(c + (s * w, r * np.cos(g), r * np.sin(g))); uv.append((208 + 15 * np.cos(g), 208 + 15 * np.sin(g)))
        t += [(i0, i0 + 1 + k, i0 + 2 + k) for k in range(seg)]
    m = seg + 2
    t += [q for k in range(1, seg + 1) for q in ((k, k + 1, k + m), (k + 1, k + m + 1, k + m))]
    add(v, uv, t, lambda p: c)

# ---- the shape: about 19 units to the metre, nose at -y, ground at z = -2 (as the H-5) ----
FUS, FIN, STAB = (0, 0, 256, 112), (4, 120, 68, 184), (76, 120, 204, 168)
DARK, METAL, GLASS = (212, 124, 250, 160), (4, 192, 60, 248), (212, 164, 250, 184)
lathe([(-56, 1, 1, 29), (-55, 5.5, 6, 29), (-50, 7.5, 9, 28.5), (-36, 8.3, 10, 28.5), (-22, 9.2, 11.5, 29), (0, 9.5, 12, 29),
       (18, 9, 11.5, 29.5), (34, 7, 9, 30.5), (52, 4.6, 6, 32), (72, 2, 3, 34), (76, .5, 1, 34.5)], FUS)
lathe([(-60, .3, .3, 29), (-58, 2, 2, 29), (-55, 2.6, 2.6, 29)], METAL, 8)                    # spinner
for y in (-9, 14):                                                                             # two open cockpits
    slab([(-5, y - 6), (5, y - 6), (6, y), (5, y + 6), (-5, y + 6), (-6, y)], (41, .7), 2, DARK)
    slab([(-5, 41), (5, 41), (3.5, 48), (-3.5, 48)], (y - 7, .4), 1, GLASS)                    # windscreen
for x in (-4.5, 4.5): bar((x, -24, 38), (0, -2, 64), 1.3, METAL)                               # rotor pylon
bar((0, 3, 40), (0, -1, 65), 1.6, METAL); bar((0, -1, 61), (0, -1, 68.5), 3, METAL, 8)
slab([(52, 34), (76, 34), (79, 54), (70, 58), (62, 52)], (0, .8), 0, FIN)                      # fin and rudder
slab([(-30, 60), (-27, 56), (27, 56), (30, 60), (29, 72), (-29, 72)], (34, .8), 2, STAB)       # tailplane
for s in (-1, 1):
    slab([(59, 28), (73, 28), (73, 42), (62, 42)], (s * 29, .6), 0, (4, 120, 36, 184))         # small end fins
    bar((s * 6, -34, 22), (s * 23, -30, 6), 1.3, METAL); bar((s * 7, -14, 20), (s * 23, -29, 6), 1, METAL)
    bar((s * 8.5, -30, 34), (s * 23, -30, 8), 1, METAL)
    wheel((s * 24, -30, 5.5), 7.5, 2.4)
bar((0, 60, 28), (0, 66, 22), 1, METAL); wheel((0, 67, 20.5), 3.5, 1.2)                       # short tail wheel

# ---- the texture, painted at 4x ----
Q = 4
im = Image.new('RGB', (1024, 1024), (70, 78, 48)); d = ImageDraw.Draw(im)
R = lambda x0, y0, x1, y1, c: d.rectangle([x0 * Q, y0 * Q, x1 * Q, y1 * Q], fill=c)
GREEN, GREY, LINE = (72, 82, 50), (150, 154, 142), (48, 55, 34)
R(0, 0, 256, 112, GREEN); R(0, 0, 256, 20, GREY); R(0, 92, 256, 112, GREY)                     # belly at both edges
fx = lambda y: (y + 56) / 132.0 * 256                                                          # model y to texture x
R(0, 0, fx(-49), 112, (44, 46, 40))
for y in (-49, -36, -22, 0, 18, 34, 52): d.line([fx(y) * Q, 0, fx(y) * Q, 112 * Q], fill=LINE, width=3)
for v in (20, 38, 74, 92): d.line([0, v * Q, 1024, v * Q], fill=LINE, width=2)
R(fx(24), 0, fx(27), 112, (214, 212, 200))                                                     # white combat band
for v in (30, 82):                                                                             # both sides
    for k in range(4): R(fx(-46) + k * 5, v - 5, fx(-46) + k * 5 + 2, v + 3, (30, 31, 27))     # exhausts
    x = fx(36); d.ellipse([(x - 11) * Q, (v - 9) * Q, (x + 11) * Q, (v + 9) * Q], fill=(176, 30, 34), outline=(222, 220, 208), width=4)
R(0, 116, 70, 188, GREEN); R(72, 116, 208, 172, GREEN)
d.line([44 * Q, 120 * Q, 44 * Q, 184 * Q], fill=LINE, width=4); d.line([76 * Q, 134 * Q, 204 * Q, 134 * Q], fill=LINE, width=4)
R(210, 120, 254, 162, (26, 24, 22)); R(216, 128, 246, 154, (74, 52, 34)); R(210, 163, 254, 186, (150, 176, 190))
R(0, 190, 64, 252, (92, 98, 78))
d.ellipse([192 * Q, 192 * Q, 224 * Q, 224 * Q], fill=(26, 26, 27)); d.ellipse([201 * Q, 201 * Q, 215 * Q, 215 * Q], fill=(112, 116, 104))
a = np.asarray(im.resize((256, 256), Image.LANCZOS)).astype(float); rng = np.random.RandomState(41)
noise = np.asarray(Image.fromarray((rng.rand(256, 256) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2))).astype(float) - 127
a = np.clip(a + noise[..., None] * .35, 0, 255)
os.makedirs(out, exist_ok=True)
ddswrite.save(Image.fromarray(a.astype(np.uint8)).convert('RGBA'), os.path.join(out, 'ka1.dds'), 'DXT3')

# ---- put the body on the H-5's skeleton ----
data = N.Data(); data.read(io.BytesIO(open(src, 'rb').read())); root = data.roots[0]
def find(name):
    return [b for b in root.tree() if isinstance(b, N.NiAVObject) and b.name == name][0]
def world(b):
    "Rotation, scale and position of block b from the root (row vectors, as in the NIF format)."
    M, t, s = np.eye(3), np.zeros(3), 1.0
    for q in root.find_chain(b):
        t = np.array(q.translation.as_list()) @ M * s + t; M = np.array(q.rotation.as_list()) @ M; s *= q.scale
    return M, s, t
def fill(shape, v, n, uv, tris):
    "Gives a shape new geometry, in root coordinates."
    M, s, t = world(shape); g = shape.data
    v = (np.asarray(v) - t) @ M.T / s; n = np.asarray(n) @ M.T
    g.num_vertices = len(v); g.vertices.update_size(); g.has_normals = True; g.normals.update_size(); g.uv_sets.update_size()
    if g.has_vertex_colors:
        g.vertex_colors.update_size()
        for c in g.vertex_colors: c.r = c.g = c.b = c.a = 1
    for i in range(len(v)):
        g.vertices[i].x, g.vertices[i].y, g.vertices[i].z = map(float, v[i])
        g.normals[i].x, g.normals[i].y, g.normals[i].z = map(float, n[i])
        g.uv_sets[0][i].u, g.uv_sets[0][i].v = map(float, uv[i])
    g.num_match_groups = 0; g.match_groups.update_size()
    g.set_triangles([tuple(map(int, q)) for q in tris]); g.update_center_radius()

body = find(b'Cylinder02'); body.name = b'Ka1'
fill(body, V, NO, UV, T)
for p in body.properties:
    if isinstance(p, N.NiTexturingProperty): p.decal_0_texture.source.file_name = b'ka1.dds'
# the tail rotor becomes the propeller disc: fixed to the body, because the animation turns the tail rotor sideways
rear = find(b'Editable Poly@#1')
M, s, t = world(rear); q = np.array([w.as_list() for w in rear.data.vertices]) * s @ M + t; q -= q.mean(0)
uv = [(w.u, w.v) for w in rear.data.uv_sets[0]]; tr = [tuple(w) for w in rear.data.get_triangles()]
find(b'gunship_prop01').remove_child(rear); find(b'Damage_BodyGeometry').add_child(rear); rear.name = b'Ka1Propeller'
q = np.c_[q[:, 1], q[:, 0], q[:, 2]] * 24 / np.abs(q[:, 1:]).max()                             # y-z disc turned to face forward
fill(rear, q + (0, -57.5, 29), np.tile((0., -1., 0.), (len(q), 1)), uv, tr)
find(b'gunship_propDIE').remove_child(find(b'Editable Poly@#3'))
root.name = b'Ka1.nif'
b = io.BytesIO(); data.write(b); open(os.path.join(out, 'ka1.nif'), 'wb').write(b.getvalue())
print(len(V), 'vertices', len(T), 'triangles')
