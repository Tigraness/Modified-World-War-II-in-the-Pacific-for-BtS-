"""Puts dailidgleb's Panhard 178 (47 mm gun, round 1945 turret; CC BY 4.0, from Sketchfab) on the skeleton of the 1939
mod's Sd.Kfz. 222, so that the 222's animations drive it, and paints a texture for it (the original has plain colours).

python panhard178.py <folder with scene.gltf> sdkfz222.nif out_folder     (needs PyFFI, numpy, Pillow, xatlas)
"""
import io, json, os, sys, time
if not hasattr(time, 'clock'): time.clock = time.perf_counter   # PyFFI is older than Python 3.8
import numpy as np, xatlas
from PIL import Image, ImageFilter
from pyffi.formats.nif import NifFormat as N
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ddswrite
SRC, NIF, OUT = sys.argv[1:4]
SIZE, SCALE = 512, 0.0365                                # texture size; model millimetres to game units
OLIVE = (84, 90, 54)
PAINT = {'main': OLIVE, 'rubber': (42, 41, 39), 'dark_metal': (58, 58, 52), 'second': (46, 48, 38), 'metal': (84, 64, 48),
         'red_lights': (130, 26, 22), 'void': (14, 14, 12), 'light': (205, 205, 190), 'glass': (120, 135, 138),
         'lambert5': (128, 116, 78), 'pasted__lambert6': (134, 122, 82), 'pasted__lambert5': (116, 104, 70),
         'pasted__pasted__lambert5': (92, 66, 40), 'material': (165, 36, 36), 'blue': (38, 62, 130), 'white': (212, 210, 198)}

# ---- read the model: x right, front at -y, ground at z = 0, turret axis over the skeleton's turret bone ----
g = json.load(open(os.path.join(SRC, 'scene.gltf'))); raw = open(os.path.join(SRC, 'scene.bin'), 'rb').read()
def acc(i):
    a = g['accessors'][i]; v = g['bufferViews'][a['bufferView']]
    n = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3}[a['type']]; dt = {5126: '<f4', 5125: '<u4', 5123: '<u2'}[a['componentType']]
    assert v.get('byteStride', 0) in (0, 4 * n)
    return np.frombuffer(raw, dt, a['count'] * n, v.get('byteOffset', 0) + a.get('byteOffset', 0)).reshape(-1, n)
V, NO, T, MAT, BONE = [], [], [], [], []; base = 0
mats = [m['name'] for m in g['materials']]
for m in g['meshes']:
    p = m['primitives'][0]; v = acc(p['attributes']['POSITION']).astype(float); n = acc(p['attributes']['NORMAL']).astype(float)
    t = acc(p['indices']).reshape(-1, 3).astype(int); turret = m['name'].startswith('polySurface138')
    V.append(np.c_[(v[:, 0] + 39) * SCALE, (13 - v[:, 2]) * SCALE + .95, (v[:, 1] - 18) * SCALE])
    NO.append(np.c_[n[:, 0], -n[:, 2], n[:, 1]]); T.append(t + base); base += len(v)
    MAT += [p['material']] * len(t)
    b = np.full(len(v), 1 if turret else 0)
    if m['name'] == 'polySurface138_main_0':             # the gun: connected part that reaches past the mantlet
        _, inv = np.unique(v.round(), axis=0, return_inverse=True); inv = inv.ravel(); lab = np.arange(inv.max() + 1)
        while True:
            new = lab.copy(); e = lab[inv[t]].min(1)
            for k in range(3): np.minimum.at(new, inv[t[:, k]], e)
            if (new == lab).all(): break
            lab = new
        gun = lab[inv] == lab[inv][v[:, 2].argmax()]; b[gun] = 2
        print('gun', gun.sum(), 'vertices', v[gun].min(0).round(), v[gun].max(0).round())
    BONE.append(b)
