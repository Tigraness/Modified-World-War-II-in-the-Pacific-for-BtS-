"""Banque de l'Indochine (build 36, Tigranes): headquarters model and texture, button, and text icons.
Run from the mod folder: python tools/art/banque_indochine/banque_indochine.py (needs numpy, Pillow and the DejaVu font).
stamp_font.py only puts the two finished text icons into the GameFont files and needs plain Python.
Model: the mod's own Bank (Assets/Art/Structures/Buildings/Bank), wider, with a lower roof and a French flag, after the bank's
neoclassical granite building of 1930 on the Quai de Belgique in Saigon; the facade carries its name."""
import os, sys, struct
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
sys.path.insert(0, HERE)
import nif, r3, ddswrite, stamp_font
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
A = os.path.join(ROOT, 'Assets', 'Art')
BANK = os.path.join(A, 'Structures', 'Buildings', 'Bank')
OUT = os.path.join(A, 'Structures', 'Buildings', 'BanqueIndochine')
BTN = os.path.join(A, 'Interface', 'Buttons', 'Corporations', 'Banque_Indochine.dds')
WIDER, ROOF = 1.35, 0.60  # width factor; height factor of everything above the eaves
FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf'
NAME = "BANQUE DE L'INDOCHINE"

def sign(w, h):
    big = Image.new('RGBA', (w * 4, h * 4), (34, 40, 58, 255)); d = ImageDraw.Draw(big)
    size = h * 4
    while True:
        f = ImageFont.truetype(FONT, size); b = d.textbbox((0, 0), NAME, font=f)
        if b[2] - b[0] <= w * 4 * 0.94: break
        size -= 1
    # drawn narrow, then stretched upward: the strip is long and low
    t = Image.new('L', (b[2] - b[0], b[3] - b[1]), 0)
    ImageDraw.Draw(t).text((-b[0], -b[1]), NAME, font=f, fill=255)
    t = t.resize((int(w * 4 * 0.94), int(h * 4 * 0.60)), Image.LANCZOS)
    at = ((big.width - t.width) // 2, (big.height - t.height) // 2)
    big.paste((12, 14, 20, 255), (at[0] + 3, at[1] + 4), t)
    big.paste((250, 208, 92, 255), at, t)
    return big.resize((w, h), Image.LANCZOS)

def texture():
    src = Image.open(os.path.join(BANK, 'Bank.dds')).convert('RGBA')
    im = src.resize((512, 512), Image.LANCZOS); a = np.asarray(im).astype(np.float32).copy()
    s = 512 / 1024.0
    def box(x0, y0, x1, y1): return slice(int(y0 * s), int(y1 * s)), slice(int(x0 * s), int(x1 * s))
    def tint(b, m, gain=1.0, add=0):
        g = a[b][..., :3].mean(2, keepdims=True); a[b][..., :3] = np.clip((0.35 * a[b][..., :3] + 0.65 * g) * gain * np.array(m) + add, 0, 255)
    # Bien Hoa granite, warmer and lighter; clay tiles on the roofs
    for b in ((0, 335, 630, 1024), (0, 684, 866, 1024), (400, 0, 585, 330)): tint(box(*b), (1.06, 1.0, 0.88), 1.08, 8)
    for b in ((585, 0, 950, 272), (625, 430, 945, 682)): tint(box(*b), (1.22, 0.86, 0.66), 1.05)
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), 'RGBA')
    x0, y0, x1, y1 = [int(v * s) for v in (8, 134, 396, 216)]
    im.paste(sign(x1 - x0, y1 - y0), (x0, y0))
    d = ImageDraw.Draw(im)  # the flag, in the unused corner above the pediment
    for k, c in enumerate(((0, 38, 100, 255), (246, 246, 246, 255), (206, 17, 38, 255))): d.rectangle((1 + k * 10, 1, 10 + k * 10, 20), fill=c)
    return im
FLAG_UV = (1.5 / 512, 1.5 / 512, 30.5 / 512, 20.5 / 512)
POLE_UV = (905 / 1024.0, 850 / 1024.0)

def read_trishape(d, i):
    r = nif.R(d, i); g = {'start': i}
    g['gid'] = r.i32(); n = r.u16(); g['keep'] = (r.u8(), r.u8())
    assert r.u8(); g['v'] = r.arr('<f4', 3 * n).reshape(n, 3).copy()
    g['flags'] = r.u16(); assert r.u8() and not g['flags'] & 4096 and g['flags'] & 63 == 1, g['flags']
    g['n'] = r.arr('<f4', 3 * n).reshape(n, 3).copy(); r.f(4)
    g['c'] = r.arr('<f4', 4 * n).reshape(n, 4).copy() if r.u8() else None
    g['uv'] = r.arr('<f4', 2 * n).reshape(n, 2).copy()
    g['cons'] = r.u16(); g['add'] = r.i32(); nt = r.u16(); r.u32(); assert r.u8()
    g['t'] = r.arr('<u2', 3 * nt).reshape(nt, 3).copy()
    for _ in range(r.u16()): r.arr('<u2', r.u16())
    g['end'] = r.i; return g
