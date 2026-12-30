"""Models the armored truck that Nationalist China's workshops built on lorry chassis, and hangs it on the skeleton of the mod's M3 halftrack.
Drawn from descriptions and drawings of the Kuomintang's cars on GMC 6x4 chassis (warwheels.net): civilian lamps and mudguards, plates bolted
over a lorry, a small turret with two gun ports, the white sun on the sides. Original work for this mod.
python armored_truck.py M3HT.nif out_folder"""
import sys, os
from solid import *
SRC, OUT = sys.argv[1:3]; S = 30.0; os.makedirs(OUT, exist_ok=True)
COL = {'paint': (92, 98, 78), 'plate': (112, 110, 92), 'dark': (26, 26, 24), 'rubber': (44, 42, 40), 'steel': (66, 66, 62), 'glass': (214, 208, 176), 'louvre': (62, 66, 54), 'canvas': (140, 122, 84), 'wood': (120, 92, 58), 'sun': (92, 98, 78)}

# chassis, wheels, mudguards
box((0, .05, .62), (.78, 5.5, .20), mat='dark')
for y in (-1.95, 1.35, 2.25):
    rod((-.80, y, .46), (.80, y, .46), .07, mat='dark')
    turned((.70, y, .46), (1, 0, 0), [(0, .40), (.03, .46), (.24, .46), (.28, .40), (.28, .27), (.22, .25), (.22, .12), (.31, .10)], 16, mat='rubber', side=True)
    turned((.915, y, .46), (1, 0, 0), [(0, .255), (.035, .24), (.035, .10), (.11, .085)], 12, mat='steel', side=True)
def guard(y, r, a0, a1, x0, x1, n=9):
    a = np.radians(np.linspace(a0, a1, n)); o = [(y + r * np.cos(t), .46 + r * np.sin(t)) for t in a]; i = [(y + (r - .045) * np.cos(t), .46 + (r - .045) * np.sin(t)) for t in a]
    f = [(k, k + 1, 2 * n - 2 - k, 2 * n - 1 - k) for k in range(n - 1)]; m = 2 * n; p = o + i[::-1]
    F = [tuple(q) for q in f] + [tuple(m + v for v in q) for q in f] + [(k, (k + 1) % m, m + (k + 1) % m, m + k) for k in range(m)]
    add([(x, *q) for x in (x0, x1) for q in p], F, side=True)
guard(-1.95, .60, 28, 172, .66, 1.08)                      # round lorry mudguards in front
box((1.0, -.75, .66), (.22, 1.30, .05), side=True)         # running board
bar((.86, -2.62, .52), (-.86, -2.62, .52), .10, .16, mat='steel')
for x in (.40,): bar((x, -2.70, .52), (x, -2.3, .60), .08, mat='steel', side=True)

# bonnet with radiator shutters
def ring(y, hw, z0, z1, c=.10): return [(-hw, y, z0), (hw, y, z0), (hw, y, z1 - c), (hw - c * 1.3, y, z1), (-hw + c * 1.3, y, z1), (-hw, y, z1 - c)]
loft([ring(-2.62, .42, .72, 1.34), ring(-2.50, .47, .68, 1.42), ring(-1.40, .62, .68, 1.56)])
for z in np.linspace(.82, 1.24, 6): box((0, -2.635, z), (.66, .05, .045), mat='louvre')
for y in np.linspace(-2.25, -1.70, 5): box((.515 + (y + 2.5) * .125, y, 1.12), (.05, .06, .36), mat='louvre', side=True)
turned((.63, -2.50, 1.20), (0, -1, 0), [(-.14, .05), (-.05, .13), (.03, .14)], 10, mat='steel', side=True)
turned((.63, -2.535, 1.20), (0, -1, 0), [(0, .115), (.03, .08)], 10, mat='glass', side=True); rod((.63, -2.45, 1.10), (.63, -2.30, .92), .03, mat='steel', side=True)

