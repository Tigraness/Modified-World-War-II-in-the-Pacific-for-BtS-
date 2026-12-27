"""Writes the island into copies of p71.nif / p71_fx.nif: same node tree (so Carrier.kfm and the effect nodes keep
working), the carrier mesh replaced by an unskinned island mesh that does not rock with the hull bone."""
import os as _os
REPO = _os.path.abspath(_os.path.join(_os.path.dirname(_os.path.abspath(__file__)), '..', '..', '..'))
import io, os, sys, time, shutil
if not hasattr(time, 'clock'): time.clock = time.perf_counter
import numpy as np
from pyffi.formats.nif import NifFormat as N
sys.path.insert(0, REPO + '/tools/art')
import ddswrite
import nas_geo as G, nas_paint as P, nas_render as R

SRC = REPO + '/Assets/Art/Units/Russia/WW2CV'
TEX, GLOSS, DAMAGE = b'naval_air_station.dds', b'naval_air_station_gloss.dds', b'carrier_damaged_All.dds'

def write(out, variant):
    os.makedirs(out, exist_ok=True)
    tex, gloss, (V, T, K, UV) = P.paint(variant)
    ddswrite.save(tex, os.path.join(out, TEX.decode()), 'DXT3')
    ddswrite.save(gloss.convert('RGBA'), os.path.join(out, GLOSS.decode()), 'DXT1')
    shutil.copy(os.path.join(SRC, 'carrier_damaged_all.dds'), os.path.join(out, DAMAGE.decode()))
    V, T = G.orient(V, T); NO = R.vnormals(V, T)
    for name, fx in (('naval_air_station.nif', False), ('naval_air_station_fx.nif', True)):
        data = N.Data(); data.read(io.BytesIO(open(os.path.join(SRC, 'p71_fx.nif' if fx else 'p71.nif'), 'rb').read()))
        root = data.roots[0]
        shape = [b for b in root.tree() if isinstance(b, N.NiTriShape)]; assert len(shape) == 1; shape = shape[0]
        model = [b for b in root.tree() if isinstance(b, N.NiNode) and b.name == b'Carrier_Model'][0]
        shape.skin_instance = None                                     # static: parented to Carrier_Model, no hull rocking
        shape.translation.x, shape.translation.y, shape.translation.z = -model.translation.x, -model.translation.y, -model.translation.z
        shape.rotation.set_identity(); shape.scale = 1.0
        shape.name = b'NavalAirStation'
        d = shape.data
        d.num_vertices = len(V); d.vertices.update_size(); d.has_normals = True; d.normals.update_size()
        d.has_uv = True; d.num_uv_sets = 1; d.uv_sets.update_size(); d.uv_sets[0].update_size() if hasattr(d.uv_sets[0], 'update_size') else None
        for i in range(len(V)):
            d.vertices[i].x, d.vertices[i].y, d.vertices[i].z = map(float, V[i])
            d.normals[i].x, d.normals[i].y, d.normals[i].z = map(float, NO[i])
            d.uv_sets[0][i].u, d.uv_sets[0][i].v = map(float, UV[i])
        d.num_match_groups = 0; d.match_groups.update_size()
        d.set_triangles([tuple(map(int, t)) for t in T]); d.update_center_radius()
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
