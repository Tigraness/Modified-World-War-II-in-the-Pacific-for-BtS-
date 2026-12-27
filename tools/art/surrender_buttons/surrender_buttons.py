"""Three 64x64 building buttons for the surrender buildings of WWII in the Pacific+ (build 35).

Fanatic Regime        : an officer's sword drawn across the Rising Sun battle flag (the August 1945 coup officers)
Homeland Mobilization : bamboo spears stacked like rifles under Mount Fuji (the Volunteer Fighting Corps, Ketsu-Go)
Martial Law           : a Military Police helmet before the Capitol under searchlights (MacArthur's America)

Each scene is painted at 1024 px and scaled to 64 px, then set in the frame of the mod's own building buttons
(the frame pixels are copied from training_grounds.dds), and saved as DXT3 with mipmaps like Plague.dds.
Run: python surrender_buttons.py <repo> <outdir>
"""
import sys, os, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

N = 1024


def grad(c0, c1, n=N, axis=0):
    t = np.linspace(0, 1, n)
    g = np.array(c0, float) * (1 - t)[:, None] + np.array(c1, float) * t[:, None]
    return np.repeat(g[:, None, :], n, 1) if axis == 0 else np.repeat(g[None, :, :], n, 0)


def vgrad(stops, n=N):
    "Vertical gradient through (pos, colour) stops."
    t = np.linspace(0, 1, n); out = np.zeros((n, 3))
    for (p0, c0), (p1, c1) in zip(stops, stops[1:]):
        m = (t >= p0) & (t <= p1); u = ((t[m] - p0) / (p1 - p0))[:, None]
        out[m] = np.array(c0) * (1 - u) + np.array(c1) * u
    return np.repeat(out[:, None, :], n, 1)


def to_img(a): return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), 'RGB')


def layer(draw_fn, n=N):
    "Draw RGBA shapes on a transparent layer."
    im = Image.new('RGBA', (n, n), (0, 0, 0, 0)); draw_fn(ImageDraw.Draw(im)); return im


def paste(base, lay, blur=0):
    if blur: lay = lay.filter(ImageFilter.GaussianBlur(blur))
    base.alpha_composite(lay); return base


def shadow(base, lay, off=(14, 18), blur=14, op=0.55):
    a = np.asarray(lay)[..., 3].astype(float) * op
    sh = np.zeros((N, N, 4), np.uint8); sh[..., 3] = np.clip(a, 0, 255).astype(np.uint8)
    s = Image.fromarray(sh, 'RGBA').filter(ImageFilter.GaussianBlur(blur))
    s2 = Image.new('RGBA', (N, N), (0, 0, 0, 0)); s2.paste(s, off); base.alpha_composite(s2)


