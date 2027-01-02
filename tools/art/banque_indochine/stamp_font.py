"""Puts the two small text icons of the Banque de l'Indochine (company, headquarters) into Assets/res/Fonts/GameFont.tga and
GameFont_75.tga and touches nothing else there, so it can be run on any newer GameFont. Plain Python, no extra packages.
Run from anywhere: python tools/art/banque_indochine/stamp_font.py"""
import os, struct
HERE = os.path.dirname(os.path.abspath(__file__))
# file, cell pitch, icon width, top row, icon height, row of the cyan base line mark
FONTS = (('GameFont.tga', 22, 21, 156, 20, 172), ('GameFont_75.tga', 17, 16, 124, 16, 137))

def stamp(root):
    cells = open(os.path.join(HERE, 'font_cells.bin'), 'rb').read(); at = 0
    for name, pitch, w, y0, h, cy in FONTS:
        p = os.path.join(root, 'Assets', 'res', 'Fonts', name); d = bytearray(open(p, 'rb').read())
        W, H = struct.unpack_from('<HH', d, 12)
        assert d[2] == 2 and d[16] == 32 and not d[17] & 32, 'not a plain 32 bit TGA stored bottom up: ' + p
        def pos(x, y): return 18 + d[0] + ((H - 1 - y) * W + x) * 4
        for x in (3 * pitch, 4 * pitch):
            for y in range(y0, y0 + h):
                d[pos(x, y):pos(x, y) + 4 * w] = cells[at:at + 4 * w]; at += 4 * w
            d[pos(x + w, cy):pos(x + w, cy) + 4] = b'\xff\xff\x00\x00'
        open(p, 'wb').write(d)
    assert at == len(cells)

if __name__ == '__main__':
    stamp(os.path.abspath(os.path.join(HERE, '..', '..', '..')))
