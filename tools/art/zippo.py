import sys
from PIL import Image, ImageDraw, ImageFilter
import numpy as np
mod, out = sys.argv[1], sys.argv[2]
tex = Image.open(mod + '/Assets/Art/Units/America/M4A3_Sherman/M4A3.dds').convert('RGBA')
a = np.array(tex).astype(float)

# 1) soot on the barrel cylinder (bottom right strip, x 214-234, y 184-250): darker toward the muzzle end
x0, x1, y0, y1 = 212, 236, 182, 252
for y in range(y0, y1):
    t = (y - y0) / (y1 - y0)            # 0 top .. 1 bottom
    k = 0.35 + 0.55 * (1 - t) ** 1.5    # strongest at the top (muzzle end guess)
    a[y, x0:x1, :3] *= (1 - k)
tex2 = Image.fromarray(a.clip(0, 255).astype('uint8'), 'RGBA')

# 2) small flame emblem on the turret side, beside the big star (2x preview at 240,360 -> 120,180)
d = ImageDraw.Draw(tex2)
def flame(d, cx, cy, s):
    d.polygon([(cx, cy - 2*s), (cx + s, cy), (cx + 0.6*s, cy + s), (cx - 0.6*s, cy + s), (cx - s, cy)], fill=(214, 96, 24, 255))
    d.polygon([(cx, cy - 1.0*s), (cx + 0.5*s, cy + 0.2*s), (cx, cy + 0.8*s), (cx - 0.5*s, cy + 0.2*s)], fill=(250, 200, 60, 255))
flame(d, 150, 180, 5)
tex2.save(out + '/M4A3_Zippo.png')
tex2.save(out + '/M4A3_Zippo.dds', pixel_format='DXT1')
side = Image.new('RGBA', (1024, 512))
side.paste(tex.resize((512, 512), Image.NEAREST), (0, 0)); side.paste(tex2.resize((512, 512), Image.NEAREST), (512, 0))
side.save(out + '/texture-before-after-2x.png')

# 3) 64x64 button: the 3/4 model view, a flame jet from the gun, stock-style sky/ground and rounded frame
src = Image.open(sys.argv[3]).convert('RGBA').crop((770, 0, 1240, 350))
px = np.array(src).astype(int)
bg = (abs(px[..., 0] - 58) < 14) & (abs(px[..., 1] - 88) < 14) & (abs(px[..., 2] - 133) < 18)
px[bg, 3] = 0
tank = Image.fromarray(px.astype('uint8'), 'RGBA')
S = 256
canvas = Image.new('RGBA', (S, S))
g = np.zeros((S, S, 4), 'uint8')
for y in range(S):
    if y < S * 0.55:
        t = y / (S * 0.55); g[y] = (int(120 + 60*t), int(160 + 40*t), int(200 + 20*t), 255)
    else:
        t = (y - S*0.55) / (S*0.45); g[y] = (int(150 - 40*t), int(130 - 40*t), int(60 - 20*t), 255)
canvas = Image.fromarray(g, 'RGBA')
fl = Image.new('RGBA', (S, S)); fd = ImageDraw.Draw(fl)
# the gun points up-right toward the viewer's right in this view; the jet goes right-down from the muzzle
mx, my = 186, 146   # muzzle: 1140,175 in the angle image -> crop 370,175 -> x0.5 + (2,60)
ux, uy = 0.82, 0.57  # barrel direction (down-right)
L = 90; W = 22
px_, py_ = -uy, ux
fd.polygon([(mx, my), (mx + L*ux + W*px_, my + L*uy + W*py_), (mx + L*ux - W*px_, my + L*uy - W*py_)], fill=(230, 110, 20, 230))
fd.polygon([(mx, my), (mx + 0.7*L*ux + 0.45*W*px_, my + 0.7*L*uy + 0.45*W*py_), (mx + 0.7*L*ux - 0.45*W*px_, my + 0.7*L*uy - 0.45*W*py_)], fill=(255, 215, 80, 255))
fl = fl.filter(ImageFilter.GaussianBlur(3))
t = tank.resize((int(470 * 0.5), int(350 * 0.5)), Image.LANCZOS)
canvas.alpha_composite(t, (2, 60))
canvas.alpha_composite(fl)
btn = canvas.resize((64, 64), Image.LANCZOS)
m = Image.new('L', (64, 64), 0); ImageDraw.Draw(m).rounded_rectangle((0, 0, 63, 63), 9, fill=255)
btn.putalpha(m)
fr = ImageDraw.Draw(btn); fr.rounded_rectangle((0, 0, 63, 63), 9, outline=(40, 40, 46, 255), width=2)
btn.save(out + '/Zippo_button.png')
btn.save(out + '/Zippo_button.dds', pixel_format='DXT3')
btn.resize((256, 256), Image.NEAREST).save(out + '/Zippo_button-4x.png')
print('ok')
