"""Small solid modeller for map units, taken out of arl44.py so that more than one model can use it: closed solids in metres,
one unwrapped and painted texture, soft corner shadows, and plain (unskinned) meshes hung on the nodes of an existing unit's
skeleton, so that the skeleton's own animations move them. Used by drum_cannon.py and armored_truck.py.
Needs PyFFI, numpy, Pillow, xatlas."""
import io, os, sys, time
if not hasattr(time, 'clock'): time.clock = time.perf_counter   # PyFFI is older than Python 3.8
import numpy as np, xatlas
from PIL import Image
from pyffi.formats.nif import NifFormat as N
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ddswrite
MAXV = 2400                                              # most vertices in one mesh piece (see split_panhard.py)
parts = []                                               # (vertices, faces, material, node, both sides?)

def add(v, f, mat='paint', node=0, side=False):
    "Adds a closed solid; its faces are turned outward by the sign of its volume."
    v = np.array(v, float); t = [(p[0], p[i], p[i + 1]) for p in f for i in range(1, len(p) - 1)]
    a, b, c = (v[[q[k] for q in t]] for k in range(3)); o = v.mean(0)
    if (np.cross(a - o, b - o) * (c - o)).sum() < 0: t = [(q[0], q[2], q[1]) for q in t]
    parts.append((v, np.array(t), mat, node, side))
def loft(rings, caps=(True, True), **kw):
    "Skin over rings of equally many points."
    n = len(rings[0]); f = [(i * n + k, i * n + (k + 1) % n, (i + 1) * n + (k + 1) % n, (i + 1) * n + k) for i in range(len(rings) - 1) for k in range(n)]
    if caps[0]: f.append(tuple(range(n))[::-1])
    if caps[1]: f.append(tuple((len(rings) - 1) * n + k for k in range(n)))
    add(np.concatenate(rings), f, **kw)
def box(c, s, turn=0., **kw):
    "Box; turn = degrees round the vertical."
    x, y, z = np.array(s) / 2; c = np.array(c, float); a = np.radians(turn); R = np.array([[np.cos(a), np.sin(a), 0], [-np.sin(a), np.cos(a), 0], [0, 0, 1]])
    loft([c + np.array([(-x, -y, h), (x, -y, h), (x, y, h), (-x, y, h)]) @ R for h in (-z, z)], **kw)
def frame(d):
    d = np.array(d, float); d /= np.linalg.norm(d); s = np.cross(d, (0, 0, 1.) if abs(d[2]) < .95 else (0, 1., 0)); s /= np.linalg.norm(s)
    return d, s, np.cross(s, d)
def turned(o, d, prof, n=12, caps=(True, True), turn=0., **kw):
    "Body turned round the line from o along d; prof = (distance along the line, radius)."
    d, s, u = frame(d); a = np.arange(n) * 2 * np.pi / n + turn; o = np.array(o, float)
    loft([o + d * h + (np.cos(a)[:, None] * s + np.sin(a)[:, None] * u) * r for h, r in prof], caps=caps, **kw)
def rod(a, b, r, n=6, **kw):
    a, b = np.array(a, float), np.array(b, float); turned(a, b - a, [(0, r), (np.linalg.norm(b - a), r)], n, **kw)
def bar(a, b, w, h=None, **kw):
    a, b = np.array(a, float), np.array(b, float); d, s, u = frame(b - a); h = h or w
    loft([p + np.array([s * x * w / 2 + u * z * h / 2 for x, z in ((-1, -1), (1, -1), (1, 1), (-1, 1))]) for p in (a, b)], **kw)
def slab(poly, x0, x1, **kw):
    "Side-view outline (y, z) drawn out from x0 to x1."
    loft([[(x, y, z) for y, z in poly] for x in (x0, x1)], **kw)