# the armored box: upright below, leaning in above, sloped in front and behind
def sec(y0, y1, hw, z): return [(-hw, y0, z), (hw, y0, z), (hw, y1, z), (-hw, y1, z)]
loft([sec(-1.46, 2.72, .98, .78), sec(-1.46, 2.86, 1.04, 1.36), sec(-.98, 2.62, .82, 2.10)])
box((0, -.10, 2.12), (1.30, 1.10, .05), mat='plate'); box((0, 1.95, 2.12), (1.20, .85, .04), mat='plate')
def on_side(y, z, w, h, t=.035, mat='plate'):              # a plate lying on the leaning upper side or the upright lower side
    q = lambda z: 1.04 - (z - 1.36) * .22 / .74 if z > 1.36 else .98 + (z - .78) * .06 / .58
    loft([[(q(a) + d, y - w / 2, a), (q(a) + d, y + w / 2, a), (q(b) + d, y + w / 2, b), (q(b) + d, y - w / 2, b)] for d, (a, b) in ((-.02, (z - h / 2, z + h / 2)), (t, (z - h / 2, z + h / 2)))], mat=mat, side=True)
on_side(-.70, 1.05, .74, .50); on_side(.35, 1.08, 1.10, .46, .025); on_side(-.62, 1.74, .58, .46, .03); on_side(2.25, 1.76, .55, .44, .03)
on_side(-.62, 1.80, .34, .10, .05, 'dark'); on_side(.35, 1.84, .30, .09, .035, 'dark'); on_side(1.50, 1.84, .30, .09, .035, 'dark')   # vision and rifle slits
on_side(.95, 1.62, .78, .40, .02, 'sun')                   # smooth field for the emblem
for x in (.40,):                                           # windscreen flaps, propped open
    bar((x - .24, -1.30, 1.62), (x + .24, -1.30, 1.62), .06, .20, mat='dark', side=True)
    loft([[(x - .27, -1.23, 1.80), (x + .27, -1.23, 1.80), (x + .27, -1.20, 1.84), (x - .27, -1.20, 1.84)], [(x - .27, -1.52, 1.72), (x + .27, -1.52, 1.72), (x + .27, -1.52, 1.76), (x - .27, -1.52, 1.76)]], mat='plate', side=True)
bar((.88, -1.42, .86), (.88, -1.42, 1.30), .05, mat='steel', side=True)

# turret: eight plates, one machine gun forward, an empty port behind, an open hatch
C = np.array([0, .72, 0])
def octo(r, z, y=0.): a = np.arange(8) * np.pi / 4 + np.pi / 8; return [C + (r * np.cos(t), r * np.sin(t) + y, z) for t in a]
loft([octo(.70, 2.08), octo(.70, 2.16)], mat='steel'); loft([octo(.66, 2.14), octo(.64, 2.34), octo(.53, 2.64)])
box((0, .80, 2.655), (.52, .50, .05), mat='plate'); loft([[(-.24, 1.04, 2.66), (.24, 1.04, 2.66), (.24, 1.09, 2.66), (-.24, 1.09, 2.66)], [(-.24, 1.18, 3.05), (.24, 1.18, 3.05), (.24, 1.23, 3.04), (-.24, 1.23, 3.04)]], mat='plate')
box((0, .74, 2.67), (.38, .34, .04), mat='dark')
box((0, .12, 2.40), (.38, .16, .26), mat='plate'); turned((0, .10, 2.40), (0, -1, 0), [(0, .085), (.30, .085), (.32, .05), (.98, .042), (1.0, .062), (1.10, .062)], 8, mat='steel')
box((0, -.02, 2.53), (.06, .24, .16), mat='dark'); box((0, 1.34, 2.40), (.26, .06, .16), mat='dark')

