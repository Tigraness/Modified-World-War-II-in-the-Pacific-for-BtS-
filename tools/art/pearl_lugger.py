"""Models a pearling lugger of Broome and Thursday Island (about 16 m, two masts, white hull, canvas sails) with its dinghy,
paints it, and puts it on the boat bone of the Marine Reserve model of Leoreth's Dawn of Civilization, which is the stock
Fishing Boats model without the boat, so that the stock animations rock it on the water. The ring of buoys is taken out.
The lugger is original work for this mod.

python pearl_lugger.py nets.nif out_folder frame_button.dds     (needs PyFFI, numpy, Pillow)
"""
import io, os, sys, time
if not hasattr(time, 'clock'): time.clock = time.perf_counter   # PyFFI is older than Python 3.8
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from pyffi.formats.nif import NifFormat as N
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ddswrite
NIF, OUT, FRAME = sys.argv[1:4]
SCALE, SIZE = 3.6, 256                                   # metres to game units; texture size
TURN, SHIFT = -30., (-10., 22.)                           # broadside to the camera, and clear of the shells in the middle of the tile
WATER = 4.65                                             # the boat bone lies this far under the water

# ---- texture: rectangles (x0, y0, x1, y1) in pixels ----
R = {'hull': (2, 2, 254, 62), 'deck': (2, 68, 126, 124), 'sail': (130, 68, 254, 190), 'wood': (2, 130, 62, 158),
     'dark': (68, 130, 92, 158), 'shell': (98, 130, 126, 158), 'red': (2, 164, 30, 190), 'white': (36, 164, 62, 190),
     'rope': (68, 164, 92, 190)}
rng = np.random.default_rng(7)
tex = np.zeros((SIZE, SIZE, 3)) + 90
def fill(k, c, noise=5):
    x0, y0, x1, y1 = R[k]; x0 -= 2; y0 -= 2; x1 += 2; y1 += 2
    a = tex[y0:y1, x0:x1]; a[:] = np.array(c) + rng.normal(0, noise, a.shape[:2])[..., None]; return a
a = fill('hull', (232, 228, 214), 4)                     # u bow to stern, v keel (bottom) to rail (top)
h = a.shape[0]
for y in range(8, h, 7): a[y] *= .86                     # planks
a[:5] = (58, 78, 62)                                     # green rail
a[int(h * .62):] = np.array((128, 48, 36)) + rng.normal(0, 6, a[int(h * .62):].shape[:2])[..., None]   # red below the water
a[int(h * .58):int(h * .62)] = (40, 40, 40)
for x in rng.integers(0, a.shape[1], 26): a[5:int(h * .58), x] *= rng.uniform(.90, .97)               # rust and wear
a = fill('deck', (176, 142, 98), 6); a[::6] *= .68
a = fill('sail', (240, 226, 194), 4); a[:, ::14] *= .84; a[88:90] *= .8; a[104:106] *= .8
a += np.linspace(8, -16, a.shape[0])[:, None, None]
fill('wood', (134, 92, 52), 8); fill('dark', (44, 38, 34)); fill('red', (170, 44, 34)); fill('white', (238, 236, 226)); fill('rope', (92, 78, 58))
fill('shell', (214, 206, 196), 22)
tex = np.clip(tex, 0, 255).astype(np.uint8)

# ---- modelling, in metres: bow at -y, water at z = 0 ----
V, U, F = [], [], []
def add(v, uv, f, mat):
    x0, y0, x1, y1 = R[mat]; v = np.asarray(v, float); uv = np.clip(np.asarray(uv, float), 0, 1)
    uv = np.c_[x0 + uv[:, 0] * (x1 - x0), y0 + uv[:, 1] * (y1 - y0)] / SIZE
    for flip in (False, True):                           # every face from both sides: the game hides back faces
        n = sum(map(len, V)); V.append(v); U.append(uv)
        F.extend(tuple(n + i for i in (t[::-1] if flip else t)) for t in f)
def grid(P, mat, uv=None):
    P = np.asarray(P, float); m, n = P.shape[:2]
    if uv is None: uv = np.stack(np.meshgrid(np.linspace(0, 1, n), np.linspace(0, 1, m)), -1)
    f = []
    for i in range(m - 1):
        for j in range(n - 1):
            q = i * n + j; f += [(q, q + 1, q + n), (q + 1, q + n + 1, q + n)]
    add(P.reshape(-1, 3), np.asarray(uv).reshape(-1, 2), f, mat)
