"""Preview sheet rendered from the written NIFs and DDS files (out_A, out_B, out_C)."""
import os, sys, numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from PIL import Image, ImageDraw, ImageFont
import r3, at_render as R, previews as PV
FB = lambda s: ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', s)
F = lambda s: ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', s)
def parts(v):
    out = []
    for q in r3.load(f'out_{v}/air_transport.nif'):
        out.append(dict(w=q['w'], tris=q['tris'], uv=q['uv'], img=q['img'], blend=q['name'].endswith('Ground')))
    return out
def label(im, text, xy, size=24):
    d = ImageDraw.Draw(im); x, y = xy
    d.text((x + 2, y + 2), text, font=FB(size), fill=(0, 0, 0)); d.text((x, y), text, font=FB(size), fill=(255, 255, 255))
TITLES = {'A': 'A: Skytrain on the runway', 'B': 'B: Loading for the front', 'C': 'C: Busy cargo field'}
SUB = {'A': 'concrete runway, arched hangar, tower', 'B': 'steel-mat strip, door open, truck, crates, tent', 'C': 'one taking off, one parked at the hangar'}
TRIS = {'A': '1,100', 'B': '1,390', 'C': '1,930'}
if __name__ == '__main__':
    vs = sys.argv[1:] or ['A', 'B', 'C']
    W, H = 600, 360
    sheet = Image.new('RGB', (W * len(vs) + 10 * (len(vs) + 1), 70 + H * 2 + 20 + 40), (24, 26, 30))
    for i, v in enumerate(vs):
        ps = parts(v); x = 10 + i * (W + 10)
        g = R.render(ps, yaw=0, elev=55, ppu=3.6, size=(W, H), bg=PV.grassbg((W, H), 3 + i))
        c = R.render(ps, yaw=-30, elev=28, ppu=6.2, size=(W, H), bg=PV.grassbg((W, H), 9 + i), center=(0, -6, 4))
        sheet.paste(g, (x, 70)); sheet.paste(c, (x, 70 + H + 10))
        label(sheet, TITLES[v], (x + 6, 8)); ImageDraw.Draw(sheet).text((x + 8, 40), SUB[v] + '  |  ' + TRIS[v] + ' triangles', font=F(16), fill=(205, 205, 195))
    ImageDraw.Draw(sheet).text((20, sheet.height - 32), 'Top row: about the game camera. Bottom row: closer, from the front left. No national markings; one 512 px texture each.', font=F(17), fill=(200, 200, 190))
    sheet.save('air_transport_options.png')
