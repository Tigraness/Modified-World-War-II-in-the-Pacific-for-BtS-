"""Small reader for Civ4 BtS model files (Gamebryo NIF 20.0.0.4, no block-size table).
Parses only the block types Civ4 unit models use; raises on any other, so a model it cannot read
fails loudly instead of giving wrong geometry. parse(path) -> (blocks, end_offset, file_size);
shapes(blocks) -> list of dicts for r3.py: w (world vertices Nx3), tris (Mx3), uv (Nx2 or None),
tex [(slot, file)], hidden, chain (node names root..shape)."""
import struct
import numpy as np

class R:
    def __init__(s, d, i): s.d, s.i = d, i
    def u8(s): v = s.d[s.i]; s.i += 1; return v
    def u16(s): v = struct.unpack_from('<H', s.d, s.i)[0]; s.i += 2; return v
    def u32(s): v = struct.unpack_from('<I', s.d, s.i)[0]; s.i += 4; return v
    def i32(s): v = struct.unpack_from('<i', s.d, s.i)[0]; s.i += 4; return v
    def f(s, n=1):
        v = struct.unpack_from('<%df' % n, s.d, s.i); s.i += 4 * n; return v if n > 1 else v[0]
    def arr(s, fmt, n):
        a = np.frombuffer(s.d, dtype=fmt, count=n, offset=s.i); s.i += a.nbytes; return a
    def str(s): n = s.u32(); v = s.d[s.i:s.i + n].decode('latin-1'); s.i += n; return v
    def refs(s): return [s.i32() for _ in range(s.u32())]

def obj_net(r, b):
    b['name'] = r.str(); b['extra'] = r.refs(); b['ctrl'] = r.i32()

def av_obj(r, b):
    obj_net(r, b); b['flags'] = r.u16()
    b['t'] = np.array(r.f(3)); b['r'] = np.array(r.f(9)).reshape(3, 3); b['s'] = r.f()
    b['props'] = r.refs(); b['coll'] = r.i32()

def time_ctrl(r, b):
    b['next'] = r.i32(); r.u16(); r.f(4); b['target'] = r.i32()

def texdesc(r):
    d = {'src': r.i32()}; r.u32(); r.u32(); d['uvset'] = r.u32()
    if r.u8(): r.f(2); r.f(2); r.f(); r.u32(); r.f(2)
    return d

def p_NiNode(r, b): av_obj(r, b); b['children'] = r.refs(); b['effects'] = r.refs()
def p_NiZBufferProperty(r, b): obj_net(r, b); r.u16(); r.u32()
def p_NiVertexColorProperty(r, b): obj_net(r, b); r.u16(); r.u32(); r.u32()
def p_NiAlphaProperty(r, b): obj_net(r, b); r.u16(); r.u8()
def p_NiSpecularProperty(r, b): obj_net(r, b); r.u16()
def p_NiStencilProperty(r, b): obj_net(r, b); r.u8(); [r.u32() for _ in range(7)]  # 20.0.0.4: no flags field
def p_NiStringExtraData(r, b): b['name'] = r.str(); b['value'] = r.str()
def p_NiBinaryExtraData(r, b): b['name'] = r.str(); r.arr('u1', r.u32())
def p_NiTextKeyExtraData(r, b): b['name'] = r.str(); b['keys'] = [(r.f(), r.str()) for _ in range(r.u32())]
def p_NiStringsExtraData(r, b): b["name"] = r.str(); b["values"] = [r.str() for _ in range(r.u32())]
def p_NiIntegerExtraData(r, b): b['name'] = r.str(); b['value'] = r.u32()
def p_NiMultiTargetTransformController(r, b):
    time_ctrl(r, b); b['targets'] = [r.i32() for _ in range(r.u16())]
def p_NiTransformController(r, b): time_ctrl(r, b); b['interp'] = r.i32()
p_NiVisController = p_NiTransformController
def p_NiTriShape(r, b):
    av_obj(r, b); b['data'] = r.i32(); b['skin'] = r.i32()
    if r.u8(): b['shader'] = r.str(); r.i32()
def p_NiTexturingProperty(r, b):
    obj_net(r, b); r.u32(); n = r.u32(); b['tex'] = []
    for slot in ('base', 'dark', 'detail', 'gloss', 'glow', 'bump', 'decal0', 'decal1', 'decal2', 'decal3')[:n]:
        if r.u8():
            b['tex'].append((slot, texdesc(r)))
            if slot == 'bump': r.f(); r.f(); r.f(4)
    b['shadertex'] = []
    for _ in range(r.u32()):
        if r.u8(): b['shadertex'].append(texdesc(r)); r.u32()
