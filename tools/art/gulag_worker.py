"""Makes Assets/Art/Units/Workers/Gulag from the stock modern worker (run from the mod folder).
Mesh: only vertex positions and normals are rewritten in place, so bones, animations, tools and block layout
stay exactly as in the original. The cap becomes an ushanka with ear flaps, the shirt a padded jacket with a hem,
the trouser bottoms felt boots. Texture: painted here; face and hands come from the UK worker."""
import os, sys, random
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import nif, ddswrite
W = 'Assets/Art/Units/Workers/'; OUT = W + 'Gulag/'

def mesh():
    src = W + 'UK/ModernWorker.nif'; raw = bytearray(open(src, 'rb').read())
    b, _, _ = nif.parse(src)
    shp = [x for x in b if x['type'] == 'NiTriShape' and x.get('name') == 'Modern Worker'][0]
    q = [s for s in nif.shapes(b) if s['chain'].endswith('/Modern Worker')][0]
    w0, tris, uv = q['w'], q['tris'], q['uv']; w = w0.copy(); n = len(w)
    # blended skin matrix of every vertex, to turn edited world positions back into stored ones
    world = {}
    def walk(k, P):
        world[k] = P @ nif._mat(b[k])
        for c in b[k].get('children', []):
            if c >= 0: walk(c, world[k])
    for r in b[0]['_roots']: walk(r, np.eye(4))
    si = b[shp['skin']]; M = np.zeros((n, 4, 4))
    for bone, (x, ww) in zip(si['bones'], b[si['data']]['bones']):
        for i, a in ww: M[i] += a * (world[bone] @ nif._xmat(x))
    key = [tuple(np.round(p, 1)) for p in w0]
    def normals(p):
        fn = np.cross(p[tris[:, 1]] - p[tris[:, 0]], p[tris[:, 2]] - p[tris[:, 0]]); acc = {}
        for t, f in zip(tris, fn):
            for i in t: acc[key[i]] = acc.get(key[i], 0) + f
        v = np.array([acc.get(k, np.array([0, 0, 1.])) for k in key])
        return v / np.maximum(np.linalg.norm(v, axis=1, keepdims=True), 1e-6)
    cap = (w0[:, 2] > 115.6) & (uv[:, 0] < .3) & (uv[:, 1] < .57)
    torso = (uv[:, 0] < .785) & (uv[:, 1] < .42) & (w0[:, 2] > 74) & (abs(w0[:, 0]) < 17)
    sleeve = (uv[:, 0] > .675) & (uv[:, 1] < .59) & (abs(w0[:, 0]) > 9) & (w0[:, 2] > 78)
    # quilted padding
    nm = normals(w0); pad = (torso | sleeve) & (abs(w0[:, 0]) < 45); padk = {key[i] for i in np.where(pad)[0]}
    for i in range(n):
        if key[i] in padk and w0[i, 2] < 104: w[i] += nm[i] * 0.8
    # hem of the jacket: lowest ring of the shirt goes down over the hips
    for i in np.where(torso & (w0[:, 2] < 80))[0]:
        x, y, z = w0[i]
        w[i] = ((0 if abs(x) < 1 else np.sign(x) * (15 if abs(x) > 8 else 9.2)), -1.5 if abs(x) > 8 else (-11.8 if y < 0 else 11.2), 66.5)
    # felt boots: draw the wide trouser bottoms in
    for i in range(n):
        x, y, z = w0[i]
        if 2.8 < z < 8 and abs(x) > 14 and y > -7:
            c = np.sign(x) * 22.4; w[i, 0] = c + (x - c) * .8; w[i, 1] = .8 + (y - .8) * .85
    # ushanka: (|x|, y, z) of the old cap -> new place
    cm = {(0, 7.3, 116.0): (0, 8.8, 110), (5.1, 5.4, 116.2): (6.7, 5.4, 107.8), (5.7, 0, 117.1): (7.3, -.6, 107),
          (4.9, -6.9, 116.6): (6.4, -5.4, 115.4), (3.3, -9.9, 117.3): (4.6, -9.6, 116.6), (0, -10.5, 117.7): (0, -10.9, 116.8),
          (3.2, -9.1, 117.5): (5, -10.3, 121.6), (0, -9.8, 117.9): (0, -11.7, 122), (7.2, .2, 118.3): (8.3, .2, 119),
          (6.4, 6, 118.4): (7.3, 6.6, 119), (0, 9.2, 118.6): (0, 10, 119), (4.5, -8, 120.3): (6, -7, 123.2),
          (0, -8.8, 121.5): (0, -8.6, 124), (5.1, -.6, 122.1): (6.2, -.6, 124.8), (5.1, 4.1, 122.7): (5.8, 4.6, 124.8),
          (0, 7.1, 123.3): (0, 7.6, 125), (0, -2, 123.8): (0, -2, 126.6), (0, 3, 124.4): (0, 3, 126.6),
          (0, 6.6, 115.7): (0, 7.6, 110.4), (4.4, 4.9, 116): (5.7, 4.9, 108.2), (5.4, 0, 116.7): (6, -.4, 107.5),
          (4.1, -6.7, 116.2): (4.9, -5.9, 115.6), (2.9, -7.7, 117.5): (3.2, -8.4, 116.8), (0, -8.2, 117.6): (0, -9, 117)}
    ks = np.array(list(cm)); vs = np.array(list(cm.values()), float)
    for i in np.where(cap)[0]:
        p = np.array([abs(w0[i, 0]), *w0[i, 1:]]); j = np.argmin(((ks - p) ** 2).sum(1))
        assert np.abs(ks[j] - p).max() < .15, (i, w0[i])
        w[i] = vs[j] * ((-1 if w0[i, 0] < 0 else 1), 1, 1)
    nm = normals(w)
    v = np.array([np.linalg.solve(M[i], np.r_[w[i], 1])[:3] for i in range(n)])
    old = b[shp['data']]['v']; ln = np.array([np.linalg.solve(M[i][:3, :3], nm[i]) for i in range(n)])
    ln /= np.linalg.norm(ln, axis=1, keepdims=True)
    at = bytes(raw).find(old.tobytes()); assert at > 0 and bytes(raw).count(old.tobytes()) == 1
    nat = at + 12 * n + 3; assert raw[nat - 1] == 1  # u16 flags, u8 has-normals
    on = np.frombuffer(bytes(raw[nat:nat + 12 * n]), '<f4').reshape(n, 3)
    assert abs(np.linalg.norm(on, axis=1) - 1).max() < .01
    same = np.abs(w - w0).max(1) < 1e-3; v[same] = old[same]; ln[same] = on[same]
    raw[at:at + 12 * n] = v.astype('<f4').tobytes(); raw[nat:nat + 12 * n] = ln.astype('<f4').tobytes()
    open(OUT + 'ModernWorker.nif', 'wb').write(raw)

