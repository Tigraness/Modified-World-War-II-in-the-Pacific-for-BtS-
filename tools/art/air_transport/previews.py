import sys, numpy as np
from PIL import Image
import at_geo as G, at_paint as P, at_render as R

def parts(variant):
    tex, b = P.paint(variant); img = np.asarray(tex, float) / 255
    V, T, UV = b['obj']; GV, GT, GUV = b['ground']
    return [dict(w=GV, tris=GT, uv=GUV, img=img, blend=True), dict(w=V, tris=T, uv=UV, img=img)], tex

def grassbg(size, seed=3):
    r = np.random.RandomState(seed); W, H = size
    g = Image.fromarray((r.rand(H // 30 + 2, W // 30 + 2) * 255).astype(np.uint8)).resize((W, H), Image.BICUBIC)
    g = np.asarray(g, float) / 255 - .5; fine = r.rand(H, W) - .5
    c = np.array((96, 108, 62), float)[None, None] * (1 + .14 * g[..., None] + .05 * fine[..., None])
    return Image.fromarray(c.clip(0, 255).astype(np.uint8))

if __name__ == '__main__':
    for v in sys.argv[1:] or ['A']:
        ps, tex = parts(v); tex.save(f'tex_{v}.png')
        S = (1000, 600)
        R.render(ps, yaw=0, elev=55, ppu=5.6, size=S, bg=grassbg(S)).save(f'view_game_{v}.png')
        R.render(ps, yaw=-30, elev=28, ppu=9, size=S, bg=grassbg(S), center=(0, -10, 4)).save(f'view_close_{v}.png')
