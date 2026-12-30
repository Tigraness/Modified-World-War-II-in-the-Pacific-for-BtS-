"""Bends the mod's own Chinese infantryman into a pose and returns it as a plain mesh, for crews that stand beside a weapon."""
from solid import *
def turnm(axis, deg):
    c, s = np.cos(np.radians(deg)), np.sin(np.radians(deg)); return {'x': np.array([[1, 0, 0], [0, c, s], [0, -s, c]]), 'y': np.array([[c, 0, -s], [0, 1, 0], [s, 0, c]]), 'z': np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]])}[axis]
def soldier(path, pose, hide=('Rifle_Springfield', 'TopFold_Letter')):
    """pose = {bone: [(axis, degrees), ...]} in the bone's own axes. Returns [(vertices, normals, uv, triangles, texture name)]; feet at z = 0."""
    root = read(path).roots[0]
    for b in root.tree():
        if isinstance(b, N.NiNode):
            for ax, deg in pose.get(b.name.decode(), ()):
                R = turnm(ax, deg) @ np.array(b.rotation.as_list()); [setattr(b.rotation, 'm_%d%d' % (i + 1, j + 1), float(R[i, j])) for i in range(3) for j in range(3)]
    out = []; gone = [c for h in hide for c in find(root, h).tree()]
    for g in root.tree():
        if not isinstance(g, N.NiTriBasedGeom) or any(g is c for c in gone): continue
        d = g.data; V = np.array([[v.x, v.y, v.z, 1.] for v in d.vertices]); NO = np.array([[v.x, v.y, v.z] for v in d.normals]); W = np.zeros((len(V), 4)); Q = np.zeros((len(V), 3))
        if g.skin_instance:
            for b, sk in zip(g.skin_instance.bones, g.skin_instance.data.bone_list):
                M = np.array(sk.get_transform().as_list()) @ np.array(b.get_transform(root).as_list())
                for w in sk.vertex_weights: W[w.index] += w.weight * (V[w.index] @ M); Q[w.index] += w.weight * (NO[w.index] @ M[:3, :3])
        else: M = np.array(g.get_transform(root).as_list()); W = V @ M; Q = NO @ M[:3, :3]
        t = [p for p in g.properties if isinstance(p, N.NiTexturingProperty)][0]; s = t.decal_0_texture if t.has_decal_0_texture else t.base_texture
        out.append((W[:, :3], Q / np.maximum(np.linalg.norm(Q, axis=1, keepdims=True), 1e-9), np.array([[u.u, u.v] for u in d.uv_sets[0]]), np.array(d.get_triangles()), s.source.file_name.decode().replace('\\', '/').split('/')[-1]))
    low = min(o[0][:, 2].min() for o in out); return [(o[0] - (0, 0, low),) + o[1:] for o in out]