def texture():
    S = 1024; rnd = np.random.RandomState(5); random.seed(5)
    def noise(c, amp):
        a = Image.fromarray((rnd.rand(c, c) * 255).astype('uint8')).resize((S, S), Image.BICUBIC)
        return (np.asarray(a, float) / 255 - .5)[..., None] * amp
    uk = Image.open(W + 'UK/Modern_Worker_128.dds').convert('RGB').resize((S, S), Image.LANCZOS)
    P = lambda *a: [int(round(v * S)) for v in a]
    im = Image.new('RGB', (S, S), (66, 60, 52)); d = ImageDraw.Draw(im)
    def quilt(box, vertical, step, base):
        x0, y0, x1, y1 = P(*box); a = np.zeros((y1 - y0, x1 - x0, 3)) + base
        t = (np.arange(x1 - x0)[None, :] if vertical else np.arange(y1 - y0)[:, None]) / (step * S) % 1
        prof = .62 + .55 * np.sin(np.pi * t) ** .6
        a *= np.broadcast_to(prof[..., None], (y1 - y0, x1 - x0, 1)); im.paste(Image.fromarray(a.clip(0, 255).astype('uint8')), (x0, y0))
    coat = np.array([94, 84, 70.])
    quilt((0, 0, .785, .42), True, .0265, coat)                       # jacket
    quilt((.76, 0, 1, .42), False, .036, coat * .97)                  # upper sleeves
    quilt((.665, .34, .9, .6), False, .03, coat * .93)                # forearms
    quilt((.25, .5, 1, 1), False, .045, np.array([66, 62, 57.]))      # padded trousers
    d.rectangle(P(.205, .06, .224, .42), fill=(48, 42, 36))           # front closing with ties
    for y in (.13, .2, .27, .34): d.line(P(.19, y, .24, y + .004), fill=(132, 120, 98), width=7)
    d.rectangle(P(0, .385, .785, .392), fill=(46, 41, 35))
    for x0, y0, x1, y1, c in ((.06, .29, .115, .35, (106, 92, 70)), (.52, .29, .575, .35, (74, 74, 72)), (.86, .13, .92, .2, (104, 88, 66)),
                              (.63, .84, .7, .91, (92, 82, 66)), (.5, .68, .56, .74, (78, 76, 74))):
        q = P(x0, y0, x1, y1); d.rectangle(q, fill=c); d.rectangle(q, outline=(34, 30, 26), width=4)
        for k in range(q[0], q[2], 14): d.line((k, q[1] - 5, k, q[1] + 6), fill=(150, 138, 112), width=3); d.line((k, q[3] - 6, k, q[3] + 5), fill=(150, 138, 112), width=3)
    felt = (112, 104, 94)
    d.rectangle(P(.865, .57, 1, 1), fill=felt); d.rectangle(P(.86, .57, .872, 1), fill=(44, 40, 36))   # boot shafts
    d.rectangle(P(0, .562, .25, .79), fill=felt); d.rectangle(P(.08, .562, .375, .665), fill=felt)
    d.rectangle(P(0, .7, .052, .83), fill=(50, 44, 38))                                                # soles
    d.rectangle(P(.6, .36, .665, .57), fill=(98, 90, 78)); d.rectangle(P(.9, .36, 1, .58), fill=(92, 82, 68))  # neck rag, collar
    # face and hands, thinned and greyed
    a = np.asarray(uk, float); g = a.mean(2, keepdims=True); a = (g + (a - g) * .55) * (1.02, 1.01, 1.02)
    sk = Image.fromarray(a.clip(0, 255).astype('uint8'))
    im.paste(sk.crop(P(.29, .4, .615, .562)), P(.29, .4)); im.paste(sk.crop(P(0, .785, .29, 1)), P(0, .785))
    m = Image.new('L', (S, S), 0); md = ImageDraw.Draw(m)
    md.ellipse(P(.232, .868, .262, .9), fill=70); md.ellipse(P(.248, .805, .285, .83), fill=60)   # hollow cheek, eye socket
    md.polygon(P(.18, .9, .235, .905, .285, .89, .285, .93, .2, .94), fill=60)                     # stubble
    m = m.filter(ImageFilter.GaussianBlur(9)); im.paste(Image.new('RGB', (S, S), (52, 46, 44)), (0, 0), m)
    d.polygon(P(0, .925, .16, .94, .29, .955, .29, 1, 0, 1), fill=(96, 88, 76))                    # rag round the neck
    for k in range(5): d.line(P(0, .935 + k * .014, .29, .957 + k * .012), fill=(66, 60, 52), width=4)
    # ushanka: cloth crown, fur band and flaps
    d.rectangle(P(0, .41, .295, .562), fill=(92, 80, 60))
    fur = [(0, .49), (.05, .5), (.1, .507), (.147, .507), (.2, .515), (.235, .515), (.262, .497), (.295, .49), (.295, .565), (0, .565)]
    d.polygon([tuple(P(*p)) for p in fur], fill=(74, 68, 62))
    for _ in range(1100):
        x, y = random.uniform(0, .295), random.uniform(.5, .565); c = random.choice([(94, 88, 80), (58, 53, 48), (108, 101, 92), (46, 42, 38)])
        d.ellipse(P(x, y, x + .006, y + .005), fill=c)
    d.line([tuple(P(*p)) for p in fur[:8]], fill=(38, 34, 30), width=5)
    a = np.asarray(im, float); mask = np.ones((S, S, 1)); mask[P(.785)[0]:P(.93)[0], :P(.29)[0]] = .35
    a = a * (1 + (noise(9, .34) + noise(30, .22)) * mask) + noise(128, 16)
    im = Image.fromarray(a.clip(0, 255).astype('uint8')); d = ImageDraw.Draw(im)
    # number patches: chest, back
    font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', 34)
    for box, txt in (((.238, .128, .33, .176), 'К-317'), ((.525, .1, .655, .165), 'К-317')):
        q = P(*box); d.rectangle(q, fill=(184, 178, 162), outline=(60, 54, 46), width=3)
        d.text(((q[0] + q[2]) / 2, (q[1] + q[3]) / 2), txt, fill=(28, 26, 26), font=font.font_variant(size=36 if box[0] > .5 else 28), anchor='mm')
    ddswrite.save(im.resize((256, 256), Image.LANCZOS), OUT + 'Modern_Worker_128.dds', 'DXT3')

