"""Builds the Flying Pig, the build 35 easter egg (granted at Nauru). Made like the Ka-1 (tools/art/ka1.py): the skeleton and
effects come from the 1939 mod's Sikorsky H-5, so the stock Gunship animations work; the body and its texture are drawn here.
A pink pig in an olive WW2 helmet, white wings on its back, a scarf in the owner's colour, no rotors. The Gunship animations
only spin the rotors, so each wing is its own shape on its own node with a looping keyframe controller that flaps it.

python flying_pig.py sikorsky_h_5_generic.nif out_folder      (needs PyFFI, numpy, Pillow)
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

def placed(R, pivot, part, *args):
    "Builds a part, then turns it by R about pivot."
    s = len(V); part(*args); p = np.array(pivot, float)
    for i in range(s, len(V)): V[i] = (V[i] - p) @ R.T + p; NO[i] = NO[i] @ R.T

def turn(axis, deg):
    c, s = np.cos(np.radians(deg)), np.sin(np.radians(deg))
    return {'x': np.array([[1, 0, 0], [0, c, -s], [0, s, c]]), 'y': np.array([[c, 0, -s], [0, 1, 0], [s, 0, c]]),
            'z': np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])}[axis]

def lathe(st, box, seg=16):
    "Body along y. st = (y, half width, half height, centre z). box = texture rectangle (length, once around)."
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

def revolve(c, prof, box, seg=16, inside=None):
    "Upright body round the vertical line through c = (x, y, z). prof = (height above c, radius). box: once around, then up."
    c = np.array(c, float); x0, y0, x1, y1 = box; v, uv, t = [], [], []
    for i, (hgt, r) in enumerate(prof):
        for k in range(seg + 1):
            a = 2 * np.pi * k / seg
            v.append(c + (r * np.cos(a), r * np.sin(a), hgt))
            uv.append((x0 + (x1 - x0) * k / seg, y1 - (y1 - y0) * i / (len(prof) - 1)))
    m = seg + 1
    for i in range(len(prof) - 1):
        for k in range(seg):
            a = i * m + k; t += [(a, a + 1, a + m), (a + 1, a + m + 1, a + m)]
    add(v, uv, t, inside or (lambda p: np.array([c[0], c[1], p[2]])))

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

def bar(a, b, r, box, seg=5):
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

def ellipse(cx, cy, rx, ry, n=14):
    return [(cx + rx * np.cos(2 * np.pi * k / n), cy + ry * np.sin(2 * np.pi * k / n)) for k in range(n)]

# ---- texture rectangles (256 units square) ----
BODY = (0, 0, 256, 120)
SNOUT, SNSIDE, EYE, EAR, SCARF = (0, 124, 40, 164), (44, 124, 100, 152), (104, 124, 136, 156), (140, 124, 176, 164), (204, 124, 252, 164)
WING, HELMET, BRIM, LEG, PINK = (0, 168, 120, 232), (124, 168, 200, 220), (124, 224, 200, 236), (204, 168, 228, 216), (60, 156, 96, 164)

# ---- the shape: nose at -y, ground at z = -2 (as the H-5), about as long as a small helicopter at the same scale ----
BODYST = [(-36, .5, .5, 28), (-35.5, 7, 6.5, 28), (-34, 10, 9.5, 28.5), (-30, 13.5, 13, 29.5), (-24, 15.5, 15, 30.5),
          (-17, 16, 15.5, 31), (-11, 16.5, 16, 31), (-4, 19.5, 18.5, 30.5), (8, 21.5, 20, 30), (22, 21.5, 20, 30),
          (33, 19, 18, 30.5), (41, 14, 14, 31), (46, 8, 8.5, 31.5), (48, .5, .5, 31.5)]
lathe(BODYST, BODY)
lathe([(-41.6, 7, 6, 26.5), (-37, 7.3, 6.3, 26.8), (-32, 6.6, 6, 27.5)], SNSIDE)                     # snout
slab(ellipse(0, 26.5, 7, 6), (-41.9, .35), 1, SNOUT)                                                # its flat end
lathe([(-13.5, 16.4, 15.9, 31), (-12.6, 17.6, 17.1, 31), (-10, 17.8, 17.3, 31), (-8.6, 16.9, 16.3, 30.9)], SCARF)  # scarf
for s in (-1, 1):
    placed(turn('z', s * -32), (s * 12.6, -29.5, 35), slab, ellipse(-29.5, 35, 3.1, 3.4), (s * 12.6, .45), 0, EYE)  # eyes
    ear = [(s * 10.5, 40.5), (s * 14, 33.5), (s * 28.5, 33.5), (s * 25.5, 41.5)]
    placed(turn('x', 22), (0, -15, 38), slab, ear, (-15, .7), 1, EAR)                                # floppy ears
    for y in (-8, 26):                                                                               # stubby legs
        revolve((s * 9.5, y, 6.5), [(0, .3), (0, 3.6), (3, 3.8), (3.5, 4.1), (7, 4.3), (12, 4.6)], LEG, 10)
helm = (0, -19, 40.2)
revolve(helm, [(0, 15.8), (.7, 15.9), (1.4, 14.4), (3, 13.8), (5.5, 13.2), (8, 11.6), (10, 9), (11.5, 6), (12.4, 3), (12.7, .2)], HELMET, 18)
revolve(helm, [(0, 11), (0, 15.8)], BRIM, 18, inside=lambda p: np.array([0, -19, 45]))                 # under the brim
pts = [(0, 47.5, 33)] + [(2.6 * np.sin(a), 49 + 1.1 * a, 35.5 - 2.6 * np.cos(a)) for a in np.linspace(.4, 3.2 * np.pi, 11)]
for a, b in zip(pts, pts[1:]): bar(a, b, .95, PINK)                                                  # curly tail
# wings last, each its own shape on its own node, so they can flap (see the end); drawn flat, the node holds the tilt
WINGOUT = [(9, -1), (9, -12), (16, -17), (27, -20), (37, -19), (43, -15), (41, -8), (36, -7), (35, -1), (29, -1),
           (28, 5), (21, 5), (20, 10), (13, 9), (9, 8)]
WINGS = []                                                                     # (side, first vertex, first triangle)
for s in (1, -1):
    WINGS.append((s, len(V), len(T)))
    slab([(s * x, y + 8) for x, y in WINGOUT], (44, .6), 2, WING)
WING_REST, WING_FLAP = 26, ((0, 40), (.18, -6), (.36, 40))                    # degrees up; flap keys (seconds, degrees)

# ---- the texture, painted at 4x ----
Q = 4
im = Image.new('RGBA', (1024, 1024), (236, 158, 168, 255)); d = ImageDraw.Draw(im)
R = lambda box, c: d.rectangle([box[0] * Q, box[1] * Q, box[2] * Q, box[3] * Q], fill=c)
E = lambda x0, y0, x1, y1, c, **k: d.ellipse([x0 * Q, y0 * Q, x1 * Q, y1 * Q], fill=c, **k)
PIG, BELLY, DEEP = (238, 160, 170), (246, 190, 196), (214, 120, 136)
R(BODY, PIG)
for v0, v1 in ((0, 22), (98, 120)): R((0, v0, 256, v1), BELLY)                                       # belly at both edges
fx = lambda y: (y + 36) / 84.0 * 256                                                                 # model y to texture x
for v in (27, 93):                                                                                    # rosy cheeks, both sides
    E(fx(-30), v - 7, fx(-23), v + 7, (242, 128, 142))
R(SNOUT, DEEP); E(10, 131, 17, 151, (120, 52, 66)); E(23, 131, 30, 151, (120, 52, 66))               # nostrils
R(SNSIDE, (226, 140, 152)); R(PINK, PIG)
R(EYE, (24, 18, 20)); E(108, 128, 132, 152, (34, 26, 30)); E(110, 129, 120, 139, (250, 250, 250)); E(122, 142, 127, 147, (220, 220, 230))
R(EAR, PIG); d.polygon([(146 * Q, 160 * Q), (158 * Q, 128 * Q), (170 * Q, 160 * Q)], fill=(222, 122, 138))
R(SCARF, (0, 0, 0, 0))                                                                               # shows the owner's colour
R(WING, (246, 246, 242))
for k in range(9):                                                                                    # flight feathers fan out
    t = k / 8.0; d.line([4 * Q, 210 * Q, (12 + 106 * t) * Q, (170 + 14 * abs(t - .55)) * Q], fill=(196, 200, 206), width=5)
for k in range(12): E(8 + k * 9, 218, 16 + k * 9, 230, (232, 234, 236), outline=(204, 206, 212), width=4)   # coverts
R(HELMET, (88, 96, 58)); R(BRIM, (66, 72, 44))
d.line([124 * Q, 214 * Q, 200 * Q, 214 * Q], fill=(70, 76, 46), width=8)                            # edge of the shell
R(LEG, PIG); R((LEG[0], LEG[3] - 13, LEG[2], LEG[3]), (82, 62, 60))                                  # trotters
a = np.asarray(im.resize((256, 256), Image.LANCZOS)).astype(float); rng = np.random.RandomState(7)
noise = np.asarray(Image.fromarray((rng.rand(256, 256) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2))).astype(float) - 127
a[..., :3] = np.clip(a[..., :3] + noise[..., None] * .18, 0, 255)
hx0, hy0, hx1, hy1 = HELMET; a[hy0:hy1, hx0:hx1, :3] = np.clip(a[hy0:hy1, hx0:hx1, :3] + noise[hy0:hy1, hx0:hx1, None] * .35, 0, 255)
os.makedirs(out, exist_ok=True)
ddswrite.save(Image.fromarray(a.astype(np.uint8)), os.path.join(out, 'flying_pig.dds'), 'DXT3')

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

body = find(b'Cylinder02'); body.name = b'FlyingPig'
w0, t0 = WINGS[0][1], WINGS[0][2]
fill(body, V[:w0], NO[:w0], UV[:w0], T[:t0])
for p in body.properties:
    if isinstance(p, N.NiTexturingProperty): p.decal_0_texture.source.file_name = b'flying_pig.dds'
for prop, poly in ((b'gunship_prop', b'Editable Poly@#0'), (b'gunship_prop01', b'Editable Poly@#1'),
                   (b'gunship_prop_DIE', b'Editable Poly@#2'), (b'gunship_propDIE', b'Editable Poly@#3')):
    find(prop).remove_child(find(poly))                                                              # a pig has no rotors

def quat(Mc):
    "Quaternion (w, x, y, z) of a rotation matrix for column vectors (a NIF key's convention; the stored node matrix is its transpose)."
    w = np.sqrt(max(0.0, 1 + Mc[0, 0] + Mc[1, 1] + Mc[2, 2])) / 2
    x = np.copysign(np.sqrt(max(0.0, 1 + Mc[0, 0] - Mc[1, 1] - Mc[2, 2])) / 2, Mc[2, 1] - Mc[1, 2])
    y = np.copysign(np.sqrt(max(0.0, 1 - Mc[0, 0] + Mc[1, 1] - Mc[2, 2])) / 2, Mc[0, 2] - Mc[2, 0])
    z = np.copysign(np.sqrt(max(0.0, 1 - Mc[0, 0] - Mc[1, 1] + Mc[2, 2])) / 2, Mc[1, 0] - Mc[0, 1])
    return w, x, y, z
parent = root.find_chain(body)[-2]
Mp, sp, tp = world(parent)
for side, v0, tri0 in WINGS:
    v1 = len(V) if side == WINGS[-1][0] else WINGS[1][1]; t1 = len(T) if side == WINGS[-1][0] else WINGS[1][2]
    node = N.NiNode(); node.name = b'PigWingR' if side > 0 else b'PigWingL'; node.flags = 14; node.scale = 1.0
    pivot = np.array((side * 9, 0, 44), float)
    tl = (pivot - tp) @ Mp.T / sp
    node.translation.x, node.translation.y, node.translation.z = map(float, tl)
    node.rotation.set_identity()
    shape = N.NiTriShape(); shape.deepcopy(body); shape.name = node.name + b'Mesh'
    shape.translation.x = shape.translation.y = shape.translation.z = 0.0; shape.rotation.set_identity(); shape.scale = 1.0
    shape.controller = None
    g = N.NiTriShapeData(); g.deepcopy(body.data); shape.data = g
    parent.add_child(node); node.add_child(shape)
    fill(shape, V[v0:v1], NO[v0:v1], UV[v0:v1], [tuple(np.array(q) - v0) for q in T[tri0:t1]])
    def nodemat(deg):
        "Stored rotation of the node that turns the flat wing deg degrees up about the body's long axis (root y)."
        return Mp @ turn('y', side * deg).T @ Mp.T
    rest = nodemat(WING_REST)
    for i in range(3):
        for j in range(3): setattr(node.rotation, 'm_%d%d' % (i + 1, j + 1), float(rest[i, j]))
    # the flap: a looping keyframe controller on the node, as the Radar Station's dish (flags 136, active, loop)
    tdata = N.NiTransformData(); tdata.rotation_type = N.KeyType.LINEARKEY
    tdata.num_rotation_keys = len(WING_FLAP); tdata.quaternion_keys.update_size()
    for k, (tk, deg) in zip(tdata.quaternion_keys, WING_FLAP):
        k.time = tk; k.value.w, k.value.x, k.value.y, k.value.z = map(float, quat(nodemat(deg).T))
    interp = N.NiTransformInterpolator(); interp.data = tdata; interp.scale = 1.0
    interp.translation.x, interp.translation.y, interp.translation.z = map(float, tl)
    interp.rotation.w, interp.rotation.x, interp.rotation.y, interp.rotation.z = map(float, quat(rest.T))
    ctrl = N.NiTransformController(); ctrl.flags = 136; ctrl.frequency = 1.0; ctrl.phase = 0.0
    ctrl.start_time = WING_FLAP[0][0]; ctrl.stop_time = WING_FLAP[-1][0]; ctrl.target = node; ctrl.interpolator = interp
    node.controller = ctrl
root.name = b'FlyingPig.nif'
b = io.BytesIO(); data.write(b); open(os.path.join(out, 'flying_pig.nif'), 'wb').write(b.getvalue())
print(len(V), 'vertices', len(T), 'triangles (wings flap: two looping keyframe controllers)')
