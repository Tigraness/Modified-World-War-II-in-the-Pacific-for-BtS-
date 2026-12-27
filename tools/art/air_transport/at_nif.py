"""Writes the Air Transport NIF and its texture.

python3 at_nif.py C out_folder      -> air_transport.nif, air_transport.dds (512 x 512 DXT3); C is the one in the game

The NIF copies the node tree of the mod's Airbase model (Assets/Art/Structures/Buildings/airbase/Airbase.nif): a
static Scene Root with plain NiTriShapes, no animation. Two shapes share one texture: 'Airfield' (opaque: plane,
hangar, tower, cargo) and 'Ground' (alpha blended: the field, runway and baked shadows, with a soft edge).
Needs PyFFI 2.2.3, numpy, Pillow."""
import io, os, sys, time
if not hasattr(time, 'clock'): time.clock = time.perf_counter
import numpy as np
from pyffi.formats.nif import NifFormat as N
HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.environ.get('MOD_REPO') or os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'art'))
import ddswrite
import at_paint as P

TEX = 'air_transport.dds'

def vnormals(V, T):
    f = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); n = np.zeros_like(V)
    for k in range(3): np.add.at(n, T[:, k], f)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)

def fill(shape, V, T, UV, name, NO=None):
    shape.name = name.encode(); shape.translation.x = shape.translation.y = shape.translation.z = 0
    shape.rotation.set_identity(); shape.scale = 1.0
    NO = vnormals(V, T) if NO is None else NO; d = shape.data
    d.num_vertices = len(V); d.vertices.update_size(); d.has_normals = True; d.normals.update_size()
    d.has_vertex_colors = False; d.vertex_colors.update_size(); d.uv_sets.update_size()
    for i in range(len(V)):
        d.vertices[i].x, d.vertices[i].y, d.vertices[i].z = map(float, V[i])
        d.normals[i].x, d.normals[i].y, d.normals[i].z = map(float, NO[i])
        d.uv_sets[0][i].u, d.uv_sets[0][i].v = map(float, UV[i])
    d.num_match_groups = 0; d.match_groups.update_size()
    d.set_triangles([tuple(map(int, t)) for t in T]); d.update_center_radius()
    for p in shape.properties:
        if isinstance(p, N.NiTexturingProperty): p.base_texture.source.file_name = TEX.encode()
        if isinstance(p, N.NiMaterialProperty):
            p.specular_color.r = p.specular_color.g = p.specular_color.b = .25; p.glossiness = 10.0

def write(variant, out):
    os.makedirs(out, exist_ok=True)
    tex, b = P.paint(variant)
    ddswrite.save(tex, os.path.join(out, TEX), 'DXT3')
    data = N.Data(); data.read(io.BytesIO(open(os.path.join(REPO, 'Assets/Art/Structures/Buildings/airbase/Airbase.nif'), 'rb').read()))
    root = data.roots[0]
    kids = {c.name: c for c in root.children if c}
    obj, gnd = kids[b'Box02'], kids[b'Plane01']
    root.num_children = 2; root.children.update_size(); root.children[0] = gnd; root.children[1] = obj
    keep = [p for p in obj.properties if not isinstance(p, N.NiAlphaProperty)]   # the plane and buildings are opaque
    obj.num_properties = len(keep); obj.properties.update_size()
    for i, p in enumerate(keep): obj.properties[i] = p
    V, T, UV = b['obj']; fill(obj, V, T, UV, 'Airfield')
    GV, GT, GUV = b['ground']; fill(gnd, GV, GT, GUV, 'Ground', NO=np.tile([0, 0, 1.0], (len(GV), 1)))
    buf = io.BytesIO(); data.write(buf); open(os.path.join(out, 'air_transport.nif'), 'wb').write(buf.getvalue())
    return len(V) + len(GV), len(T) + len(GT)

if __name__ == '__main__':
    v = sys.argv[1] if len(sys.argv) > 1 else 'C'; out = sys.argv[2] if len(sys.argv) > 2 else 'out_' + v
    nv, nt = write(v, out); print(out, nv, 'vertices', nt, 'triangles')