def bag(c, size, turn, sag=0., n=8, **kw):
    "A filled sandbag: a pillow with pinched ends."
    L, W, H = size; a = np.radians(turn); R = np.array([[np.cos(a), np.sin(a), 0], [-np.sin(a), np.cos(a), 0], [0, 0, 1]]); g = np.arange(n) * 2 * np.pi / n
    rings = []
    for x, k in ((-.5, .42), (-.40, .86), (0, 1.), (.40, .86), (.5, .42)):
        co, si = np.cos(g), np.sin(g); q = np.c_[np.full(n, x * L), np.sign(co) * abs(co) ** .7 * W / 2 * k, np.sign(si) * abs(si) ** .75 * H / 2 * (k if k > .8 else .6) - sag * (1 - (2 * x) ** 2)]
        rings.append(q @ R + np.array(c, float))
    loft(rings, **kw)

def shade(v, t):
    "Normals: smooth within 40 degrees, hard beyond."
    fn = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]); ar = np.linalg.norm(fn, axis=1); ok = ar > 1e-9; t, fn, ar = t[ok], fn[ok], ar[ok]
    u = fn / ar[:, None]; out = {}; V, NO, T = [], [], []; key = [tuple(x) for x in v.round(5)]; near = {}
    for i, q in enumerate(t):
        for c in q: near.setdefault(key[c], []).append(i)
    for i, q in enumerate(t):
        r = []
        for c in q:
            s = [j for j in near[key[c]] if u[j] @ u[i] > .766]; n = fn[s].sum(0); n /= np.linalg.norm(n); k = key[c] + tuple(n.round(3))
            if k not in out: out[k] = len(V); V.append(v[c]); NO.append(n)
            r.append(out[k])
        T.append(r)
    return np.array(V), np.array(NO), np.array(T)

def raster(P, shape):
    "Yields the pixels and barycentric weights of each triangle."
    H, W = shape
    for k, (a, b, c) in enumerate(P):
        d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
        if abs(d) < 1e-9: continue
        x0, x1 = int(max(min(a[0], b[0], c[0]), 0)), int(min(max(a[0], b[0], c[0]) + 1, W)); y0, y1 = int(max(min(a[1], b[1], c[1]), 0)), int(min(max(a[1], b[1], c[1]) + 1, H))
        if x1 <= x0 or y1 <= y0: continue
        X, Y = np.meshgrid(np.arange(x0, x1) + .5, np.arange(y0, y1) + .5)
        u = ((b[1] - c[1]) * (X - c[0]) + (c[0] - b[0]) * (Y - c[1])) / d; w = ((c[1] - a[1]) * (X - c[0]) + (a[0] - c[0]) * (Y - c[1])) / d
        m = (u >= -1e-4) & (w >= -1e-4) & (u + w <= 1.0001)
        if m.any(): yield k, Y[m].astype(int), X[m].astype(int), np.stack([u[m], w[m], 1 - u[m] - w[m]], 1)

