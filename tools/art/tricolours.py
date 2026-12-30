"""Unit flags of Free France and the Netherlands (Tigranes, build 36). Run from the mod folder: python tools/art/tricolours.py

Tigran, 30 Dec 2026: "French and Dutch flags are nearly identical ... maybe replace orientation?". The game hangs a flag as an
upright banner. The Dutch flag had been drawn lying on its side, so its stripes stood upright: blue, white and red, just like
the French ones. Now each has the stripes of the real flag, in the colours he gave from FlagDB."""
import os, sys
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ddswrite

D = 'Assets/Art/Interface/TeamColor/'

def stripes(size, colours, upright):
	im = Image.new('RGB', (size, size))
	for y in range(size):
		for x in range(size):
			i = x if upright else y
			im.putpixel((x, y), colours[min(2, i * 3 // size)])
	return im

def write(colours, upright, path):
	b = open(path, 'rb').read(); assert b[84:88] == b'DXT3' and len(b) == 22000
	big = stripes(768, colours, upright); out = bytearray(b[:128]); s = 128
	while s:
		e = bytearray(ddswrite._encode(big.resize((s, s), Image.BOX), 'DXT3'))
		for i in range(0, len(e), 16): e[i:i + 8] = bytes(8) # opacity 0 everywhere, as on every flag of this mod
		out += e; s //= 2
	assert len(out) == 22000
	open(path, 'wb').write(out)

WHITE = (255, 255, 255)
write([(0x00, 0x23, 0x95), WHITE, (0xED, 0x29, 0x39)], True, D + 'FlagDECAL_FreeFrance.dds')
write([(0xAE, 0x1C, 0x28), WHITE, (0x21, 0x46, 0x8B)], False, D + 'FlagDECAL_Netherlands.dds')