def p_NiSourceTexture(r, b):
    obj_net(r, b); ext = r.u8(); b['file'] = r.str(); r.i32()
    r.u32(); r.u32(); r.u32(); r.u8(); r.u8()
    if not ext: b['file'] = None
def p_NiMaterialProperty(r, b): obj_net(r, b); b['diffuse'] = r.f(3); r.f(3); r.f(3); r.f(3); r.f(); b['alpha'] = r.f()
def p_NiTriShapeData(r, b):
    r.i32(); n = r.u16(); r.u8(); r.u8()
    b['v'] = r.arr('<f4', 3 * n).reshape(n, 3) if r.u8() else None
    flags = r.u16(); nuv = flags & 63
    if r.u8():
        r.arr('<f4', 3 * n)
        if flags & 4096: r.arr('<f4', 6 * n)
    r.f(4)
    if r.u8(): r.arr('<f4', 4 * n)
    uvs = [r.arr('<f4', 2 * n).reshape(n, 2) for _ in range(nuv)]
    b['uv'] = uvs[0] if uvs else None
    r.u16(); r.i32()
    ntri = r.u16(); r.u32()
    b['tris'] = r.arr('<u2', 3 * ntri).reshape(ntri, 3).astype(int) if r.u8() else None
    for _ in range(r.u16()): r.arr('<u2', r.u16())
def p_NiTriStripsData(r, b):  # same geometry header as NiTriShapeData, then strips turned into triangles
    r.i32(); n = r.u16(); r.u8(); r.u8()
    b['v'] = r.arr('<f4', 3 * n).reshape(n, 3) if r.u8() else None
    flags = r.u16(); nuv = flags & 63
    if r.u8():
        r.arr('<f4', 3 * n)
        if flags & 4096: r.arr('<f4', 6 * n)
    r.f(4)
    if r.u8(): r.arr('<f4', 4 * n)
    uvs = [r.arr('<f4', 2 * n).reshape(n, 2) for _ in range(nuv)]
    b['uv'] = uvs[0] if uvs else None
    r.u16(); r.i32()
    r.u16(); lens = [r.u16() for _ in range(r.u16())]
    tris = []
    if r.u8():
        for L in lens:
            st = r.arr('<u2', L).astype(int)
            for k in range(L - 2):
                t = (st[k], st[k + 1], st[k + 2]) if k % 2 == 0 else (st[k], st[k + 2], st[k + 1])
                if len(set(t)) == 3: tris.append(t)
    b['tris'] = np.array(tris, dtype=int).reshape(-1, 3) if tris else None
p_NiTriStrips = p_NiTriShape
def keys(r, nval):  # KeyGroup of nval floats per value
    n = r.u32()
    if n:
        t = r.u32(); per = {1: 1 + nval, 2: 1 + 3 * nval, 3: 1 + nval + 3, 5: 1 + nval}[t]
        r.f(per * n) if per * n > 1 else r.f()
def bytekeys(r):
    n = r.u32()
    if n:
        t = r.u32()
        for _ in range(n): r.f(); r.u8()
def p_NiBoolInterpolator(r, b): r.u8(); b['data'] = r.i32()
def p_NiBoolData(r, b): bytekeys(r)
def p_NiFloatInterpolator(r, b): r.f(); b['data'] = r.i32()
def p_NiFloatData(r, b): keys(r, 1)
def p_NiPoint3Interpolator(r, b): r.f(3); b['data'] = r.i32()
def p_NiPosData(r, b): keys(r, 3)
p_NiAlphaController = p_NiTransformController
def p_NiMaterialColorController(r, b): time_ctrl(r, b); b['interp'] = r.i32(); r.u16()
def p_NiTextureTransformController(r, b): time_ctrl(r, b); b['interp'] = r.i32(); r.u8(); r.u32(); r.u32()
def p_NiTransformInterpolator(r, b): r.f(8); b['data'] = r.i32()
def p_NiTransformData(r, b):  # = NiKeyframeData
    n = r.u32()
    if n:
        t = r.u32()
        if t == 4:
            for _ in range(3): keys(r, 1)
        else:
            r.f(n * (5 if t != 3 else 8))
    keys(r, 3); keys(r, 1)
p_NiKeyframeData = p_NiTransformData
def p_NiWireframeProperty(r, b): obj_net(r, b); r.u16()
def p_NiSkinInstance(r, b):
    b['data'] = r.i32(); b['part'] = r.i32(); b['root'] = r.i32(); b['bones'] = r.refs()
