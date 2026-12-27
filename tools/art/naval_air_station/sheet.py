import sys, numpy as np
from PIL import Image, ImageDraw, ImageFont
import nas_render as R, previews as PV
F = lambda s: ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', s)
FB = lambda s: ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', s)
PLOT = 180 / 0.8                                                     # one plot in NIF units at fScale 0.8

def label(im, text, xy, size=22, fill=(255, 255, 255)):
    d = ImageDraw.Draw(im); x, y = xy
    d.text((x + 2, y + 2), text, font=FB(size), fill=(0, 0, 0)); d.text((x, y), text, font=FB(size), fill=fill)

def plot_square(im, ppu, center, elev):
    "Dashed outline of one plot, seen with the same camera."
    d = ImageDraw.Draw(im); W, H = im.size; h = PLOT / 2; C = R.camera(0, elev)
    pts = [np.array(p) @ C.T for p in [(-h, -h, 0), (h, -h, 0), (h, h, 0), (-h, h, 0)]]
    pts = [(W / 2 + p[0] * ppu + center[0], H / 2 - p[1] * ppu + center[1]) for p in pts]
    for i in range(4):
        a, b = np.array(pts[i]), np.array(pts[(i + 1) % 4]); n = int(np.linalg.norm(b - a) / 12)
        for k in range(0, n, 2):
            p, q = a + (b - a) * k / n, a + (b - a) * (k + 1) / n; d.line([tuple(p), tuple(q)], fill=(235, 235, 210), width=2)

if __name__ == '__main__':
    A, texA = PV.island_parts('A'); B, texB = PV.island_parts('B')
    car = PV.carrier_parts((0, 0, 0))
    E = 55
    # 1: now vs new, same scale, one plot each
    S = (620, 520); ppu = 2.2
    left = R.render(car, yaw=0, elev=E, ppu=ppu, size=S, bg=R.water(S, 1)); plot_square(left, ppu, (0, 0), E)
    right = R.render(A, yaw=0, elev=E, ppu=ppu, size=S, bg=R.water(S, 2)); plot_square(right, ppu, (0, 0), E)
    sheet = Image.new('RGB', (1260, 590), (24, 26, 30)); sheet.paste(left, (10, 60)); sheet.paste(right, (630, 60))
    label(sheet, 'Now (the carrier model)', (20, 16)); label(sheet, 'New island, same size setting', (640, 16))
    label(left, '', (0, 0)); ImageDraw.Draw(sheet).text((20, 560), 'Dashed square = one map tile. Both at the current size setting (0.8).', font=F(17), fill=(200, 200, 190))
    sheet.save('sheet_1_now_vs_new.png')
    # 2: the two runways
    S = (620, 420); ppu = 3.0
    a = R.render(A, yaw=0, elev=E, ppu=ppu, size=S, bg=R.water(S, 3)); b = R.render(B, yaw=0, elev=E, ppu=ppu, size=S, bg=R.water(S, 4))
    sheet = Image.new('RGB', (1260, 490), (24, 26, 30)); sheet.paste(a, (10, 60)); sheet.paste(b, (630, 60))
    label(sheet, 'A: concrete runway', (20, 16)); label(sheet, 'B: the old carrier deck as the runway', (640, 16))
    sheet.save('sheet_2_runways.png')
    # 3: close-ups from two sides
    S = (620, 440)
    a = R.render(A, yaw=-25, elev=30, ppu=5.2, size=S, bg=R.water(S, 5), center=(-30, 0, 0))
    b = R.render(A, yaw=150, elev=34, ppu=5.2, size=S, bg=R.water(S, 6), center=(30, 0, 0))
    sheet = Image.new('RGB', (1260, 510), (24, 26, 30)); sheet.paste(a, (10, 60)); sheet.paste(b, (630, 60))
    label(sheet, 'Close: trees and hangars', (20, 16)); label(sheet, 'Close: fuel tanks and the north shore', (640, 16))
    sheet.save('sheet_3_close.png')
    # 4: roughly the default game zoom, a 3 x 2 tile patch
    S = (420, 260); ppu = .62
    g = R.render(A, yaw=0, elev=E, ppu=ppu, size=S, bg=R.water(S, 7), ss=4)
    for cx in (-1, 0, 1): plot_square(g, ppu, (cx * PLOT * ppu, 0), E)
    gc = R.render(car, yaw=0, elev=E, ppu=ppu, size=S, bg=R.water(S, 8), ss=4)
    for cx in (-1, 0, 1): plot_square(gc, ppu, (cx * PLOT * ppu, 0), E)
    sheet = Image.new('RGB', (880, 330), (24, 26, 30)); sheet.paste(gc, (10, 50)); sheet.paste(g, (450, 50))
    label(sheet, 'Zoomed out (rough): now', (20, 12), 20); label(sheet, 'Zoomed out (rough): new', (460, 12), 20)
    sheet.save('sheet_4_game_zoom.png')
