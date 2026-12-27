import os as _os
REPO = _os.path.abspath(_os.path.join(_os.path.dirname(_os.path.abspath(__file__)), '..', '..', '..'))
import sys, numpy as np
sys.path.insert(0, REPO + '/tools/art')
from PIL import Image, ImageDraw
import nas_geo as G, nas_paint as P, nas_render as R

def island_parts(variant, tex=None, shift=(0, 0, 0)):
    if tex is None: tex, _, (V, T, K, UV) = P.paint(variant)
    else: V, T, K, UV = G.build()
    img = np.asarray(tex.convert('RGBA'), float) / 255
    V, T = G.orient(V, T); N = R.vnormals(V, T)
    sea = (K == 'terrain') & (V[T, 2].max(1) <= G.COAST_Z + 1e-3)
    W = V + np.array(shift)
    return [dict(w=W, tris=T[~sea], uv=UV, img=img, n=N), dict(w=W, tris=T[sea], uv=UV, img=img, n=N, blend=True)], tex

def carrier_parts(shift):
    import r3
    out = []
    for p in r3.load(REPO + '/Assets/Art/Units/Russia/WW2CV/p71.nif'):
        img = p['img']
        out.append(dict(w=p['w'] + np.array(shift), tris=p['tris'], uv=p['uv'], img=img))
    return out

if __name__ == '__main__':
    for v in sys.argv[1:] or ['A']:
        parts, tex = island_parts(v)
        tex.save(f'nas_{v}.png')
        bg = R.water((1000, 640))
        R.render(parts, yaw=90, elev=55, ppu=4.6, size=(1000, 640), bg=bg).save(f'view_game_{v}.png')
        R.render(parts, yaw=60, elev=32, ppu=6.5, size=(1000, 640), bg=bg, center=(0, -30, 0)).save(f'view_close_{v}.png')
        R.render(parts, yaw=200, elev=50, ppu=4.6, size=(1000, 640), bg=bg).save(f'view_other_{v}.png')