def xform(r):
    R_ = np.array(r.f(9)).reshape(3, 3); t = np.array(r.f(3)); s = r.f(); return R_, t, s
def p_NiSkinData(r, b):
    b['xf'] = xform(r); nb = r.u32(); hw = r.u8(); b['bones'] = []
    for _ in range(nb):
        x = xform(r); r.f(4); nv = r.u16()
        w = r.arr(np.dtype([('i', '<u2'), ('w', '<f4')]), nv) if hw else None
        b['bones'].append((x, w))
def p_NiSkinPartition(r, b):  # render data only: read past it (it is not always the last block)
    for _ in range(r.u32()):
        nv, nt, nb, ns, nw = [r.u16() for _ in range(5)]
        r.arr('<u2', nb)
        if r.u8(): r.arr('<u2', nv)
        if r.u8(): r.arr('<f4', nv * nw)
        lens = [r.u16() for _ in range(ns)]
        if r.u8(): r.arr('<u2', sum(lens) if ns else 3 * nt)
        if r.u8(): r.arr('u1', nv * nw)

def p_NiTextureEffect(r, b):  # environment-map light on the worker tools
    av_obj(r, b); r.u8(); b['affected'] = r.refs()
    r.f(9); r.f(3); r.u32(); r.u32(); r.u32(); r.u32(); b['src'] = r.i32(); r.u8(); r.f(4)

def p_NiDirectionalLight(r, b): av_obj(r, b); r.u8(); b['affected'] = r.refs(); r.f(10)

def parse(path):
    d = open(path, 'rb').read()
    r = R(d, d.index(b'\n') + 1)
    ver = r.u32(); r.u8(); r.u32(); nb = r.u32()
    if ver != 0x14000004: raise ValueError('NIF version %x, only 20.0.0.4 is supported' % ver)
    types = [r.str() for _ in range(r.u16())]
    idx = [r.u16() for _ in range(nb)]
    r.u32()  # groups
    blocks = []
    for k in range(nb):
        t = types[idx[k]]; fn = globals().get('p_' + t)
        if fn is None: raise ValueError('block %d: unsupported type %s at %d' % (k, t, r.i))
        b = {'type': t}; fn(r, b); blocks.append(b)
    roots = r.refs()
    for b in blocks: b['_roots'] = roots
    return blocks, r.i, len(d)

def _mat(b):  # local transform as 4x4, column vectors; the stored rotation is used as is
    # (checked on the Sherman: transposing the skin rotations stood the tank on its nose)
    M = np.eye(4); M[:3, :3] = b['r'] * b['s']; M[:3, 3] = b['t']; return M
def _xmat(x):
    M = np.eye(4); M[:3, :3] = x[0] * x[2]; M[:3, 3] = x[1]; return M

def shapes(blocks):
    world, chain, hidden = {}, {}, {}
    def walk(k, P, names, hid):
        b = blocks[k]; W = P @ _mat(b); world[k] = W
        nm = names + [b.get('name', '')]; h = hid or bool(b['flags'] & 1)
        chain[k] = '/'.join(nm); hidden[k] = h
        for c in b.get('children', []):
            if c >= 0: walk(c, W, nm, h)
    for root in blocks[0]['_roots']: walk(root, np.eye(4), [], False)
    out = []
    for k, b in enumerate(blocks):
        if b['type'] not in ('NiTriShape', 'NiTriStrips') or k not in world: continue
        dat = blocks[b['data']]; v = dat['v']
        if v is None: continue
        if b['skin'] >= 0:
            si = blocks[b['skin']]; sd = blocks[si['data']]
            acc = np.zeros((len(v), 3)); vh = np.c_[v, np.ones(len(v))]
            for bone, ((x, w)) in zip(si['bones'], sd['bones']):
                M = world[bone] @ _xmat(x)
                acc[w['i']] += (vh[w['i']] @ M.T)[:, :3] * w['w'][:, None]
            wv = acc
        else:
            wv = (np.c_[v, np.ones(len(v))] @ world[k].T)[:, :3]
        tex = []
        for p in b['props']:
            pb = blocks[p]
            if pb['type'] == 'NiTexturingProperty':
                for slot, td in pb['tex']:
                    tex.append((slot, blocks[td['src']]['file'] if td['src'] >= 0 else None))
        out.append(dict(w=wv, tris=dat['tris'], uv=dat['uv'], tex=tex, hidden=hidden[k], chain=chain[k]))
    return out