class Model:
    """Unwraps, paints and holds the parts. paint(model) gets the texels: P (metres), N (normals), M (material names), C (colours to change),
    noise(cell in metres). extra = [(vertices in metres, triangles)] only throws shadow (a crew with its own skin)."""
    def __init__(self, colours, size=512, seed=1, big={}, extra=(), base=(90, 85, 70)):
        names = list(colours); V, NO, T, M, PI, ND, SD = [], [], [], [], [], [], []; n = 0
        for i, (v, t, m, node, side) in enumerate(parts):
            a, b, c = shade(v, t); V.append(a); NO.append(b); T.append(c + n); n += len(a); M += [names.index(m)] * len(c); PI += [i] * len(c); ND += [node] * len(c); SD += [side] * len(c)
        V, NO, T, M, ND, SD = np.vstack(V), np.vstack(NO), np.vstack(T), np.array(M), np.array(ND), np.array(SD)
        X = V.copy()
        for m, k in big.items(): X[np.unique(T[M == names.index(m)])] *= k                       # more texels for some materials
        at = xatlas.Atlas(); at.add_mesh(X.astype(np.float32), T.astype(np.uint32), NO.astype(np.float32)); po = xatlas.PackOptions(); po.resolution = size; po.padding = 2; po.create_image = False
        at.generate(pack_options=po); vm, T2, UV = at[0]; T2 = T2.astype(int); print('atlas', at.width, at.height, 'pages', at.atlas_count, 'use', round(at.utilization, 2)); assert at.atlas_count == 1
        SV, SN = V[vm], NO[vm]; side = np.zeros(len(vm), bool); side[T2[SD]] = True
        k = np.flatnonzero(SD); re = np.full(len(vm), -1); us = np.flatnonzero(side); re[us] = np.arange(len(us)) + len(vm)          # mirrored copies share the skin
        self.V = np.vstack([SV, SV[us] * (-1, 1, 1)]); self.N = np.vstack([SN, SN[us] * (-1, 1, 1)]); self.UV = np.vstack([UV, UV[us]])
        self.T = np.vstack([T2, re[T2[k]][:, ::-1]]); self.node = np.r_[ND, ND[k]]; print(len(self.V), 'vertices', len(self.T), 'triangles', self.V.min(0).round(2), self.V.max(0).round(2))
        pos, nor, mat = np.zeros((size, size, 3)), np.zeros((size, size, 3)), np.full((size, size), -1)
        for q, y, x, w in raster(UV[T2] * (at.width, at.height) if UV.max() > 1.5 else UV[T2] * size, (size, size)): pos[y, x] = w @ SV[T2[q]]; nor[y, x] = w @ SN[T2[q]]; mat[y, x] = M[q]
        on = mat >= 0; self.P = pos[on]; self.Nt = nor[on]; self.Nt /= np.maximum(np.linalg.norm(self.Nt, axis=1, keepdims=True), 1e-9); self.M = np.array(names)[mat[on]]
        self.C = np.array([colours[m] for m in names], float)[mat[on]]; self.rng = np.random.RandomState(seed); self.G = self.rng.rand(64, 64, 64); self.on, self.size, self.basecol = on, size, base
        self.sky(extra)
    def sky(self, extra, dirs=48, R=300):
        "How much open sky each texel sees."
        VV, TT = [self.V], [self.T]; n = len(self.V)
        for v, t in extra: VV.append(v); TT.append(np.array(t) + n); n += len(v)
        VV, TT = np.vstack(VV), np.vstack(TT); C = (VV.min(0) + VV.max(0)) / 2; r = np.linalg.norm(VV - C, axis=1).max() * 1.02; e = r / 120; seen = tot = 0
        for k in range(dirs):
            z = 1 - 1.5 * (k + .5) / dirs; a = k * 2.39996; d = np.array([np.sqrt(1 - z * z) * np.cos(a), np.sqrt(1 - z * z) * np.sin(a), z]); d, e1, e2 = frame(d); B = np.stack([e1, e2, d])
            q = (VV - C) @ B.T; s = np.c_[(q[:, :2] / r + 1) * R / 2, q[:, 2]]; zb = np.full((R, R), -1e9)
            for i, y, x, w in raster(s[TT][:, :, :2], (R, R)): zb[y, x] = np.maximum(zb[y, x], w @ s[TT[i], 2])
            h = (self.P - C + self.Nt * e * 1.3) @ B.T; ix = ((h[:, :2] / r + 1) * R / 2).astype(int).clip(0, R - 1); c = np.maximum(self.Nt @ d, 0) * (1.3 if z > 0 else .5)
            seen = seen + c * (h[:, 2] > zb[ix[:, 1], ix[:, 0]] - e * 1.3); tot = tot + c
        self.ao = np.where(tot > 0, seen / np.maximum(tot, 1e-9), .4)
    def noise(self, cell):
        "Smooth 3D noise, -0.5 to 0.5, that runs on across seams."
        q = self.P / cell + 20; i = np.floor(q).astype(int); f = q - i; f = f * f * (3 - 2 * f); o = 0
        for dx in (0, 1):
            for dy in (0, 1):
                for dz in (0, 1): o = o + np.prod(np.where([dx, dy, dz], f, 1 - f), axis=1) * self.G[(i[:, 0] + dx) % 64, (i[:, 1] + dy) % 64, (i[:, 2] + dz) % 64]
        return o - .5
    def save(self, path, dark=.42, light=.66):
        S = self.size; img = np.zeros((S, S, 3)); img[self.on] = self.C * (dark + light * self.ao)[:, None]; have = self.on.copy()
        for _ in range(6):                                                                     # bleed past the seams
            s = np.zeros_like(img); n = np.zeros((S, S))
            for a, x in ((0, 1), (0, -1), (1, 0), (-1, 0)): h = np.roll(have, (a, x), (0, 1)); s += np.roll(img, (a, x), (0, 1)) * h[..., None]; n += h
            new = ~have & (n > 0); img[new] = s[new] / n[new][:, None]; have |= new
        img[~have] = self.basecol; ddswrite.save(Image.fromarray(img.clip(0, 255).astype(np.uint8)).convert('RGBA'), path, 'DXT3')