V, NO, T, MAT, BONE = np.vstack(V), np.vstack(NO), np.vstack(T), np.array(MAT), np.concatenate(BONE)
f = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); ok = np.linalg.norm(f, axis=1) > 1e-7
T, MAT, f = T[ok], MAT[ok], f[ok]
print('winding agrees with normals:', ((f * NO[T].sum(1)).sum(1) > 0).mean().round(3))
NO /= np.maximum(np.linalg.norm(NO, axis=1, keepdims=True), 1e-9)

# ---- unwrap ----
at = xatlas.Atlas(); at.add_mesh(V.astype(np.float32), T.astype(np.uint32), NO.astype(np.float32))
po = xatlas.PackOptions(); po.resolution = SIZE; po.padding = 2; po.create_image = False
at.generate(pack_options=po); vm, T2, UV = at[0]
print('atlas', at.width, at.height, 'charts', at.chart_count, 'pages', at.atlas_count)
assert at.atlas_count == 1
V, NO, BONE, T = V[vm], NO[vm], BONE[vm], T2.astype(int)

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
for k, y, x, w in raster(px[T], (SIZE, SIZE), 0):
    pos[y, x] = w @ V[T[k]]; nor[y, x] = w @ NO[T[k]]; mat[y, x] = MAT[k]
on = mat >= 0; Pp = pos[on]; Pn = nor[on]; Pn /= np.maximum(np.linalg.norm(Pn, axis=1, keepdims=True), 1e-9)

# ---- soft shadow in corners: how much open sky each texel sees, from 60 directions ----
seen, tot = np.zeros(len(Pp)), np.zeros(len(Pp)); R = 256; r = 105.0
for k in range(60):
    z = 1 - 1.55 * (k + .5) / 60; a = k * 2.39996; d = np.array([np.sqrt(1 - z * z) * np.cos(a), np.sqrt(1 - z * z) * np.sin(a), z])
    e1 = np.cross(d, (0, 0, 1) if abs(z) < .9 else (1, 0, 0)); e1 /= np.linalg.norm(e1); e2 = np.cross(d, e1); B = np.stack([e1, e2, d])
    q = (V - (0, 0, 40)) @ B.T; s = np.c_[(q[:, :2] / r + 1) * R / 2, q[:, 2]]; zb = np.full((R, R), -1e9)
    for i, y, x, w in raster(s[T][:, :, :2], (R, R), 0): zb[y, x] = np.maximum(zb[y, x], w @ s[T[i], 2])
    h = (Pp - (0, 0, 40) + Pn * .8) @ B.T; ix = ((h[:, :2] / r + 1) * R / 2).astype(int).clip(0, R - 1)
    c = np.maximum(Pn @ d, 0) * (1.3 if z > 0 else .5); seen += c * (h[:, 2] > zb[ix[:, 1], ix[:, 0]] - .8); tot += c
ao = np.where(tot > 0, seen / np.maximum(tot, 1e-9), .4)

# ---- paint ----
rng = np.random.RandomState(178)
def noise(cell):
    "Smooth 3D noise read at every texel, so that it runs on across seams."
    G = rng.rand(64, 64, 64); q = Pp / cell + 20; i = np.floor(q).astype(int); fr = q - i; fr = fr * fr * (3 - 2 * fr); o = 0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                w = np.prod(np.where([dx, dy, dz], fr, 1 - fr), axis=1)
                o = o + w * G[(i[:, 0] + dx) % 64, (i[:, 1] + dy) % 64, (i[:, 2] + dz) % 64]
    return o - .5
