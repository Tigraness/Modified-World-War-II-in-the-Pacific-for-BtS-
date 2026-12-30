"""Models Communist China's oil drum cannon of 1948 ("Flying Thunder"): a petrol drum dug in at 45 degrees behind sandbags, wire wound round
its middle, round explosive packs beside it, and two men of the mod's own Chinese infantry as its crew. It hangs on the skeleton of the
stock Artillery: drum and logs on the part that jumps when the gun fires, earth, bags and men on the part that stays still.
Original work for this mod (earth, drum, packs); the men are the mod's own model, bent into new poses.
python drum_cannon.py <152 mm ML-20.nif> <chiin.nif> out_folder"""
import sys, os
from crew import *
SRC, MAN, OUT = sys.argv[1:4]; S = 36.0; os.makedirs(OUT, exist_ok=True)
COL = {'drum': (122, 62, 44), 'inside': (20, 17, 15), 'wire': (58, 54, 50), 'earth': (118, 92, 62), 'bag': (158, 140, 98), 'log': (112, 82, 52), 'pack': (172, 150, 104), 'rope': (84, 62, 38), 'iron': (70, 66, 62)}
STILL, JUMP = 0, 1; rng = np.random.RandomState(48)

# earth thrown up round the pit
n = 26; rad = lambda k, r: r * (1 + .07 * np.sin(k * 2.4) + .05 * np.sin(k * 5.1 + 1)); an = np.arange(n) * 2 * np.pi / n
loft([[(rad(k, r) * np.cos(a), .06 + rad(k, r) * 1.02 * np.sin(a), z + (.045 * np.sin(k * 3.3 + j) if 0 < j else 0)) for k, a in enumerate(an)] for j, (r, z) in enumerate(((1.20, -.02), (1.02, .10), (.82, .20), (.55, .24), (.25, .22)))], mat='earth')
for k in range(12): a = rng.rand() * 6.3; r = 1.02 + rng.rand() * .16; box((r * np.cos(a), .06 + r * np.sin(a), .05), rng.rand(3) * .08 + .06, turn=rng.rand() * 90, mat='earth')

# the drum: 45 degrees, mouth forward (-y) and up; rolling hoops, rim, dark open mouth
D = np.array((0, -np.cos(np.radians(47)), np.sin(np.radians(47)))); O = np.array((0, .52, .10)); R = .41; L = 1.22
hoop = lambda h: [(h - .045, R), (h - .018, R + .035), (h + .018, R + .035), (h + .045, R)]
turned(O, D, [(0, R - .02), (.02, R + .02), (.05, R)] + hoop(.42) + hoop(.82) + [(L - .05, R), (L - .03, R + .028), (L, R + .028), (L, R - .03), (L - .10, R - .035)], 20, caps=(True, False), mat='drum', node=JUMP)
turned(O, D, [(L - .02, R - .031), (.30, R - .036)], 20, mat='inside', node=JUMP); parts[-1] = (parts[-1][0], parts[-1][1][:, ::-1], *parts[-1][2:])   # seen from within
turned(O, D, [(.29, R - .05), (.31, R - .05)], 20, mat='inside', node=JUMP)
for h in (.56, .62, .68, .95, 1.01): turned(O, D, [(h - .018, R + .006), (h - .008, R + .022), (h + .008, R + .022), (h + .018, R + .006)], 20, mat='wire', node=JUMP)
turned(O + D * .62 + np.array((R + .02, 0, .0)), (1, 0, 0), [(0, .05), (.05, .05)], 6, mat='iron', node=JUMP)                         # knot of the wire
for s in (1, -1): rod((s * .50, -.62, .30), (s * .46, .50, .36), .065, 7, mat='log', node=JUMP)                                          # cradle of logs
rod((-.62, -.44, .40), (.62, -.40, .41), .07, 7, mat='log', node=JUMP); rod((-.60, .44, .47), (.62, .47, .46), .06, 7, mat='log', node=JUMP)
rod((.30, .60, .52), (.75, .98, .10), .016, 5, mat='rope'); rod((.75, .98, .13), (1.02, 1.05, .10), .016, 5, mat='rope')              # fuse

# sandbags: a horseshoe, open in front
for lay, (r, z, a0, a1, m) in enumerate(((.93, .27, -38, 218, 10), (.88, .43, -20, 200, 9), (.86, .58, 22, 158, 5))):
    for a in np.linspace(a0, a1, m):
        t = np.radians(a + rng.uniform(-2, 2)); bag((r * np.cos(t), .06 + r * np.sin(t), z + rng.uniform(-.012, .012)), (.44, .25, .19), a + 90 + rng.uniform(-6, 6), .012, mat='bag')