def bar(a, b, r0, r1=None, mat='wood', n=6):
    a, b = np.array(a, float), np.array(b, float); r1 = r0 if r1 is None else r1
    d = (b - a) / np.linalg.norm(b - a); s = np.cross(d, (1, 0, 0) if abs(d[0]) < .9 else (0, 1, 0)); s /= np.linalg.norm(s); t = np.cross(d, s)
    ring = [np.cos(k) * s + np.sin(k) * t for k in np.linspace(0, 2 * np.pi, n + 1)]
    grid([[a + r0 * q for q in ring], [b + r1 * q for q in ring]], mat)
    k = [b + r1 * q for q in ring[:-1]]; add(k, [(.5, .5)] * n, [(0, i, i + 1) for i in range(1, n - 1)], mat)
def box(c, s, mat, top=None):
    c, s = np.array(c, float), np.array(s, float) / 2
    p = lambda x, y, z: c + s * (x, y, z)
    for q in ([(-1, -1), (1, -1), (1, 1), (-1, 1), (-1, -1)],): grid([[p(x, y, -1) for x, y in q], [p(x, y, 1) for x, y in q]], mat)
    grid([[p(-1, -1, 1), p(1, -1, 1)], [p(-1, 1, 1), p(1, 1, 1)]], top or mat)
def hull(L, beam, free, draft, sheer, deck, at=(0, 0, 0), stern=.62, n=13):
    """Half sections from rail to keel at n stations, mirrored; a deck and the inside of the bulwark."""
    at = np.array(at, float); S, side = np.linspace(0, 1, n), []
    for s in S:
        w = beam / 2 * (np.sin(np.pi * min(s / .55, 1) / 2) ** .8 if s < .55 else 1 - (1 - stern) * ((s - .55) / .45) ** 2)
        w = max(w, .05); top = free + sheer * (2 * s - 1.1) ** 2
        rake = -L * .06 * (1 - s) ** 3; keel = -draft * min(1, .25 + 3 * s) * (1 if s < .8 else 1 - 1.1 * (s - .8) / .2)
        y = (s - .5) * L
        sec = [(1, top, 1), (.98, top * .5, .6), (.93, 0, .2), (.72, keel * .45, 0), (.36, keel * .8, 0), (0, keel, 0)]
        side.append([(w * a, y + rake * r * 1.6 + (.05 * L * r if s > .8 else 0) * (s - .8) / .2, z) for a, z, r in sec])
    side = np.array(side)                                # station, section point, xyz
    v = np.array([0, .28, .56, .66, .85, 1])
    for m in (1, -1):
        P = side * (m, 1, 1) + at; P = P if m == 1 else P[::-1]
        uv = np.stack([np.repeat((S if m == 1 else S[::-1])[:, None], 6, 1), np.repeat(v[None], n, 0)], -1)
        grid(P[:, ::-1], 'hull', uv=uv[:, ::-1])
    end = side[-1]; T = np.stack([end * (-1, 1, 1), end * (1, 1, 1)], 1) + at
    grid(T[::-1], 'hull', uv=[[(.93, q), (1, q)] for q in v[::-1]])
    inner = side[:, 0] * (.93, 1, 1); low = inner - (0, 0, deck)
    for m in (1, -1): grid(np.stack([inner * (m, 1, 1) + at, low * (m, 1, 1) + at], 0), 'white')
    d = np.stack([low * (-1, 1, 1), low], 1) + at
    grid(d, 'deck', uv=[[(0, s), (1, s)] for s in S])
    for m in (1, -1): grid(np.stack([side[:, 0] * (m, 1, 1) + at, inner * (m, 1, 1) + at], 0), 'wood')
def sail(tack, clew, throat, peak, belly, swing, n=7):
    """Four-cornered sail, bellied to +x, swung about its mast; tack and throat are at the mast."""
    c = [np.array((0, y, z), float) for y, z in (tack, clew, throat, peak)]; P, base = [], c[0]
    for t in np.linspace(1, 0, n):
        row = []
        for s in np.linspace(0, 1, n):
            p = (1 - t) * ((1 - s) * c[0] + s * c[1]) + t * ((1 - s) * c[2] + s * c[3])
            p[0] += belly * np.sin(np.pi * s ** .8) * (np.sin(np.pi * (.12 + .8 * t)))
            d = p - base; a = np.radians(swing) * (1 + .15 * t); row.append(base + (d[0] * np.cos(a) + d[1] * np.sin(a), d[1] * np.cos(a) - d[0] * np.sin(a), d[2]))
        P.append(row)
    grid(P, 'sail'); return np.array(P)

