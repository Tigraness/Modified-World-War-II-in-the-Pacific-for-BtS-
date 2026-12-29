"""Soviet and Communist Chinese unit flags (Tigranes, build 36). Run from the mod folder: python tools/art/red_flags.py [preview.png]

The game hangs a unit flag as an upright banner, about 0.73 as wide as it is high, and squeezes the whole square picture
onto it. So each flag is drawn on a 0.73 x 1 banner and then stretched to a square. The opacity stays 0 everywhere (that
is how the flags of this mod show their own colours), so the smaller copies are made from the plain colours: resizing with
the opacity in would turn them black, as once happened to Free France's flag.
red_flags_hammer.png is cut from the picture Tigran sent on 29 Dec 2026."""
import math, os, sys
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ddswrite

D = 'Assets/Art/Interface/TeamColor/'
H = 2048; W = int(H * .73)
YELLOW = (255, 222, 0)

def star(cx, cy, r, tip=-90, k=.382):
    return [(cx + (r if i % 2 == 0 else r * k) * math.cos(math.radians(tip + 36 * i)),
             cy + (r if i % 2 == 0 else r * k) * math.sin(math.radians(tip + 36 * i))) for i in range(10)]

def soviet():
    red = (204, 0, 0); im = Image.new('RGB', (W, H), red); d = ImageDraw.Draw(im)
    src = Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'red_flags_hammer.png')).convert('RGB')
    w = int(W * .62); h = w * src.size[1] // src.size[0]
    m = src.split()[1].resize((w, h), Image.BICUBIC).point(lambda g: max(0, min(255, (g - 70) * 4)))
    x, y = int(W * .10), int(H * .30)
    im.paste(YELLOW, (x, y), m)
    cx, cy, r = x + w // 2, int(H * .175), int(W * .155)
    d.polygon(star(cx, cy, r), fill=YELLOW); d.polygon(star(cx, cy + r * .01, r * .56), fill=red)
    return im

def prc():
    im = Image.new('RGB', (W, H), (228, 57, 15)); d = ImageDraw.Draw(im)
    u = W * .80 / 11; ox, oy = W * .09 - 2 * u, H * .10 - u      # the flag's own grid: 30 x 20 units
    d.polygon(star(ox + 5 * u, oy + 5 * u, 3 * u), fill=YELLOW)
    for x, y in ((10, 2), (12, 4), (12, 7), (10, 9)):
        d.polygon(star(ox + x * u, oy + y * u, 1.1 * u, math.degrees(math.atan2(5 - y, 5 - x))), fill=YELLOW)
    return im

def write(im, path):
    b = open(path, 'rb').read(); assert b[84:88] == b'DXT3' and len(b) == 22000
    out = bytearray(b[:128]); s = 128
    while s:
        e = bytearray(ddswrite._encode(im.resize((s, s), Image.LANCZOS), 'DXT3'))
        for i in range(0, len(e), 16): e[i:i + 8] = bytes(8)
        out += e; s //= 2
    assert len(out) == 22000
    open(path, 'wb').write(out)

for f, name in ((soviet, 'FlagDECAL_BR_V_USSR.dds'), (prc, 'FlagDECAL_PRC.dds')): write(f(), D + name)