# ---- the unit file ----
def read(path):
    d = N.Data(); d.read(io.BytesIO(open(path, 'rb').read())); return d
def find(root, name): return next(b for b in root.tree() if isinstance(b, N.NiNode) and b.name == name.encode())
def drop(root, blocks):
    "Takes blocks out of the tree."
    for b in list(root.tree()):
        if isinstance(b, N.NiNode):
            k = [c for c in b.children if c is not None and not any(c is x for x in blocks)]
            b.num_children = len(k); b.children.update_size()
            for i, c in enumerate(k): b.children[i] = c
            e = [c for c in b.effects if c is not None and not any(c is x for x in blocks)]
            b.num_effects = len(e); b.effects.update_size()
            for i, c in enumerate(e): b.effects[i] = c
def hang(root, node, name, V, NO, UV, T, tex, material):
    "Hangs a mesh, given in the model's own space at rest, on a node, in pieces of at most MAXV vertices."
    inv = np.linalg.inv(np.array(node.get_transform(root).as_list())); LV = (np.c_[V, np.ones(len(V))] @ inv)[:, :3]; LN = NO @ inv[:3, :3]; todo, k = [np.asarray(T)], 0
    while todo:
        t = todo.pop()
        if len(np.unique(t)) > MAXV: y = LV[t].mean(1)[:, 1]; m = np.median(y); todo += [t[y <= m], t[y > m]]; continue
        used = np.unique(t); re = np.full(len(V), -1); re[used] = np.arange(len(used)); s = N.NiTriShape(); s.name = (name + ('_%d' % k if k else '')).encode(); k += 1; s.flags = 4
        s.rotation.set_identity(); s.scale = 1.; tp = N.NiTexturingProperty(); tp.flags = 0; tp.apply_mode = 2; tp.texture_count = 7; tp.has_base_texture = True; src = N.NiSourceTexture(); src.use_external = 1
        src.file_name = tex.encode(); src.pixel_layout = 5; src.use_mipmaps = 1; src.alpha_format = 3; src.unknown_byte = 1; src.is_static = 1
        tp.base_texture.source = src; tp.base_texture.clamp_mode = 3; tp.base_texture.filter_mode = 2; s.num_properties = 2; s.properties.update_size(); s.properties[0] = tp; s.properties[1] = material
        d = N.NiTriShapeData(); d.num_vertices = len(used); d.has_vertices = True; d.vertices.update_size(); d.has_normals = True; d.normals.update_size(); d.num_uv_sets = 1; d.uv_sets.update_size(); d.consistency_flags = 0x4000
        for i, j in enumerate(used):
            d.vertices[i].x, d.vertices[i].y, d.vertices[i].z = map(float, LV[j]); d.normals[i].x, d.normals[i].y, d.normals[i].z = map(float, LN[j]); d.uv_sets[0][i].u, d.uv_sets[0][i].v = map(float, UV[j])
        d.set_triangles([tuple(map(int, re[q])) for q in t]); d.update_center_radius(); s.data = d; node.add_child(s)
def move(root, name, p):
    "Puts an effect node at p, given in the model's own space."
    n = find(root, name); par = next(b for b in root.tree() if isinstance(b, N.NiNode) and any(c is n for c in b.children))
    q = np.r_[p, 1.] @ np.linalg.inv(np.array(par.get_transform(root).as_list())); n.translation.x, n.translation.y, n.translation.z = map(float, q[:3])
def write(data, path):
    b = io.BytesIO(); data.write(b); open(path, 'wb').write(b.getvalue()); c = N.Data(); c.read(io.BytesIO(b.getvalue()))
    print(os.path.basename(path), len(b.getvalue()), 'bytes', [(q.name.decode(), q.data.num_vertices, q.data.num_triangles) for q in c.roots[0].tree() if isinstance(q, N.NiTriBasedGeom)])