os.makedirs(OUT, exist_ok=True)
open(OUT + 'Modern_Worker_tools_64.dds', 'wb').write(open(W + 'UK/Modern_Worker_tools_64.dds', 'rb').read())
def button():
    # head and shoulders of the finished model over the frame and background of the grey worker's button
    import r3
    nifp = OUT + 'ModernWorker.nif'; b, _, _ = nif.parse(nifp)
    q = [s for s in nif.shapes(b) if s['chain'].endswith('/Modern Worker')][0]
    tex = np.asarray(Image.open(OUT + 'Modern_Worker_128.dds').convert('RGBA')).astype(np.float32) / 255
    fig = r3.render([dict(w=q['w'], tris=q['tris'], uv=q['uv'], img=tex)], yaw=18, pitch=8, ppu=32)
    mid = fig.width // 2; fig = fig.crop((mid - 660, 0, mid + 660, 1290)).resize((256, 250), Image.LANCZOS)
    B = 'Assets/Art/Interface/Buttons/Units/'; base = Image.open(B + 'WW2_Worker_Grey.dds').convert('RGBA')
    base.paste(base.crop((45, 16, 60, 29)), (45, 27)); base.paste(base.crop((3, 21, 15, 28)), (3, 29))  # hide the old shoulders
    top = Image.new('RGBA', (256, 256)); top.paste(fig, (0, 14)); a = np.asarray(top.getchannel('A')).copy()
    fr = Image.new('L', (256, 256)); ImageDraw.Draw(fr).rounded_rectangle((11, 9, 244, 236), 20, fill=255)
    top.putalpha(Image.fromarray(np.minimum(a, np.asarray(fr))))
    im = Image.alpha_composite(base, top.resize((64, 64), Image.LANCZOS)); im.putalpha(base.getchannel('A'))
    raw = np.asarray(im)[..., [2, 1, 0, 3]].tobytes()
    open(B + 'WW2_Worker_Gulag.dds', 'wb').write(open(B + 'WW2_Worker_Grey.dds', 'rb').read()[:128] + raw)  # same 32-bit layout

mesh(); texture(); button()