def write_trishape(g):
    v = g['v'].astype('<f4'); n = len(v); c = (v.min(0) + v.max(0)) / 2; rad = float(np.linalg.norm(v - c, axis=1).max())
    o = struct.pack('<iHBBB', g['gid'], n, g['keep'][0], g['keep'][1], 1) + v.tobytes() + struct.pack('<HB', g['flags'], 1)
    o += g['n'].astype('<f4').tobytes() + struct.pack('<4f', c[0], c[1], c[2], rad)
    o += struct.pack('<B', 0 if g['c'] is None else 1) + (b'' if g['c'] is None else g['c'].astype('<f4').tobytes())
    t = g['t'].astype('<u2')
    return o + g['uv'].astype('<f4').tobytes() + struct.pack('<HiHIB', g['cons'], g['add'], len(t), 3 * len(t), 1) + t.tobytes() + struct.pack('<H', 0)

def model(path):
    src = os.path.join(BANK, 'Bank.nif'); d = open(src, 'rb').read(); spans = {}
    old = nif.p_NiTriShapeData
    def spy(r, b): i = r.i; old(r, b); spans[i] = b
    nif.p_NiTriShapeData = spy; nif.parse(src); nif.p_NiTriShapeData = old
    gs = [read_trishape(d, i) for i in sorted(spans)]; b, sh = gs
    for g in gs: g['v'][:, 0] *= WIDER
    b['n'][:, 0] /= WIDER
    EAVE = 38.2  # height of the cornice in Bank.nif
    up = b['v'][:, 2] > EAVE; b['v'][up, 2] = EAVE + (b['v'][up, 2] - EAVE) * ROOF; b['n'][up, 2] /= ROOF
    b['n'] /= np.maximum(np.linalg.norm(b['n'], axis=1, keepdims=True), 1e-6)
    V, N, U, T = [b['v']], [b['n']], [b['uv']], [b['t']]; cnt = [len(b['v'])]
    def quad(p, n, uv):
        V.append(np.array(p, float)); N.append(np.tile(np.array(n, float), (4, 1))); U.append(np.array(uv, float))
        T.append(np.array([[0, 1, 2], [0, 2, 3]]) + cnt[0]); cnt[0] += 4
    top = b['v'][:, 2].max(); x, y, r, h = 0.0, FLAG_Y, 0.55, 26.0
    z0, z1 = top - 4, top + h
    for (ax, ay, bx, by, n) in ((-r, -r, r, -r, (0, -1, 0)), (r, -r, r, r, (1, 0, 0)), (r, r, -r, r, (0, 1, 0)), (-r, r, -r, -r, (-1, 0, 0))):
        quad([(x + ax, y + ay, z0), (x + bx, y + by, z0), (x + bx, y + by, z1), (x + ax, y + ay, z1)], n, [POLE_UV] * 4)
    u0, v0, u1, v1 = FLAG_UV; xs = [x + r, x + 7.5, x + 15, x + 22]; ys = [y, y - 1.3, y + 1.0, y - 0.6]; fh = 14.0
    for k in range(3):
        ua, ub = u0 + (u1 - u0) * k / 3, u0 + (u1 - u0) * (k + 1) / 3
        p = [(xs[k], ys[k], z1 - fh), (xs[k + 1], ys[k + 1], z1 - fh), (xs[k + 1], ys[k + 1], z1), (xs[k], ys[k], z1)]; uv = [(ua, v1), (ub, v1), (ub, v0), (ua, v0)]
        quad(p, (0, -1, 0), uv); quad(p[::-1], (0, 1, 0), uv[::-1])
    b['v'], b['n'], b['uv'], b['t'] = np.vstack(V), np.vstack(N), np.vstack(U), np.vstack(T)
    if b['c'] is not None: b['c'] = np.vstack([b['c'], np.ones((len(b['v']) - len(b['c']), 4))])
    out = d[:b['start']] + write_trishape(b) + d[b['end']:sh['start']] + write_trishape(sh) + d[sh['end']:]
    for a_, b_ in (('Bank.dds', 'Banque_Indochine.dds'), ('BankShadow.dds', 'Banque_Shadow.dds')):
        o = struct.pack('<I', len(a_)) + a_.encode(); assert out.count(o) == 1
        out = out.replace(o, struct.pack('<I', len(b_)) + b_.encode())
    open(path, 'wb').write(out); nif.parse(path)
FLAG_Y = 8.9  # on the ridge