def finish(rgb, light=(0.25, 0.2), vign=0.35, grain=5, seed=1):
    "Top-left light, vignette and a little grain, for the painted look of the vanilla buttons."
    a = np.asarray(rgb.convert('RGB')).astype(float)
    yy, xx = np.mgrid[0:N, 0:N] / N
    d = np.hypot(xx - light[0], yy - light[1])
    a *= (1.12 - 0.28 * d)[..., None]
    r = np.hypot(xx - .5, yy - .5) / .707
    a *= (1 - vign * r ** 2.2)[..., None]
    rng = np.random.default_rng(seed)
    tex = np.zeros((N, N))
    for k, amp in [(8, 1.0), (32, 0.6), (128, 0.35)]:
        t = Image.fromarray(rng.normal(128, 40, (k, k)).clip(0, 255).astype(np.uint8)).resize((N, N), Image.BICUBIC)
        tex += (np.asarray(t).astype(float) - 128) / 40 * amp
    a *= (1 + 0.035 * tex)[..., None]
    n = Image.fromarray((rng.normal(128, 40, (N // 4, N // 4))).clip(0, 255).astype(np.uint8)).resize((N, N), Image.BICUBIC)
    a += (np.asarray(n).astype(float) - 128)[..., None] * grain / 40
    return to_img(a)


# ---------------------------------------------------------------- Fanatic Regime
def fanatic():
    # Rising Sun battle flag, waving: white field, 16 red rays from a sun left of centre.
    cx, cy = 400, 560
    yy, xx = np.mgrid[0:N, 0:N].astype(float)
    ang = np.arctan2(yy - cy, xx - cx)
    ray = (np.floor((ang + math.pi) / (2 * math.pi) * 32) % 2) == 0
    white = np.array([226, 216, 196.]); red = np.array([176, 36, 38.])
    a = np.where(ray[..., None], red, white)
    sun = np.hypot(xx - cx, yy - cy) < 175
    a[sun] = red
    # cloth folds: diagonal waves of light and shade
    w = np.sin((xx * 0.9 + yy * 0.55) / 95.0) * 0.5 + np.sin((xx * 0.4 - yy * 0.8) / 170.0) * 0.3
    a *= (0.86 + 0.16 * w)[..., None]
    # dusk smoke at the top: darken
    a *= (0.72 + 0.28 * np.clip(yy / 380, 0, 1))[..., None]
    base = to_img(a).filter(ImageFilter.GaussianBlur(2)).convert('RGBA')

    # the sword (shin-gunto): blade from lower left up to the upper right, hilt bottom left
    p0 = np.array([250., 900.]); p1 = np.array([905., 95.])     # hilt end, blade tip
    d = (p1 - p0) / np.linalg.norm(p1 - p0); nrm = np.array([-d[1], d[0]])
    L = np.linalg.norm(p1 - p0)

    def P(t, o): q = p0 + d * t + nrm * o; return (q[0], q[1])

    hilt, guard = 240, 262
    def sword(g):
        # wrapped hilt
        g.polygon([P(-6, -44), P(hilt + 6, -44), P(hilt + 6, 44), P(-6, 44)], fill=(24, 18, 16, 255))
        g.polygon([P(0, -38), P(hilt, -38), P(hilt, 38), P(0, 38)], fill=(40, 30, 26, 255))
        for k in range(10):   # diamond wrap
            t = 12 + k * 22
            g.polygon([P(t, 0), P(t + 11, -33), P(t + 22, 0), P(t + 11, 33)], fill=(206, 190, 150, 255))
        g.ellipse([P(0, 0)[0] - 26, P(0, 0)[1] - 26, P(0, 0)[0] + 26, P(0, 0)[1] + 26], fill=(150, 120, 60, 255))
        # tsuba (round guard)
        c = P(guard, 0); r = 78
        g.ellipse([c[0] - r, c[1] - r, c[0] + r, c[1] + r], fill=(60, 46, 32, 255), outline=(190, 156, 70, 255), width=14)
        # habaki
        g.polygon([P(guard + 8, -34), P(guard + 64, -32), P(guard + 64, 32), P(guard + 8, 34)], fill=(196, 160, 80, 255))
        # blade: slight curve, back (dark) and edge (bright)
        pts_back, pts_edge = [], []
        for i in range(41):
            t = guard + 60 + (L - guard - 60) * i / 40
            curve = -28 * math.sin(math.pi * i / 40 * 0.5) * (i / 40)
            wdt = 33 * (1 - (i / 40) ** 6) + 2
            pts_back.append(P(t, curve - wdt)); pts_edge.append(P(t, curve + wdt))
        g.polygon(pts_back + pts_edge[::-1], fill=(190, 196, 206, 255))
        # hamon / bright edge
        pts_mid = []
        for i in range(41):
            t = guard + 60 + (L - guard - 60) * i / 40
            curve = -28 * math.sin(math.pi * i / 40 * 0.5) * (i / 40)
            pts_mid.append(P(t, curve + 6 * (1 - (i / 40) ** 6)))
        g.polygon(pts_mid + pts_edge[::-1], fill=(246, 248, 252, 255))
        g.line(pts_back, fill=(96, 100, 112, 255), width=8)
        g.line(pts_edge, fill=(120, 126, 140, 255), width=5)
    sw = layer(sword)
    shadow(base, sw, off=(18, 22), blur=16, op=0.6)
    base.alpha_composite(sw)
    # glint on the blade
    gl = layer(lambda g: g.ellipse([700, 285, 760, 345], fill=(255, 255, 255, 200)))
    base = paste(base, gl, blur=10)
    return finish(base, light=(0.7, 0.15), vign=0.4, seed=2)


# ---------------------------------------------------------------- Homeland Mobilization
def homeland():
    sky = vgrad([(0, (72, 88, 146)), (0.4, (190, 124, 120)), (0.65, (236, 168, 96)), (1, (236, 168, 96))])
    base = to_img(sky).convert('RGBA')
    # a red setting sun, the Hinomaru in the sky
    paste(base, layer(lambda g: g.ellipse([120, 330, 420, 630], fill=(255, 190, 120, 90))), blur=40)
    paste(base, layer(lambda g: g.ellipse([170, 380, 370, 580], fill=(214, 52, 40, 255))), blur=3)
    # Mount Fuji, peak right of the sun
    def fuji(g):
        g.polygon([(-40, 800), (300, 560), (500, 400), (620, 400), (820, 560), (1064, 720), (1064, 1064), (-40, 1064)],
                  fill=(86, 84, 124, 255))
    paste(base, layer(fuji), blur=2)
    paste(base, layer(lambda g: g.polygon([(300, 560), (500, 400), (560, 400), (470, 800), (-40, 800)],
                                          fill=(150, 112, 132, 110))), blur=22)
    def snow(g):
        g.polygon([(500, 400), (620, 400), (712, 470), (676, 496), (640, 470), (606, 508), (566, 474), (528, 506),
                   (490, 474), (452, 500), (410, 468)], fill=(238, 238, 248, 255))
    paste(base, layer(snow), blur=2)
    paste(base, layer(lambda g: g.polygon([(-40, 820), (300, 760), (620, 790), (1064, 740), (1064, 1064), (-40, 1064)],
                                          fill=(72, 76, 52, 255))), blur=3)
    paste(base, layer(lambda g: g.polygon([(-40, 920), (500, 880), (1064, 900), (1064, 1064), (-40, 1064)],
                                          fill=(98, 94, 58, 255))), blur=3)

    # bamboo spears stacked like rifles, in front, right of centre: 4 poles crossing at (650, 430)
    top = np.array([650., 430.])
    feet = [(430, 1020), (580, 1050), (730, 1050), (880, 1010)]
    def spears(g):
        for fx, fy in feet:
            f = np.array([fx, fy], float); dv = top - f; L = np.linalg.norm(dv); d = dv / L; n = np.array([-d[1], d[0]])
            ext = top + d * 150
            w = 25
            def P(q, o): return (q[0] + n[0] * o, q[1] + n[1] * o)
            g.polygon([P(f, -w - 5), P(ext, -w - 5), P(ext, w + 5), P(f, w + 5)], fill=(70, 60, 26, 255))   # dark outline
            g.polygon([P(f, -w), P(ext, -w), P(ext, w), P(f, w)], fill=(190, 172, 90, 255))
            g.line([P(f, -w + 6), P(ext, -w + 6)], fill=(232, 218, 140, 255), width=8)
            g.line([P(f, w - 5), P(ext, w - 5)], fill=(120, 104, 50, 255), width=7)
            for k in range(1, 7):
                q = f + d * (L + 150) * k / 7.4
                g.line([P(q, -w - 2), P(q, w + 2)], fill=(104, 90, 40, 255), width=9)
            tip = ext + d * 140
            g.polygon([P(ext, -w - 5), (tip[0], tip[1]), P(ext, w + 5)], fill=(70, 60, 26, 255))
            g.polygon([P(ext, -w), (tip[0] - d[0] * 8, tip[1] - d[1] * 8), P(ext, w)], fill=(220, 204, 128, 255))
            g.line([P(ext, w), (tip[0] - d[0] * 8, tip[1] - d[1] * 8)], fill=(132, 114, 56, 255), width=6)
        # straw rope where they cross
        c = top + np.array([0, 50.])
        g.rounded_rectangle([c[0] - 70, c[1] - 22, c[0] + 70, c[1] + 22], radius=18, fill=(170, 140, 84, 255),
                            outline=(96, 76, 40, 255), width=6)
    sp = layer(spears)
    shadow(base, sp, off=(16, 10), blur=14, op=0.5)
    base.alpha_composite(sp)
    return finish(base, light=(0.3, 0.45), vign=0.4, seed=3)


# ---------------------------------------------------------------- Martial Law
def martial():
    sky = vgrad([(0, (36, 50, 96)), (0.55, (74, 98, 150)), (0.8, (150, 132, 140)), (1, (150, 132, 140))])
    base = to_img(sky).convert('RGBA')
    # searchlight beams
    for x0, x1 in [(120, -120), (330, 520), (900, 1060)]:
        b = layer(lambda g, x0=x0, x1=x1: g.polygon([(x0 - 14, 760), (x1 - 90, -40), (x1 + 90, -40), (x0 + 14, 760)],
                                                     fill=(230, 232, 200, 70)))
        paste(base, b, blur=18)
    # the Capitol: dome, drum, wings
    def capitol(g):
        col = (170, 168, 176, 255)
        g.rectangle([30, 600, 994, 760], fill=col)                 # wings
        g.rectangle([300, 540, 724, 620], fill=col)                # centre block
        g.polygon([(380, 540), (512, 480), (644, 540)], fill=col)  # pediment
        g.rectangle([382, 360, 642, 520], fill=col)                # drum
        g.ellipse([382, 196, 642, 456], fill=col)                  # dome
        g.rectangle([494, 140, 530, 210], fill=col)                # lantern
        g.polygon([(500, 140), (512, 96), (524, 140)], fill=col)    # Statue of Freedom (shape)
        for x in range(396, 640, 26): g.line([(x, 372), (x, 512)], fill=(120, 118, 128, 255), width=8)   # drum columns
        for x in range(50, 990, 36):
            if not 300 < x < 724: g.rectangle([x, 640, x + 16, 690], fill=(250, 214, 130, 255))  # lit windows
        g.line([(382, 360), (642, 360)], fill=(210, 208, 216, 255), width=8)
    cap = layer(capitol)
    paste(base, cap, blur=2)
    # dome lit from below
    paste(base, layer(lambda g: g.ellipse([400, 230, 560, 400], fill=(255, 240, 200, 60))), blur=30)
    # street in front
    paste(base, layer(lambda g: g.rectangle([-10, 760, 1034, 1034], fill=(52, 54, 62, 255))), blur=2)

    # MP helmet (M1): olive dome, white band, white MP letters
    def helmet(g):
        g.ellipse([215, 470, 809, 1060], fill=(92, 98, 60, 255))           # shell
        g.rectangle([150, 780, 874, 1034], fill=(0, 0, 0, 0))              # cut the bottom off
        g.ellipse([150, 740, 874, 850], fill=(80, 86, 52, 255))            # brim
    h = layer(helmet)
    # remove the lower half of the shell ellipse cleanly
    a = np.asarray(h).copy(); a[800:, :, 3] = np.where(a[800:, :, 3] > 0, 0, 0); h = Image.fromarray(a)
    brim = layer(lambda g: g.ellipse([150, 735, 874, 860], fill=(78, 84, 50, 255)))
    shadow(base, brim, off=(10, 20), blur=18, op=0.6)
    base.alpha_composite(brim)
    shadow(base, h, off=(14, 14), blur=16, op=0.5)
    base.alpha_composite(h)
    # shading on the shell
    shade = layer(lambda g: g.ellipse([300, 520, 600, 760], fill=(160, 166, 110, 110)))
    paste(base, shade, blur=40)
    dark = np.asarray(h).copy(); dark[..., :3] = (30, 34, 20); dark[:700, :, 3] = 0; dark[..., 3] = (dark[..., 3] * 0.45).astype(np.uint8)
    paste(base, Image.fromarray(dark), blur=20)
    # white band and letters
    def mp(g):
        g.polygon([(236, 700), (788, 700), (800, 760), (226, 760)], fill=(236, 236, 232, 255))
    paste(base, layer(mp), blur=1)
    def letters(g):
        w = (240, 240, 236, 255)
        # M
        g.polygon([(372, 670), (372, 540), (410, 540), (440, 600), (470, 540), (508, 540), (508, 670), (476, 670),
                   (476, 600), (446, 650), (434, 650), (404, 600), (404, 670)], fill=w)
        # P
        g.polygon([(536, 670), (536, 540), (612, 540), (640, 556), (650, 584), (640, 612), (612, 628), (570, 628),
                   (570, 670)], fill=w)
        g.polygon([(570, 568), (602, 568), (614, 584), (602, 600), (570, 600)], fill=(92, 98, 60, 255))
    paste(base, layer(letters), blur=1)
    return finish(base, light=(0.35, 0.3), vign=0.38, seed=4)


# ---------------------------------------------------------------- frame and output
def framed(scene, frame_src):
    "Scale the scene to 64 px and set it in the frame of an existing mod building button."
    small = scene.resize((64, 64), Image.LANCZOS).filter(ImageFilter.UnsharpMask(radius=1, percent=60, threshold=1))
    f = np.asarray(Image.open(frame_src).convert('RGBA')).copy()
    s = np.asarray(small.convert('RGBA'))
    alpha = f[..., 3] > 127
    # inner area: opaque pixels at least 5 px from any transparent one
    m = Image.fromarray((alpha * 255).astype(np.uint8)).filter(ImageFilter.MinFilter(11))
    inner = np.asarray(m) > 127
    out = f.copy(); out[inner, :3] = s[inner, :3]; out[inner, 3] = 255
    return Image.fromarray(out, 'RGBA')


def main(repo, outdir):
    sys.path.insert(0, os.path.join(repo, 'tools', 'art'))
    import ddswrite
    os.makedirs(outdir, exist_ok=True)
    frame_src = os.path.join(repo, 'Assets/Art/Interface/Buttons/Buildings/training_grounds.dds')
    res = {}
    for name, fn in [('FanaticRegime', fanatic), ('HomelandMobilization', homeland), ('MartialLaw', martial)]:
        sc = fn(); sc.save(os.path.join(outdir, name + '_1024.png'))
        b = framed(sc, frame_src); b.save(os.path.join(outdir, name + '.png'))
        ddswrite.save(b, os.path.join(outdir, name + '.dds'), 'DXT3')
        res[name] = b
    return res


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
