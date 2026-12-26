"""Icons for the programs, written while building: python tools/icon.py OUT.ico [TITLE.PCX]
Without a picture: a plain one of our own, for the launcher, which may be given to others. With the title picture of your own game: the
soldier's face, and the L of the logo in the smallest sizes, for ledwars.exe, which stays on your PC. launcher/look.c makes the same at run time."""
import struct, sys
SIZES = 16, 24, 32, 48, 64, 128, 256
def pcx(path):
    d = open(path, 'rb').read(); x0, y0, x1, y1 = struct.unpack_from('<4H', d, 4); w, h, bpl = x1 - x0 + 1, y1 - y0 + 1, d[66] | d[67] << 8
    assert d[0] == 10 and d[3] == 8 and d[65] == 1 and d[-769] == 12 and (w, h) == (640, 480)
    out = bytearray(); i = 128
    while len(out) < bpl * h:
        c = d[i]; i += 1
        if c >= 0xc0: out += d[i:i + 1] * (c & 63); i += 1
        else: out.append(c)
    pal = d[-768:]; return lambda x, y: pal[3 * out[y * bpl + x]:][:3]
def part(px, x0, y0, n, s):                           # a square of n pixels in the size s
    k = max(1, -(-n // s)); rows = []
    for y in range(s):
        row = []
        for x in range(s):
            t = [0.0] * 3
            for j in range(k):
                for i in range(k):
                    u, v = (x + (i + .5) / k) * n / s - .5, (y + (j + .5) / k) * n / s - .5; a, b = int(u // 1), int(v // 1)
                    for q, r, f in ((a, b, (1 - u + a) * (1 - v + b)), (a + 1, b, (u - a) * (1 - v + b)), (a, b + 1, (1 - u + a) * (v - b)), (a + 1, b + 1, (u - a) * (v - b))):
                        c = px(x0 + min(n - 1, max(0, q)), y0 + min(n - 1, max(0, r)))
                        for m in range(3): t[m] += f * c[m]
            row.append([round(c / k / k) for c in t] + [255])
        rows.append(row)
    return rows
def plain(s):                                         # a lamp: an orange disc with a bright centre on a dark tile
    rows = []
    for y in range(s):
        row = []
        for x in range(s):
            t = [0] * 4
            for j in range(4):
                for i in range(4):
                    u, v = (x + (i + .5) / 4) / s * 2 - 1, (y + (j + .5) / 4) / s * 2 - 1; r = (u * u + v * v) ** .5; e = max(abs(u), abs(v), (abs(u) + abs(v)) * .58)
                    c = (0, 0, 0, 0) if e > .96 else (255, 226, 150, 255) if r < .22 else (255, 140, 40, 255) if r < .5 else (120, 58, 18, 255) if r < .62 else (84, 62, 34, 255) if e > .84 else (24, 20, 16, 255)
                    for m in range(3): t[m] += c[m] * c[3]
                    t[3] += c[3]
            row.append([round(c / t[3]) if t[3] else 0 for c in t[:3]] + [round(t[3] / 16)])
        rows.append(row)
    return rows
px = pcx(sys.argv[2]) if len(sys.argv) > 2 else None; head = struct.pack('<3H', 0, 1, len(SIZES)); data = b''; at = 6 + 16 * len(SIZES)
for s in SIZES:
    rows = plain(s) if not px else part(px, 212, 274, 78, s) if s < 32 else part(px, 160, 35, 90, s)
    b = struct.pack('<IiiHHIIiiII', 40, s, 2 * s, 1, 32, 0, 0, 0, 0, 0, 0) + b''.join(bytes((c[2], c[1], c[0], c[3])) for r in reversed(rows) for c in r) + bytes((s + 31) // 32 * 4 * s)
    head += struct.pack('<4B2H2I', s & 255, s & 255, 0, 0, 1, 32, len(b), at + len(data)); data += b
open(sys.argv[1], 'wb').write(head + data)
