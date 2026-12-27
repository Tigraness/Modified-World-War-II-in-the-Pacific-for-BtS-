"""Writes the island into copies of p71.nif / p71_fx.nif: same node tree (so Carrier.kfm and the effect nodes keep
working), the carrier mesh replaced by the island mesh, skinned to the hull bone exactly as the carrier was.

Build 35 fix (Tigran's screenshot, 27 Dec 2026): the first version was an unskinned mesh under the Carrier_Model node and
the game drew nothing but the carrier's shadow. A skinned mesh ignores its own node, so the animation file can move
or hide that node freely; an unskinned mesh hanging there goes wherever the animation puts the node. The island is now
skinned to DUMMY_Carrier_Hull with the carrier's own skin data, so it sits where the carrier sat."""
import os as _os
REPO = _os.path.abspath(_os.path.join(_os.path.dirname(_os.path.abspath(__file__)), '..', '..', '..'))
import io, os, sys, time, shutil
if not hasattr(time, 'clock'): time.clock = time.perf_counter
import numpy as np
from pyffi.formats.nif import NifFormat as N
sys.path.insert(0, REPO + '/tools/art')
import ddswrite
import nif as nif_mod
import nas_geo as G, nas_paint as P, nas_render as R

SRC = REPO + '/Assets/Art/Units/Russia/WW2CV'
TEX, GLOSS, DAMAGE = b'naval_air_station.dds', b'naval_air_station_gloss.dds', b'carrier_damaged_All.dds'

def write(out, variant):
    os.makedirs(out, exist_ok=True)
    tex, gloss, (V, T, K, UV) = P.paint(variant)
    ddswrite.save(tex, os.path.join(out, TEX.decode()), 'DXT1')     # opaque: no owner colour
    ddswrite.save(gloss.convert('RGBA'), os.path.join(out, GLOSS.decode()), 'DXT1')
    shutil.copy(os.path.join(SRC, 'carrier_damaged_all.dds'), os.path.join(out, DAMAGE.decode()))
    V, T = G.orient(V, T); NO = R.vnormals(V, T)
    # the rim's sloping part faced the sun and drew brighter than the sea: give every rim vertex a straight-up normal,
    # so the whole rim is lit like the flat sea beside it
    rim = np.zeros(len(V), bool); rim[T[K == 'terrain'].ravel()] = True; rim &= V[:, 2] <= G.COAST_Z + 1e-3
    NO[rim] = (0, 0, 1)
    for name, fx in (('naval_air_station.nif', False), ('naval_air_station_fx.nif', True)):
        data = N.Data(); data.read(io.BytesIO(open(os.path.join(SRC, 'p71_fx.nif' if fx else 'p71.nif'), 'rb').read()))
        root = data.roots[0]
        shape = [b for b in root.tree() if isinstance(b, N.NiTriShape)]; assert len(shape) == 1; shape = shape[0]
        model = [b for b in root.tree() if isinstance(b, N.NiNode) and b.name == b'Carrier_Model'][0]
        nf = nif_mod.parse(os.path.join(SRC, 'p71.nif')); ref = nif_mod.shapes(nf[0])[0]['w']   # the carrier as drawn
        raw = np.array([[v.x, v.y, v.z] for v in shape.data.vertices])
        A, *_ = np.linalg.lstsq(np.c_[raw, np.ones(len(raw))], ref, rcond=None)   # mesh space -> drawn space (exact affine)
        assert np.abs(np.c_[raw, np.ones(len(raw))] @ A - ref).max() < 1e-4
        Lin, off = A[:3].T, A[3]; Inv = np.linalg.inv(Lin)
        Vm = (V - off) @ Inv.T                                            # island in the carrier's mesh space
        Nm = NO @ Lin; Nm /= np.linalg.norm(Nm, axis=1, keepdims=True)    # normals: inverse transpose
        shape.name = b'NavalAirStation'
        d = shape.data
        d.num_vertices = len(Vm); d.vertices.update_size(); d.has_normals = True; d.normals.update_size()
        d.uv_sets.update_size()
        for i in range(len(Vm)):
            d.vertices[i].x, d.vertices[i].y, d.vertices[i].z = map(float, Vm[i])
            d.normals[i].x, d.normals[i].y, d.normals[i].z = map(float, Nm[i])
            d.uv_sets[0][i].u, d.uv_sets[0][i].v = map(float, UV[i])
        d.num_match_groups = 0; d.match_groups.update_size()
        d.set_triangles([tuple(map(int, t)) for t in T]); d.update_center_radius()
        si = shape.skin_instance; assert si.num_bones == 1 and si.bones[0].name == b'DUMMY_Carrier_Hull'
        sk = si.data.bone_list[0]; sk.num_vertices = len(Vm); sk.vertex_weights.update_size()
        for i, w in enumerate(sk.vertex_weights): w.index = i; w.weight = 1.0
        shape.update_skin_center_radius(); shape.update_skin_partition(maxbonesperpartition=4, maxbonespervertex=4, stripify=False)
        for p in shape.properties:
            if isinstance(p, N.NiTexturingProperty):
                p.detail_texture.source.file_name = TEX; p.gloss_texture.source.file_name = GLOSS
                p.decal_0_texture.source.file_name = DAMAGE
                if fx: p.has_glow_texture = False                       # no metal reflection on an island
            if isinstance(p, N.NiMaterialProperty):
                p.specular_color.r = p.specular_color.g = p.specular_color.b = .25
        for b in root.tree():                                          # bring hit, blast and smoke points down to the island
            if isinstance(b, N.NiNode) and (b.name.startswith(b'Effect') or b.name.startswith(b'EFFECT_DEATH')):
                b.translation.x, b.translation.y = b.translation.y, b.translation.x; b.translation.z = 3.5
        smoke = {b'ATTACHABLE_DAMAGE_SMOKE_03': (15.0, -21.0, 4.0), b'ATTACHABLE_DAMAGE_SMOKE_04': (75.0, -2.0, 5.5)}
        for b in root.tree():
            if isinstance(b, N.NiNode) and b.name in smoke:            # parent chain: hull (0, .4, 0) + body (0, -12.3, 0)
                w = smoke[b.name]; b.translation.x, b.translation.y, b.translation.z = w[0], w[1] + 11.9, w[2]
        buf = io.BytesIO(); data.write(buf); open(os.path.join(out, name), 'wb').write(buf.getvalue())
    print(variant, len(V), 'vertices', len(T), 'triangles')

if __name__ == '__main__':
    for v in sys.argv[1:] or ['A']: write(_os.path.join(_os.getcwd(), f'out_{v}'), v)
