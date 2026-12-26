"""Decodes the player's own L.E.D. Wars art (static\\image_*.000, piclist.*, *.pcx). Nothing it reads or writes may be committed."""
import struct
from pathlib import Path
import numpy as np

class Art:
    def __init__(self, game):
        g = Path(game); r = lambda n: (g / 'STATIC' / n).read_bytes()
        self.pal = (np.frombuffer(r('GAMEPAL.PAL'), np.uint8).reshape(256, 3).astype(int) * 255 // 63).astype(np.uint8)
        self.data = r('IMAGE_D.000'); idx = r('IMAGE_I.000'); self.game = g
        self.index = [struct.unpack_from('<4i', idx, i) for i in range(0, len(idx), 16)]
        self.tiles = np.frombuffer(r('PICLIST.2'), np.uint8).reshape(-1, 32, 32)

    def sprite(self, n):
        """Palette indices, 0 = see-through. Negative size: 6-byte row table; else rows of left skip, right skip, pixels."""
        o, s, w, h = self.index[n]; d = self.data[o:o + abs(s)]; out = np.zeros((h, w), np.uint8); p = 0
        for y in range(h):
            if s < 0:
                p, l, r = struct.unpack_from('<IBB', d, y * 6); p &= 0x7fffffff
            else:
                l, r = d[p], d[p + 1]; p += 2
            k = w - l - r; out[y, l:l + k] = np.frombuffer(d, np.uint8, k, p); p += k
        assert s < 0 or p == s
        return out

    def groups(self):
        """Units, buildings and scenery: side x side cells, each a stack of (tile, extra) drawn bottom first."""
        d = (self.game / 'STATIC' / 'GROUPS.000').read_bytes(); n, p, out = struct.unpack_from('<i', d)[0], 4, []
        for _ in range(n):
            side, = struct.unpack_from('<i', d, p); p += 4; cells = []
            for _ in range(side * side):
                k = d[p]; p += 4; cells.append([struct.unpack_from('<2i', d, p + j * 8) for j in range(k)]); p += k * 8
            out.append((side, cells))
        assert p == len(d); return out

    def group(self, g):
        side, cells = g; out = np.zeros((side * 32, side * 32), np.uint8)
        for i, c in enumerate(cells):
            y, x = divmod(i, side)
            for t, _ in c:
                v = out[y * 32:y * 32 + 32, x * 32:x * 32 + 32]; s = self.tiles[t]; v[s > 0] = s[s > 0]
        return out