hull(16, 4.4, 1.25, 1.5, .75, .45)
bar((0, -8.0, 1.75), (0, -12.4, 2.5), .13, .08)                                      # bowsprit
bar((0, -3.0, .5), (0, -3.0, 11.6), .19, .09); bar((0, 4.7, .5), (0, 4.7, 9.2), .16, .08)   # masts
main = sail((-2.8, 2.7), (3.7, 2.9), (-2.8, 8.2), (1.2, 11.1), .85, 14)
miz = sail((4.9, 2.9), (9.6, 3.2), (4.9, 6.7), (7.8, 8.7), .6, 14)
for P in (main, miz): bar(P[0, 0], P[0, -1], .09); bar(P[-1, 0], P[-1, -1], .10)     # gaffs and booms
def tri(tack, head, clew, belly, n=6):
    a, b, c = (np.array(q, float) for q in (tack, head, clew)); P = []
    for t in np.linspace(1, 0, n):
        P.append([(1 - t) * (a + s * (c - a)) + t * b + np.array((belly * np.sin(np.pi * s) * (1 - t) * 1.2, 0, 0)) for s in np.linspace(0, 1, n)])
    grid(P, 'sail')
tri((0, -12.2, 2.6), (0, -3.6, 10.4), (.7, -5.6, 2.9), .55); tri((0, -8.3, 2.2), (0, -3.2, 8.2), (.6, -3.7, 2.5), .4)
for y, z, w in ((-3, 9.6, 1.9), (4.7, 7.8, 1.75)):                                   # shrouds
    for m in (1, -1):
        for dy in (.35, 1.2): bar((0, y, z), (m * w, y + dy, 1.3), .035, mat='rope', n=3)
bar((0, -3, 11.4), (0, 4.7, 9), .03, mat='rope', n=3); bar((0, -12.3, 2.5), (0, -3, 10.8), .03, mat='rope', n=3)
box((0, -.2, 1.35), (1.7, 2.2, .9), 'white', 'deck'); box((0, 2.4, 1.3), (1.1, 1.0, .9), 'red', 'dark')   # hatch, air pump
box((0, 6.4, 1.6), (1.9, 1.5, 1.1), 'white', 'wood')                                 # cabin top
for x, y in ((-1.1, -1.6), (1.05, 1.5), (-1.0, 3.4)): box((x, y, 1.15), (.8, .9, .6), 'wood', 'shell')    # boxes of shell
D = (4.4, 2.6, 0)                                                                   # dinghy on the camera side
hull(4.6, 1.7, .55, .3, .22, .3, at=D, stern=.75, n=8)
for y in (-.7, .6): box((D[0], D[1] + y, .5), (1.4, .3, .08), 'wood')
bar((D[0] - .5, D[1] - 1.6, .66), (D[0] + .35, D[1] + 1.7, .66), .05); bar((D[0], D[1] + 2.2, .5), (1.3, 7.6, 1.5), .03, mat='rope', n=3)

V, U, F = np.vstack(V) * SCALE, np.vstack(U), np.array(F)
V[:, 2] += WATER
data = N.Data(); data.read(io.BytesIO(open(NIF, 'rb').read())); root = data.roots[0]
nodes = {q.name: q for q in root.tree() if isinstance(q, N.NiNode)}
B = np.array(nodes[b'Bone_Boat'].rotation.as_list())     # row vectors: world = local @ B
a = np.radians(TURN); V[:, :2] = V[:, :2] @ np.array([[np.cos(a), np.sin(a)], [-np.sin(a), np.cos(a)]])
V += np.array([*SHIFT, 0]) @ B.T
NO = np.zeros_like(V); fn = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]])
keep = np.linalg.norm(fn, axis=1) > 1e-6; F, fn = F[keep], fn[keep]
for k in range(3): np.add.at(NO, F[:, k], fn)
NO /= np.maximum(np.linalg.norm(NO, axis=1), 1e-9)[:, None]
print('vertices', len(V), 'triangles', len(F), 'size', np.ptp(V, axis=0).round(1))

