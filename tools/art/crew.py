"""Bends the mod's own Chinese infantryman into a pose and returns it as a plain mesh, for crews that stand beside a weapon."""
from solid import *
def turnm(axis, deg):
    c, s = np.cos(np.radians(deg)), np.sin(np.radians(deg)); return {'x': np.array([[1, 0, 0], [0, c, s], [0, -s, c]]), 'y': np.array([[c, 0, -s], [0, 1, 0], [s, 0, c]]), 'z': np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]])}[axis]
def soldier(path, pose, hide=('Rifle_Springfield', 'TopFold_Letter')):
    """pose = {bone: [(axis, degrees), ...]} in the bone's own axes. Returns ([(vertices, normals, uv, triangles, texture name, part)], joints); feet at z = 0. A part is one of legs,
    torso, head, arms, so that each can hang on a node of its own; the triangles across a joint are in both parts, which keeps it closed when it bends."""
    root = read(path).roots[0]
    for b in root.tree():
        if isinstance(b, N.NiNode):
            for ax, deg in pose.get(b.name.decode(), ()):
                R = turnm(ax, deg) @ np.array(b.rotation.as_list()); [setattr(b.rotation, 'm_%d%d' % (i + 1, j + 1), float(R[i, j])) for i in range(3) for j in range(3)]
    part = lambda b: 'arms' if any(k in b for k in ('UpperArm', 'Forearm', 'Hand', 'Finger')) else 'head' if 'Head' in b else 'torso' if any(k in b for k in ('Spine', 'Neck', 'Clavicle')) else 'legs'
    out = []; gone = [c for h in hide for c in find(root, h).tree()]
    for g in root.tree():
        if not isinstance(g, N.NiTriBasedGeom) or any(g is c for c in gone): continue
        d = g.data; V = np.array([[v.x, v.y, v.z, 1.] for v in d.vertices]); NO = np.array([[v.x, v.y, v.z] for v in d.normals]); W = np.zeros((len(V), 4)); Q = np.zeros((len(V), 3)); L = np.array(['legs'] * len(V), object); best = np.zeros(len(V))
        if g.skin_instance:
            for b, sk in zip(g.skin_instance.bones, g.skin_instance.data.bone_list):
                M = np.array(sk.get_transform().as_list()) @ np.array(b.get_transform(root).as_list())
                for w in sk.vertex_weights:
                    if w.weight > best[w.index]: best[w.index] = w.weight; L[w.index] = part(b.name.decode())
                    W[w.index] += w.weight * (V[w.index] @ M); Q[w.index] += w.weight * (NO[w.index] @ M[:3, :3])
        else: M = np.array(g.get_transform(root).as_list()); L[:] = part(' '.join(c.name.decode() for c in root.find_chain(g)).split('Bip01')[-1]); W = V @ M; Q = NO @ M[:3, :3]
        t = [p for p in g.properties if isinstance(p, N.NiTexturingProperty)][0]; s = t.decal_0_texture if t.has_decal_0_texture else t.base_texture
        T = np.array(d.get_triangles()); no = Q / np.maximum(np.linalg.norm(Q, axis=1, keepdims=True), 1e-9); uv = np.array([[u.u, u.v] for u in d.uv_sets[0]])
        for p in ('legs', 'torso', 'head', 'arms'):
            t = T[(L[T] == p).any(1)]
            if len(t): u = np.unique(t); re = np.zeros(len(V), int); re[u] = np.arange(len(u)); out.append((W[u, :3], no[u], uv[u], re[t], s.source.file_name.decode().replace('\\', '/').split('/')[-1], p))
    low = np.array((0, 0, min(o[0][:, 2].min() for o in out))); at = lambda b: np.array(find(root, 'Bip01 ' + b).get_transform(root).as_list())[3, :3] - low
    return [(o[0] - low,) + o[1:] for o in out], {'torso': at('Spine'), 'head': at('Neck'), 'arms': (at('L UpperArm') + at('R UpperArm')) / 2}
def quat(M):
    "Quaternion (w, x, y, z) of a row-vector rotation matrix."
    C = M.T; w = np.sqrt(max(0., 1 + np.trace(C))) / 2; return w, (C[2, 1] - C[1, 2]) / 4 / w, (C[0, 2] - C[2, 0]) / 4 / w, (C[1, 0] - C[0, 1]) / 4 / w
def nodder(parent, name, offset, axis, keys, step=.1):
    """A node that turns about axis for ever: keys = [(second, degrees)], eased between them, played by a looping keyframe controller in the model
    itself (flags 136), as the Flying Pig's wings, so the stock animations of the unit need no change. offset: from the parent node."""
    n = N.NiNode(); n.name = name.encode(); n.flags = 14; n.scale = 1.; n.rotation.set_identity(); n.translation.x, n.translation.y, n.translation.z = map(float, offset); parent.add_child(n)
    t, d = np.array(keys, float).T; ts = np.arange(0, t[-1] + step / 2, step); i = np.clip(np.searchsorted(t, ts, 'right') - 1, 0, len(t) - 2); f = np.clip((ts - t[i]) / (t[i + 1] - t[i]), 0, 1); f = f * f * (3 - 2 * f); deg = d[i] + (d[i + 1] - d[i]) * f
    X = np.array([[0, axis[2], -axis[1]], [-axis[2], 0, axis[0]], [axis[1], -axis[0], 0]]); R = [np.eye(3) + np.sin(a) * X + (1 - np.cos(a)) * X @ X for a in np.radians(deg)]
    td = N.NiTransformData(); td.rotation_type = N.KeyType.LINEARKEY; td.num_rotation_keys = len(ts); td.quaternion_keys.update_size()
    for k, a, r in zip(td.quaternion_keys, ts, R): k.time = float(a); k.value.w, k.value.x, k.value.y, k.value.z = map(float, quat(r))
    ip = N.NiTransformInterpolator(); ip.data = td; ip.scale = 1.; ip.translation.x, ip.translation.y, ip.translation.z = map(float, offset); ip.rotation.w, ip.rotation.x, ip.rotation.y, ip.rotation.z = map(float, quat(R[0]))
    c = N.NiTransformController(); c.flags = 136; c.frequency = 1.; c.phase = 0.; c.start_time = 0.; c.stop_time = float(ts[-1]); c.target = n; c.interpolator = ip; n.controller = c
    return n
