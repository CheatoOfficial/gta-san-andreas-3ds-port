"""Convert a 3DS framebuffer PPM (portrait 240xH) to a landscape PNG for inspection."""
import struct
import sys
import zlib

src, dst, mode = sys.argv[1], sys.argv[2], (sys.argv[3] if len(sys.argv) > 3 else 'cw')
d = open(src, 'rb').read()
parts = d.split(b'\n', 3)
w, h = map(int, parts[1].split())
px = parts[3]
if mode == 'raw':
    dw, dh, dp = w, h, px
elif mode == 'cw':
    # src(x,y) -> dst(h-1-y, x)
    out = bytearray(h * w * 3)
    for y in range(h):
        row = px[y * w * 3:(y + 1) * w * 3]
        dx = h - 1 - y
        for x in range(w):
            s = x * 3
            dd = (x * h + dx) * 3
            out[dd:dd + 3] = row[s:s + 3]
    dw, dh, dp = h, w, bytes(out)
else:
    # ccw: src(x,y) -> dst(y, w-1-x)
    out = bytearray(h * w * 3)
    for y in range(h):
        row = px[y * w * 3:(y + 1) * w * 3]
        for x in range(w):
            s = x * 3
            dd = ((w - 1 - x) * h + y) * 3
            out[dd:dd + 3] = row[s:s + 3]
    dw, dh, dp = h, w, bytes(out)
raw = b''.join(b'\x00' + dp[y * dw * 3:(y + 1) * dw * 3] for y in range(dh))


def chunk(t, data):
    c = struct.pack('>I', len(data)) + t + data
    return c + struct.pack('>I', zlib.crc32(t + data) & 0xffffffff)


png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', dw, dh, 8, 2, 0, 0, 0)) + \
      chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b'')
open(dst, 'wb').write(png)
print('wrote', dst, dw, dh)
