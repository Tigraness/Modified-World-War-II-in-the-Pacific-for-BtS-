"""Small textured renderer for previews: orthographic camera, bilinear textures, sun + ambient light, alpha blending."""
import numpy as np
from PIL import Image

def vnormals(V, T):
    f = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); n = np.zeros_like(V)
    for k in range(3): np.add.at(n, T[:, k], f)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)

def camera(yaw, elev):
    cy, sy = np.cos(np.radians(yaw)), np.sin(np.radians(yaw)); ce, se = np.cos(np.radians(elev)), np.sin(np.radians(elev))
    Rz = np.array([[cy, -sy, 0], [sy, cy, 0], [0, 0, 1]])
    r = np.array([1, 0, 0]); u = np.array([0, se, ce]); f = np.array([0, ce, -se])
    return np.stack([r, u, f]) @ Rz                                    # rows: right, up, forward (into the screen)

def sample(img, uv):
    h, w = img.shape[:2]; x = uv[:, 0] * w - .5; y = uv[:, 1] * h - .5
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int); fx, fy = (x - x0)[:, None], (y - y0)[:, None]
    g = lambda yy, xx: img[yy % h, xx % w]
    return g(y0, x0) * (1 - fx) * (1 - fy) + g(y0, x0 + 1) * fx * (1 - fy) + g(y0 + 1, x0) * (1 - fx) * fy + g(y0 + 1, x0 + 1) * fx * fy

def render(parts, yaw=90, elev=55, ppu=3.0, size=(900, 600), center=(0, 0, 0), bg=None, sun=(.45, -.35, .82), ss=2,
           amb=.55, dif=.55):
    W, H = size[0] * ss, size[1] * ss; ppu = ppu * ss
    C = camera(yaw, elev); L = np.array(sun, float); L /= np.linalg.norm(L)
    col = np.zeros((H, W, 3)) if bg is None else np.asarray(bg.resize((W, H)), float)[..., :3] / 255
    zb = np.full((H, W), np.inf)
    later = []
    for p in parts:
        V = p['w'] - np.array(center); T = p['tris']; N = p.get('n')
        if N is None: N = vnormals(p['w'], T)
        S = V @ C.T; X = S[:, 0] * ppu + W / 2; Y = -S[:, 1] * ppu + H / 2; Z = S[:, 2]
        img = p['img']; uv = p['uv']; blend = p.get('blend', False); ab = p.get('alpha_test', .3)
        for k, (a, b, c) in enumerate(T):
            xs = np.array([X[a], X[b], X[c]]); ys = np.array([Y[a], Y[b], Y[c]])
            x0 = max(int(np.floor(xs.min())), 0); x1 = min(int(np.ceil(xs.max())), W - 1)
            y0 = max(int(np.floor(ys.min())), 0); y1 = min(int(np.ceil(ys.max())), H - 1)
            if x1 < x0 or y1 < y0: continue
            den = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
            if abs(den) < 1e-9: continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + .5, np.arange(y0, y1 + 1) + .5)
            l0 = ((ys[1] - ys[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gy - ys[2])) / den
            l1 = ((ys[2] - ys[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gy - ys[2])) / den
            l2 = 1 - l0 - l1; m = (l0 >= -1e-4) & (l1 >= -1e-4) & (l2 >= -1e-4)
            if not m.any(): continue
            z = l0 * Z[a] + l1 * Z[b] + l2 * Z[c]
            sub = zb[y0:y1 + 1, x0:x1 + 1]; m &= z < sub
            if not m.any(): continue
            w = np.stack([l0[m], l1[m], l2[m]], 1)
            n = w @ N[[a, b, c]]; n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
            sh = amb + dif * np.clip(n @ L, 0, 1)
            if img is not None and uv is not None:
                t = sample(img, w @ uv[[a, b, c]])
            else:
                t = np.tile([.6, .6, .6, 1.0], (len(w), 1))
            rgb = t[:, :3] * sh[:, None]; al = t[:, 3]
            reg = col[y0:y1 + 1, x0:x1 + 1]
            if blend:
                idx = np.argwhere(m)
                later.append((y0 + idx[:, 0], x0 + idx[:, 1], z[m], rgb, al))
                continue
            keep = al > ab
            mm = m.copy(); mm[m] = keep
            reg[mm] = rgb[keep]; sub[mm] = z[mm]
    for r, c_, z, rgb, al in later:                                    # blended pass over the opaque picture
        ok = z < zb[r, c_]
        col[r[ok], c_[ok]] = col[r[ok], c_[ok]] * (1 - al[ok, None]) + rgb[ok] * al[ok, None]
    out = Image.fromarray((np.clip(col, 0, 1) * 255).astype(np.uint8))
    return out.resize(size, Image.LANCZOS)

def water(size, seed=3, base=(34, 84, 104)):
    r = np.random.RandomState(seed); W, H = size
    g = Image.fromarray((r.rand(H // 24 + 2, W // 24 + 2) * 255).astype(np.uint8)).resize((W, H), Image.BICUBIC)
    g = np.asarray(g, float) / 255 - .5; fine = r.rand(H, W) - .5
    c = np.array(base, float)[None, None] * (1 + .10 * g[..., None] + .04 * fine[..., None])
    return Image.fromarray(c.clip(0, 255).astype(np.uint8))