def coin(n):
    'A silver Indochina piastre.'
    k = n * 4; im = Image.new('RGBA', (k, k), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    d.ellipse((0, 0, k - 1, k - 1), fill=(74, 70, 62, 255)); d.ellipse((k * .03, k * .03, k * .95, k * .95), fill=(226, 224, 214, 255))
    d.ellipse((k * .12, k * .12, k * .88, k * .88), fill=(150, 148, 140, 255)); d.ellipse((k * .15, k * .15, k * .88, k * .88), fill=(198, 196, 186, 255))
    f = ImageFont.truetype(FONT, int(k * .36)); b = d.textbbox((0, 0), 'BIC', font=f)
    p = ((k - b[2] - b[0]) / 2, (k - b[3] - b[1]) / 2)
    d.text((p[0] + 2, p[1] + 3), 'BIC', font=f, fill=(245, 245, 238, 255)); d.text(p, 'BIC', font=f, fill=(62, 58, 52, 255))
    return im.resize((n, n), Image.LANCZOS)

def scene(n):
    'The building in the Saigon sun, as a square picture.'
    sky = np.zeros((n, n, 4), np.uint8); t = np.linspace(0, 1, n)[:, None]
    sky[..., :3] = (np.array([70, 140, 205]) * (1 - t) + np.array([225, 236, 236]) * t)[:, None, :]; sky[..., 3] = 255
    im = Image.fromarray(sky, 'RGBA'); d = ImageDraw.Draw(im); d.rectangle((0, int(n * .74), n, n), fill=(120, 132, 84, 255))
    d.rectangle((0, int(n * .90), n, n), fill=(176, 158, 122, 255))
    ps = [p for p in r3.load(os.path.join(OUT, 'Banque_Indochine.nif')) if 'shadow' not in p['name'].lower()]
    b = r3.render(ps, yaw=22, pitch=14, ppu=n / 76.0, light=(-0.1, -0.9, 0.6)); a = np.asarray(b).astype(float).copy()
    a[..., :3] = np.clip(a[..., :3] * 1.18, 0, 255); b = Image.fromarray(a.astype(np.uint8), 'RGBA')
    b = b.resize((int(n * 1.02), int(n * 1.02 * b.height / b.width)), Image.LANCZOS)
    im.alpha_composite(b.crop((max(0, (b.width - n) // 2), 0, max(0, (b.width - n) // 2) + n, min(b.height, n))), (0, max(0, n - b.height - int(n * .05))))
    return im

def button():
    frame = np.asarray(Image.open(os.path.join(A, 'Interface', 'Buttons', 'Corporations', 'Corp.dds')).convert('RGBA')).astype(float)
    pic = scene(512).resize((58, 58), Image.LANCZOS).filter(ImageFilter.UnsharpMask(1, 90, 0)); pic.alpha_composite(coin(24), (33, 33))
    o = frame.copy(); yy, xx = np.mgrid[0:64, 0:64]
    L, T_, R_, B_, r = 3, 3, 59, 58, 6  # the picture area inside the grey frame of the other company buttons
    qx = np.maximum(np.maximum(L + r - xx, xx - (R_ - r)), 0); qy = np.maximum(np.maximum(T_ + r - yy, yy - (B_ - r)), 0)
    m = (xx >= L) & (xx <= R_) & (yy >= T_) & (yy <= B_) & (np.hypot(qx, qy) <= r + .3)
    p = np.zeros_like(o); p[3:61, 2:60] = np.asarray(pic); o[m] = p[m]; o[m, 3] = 255
    ddswrite.save(Image.fromarray(o.astype(np.uint8), 'RGBA'), BTN, 'DXT3')

def font():
    'Row 2 of the company icons: cell 3 the company, cell 4 its headquarters (with the star of the Minsheng cell before it).'
    cells = b''
    for name, pitch, w, y0, h, cy in stamp_font.FONTS:
        d = open(os.path.join(ROOT, 'Assets', 'res', 'Fonts', name), 'rb').read(); W, H = struct.unpack_from('<HH', d, 12)
        a = np.frombuffer(d, np.uint8, W * H * 4, 18 + d[0]).reshape(H, W, 4)[::-1].copy()  # BGRA, bottom up
        plain, star = a[y0:y0 + h, pitch:pitch + w].astype(int), a[y0:y0 + h, 2 * pitch:2 * pitch + w]
        m = np.abs(plain - star.astype(int)).sum(2) > 60
        im = Image.new('RGBA', (w, h), (0, 38, 100, 255)); dr = ImageDraw.Draw(im)
        dr.rectangle((w // 3, 0, w - w // 3 - 1, h), fill=(246, 246, 246, 255)); dr.rectangle((w - w // 3, 0, w, h), fill=(206, 17, 38, 255))
        c = coin(h - 3); im.alpha_composite(c, ((w - c.width) // 2, 2)); pic = np.asarray(im)[..., [2, 1, 0, 3]].copy()
        cells += pic.tobytes(); pic[m] = star[m]; cells += pic.tobytes()
    open(os.path.join(HERE, 'font_cells.bin'), 'wb').write(cells); stamp_font.stamp(ROOT)

if __name__ == '__main__':
    font()
    os.makedirs(OUT, exist_ok=True)
    ddswrite.save(texture(), os.path.join(OUT, 'Banque_Indochine.dds'), 'DXT1')
    open(os.path.join(OUT, 'Banque_Shadow.dds'), 'wb').write(open(os.path.join(BANK, 'BankShadow.dds'), 'rb').read())
    model(os.path.join(OUT, 'Banque_Indochine.nif')); button()
