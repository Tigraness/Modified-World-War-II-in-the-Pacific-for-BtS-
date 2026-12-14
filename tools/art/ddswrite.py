"""Write DXT1 / DXT3 DDS files with a full mipmap chain (Pillow writes none). save(img, path, 'DXT1'|'DXT3')."""
import struct
import numpy as np
from PIL import Image

def _565(c): return (int(c[0]) >> 3) << 11 | (int(c[1]) >> 2) << 5 | (int(c[2]) >> 3)
def _un565(v): return np.array([(v >> 11 & 31) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31], float)

def _color_block(px, dxt1):
    rgb = px[:, :3].astype(float)
    if dxt1: rgb = rgb[px[:, 3] >= 128] if (px[:, 3] >= 128).any() else rgb
    m = rgb.mean(0); cov = np.cov((rgb - m).T) if len(rgb) > 1 else np.eye(3)
    ax = np.linalg.eigh(cov)[1][:, -1] if np.ptp(rgb) > 0 else np.array([1., 0, 0])
    t = (rgb - m) @ ax
    c0, c1 = _565(np.clip(m + ax * t.max(), 0, 255)), _565(np.clip(m + ax * t.min(), 0, 255))
    trans = dxt1 and (px[:, 3] < 128).any()
    if trans:
        if c0 > c1: c0, c1 = c1, c0
    else:
        if c0 < c1: c0, c1 = c1, c0
        if c0 == c1:
            if c1 > 0: c1 -= 1
            else: c0 += 1
    a, b = _un565(c0), _un565(c1)
    pal = [a, b, (a + b) / 2, np.zeros(3)] if trans or c0 <= c1 else [a, b, (2 * a + b) / 3, (a + 2 * b) / 3]
    pal = np.array(pal)
    idx = ((px[:, None, :3].astype(float) - pal[None]) ** 2).sum(2)
    if trans or c0 <= c1: idx[:, 3] = 1e18
    idx = idx.argmin(1)
    if trans: idx[px[:, 3] < 128] = 3
    bits = 0
    for i, v in enumerate(idx): bits |= int(v) << (2 * i)
    return struct.pack('<HHI', c0, c1, bits)

def _encode(im, fmt):
    a = np.asarray(im.convert('RGBA')); h, w = a.shape[:2]; out = bytearray()
    for by in range(0, max(h, 4), 4):
        for bx in range(0, max(w, 4), 4):
            blk = np.zeros((4, 4, 4), np.uint8)
            sub = a[by:by + 4, bx:bx + 4]; blk[:sub.shape[0], :sub.shape[1]] = sub
            px = blk.reshape(16, 4)
            if fmt == 'DXT3':
                al = 0
                for i, v in enumerate(px[:, 3]): al |= (int(v) >> 4) << (4 * i)
                out += struct.pack('<Q', al) + _color_block(np.c_[px[:, :3], np.full(16, 255)], False)
            else:
                out += _color_block(px, True)
    return bytes(out)

def save(img, path, fmt='DXT1'):
    img = img.convert('RGBA'); w, h = img.size; levels = []; lw, lh = w, h; cur = img
    while True:
        levels.append(_encode(cur, fmt))
        if lw == 1 and lh == 1: break
        lw, lh = max(1, lw // 2), max(1, lh // 2); cur = img.resize((lw, lh), Image.LANCZOS)
    bs = 8 if fmt == 'DXT1' else 16
    hdr = struct.pack('<4sIIIIIII44x', b'DDS ', 124, 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | 0x80000, h, w,
                      max(1, (w + 3) // 4) * max(1, (h + 3) // 4) * bs, 0, len(levels))
    hdr += struct.pack('<II4sIIIII', 32, 0x4, fmt.encode(), 0, 0, 0, 0, 0)
    hdr += struct.pack('<IIIII', 0x1000 | 0x400000 | 0x8, 0, 0, 0, 0)
    open(path, 'wb').write(hdr + b''.join(levels))