for x in (-.34, .34): bag((x, -.80, .20), (.42, .24, .17), 0 + x * 30, .01, mat='bag')

# explosive packs: round, wrapped in cloth, tied crosswise
def pack(c, d, r=.27, h=.17):
    d, s, u = frame(d); c = np.array(c, float); turned(c - d * h / 2, d, [(0, r * .82), (h * .22, r), (h * .78, r), (h, r * .82)], 12, mat='pack')
    for q in (s, u):
        w = np.cross(d, q); loft([[c + d * z * (h / 2 + .012) + q * x * (r + .010) + w * y * .022 for y, z in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for x in (-1, 1)], mat='rope')
for c, d in (((1.04, -.52, .10), (0, 0, 1)), ((1.02, -.50, .28), (.05, 0, 1)), ((1.38, -.26, .10), (0, .04, 1)), ((1.24, -.60, .38), (.75, -.3, .55))): pack(c, d)

# the crew
both = lambda b, *r: {'Bip01 L ' + b: list(r), 'Bip01 R ' + b: [(a, d if a == 'z' else -d) for a, d in r]}
EARS = {'Bip01 L Thigh': [('z', 106), ('y', -12)], 'Bip01 L Calf': [('z', -112)], 'Bip01 R Thigh': [('z', -5), ('y', 14)], 'Bip01 R Calf': [('z', -88)], 'Bip01 R Foot': [('z', -35)], 'Bip01 Spine': [('z', 26)], 'Bip01 Head': [('z', 15)],
        **both('UpperArm', ('z', -34), ('y', 12)), **both('Forearm', ('y', -154), ('z', -20))}
LOAD = {'Bip01 L Thigh': [('z', 38), ('y', -10)], 'Bip01 L Calf': [('z', -32)], 'Bip01 R Thigh': [('z', -12), ('y', 10)], 'Bip01 R Calf': [('z', -18)], 'Bip01 R Foot': [('z', -14)], 'Bip01 Spine': [('z', 14)],
        **both('UpperArm', ('z', -84), ('y', 14)), **both('Forearm', ('z', -8))}
men, joint = [], []
# seconds and degrees, positive = bends forward; the loader heaves the pack toward the mouth, then the other man ducks
BEAT = [{'torso': [(0, 0), (1.0, -10), (1.8, 20), (2.4, 20), (3.4, 0), (4.6, 3), (6, 0)], 'arms': [(0, 0), (1.0, 16), (1.8, -26), (2.4, -22), (3.4, 0), (6, 0)], 'head': [(0, 0), (1.0, 8), (1.8, -14), (2.4, -14), (3.4, 0), (4.3, -10), (5.2, -10), (6, 0)]},
        {'torso': [(0, 0), (1.8, -13), (2.4, -11), (2.7, 16), (3.7, 14), (4.8, 0), (6, 0)], 'arms': [(0, 0), (1.8, -7), (2.4, -7), (2.7, 13), (3.7, 13), (4.8, 0), (6, 0)]}]
def stand(pose, x, y, facing, z=.0, one=()):
    "facing: degrees, 0 = forward (-y), 90 = to +x. one: parts that move as one, {'head': 'arms'}."
    a = np.radians(facing); Q = np.array([[np.cos(a), np.sin(a), 0], [-np.sin(a), np.cos(a), 0], [0, 0, 1]]); k = 61.5 / 122 / S; w = len(joint); got, js = soldier(MAN, pose)
    for v, no, uv, t, tex, part in got: men.append((v * k @ Q + (x, y, z), no @ Q, uv, t, tex, (w, dict(one).get(part, part))))
    joint.append(({p: js[p] * k @ Q + (x, y, z) for p in js}, Q[0]))
    return lambda p: np.array(p) @ Q + (x, y, z)
at = stand(LOAD, -1.30, -.62, 72); stand(EARS, 1.02, .98 + .25, -40, -.05, {'head': 'arms'})
HELD = 2; made = len(parts); pack(at((0, -.57, 1.17)), at((0, 1, .25)) - at((0, 0, 0)), .25, .16); parts[made:] = [(*p[:3], HELD, p[4]) for p in parts[made:]]

m = Model(COL, seed=48, extra=[(q[0], q[3]) for q in men], base=(118, 92, 62)); X, Y, Z = m.P.T; c = m.C; M = m.M
k = {'earth': 1.5, 'bag': .8, 'pack': .7}; g = np.array([k.get(q, 1.) for q in M]); c *= (1 + g * (.26 * m.noise(.30) + .22 * m.noise(.09) + .18 * m.noise(.03)))[:, None]
q = M == 'drum'; h = (m.P - O) @ D; rad_ = m.P - O - h[:, None] * D; ang = np.arctan2(rad_[:, 0], rad_ @ frame(D)[2])
soot = np.clip((h - .80) / .42 + .9 * m.noise(.12), 0, 1) * .72; paint = np.clip(m.noise(.16) + .7 * m.noise(.05) + .22, 0, 1) > .20                                     # old army green over rust, black with powder at the mouth
c[q & paint] = (c * .55 + np.array((86, 92, 62)) * .55)[q & paint]; c[q] *= (1 - soot[q])[:, None]
rim = q & (h > L - .035); c[rim] = c[rim] * .6 + 44
b = M == 'bag'; c[b] *= (1 + .10 * np.sign(np.sin(X * 95)) * np.sign(np.sin(Z * 95)))[b][:, None]
lg = M == 'log'; c[lg] *= (1 + .16 * np.sin(Z * 130 + 9 * m.noise(.1)))[lg][:, None]
m.save(os.path.join(OUT, 'drum_cannon.dds'), .42, .78)

d = read(SRC); root = d.roots[0]; geo = [b for b in root.tree() if isinstance(b, N.NiTriBasedGeom)]; mat = next(p for p in geo[0].properties if isinstance(p, N.NiMaterialProperty))
drop(root, [find(root, 'artillery')] + [b for b in root.tree() if isinstance(b, N.NiTextureEffect)])
still, jump = find(root, 'MD NonAccum'), find(root, 'Dummy_Artillery_Body')
for node, who, name in ((STILL, still, 'Emplacement'), (JUMP, jump, 'Drum')): hang(root, who, name, m.V * S, m.N, m.UV, m.T[m.node == node], 'drum_cannon.dds', mat)
cloth = N.NiMaterialProperty(); cloth.deepcopy(mat); cloth.name = b'Crew'                                    # the infantry's own light: full ambient and diffuse, no shine
for q, v in ((cloth.ambient_color, 1.), (cloth.diffuse_color, 1.), (cloth.specular_color, 0.), (cloth.emissive_color, 0.)): q.r = q.g = q.b = v
nodes = {}
for w, (js, axis) in enumerate(joint):
    nodes[w, 'legs'] = still; body = nodes[w, 'torso'] = nodder(still, 'Crew%d_Torso' % w, js['torso'] * S, axis, BEAT[w]['torso'])
    for p in BEAT[w]:
        if p != 'torso': nodes[w, p] = nodder(body, 'Crew%d_%s' % (w, p.title()), (js[p] - js['torso']) * S, axis, BEAT[w][p])
hang(root, nodes[0, 'arms'], 'Pack', m.V * S, m.N, m.UV, m.T[m.node == HELD], 'drum_cannon.dds', mat)
for tex in sorted({q[4] for q in men}):                    # body and head have their own pictures, copied next to the model
    name = {'infantry_128.dds': 'crew_body.dds', 'modern_worker_128.dds': 'crew_head.dds'}[tex.lower()]
    im = Image.open(next(os.path.join(os.path.dirname(MAN), f) for f in os.listdir(os.path.dirname(MAN)) if f.lower() == tex.lower())).convert('RGB').convert('RGBA'); ddswrite.save(im, os.path.join(OUT, name), 'DXT1')
    for key in sorted({q[5] for q in men if q[4] == tex}):
        V, NO, U, T, n = [], [], [], [], 0
        for v, no, u, t, x, who in men:
            if x == tex and who == key: V.append(v); NO.append(no); U.append(u); T.append(t + n); n += len(v)
        hang(root, nodes[key], 'Crew%d_%s_%s' % (key[0], key[1].title(), name[5:-4]), np.vstack(V) * S, np.vstack(NO), np.vstack(U), np.vstack(T), name, cloth)
move(root, 'EFFECT_Artillery_Fire', (O + D * (L + .05)) * S)
write(d, os.path.join(OUT, 'drum_cannon.nif'))