# what a crew hangs on it
turned((-1.06, 2.15, 1.30), (-1, 0, 0), [(0, .38), (.03, .42), (.20, .42), (.23, .36), (.23, .22), (.16, .2)], 14, mat='rubber')
bar((1.06, .32, 1.06), (1.06, 1.56, 1.06), .05, .24, mat='steel', side=True)                         # sand channels
for x in (-.55, -.25, .30): box((x, 2.98, 1.10), (.24, .16, .38), mat='plate' if x > 0 else 'paint')
box((0, 2.96, .88), (1.6, .26, .05), mat='steel')
turned((-.62, 2.30, 2.23), (1, 0, 0), [(0, .08), (.04, .13), (1.20, .13), (1.24, .08)], 8, mat='canvas'); rod((-.35, 2.30, 2.23), (-.31, 2.30, 2.23), .14, 8, mat='dark'); rod((.28, 2.30, 2.23), (.32, 2.30, 2.23), .14, 8, mat='dark')
box((.0, 1.72, 2.20), (.62, .30, .16), mat='wood')

m = Model(COL, seed=38, big={'sun': 1.8}); X, Y, Z = m.P.T; c = m.C; Nn = m.Nt
body = np.isin(m.M, ['paint', 'plate', 'sun']); c *= (1 + .20 * m.noise(.5) + .18 * m.noise(.14) + .14 * m.noise(.04))[:, None]
c[body & (np.abs(X) > .8) & (np.abs(Y + .05) < .012) & (Z > .8)] *= .5; c[body & (np.abs(X) > .8) & (np.abs(Y - 1.62) < .012) & (Z > .8)] *= .5       # joints
c[body & (np.abs(Z - 1.36) < .014) & (np.abs(X) > .9)] *= .55
for zz in (.84, 1.30, 1.43, 2.03):                                                              # bolts along the plate edges
    b = body & (np.abs(Nn[:, 0]) > .6) & (np.hypot((Y + 9) % .22 - .11, Z - zz) < .024); c[b] = c[b] * .55 + 62
b = body & (Nn[:, 2] > .8) & (Z > 2) & (np.hypot((Y + 9) % .24 - .12, np.abs(X) - .72) < .026); c[b] = c[b] * .55 + 62
streak = np.clip(m.noise(.12) + .5 * m.noise(.05) - .10, 0, 1) * 1.6 * body * (np.abs(Nn[:, 2]) < .7); c[:] = c * (1 - streak[:, None]) + np.array((112, 66, 38)) * streak[:, None]       # rust
chip = body & (m.noise(.06) + m.noise(.03) > .50); c[chip] = c[chip] * .5 + 28
# the white sun on a blue disc
q = (m.M == 'sun') & (np.abs(Nn[:, 0]) > .7); r = np.hypot(Y - .95, (Z - 1.62) * 1.03); a = np.arctan2(Z - 1.62, Y - .95); ray = np.abs((a / (np.pi / 6) + 100.5) % 1 - .5) * 2     # 1 between rays, 0 on a ray's axis
R0 = .20; R = .178
c[q & (r < R0)] = (34, 58, 128); c[q & (r < R * .50)] = (226, 226, 216); c[q & (r >= R * .56) & (r < R) & (ray < 1 - (r - R * .56) / (R * .44))] = (226, 226, 216)
dust = np.clip((1.0 - Z) / 1.0, 0, 1) * (.55 + m.noise(.2)) * .75 + np.clip(Nn[:, 2], 0, 1) * .12; dust = np.clip(dust, 0, .55); c[:] = c * (1 - dust[:, None]) + np.array((132, 112, 80)) * dust[:, None]
m.save(os.path.join(OUT, 'armored_truck.dds'), .45, .72)

d = read(SRC); root = d.roots[0]; old = [b for b in root.tree() if isinstance(b, N.NiTriShape)]
mat = next(p for p in old[0].properties if isinstance(p, N.NiMaterialProperty)); drop(root, [find(root, 'M3A1')])
hang(root, find(root, 'Dummy_Tank_Body'), 'ArmoredTruck', m.V * S, m.N, m.UV, m.T, 'armored_truck.dds', mat)
move(root, 'EFFECT_WEAPON_MACHINEGUNNERY_FIRE', np.array((0, -1.05, 2.40)) * S)
write(d, os.path.join(OUT, 'armored_truck.nif'))
