"""Builds the atomic bomb drop animation from the files Gaius's mod already carries.
Run from the repository root: python tools/art/atomic_anim.py   (needs PyFFI 2.2.3)

Reads and writes Assets/Art/Units/America/b29 nuke/ ; the original files there are left alone.
  AtomicBomber.kfm         = bomber.kfm with its bomb run pointing at AtomicBomber_MD_Bomb.kf
  AtomicBomber_MD_Bomb.kf  = bomber_md_run.kf (level flight, propellers turning) with bomb-run markers.
                             The old bomb run was a jet fighter's: it moved jet parts a B-29 does not have,
                             called EFFECT_JETFIGHTER_NONE, which is not defined, and dropped the bomb from
                             a part named Effect_Bomb_Right, which the B-29 model does not have either.
  AtomicBomb.kfm/.nif      = the falling bomb, without its link to a smoke trail part the model lost
  AtomicBomb_MD_Explode.kf = the impact, with the big blast sound at the impact, not at the drop
"""
import struct, sys, time
time.clock = time.perf_counter  # PyFFI predates Python 3.8
from pyffi.formats.nif import NifFormat as N

D = 'Assets/Art/Units/America/b29 nuke/'
BOMB_NODE = b'EFFECT_BOMBER_RIGHTBOMB'  # in Art/Units/America/B-29/B-29.nif and B-29_fx.nif

def load(f):
    d = N.Data()
    with open(D + f, 'rb') as h: d.read(h)
    return d

def save(d, f):
    with open(D + f, 'wb') as h: d.write(h)

def set_keys(seq, keys):
    t = seq.text_keys
    t.num_text_keys = len(keys)
    t.text_keys.update_size()
    for k, (at, value) in zip(t.text_keys, keys): k.time, k.value = at, value

def kfm(src, dst, names):
    d = open(D + src, 'rb').read()
    for a, b in names:
        a, b = (struct.pack('<I', len(x)) + x for x in (a, b))
        assert d.count(a) == 1, a
        d = d.replace(a, b)
    open(D + dst, 'wb').write(d)

d = load('bomber_md_run.kf')
s = d.roots[0]
s.name = b'Bomb'
s.cycle_type = 2  # play once, as every other one-shot animation of the bomber
set_keys(s, [(0.0, b'start eventcode=1032'),
             (1 / 30, b'Effect:' + BOMB_NODE + b':EFFECT_JETFIGHTER_NUKE'),
             (1.0, b'end')])
save(d, 'AtomicBomber_MD_Bomb.kf')
kfm('bomber.kfm', 'AtomicBomber.kfm', [(b'JetFighter_MD_Bomb.kf', b'AtomicBomber_MD_Bomb.kf')])

d = load('jetfighterbomb_md_explode.kf')
s = d.roots[0]
set_keys(s, [(0.0, b'start eventcode=1022'),
             (0.0, b'SOUND:AS3D_UN_ICBM_BOMB_EXPLODE'),
             (1 / 30, b'Effect:Effect_BombExplode:EFFECT_JETFIGHTER_NUKE_EXPLODE'),
             (s.stop_time, b'end')])
save(d, 'AtomicBomb_MD_Explode.kf')

d = load('jetfighterbomb.nif')
n = 0
for r in d.roots:
    for b in r.tree():
        if isinstance(b, N.NiNode):
            kids = [c for c in b.children if c]
            b.num_children = len(kids)
            b.children.update_size()
            for i, c in enumerate(kids): b.children[i] = c
        if isinstance(b, N.NiStringExtraData) and b'ATTACH:' in b.string_data:
            b.string_data = b'NiOptimizeKeep\r\n'
            n += 1
assert n == 1
save(d, 'AtomicBomb.nif')
kfm('jetfighterbomb.kfm', 'AtomicBomb.kfm', [(b'JetFighterBomb.nif', b'AtomicBomb.nif'),
                                             (b'JetFighterBomb_MD_Explode.kf', b'AtomicBomb_MD_Explode.kf')])
