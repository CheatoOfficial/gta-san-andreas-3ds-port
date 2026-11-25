"""Repaint GTA SA's PS2 button sprites (MODELS/PS2BTNS.TXD) as New 3DS buttons.

usage: python ps2btns-3ds.py <original PS2BTNS.TXD> <output PS2BTNS.TXD> [font.ttf]

The help-box icons are sprites of this texture dictionary (PS2 native rasters). Face buttons: 32x32 PSMT8 swizzled
as a PSMCT32 upload, 256-colour CSM1 palette (PS2 alpha 0x80 = opaque); they are redrawn as the 3DS button the port
maps them to (hle_3ds_padmap.c: Cross = A, Circle = X, Square = B, Triangle = Y). Shoulder buttons: 32x16 PSMT4
uploaded as PSMCT16 (the upload packet carries no format; only 16-bit matches the byte count), 16-colour palette;
L1/R1/L2/R2 are relabelled L/R/ZL/ZR with their own palette. L3/R3 (SELECT+A / SELECT+X here) and the D-pad arrows
stay as they are. Everything is written back in place: same format, size and offsets, so the file keeps its length
and the ISO metadata stays valid. Works on the user's own copy of the disc file; no game data is in this repository.
"""
import struct
import sys
from collections import Counter

from PIL import Image, ImageDraw, ImageFont

MAP = {'triangle': ('Y', (60, 200, 90)), 'Square': ('B', (240, 200, 40)),
       'cross': ('A', (230, 60, 60)), 'Circle': ('X', (70, 130, 240))}
SHOULDER = {'L1': 'L', 'R1': 'R', 'L2': 'ZL', 'R2': 'ZR'}

# GS local-memory layouts (block and column tables) for a PSMT4 image written as PSMCT16; one page is enough here
BT16 = [[0, 2, 8, 10], [1, 3, 9, 11], [4, 6, 12, 14], [5, 7, 13, 15], [16, 18, 24, 26], [17, 19, 25, 27],
        [20, 22, 28, 30], [21, 23, 29, 31]]
CT16 = [[0, 2, 8, 10, 16, 18, 24, 26, 1, 3, 9, 11, 17, 19, 25, 27], [4, 6, 12, 14, 20, 22, 28, 30, 5, 7, 13, 15, 21, 23, 29, 31],
        [32, 34, 40, 42, 48, 50, 56, 58, 33, 35, 41, 43, 49, 51, 57, 59], [36, 38, 44, 46, 52, 54, 60, 62, 37, 39, 45, 47, 53, 55, 61, 63],
        [64, 66, 72, 74, 80, 82, 88, 90, 65, 67, 73, 75, 81, 83, 89, 91], [68, 70, 76, 78, 84, 86, 92, 94, 69, 71, 77, 79, 85, 87, 93, 95],
        [96, 98, 104, 106, 112, 114, 120, 122, 97, 99, 105, 107, 113, 115, 121, 123],
        [100, 102, 108, 110, 116, 118, 124, 126, 101, 103, 109, 111, 117, 119, 125, 127]]
BT4 = [[0, 2, 8, 10], [1, 3, 9, 11], [4, 6, 12, 14], [5, 7, 13, 15], [16, 18, 24, 26], [17, 19, 25, 27],
       [20, 22, 28, 30], [21, 23, 29, 31]]
_C4 = [[0, 8, 32, 40, 64, 72, 96, 104, 2, 10, 34, 42, 66, 74, 98, 106, 4, 12, 36, 44, 68, 76, 100, 108, 6, 14, 38, 46, 70, 78, 102, 110],
       [16, 24, 48, 56, 80, 88, 112, 120, 18, 26, 50, 58, 82, 90, 114, 122, 20, 28, 52, 60, 84, 92, 116, 124, 22, 30, 54, 62, 86, 94, 118, 126],
       [65, 73, 97, 105, 1, 9, 33, 41, 67, 75, 99, 107, 3, 11, 35, 43, 69, 77, 101, 109, 5, 13, 37, 45, 71, 79, 103, 111, 7, 15, 39, 47],
       [81, 89, 113, 121, 17, 25, 49, 57, 83, 91, 115, 123, 19, 27, 51, 59, 85, 93, 117, 125, 21, 29, 53, 61, 87, 95, 119, 127, 23, 31, 55, 63],
       [192, 200, 224, 232, 128, 136, 160, 168, 194, 202, 226, 234, 130, 138, 162, 170, 196, 204, 228, 236, 132, 140, 164, 172, 198, 206, 230, 238, 134, 142, 166, 174],
       [208, 216, 240, 248, 144, 152, 176, 184, 210, 218, 242, 250, 146, 154, 178, 186, 212, 220, 244, 252, 148, 156, 180, 188, 214, 222, 246, 254, 150, 158, 182, 190],
       [129, 137, 161, 169, 193, 201, 225, 233, 131, 139, 163, 171, 195, 203, 227, 235, 133, 141, 165, 173, 197, 205, 229, 237, 135, 143, 167, 175, 199, 207, 231, 239],
       [145, 153, 177, 185, 209, 217, 241, 249, 147, 155, 179, 187, 211, 219, 243, 251, 149, 157, 181, 189, 213, 221, 245, 253, 151, 159, 183, 191, 215, 223, 247, 255]]