c = np.array([PAINT[m] for m in mats], float)[mat[on]]
c *= (1 + .22 * noise(14) + .20 * noise(4) + .16 * noise(1.2))[:, None]                        # uneven, worn paint
main = mat[on] == mats.index('main')
low = np.clip((26 - Pp[:, 2]) / 26, 0, 1) * (.75 + noise(5)); dust = np.clip(low * .55, 0, .5)
c = c * (1 - dust[:, None]) + np.array((126, 108, 78)) * dust[:, None]                         # road dust, thicker near the ground
chip = main & (noise(1.6) + noise(.8) > .52); c[chip] = c[chip] * .55 + 30                     # chipped spots
c *= (.42 + .66 * ao)[:, None]
img = np.zeros((SIZE, SIZE, 3)); img[on] = c; have = on.copy()
for _ in range(6):                                                                             # bleed past the seams
    s = np.zeros_like(img); n = np.zeros((SIZE, SIZE))
    for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        h = np.roll(have, (dy, dx), (0, 1)); s += np.roll(img, (dy, dx), (0, 1)) * h[..., None]; n += h
    new = ~have & (n > 0); img[new] = s[new] / n[new][:, None]; have |= new
img[~have] = np.array(OLIVE) * .7
os.makedirs(OUT, exist_ok=True)
ddswrite.save(Image.fromarray(img.clip(0, 255).astype(np.uint8)).convert('RGBA'), os.path.join(OUT, 'panhard178.dds'), 'DXT3')

# ---- put it on the skeleton ----
data = N.Data(); data.read(io.BytesIO(open(NIF, 'rb').read())); root = data.roots[0]
shape = [b for b in root.tree() if isinstance(b, N.NiTriShape)]; assert len(shape) == 1; shape = shape[0]; d = shape.data
off = np.array([shape.skin_instance.data.skin_transform.translation.x, shape.skin_instance.data.skin_transform.translation.y,
                shape.skin_instance.data.skin_transform.translation.z])
v = V + off; d.num_vertices = len(v); d.vertices.update_size(); d.has_normals = True; d.normals.update_size(); d.uv_sets.update_size()
if d.has_vertex_colors:
    d.vertex_colors.update_size()
    for q in d.vertex_colors: q.r = q.g = q.b = q.a = 1
for i in range(len(v)):
    d.vertices[i].x, d.vertices[i].y, d.vertices[i].z = map(float, v[i]); d.normals[i].x, d.normals[i].y, d.normals[i].z = map(float, NO[i])
    d.uv_sets[0][i].u, d.uv_sets[0][i].v = map(float, UV[i])
d.num_match_groups = 0; d.match_groups.update_size(); d.set_triangles([tuple(map(int, t)) for t in T]); d.update_center_radius()
si = shape.skin_instance; assert si.bones[3].name == b'SdKfz222'                                  # the 222's 4th bone held one stray triangle
for q in (si, si.data): q.num_bones = 3
si.bones.update_size(); si.data.bone_list.update_size()
names = {b'Dummy_Tank_Body': 0, b'Dummy_Tank_Turret': 1, b'Dummy_Tank_Cannon': 2}
for bone, sk in zip(shape.skin_instance.bones, shape.skin_instance.data.bone_list):
    ids = np.flatnonzero(BONE == names[bone.name]) if bone.name in names else np.array([], int)
    sk.num_vertices = len(ids); sk.vertex_weights.update_size()
    for w, i in zip(sk.vertex_weights, ids): w.index = int(i); w.weight = 1.0
shape.update_skin_center_radius(); shape.update_skin_partition(maxbonesperpartition=4, maxbonespervertex=4, stripify=False)
for p in shape.properties:
    if isinstance(p, N.NiTexturingProperty): p.base_texture.source.file_name = b'panhard178.dds'
for q in root.tree():                                                                          # muzzle flash at the end of the new gun
    if isinstance(q, N.NiNode) and q.name == b'EFFECT_WEAPON_PANZER_FIRE':
        q.translation.x, q.translation.y, q.translation.z = -1.7, -62.0, 64.5
b = io.BytesIO(); data.write(b); open(os.path.join(OUT, 'panhard178.nif'), 'wb').write(b.getvalue())
print(len(V), 'vertices', len(T), 'triangles', V.min(0).round(1), V.max(0).round(1))