# ---- write the model ----
old = next(q for q in root.tree() if isinstance(q, N.NiTriShape) and q.name == b'Buoys'); bone = nodes[b'Bone_Boat']
ring = next(q for q in nodes.values() if any(k is old for k in q.children))
s = N.NiTriShape(); s.name = b'PearlLugger'; s.flags = old.flags; s.scale = 1.0; s.rotation.set_identity()
s.num_properties = old.num_properties; s.properties.update_size()
for i, p in enumerate(old.properties): s.properties[i] = p
for p in s.properties:
    if isinstance(p, N.NiTexturingProperty): p.base_texture.source.file_name = b'Lugger.dds'
    if isinstance(p, N.NiMaterialProperty): p.name = b'lugger'
g = N.NiTriShapeData(); g.num_vertices = len(V); g.has_vertices = g.has_normals = True; g.num_uv_sets = 1; g.has_uv = True
g.vertices.update_size(); g.normals.update_size(); g.uv_sets.update_size(); g.consistency_flags = old.data.consistency_flags
for i in range(len(V)):
    q = g.vertices[i]; q.x, q.y, q.z = map(float, V[i]); q = g.normals[i]; q.x, q.y, q.z = map(float, NO[i])
    q = g.uv_sets[0][i]; q.u, q.v = map(float, U[i])
g.set_triangles([tuple(map(int, t)) for t in F]); g.update_center_radius(); s.data = g
for holder, kids in ((ring, [q for q in ring.children if q is not old]), (bone, list(bone.children) + [s])):
    holder.num_children = len(kids); holder.children.update_size()
    for i, q in enumerate(kids): holder.children[i] = q
b = io.BytesIO(); data.write(b); os.makedirs(OUT, exist_ok=True); open(os.path.join(OUT, 'Nets.nif'), 'wb').write(b.getvalue())
ddswrite.save(Image.fromarray(tex).convert('RGBA'), os.path.join(OUT, 'Lugger.dds'))

# ---- button: the lugger on the sea, in the frame of the pearl button ----
import r3
parts_ = r3.load(os.path.join(OUT, 'Nets.nif')); W = 512
im = r3.render(parts_, yaw=118, pitch=16, ppu=7); im = im.crop(im.getbbox())
k = min(400 / im.width, 390 / im.height); im = im.resize((int(im.width * k), int(im.height * k)), 1)
sky = np.zeros((W, W, 3)); y = np.arange(W)[:, None]
sky[:] = np.where(y < 330, 1, 0)[..., None] * (np.array((150, 186, 206)) + (y[..., None] / 330) * np.array((56, 34, 18))) + np.where(y >= 330, 1, 0)[..., None] * (np.array((38, 104, 134)) - ((y[..., None] - 330) / 182) * np.array((18, 44, 44)))
bg = Image.fromarray(sky.clip(0, 255).astype(np.uint8)).convert('RGBA'); dr = ImageDraw.Draw(bg)
for q in range(90):
    x, yy = rng.integers(0, W), rng.integers(338, W); dr.line((x, yy, x + 14 + (yy - 330) // 4, yy), (110, 166, 184, 255), 2)
x0, y0 = (W - im.width) // 2, 432 - im.height
bg.alpha_composite(im, (x0, y0))
wave = bg.crop((0, 412, W, W)); sea = Image.fromarray(sky.astype(np.uint8)).convert('RGBA').crop((0, 412, W, W)); sea.putalpha(Image.linear_gradient('L').resize((W, 100)).point(lambda q: min(255, q * 5)))
wave.alpha_composite(sea); bg.paste(wave, (0, 412))
small = bg.resize((64, 64), 1)
fr = np.array(Image.open(FRAME).convert('RGBA')); btn = np.array(small); edge = np.ones((64, 64), bool); edge[3:61, 3:61] = False
c = np.hypot(*np.mgrid[-31.5:32, -31.5:32]) > 38; edge |= c & (fr[..., 3] < 250); btn[edge] = fr[edge]
ddswrite.save(Image.fromarray(btn), os.path.join(OUT, 'button.dds'), 'DXT3' if 'DXT3' in open(ddswrite.__file__).read() else 'DXT1')