CT4 = _C4 + [[v + 256 for v in row] for row in _C4]


def _ct16(x, y):
    return BT16[(y // 8) % 8][(x // 16) % 4] * 128 + CT16[y % 8][x % 16]


def _t4(x, y):
    return BT4[(y // 16) % 8][(x // 32) % 4] * 512 + CT4[y % 16][x % 32]


def unswizzle4(buf, w, h):
    mem = bytearray(8192)
    ww, wh = w // 2, h // 2
    for y in range(wh):
        for x in range(ww):
            a, s = _ct16(x, y) * 2, (y * ww + x) * 2
            mem[a:a + 2] = buf[s:s + 2]
    out = bytearray(w * h)
    for y in range(h):
        for x in range(w):
            n = _t4(x, y)
            out[y * w + x] = (mem[n // 2] >> 4) if n & 1 else (mem[n // 2] & 15)
    return out


def swizzle4(img, w, h):
    mem = bytearray(8192)
    for y in range(h):
        for x in range(w):
            n, v = _t4(x, y), img[y * w + x] & 15
            mem[n // 2] = ((mem[n // 2] & 0x0F) | (v << 4)) if n & 1 else ((mem[n // 2] & 0xF0) | v)
    ww, wh = w // 2, h // 2
    out = bytearray(w * h // 2)
    for y in range(wh):
        for x in range(ww):
            a, s = _ct16(x, y) * 2, (y * ww + x) * 2
            out[s:s + 2] = mem[a:a + 2]
    return out


def _swizzle_addr(x, y, w):
    block = (y & ~0xf) * w + (x & ~0xf) * 2
    swap = (((y + 2) >> 2) & 1) * 4
    posy = (((y & ~3) >> 1) + (y & 1)) & 7
    col = posy * w * 2 + ((x + swap) & 7) * 4
    return block + col + ((y >> 1) & 1) + ((x >> 2) & 2)


def swizzle8(img, w, h):
    out = bytearray(w * h)
    for y in range(h):
        for x in range(w):
            out[_swizzle_addr(x, y, w)] = img[y * w + x]
    return out


def csm(i):
    """CSM1 palette order: entries 8-15 and 16-23 of each 32 are swapped."""
    return (i & 0xE7) | ((i & 0x08) << 1) | ((i & 0x10) >> 1)


def textures(d):
    """(name, pixel offset, palette offset, width, height, depth) of each PS2 texture native."""
    off = 12 + 12 + 4                                   # TXD header + its struct (texture count)
    while off + 12 <= len(d):
        t, s, _ = struct.unpack_from('<III', d, off)
        if t != 0x15:
            break
        p, end, name = off + 12, off + 12 + s, None
        while p < end:
            ct, cs, _ = struct.unpack_from('<III', d, p)
            b = p + 12
            if ct == 2 and name is None:
                name = d[b:b + cs].rstrip(b'\0').decode()
            if ct == 1 and cs > 16:                     # raster: struct(info) + struct(GIF packets)
                _, isz, _ = struct.unpack_from('<III', d, b)
                w, h, depth, _ = struct.unpack_from('<IIII', d, b + 12)
                data = b + 12 + isz + 12
                pixels = data + 0x50                    # after the GIF tag + BITBLTBUF/TRXPOS/TRXREG/TRXDIR + image tag
                yield name, pixels, pixels + w * h * depth // 8 + 0x50, w, h, depth
            p = b + cs
        off = end


def button(letter, colour, w, h, font):
    s = 4                                               # drawn at 4x, then reduced: smooth edges in 32 px
    big = Image.new('RGBA', (w * s, h * s), (0, 0, 0, 0))
    dr = ImageDraw.Draw(big)
    c = 15.5 * s
    for radius, rgba in ((15.0, (0, 0, 0, 255)), (14.0, (9, 9, 9, 255)), (13.0, (67, 67, 67, 255)),
                         (12.0, (52, 50, 49, 255))):    # the PS2 sprite's rings and fill
        r = radius * s
        dr.ellipse((c - r, c - r, c + r, c + r), fill=rgba)
    bx = dr.textbbox((0, 0), letter, font=font)
    dr.text(((w * s - (bx[2] - bx[0])) / 2 - bx[0], (h * s - (bx[3] - bx[1])) / 2 - bx[1]), letter, font=font,
            fill=colour + (255,))
    return big.resize((w, h), Image.LANCZOS)


def shoulder(d, po, pal, w, h, label, font):
    """Relabel a 4-bit shoulder bar, keeping its silhouette and its 16-colour palette."""
    idx = unswizzle4(bytes(d[po:po + w * h // 2]), w, h)
    cols = [tuple(d[pal + 4 * i:pal + 4 * i + 4]) for i in range(16)]
    rgba = [(r, g, b, min(255, a * 2)) for r, g, b, a in cols]
    opaque = [rgba[v] for v in idx if rgba[v][3] > 200]
    bar = Counter(opaque).most_common(1)[0][0]
    text = min(set(opaque), key=lambda c: c[0] + c[1] + c[2])
    s = 4
    big = Image.new('RGBA', (w * s, h * s))
    for i, v in enumerate(idx):
        if rgba[v][3] > 200:
            big.paste(bar, ((i % w) * s, (i // w) * s, (i % w + 1) * s, (i // w + 1) * s))
        else:
            big.paste(rgba[v], ((i % w) * s, (i // w) * s, (i % w + 1) * s, (i // w + 1) * s))
    dr = ImageDraw.Draw(big)
    bx = dr.textbbox((0, 0), label, font=font)
    dr.text(((w * s - (bx[2] - bx[0])) / 2 - bx[0], (h * s - (bx[3] - bx[1])) / 2 - bx[1]), label, font=font, fill=text)
    new = big.resize((w, h), Image.LANCZOS)

    def nearest(p):
        if p[3] < 64:
            return min(range(16), key=lambda i: rgba[i][3])
        return min(range(16), key=lambda i: sum((p[c] - rgba[i][c]) ** 2 for c in range(3)) +
                   (0 if rgba[i][3] > 200 else 10 ** 6))
    d[po:po + w * h // 2] = swizzle4(bytes(nearest(new.getpixel((i % w, i // w))) for i in range(w * h)), w, h)


def main():
    src, dst = sys.argv[1], sys.argv[2]
    fontfile = sys.argv[3] if len(sys.argv) > 3 else 'C:/Windows/Fonts/arialbd.ttf'
    font, small = ImageFont.truetype(fontfile, 84), ImageFont.truetype(fontfile, 48)
    d = bytearray(open(src, 'rb').read())
    done = []
    for name, po, pal, w, h, depth in list(textures(d)):
        if name in SHOULDER and depth == 4:
            shoulder(d, po, pal, w, h, SHOULDER[name], small)
            done.append(name)
            continue
        if name not in MAP or depth != 8:
            continue
        q = button(*MAP[name], w, h, font).quantize(256, method=Image.Quantize.FASTOCTREE)
        palette = q.getpalette('RGBA')
        newpal = bytearray(1024)
        for i in range(256):
            r, g, b, a = palette[4 * i:4 * i + 4] if 4 * i + 3 < len(palette) else (0, 0, 0, 0)
            newpal[4 * csm(i):4 * csm(i) + 4] = bytes((r, g, b, (a + 1) // 2))
        d[pal:pal + 1024] = newpal
        d[po:po + w * h] = swizzle8(bytes(q.getdata()), w, h)
        done.append(name)
    open(dst, 'wb').write(d)
    print('repainted', ', '.join(done))


if __name__ == '__main__':
    main()
