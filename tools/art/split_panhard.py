"""Splits the Panhard 178's single skinned mesh (7958 vertices) into pieces of at most MAXV vertices, each with its own
skin, on the same bones. The largest skinned mesh among the mod's other units has 3072 vertices.
python split_panhard.py in.nif out.nif"""
import sys, time, io
time.clock = time.perf_counter
import numpy as np
from pyffi.formats.nif import NifFormat as N
SRC, DST = sys.argv[1:3]; MAXV = 2400
data = N.Data(); data.read(open(SRC, 'rb')); root = data.roots[0]
holder = [b for b in root.tree() if isinstance(b, N.NiNode) and any(isinstance(c, N.NiTriShape) for c in b.children)][0]
old = [c for c in holder.children if isinstance(c, N.NiTriShape)]; assert len(old) == 1; old = old[0]
od = old.data; si = old.skin_instance; sd = si.data
V = np.array([[v.x, v.y, v.z] for v in od.vertices]); NO = np.array([[v.x, v.y, v.z] for v in od.normals])
UV = np.array([[u.u, u.v] for u in od.uv_sets[0]]); T = np.array(od.get_triangles())
nb = si.num_bones; bone = np.full(len(V), -1)
for j, bl in enumerate(sd.bone_list):
    for w in bl.vertex_weights: bone[w.index] = j
assert (bone >= 0).all()
tb = bone[T]; assert (tb == tb[:, :1]).all(), 'a triangle spans two bones'
tb = tb[:, 0]
# pieces: each bone's triangles, cut along the length (y) until every piece has at most MAXV vertices
pieces = []
def cut(tris):
    used = np.unique(T[tris])
    if len(used) <= MAXV: pieces.append(tris); return
    c = V[T[tris]].mean(1); ax = np.argmax(np.ptp(c, 0)); m = np.median(c[:, ax])
    cut(tris[c[:, ax] <= m]); cut(tris[c[:, ax] > m])
for j in range(nb):
    t = np.flatnonzero(tb == j)
    if len(t): cut(t)
print('pieces', [(int(tb[p[0]]), len(np.unique(T[p])), len(p)) for p in pieces])
new = []
for k, p in enumerate(pieces):
    used = np.unique(T[p]); remap = -np.ones(len(V), int); remap[used] = np.arange(len(used))
    s = N.NiTriShape(); s.name = old.name if k == 0 else old.name + b'_%d' % k; s.flags = old.flags
    s.translation = old.translation; s.rotation = old.rotation; s.scale = old.scale
    s.num_properties = old.num_properties; s.properties.update_size()
    for i, pr in enumerate(old.properties): s.properties[i] = pr
    d = N.NiTriShapeData(); d.num_vertices = len(used); d.has_vertices = True; d.vertices.update_size()
    d.has_normals = True; d.normals.update_size(); d.num_uv_sets = 1; d.uv_sets.update_size(); d.consistency_flags = od.consistency_flags
    for i, vi in enumerate(used):
        d.vertices[i].x, d.vertices[i].y, d.vertices[i].z = map(float, V[vi]); d.normals[i].x, d.normals[i].y, d.normals[i].z = map(float, NO[vi])
        d.uv_sets[0][i].u, d.uv_sets[0][i].v = map(float, UV[vi])
    d.set_triangles([tuple(map(int, remap[t])) for t in T[p]]); d.update_center_radius(); s.data = d
    ns = N.NiSkinInstance(); ns.skeleton_root = si.skeleton_root; ns.num_bones = nb; ns.bones.update_size()
    for i, b in enumerate(si.bones): ns.bones[i] = b
    nd = N.NiSkinData(); nd.skin_transform = sd.skin_transform; nd.num_bones = nb; nd.has_vertex_weights = 1; nd.bone_list.update_size()
    for j in range(nb):
        o, n = sd.bone_list[j], nd.bone_list[j]; n.skin_transform = o.skin_transform
        n.bounding_sphere_offset = o.bounding_sphere_offset; n.bounding_sphere_radius = o.bounding_sphere_radius
        ids = [int(remap[w.index]) for w in o.vertex_weights if remap[w.index] >= 0]
        n.num_vertices = len(ids); n.vertex_weights.update_size()
        for w, i in zip(n.vertex_weights, ids): w.index = i; w.weight = 1.0
    ns.data = nd; s.skin_instance = ns
    s.update_skin_partition(maxbonesperpartition=4, maxbonespervertex=4, stripify=False, padbones=True)
    new.append(s)
kids = [c for c in holder.children if c is not old] + new
holder.num_children = len(kids); holder.children.update_size()
for i, c in enumerate(kids): holder.children[i] = c
b = io.BytesIO(); data.write(b); open(DST, 'wb').write(b.getvalue())
# read back
chk = N.Data(); chk.read(open(DST, 'rb'))
for sh in [b for b in chk.roots[0].tree() if isinstance(b, N.NiTriShape)]:
    p = sh.skin_instance.skin_partition.skin_partition_blocks
    print(sh.name, sh.data.num_vertices, sh.data.num_triangles, [(q.num_vertices, q.num_bones) for q in p])
