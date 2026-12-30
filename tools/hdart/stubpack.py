"""Makes a stand-in art.pack by plain bicubic enlargement, to test the renderer without the real art.
usage: stubpack.py GAMEDIR OUT.pack [--scale 5] [--tint]    --tint turns everything from the pack bluish so it is easy to see"""
import struct, sys
from pathlib import Path
import numpy as np, cv2
from art import Art

def blocks(x):                                            # (h, w, c) -> (n, 16, c), rows of 4x4 blocks top to bottom
    h, w, c = x.shape; return x.reshape(h // 4, 4, w // 4, 4, c).transpose(0, 2, 1, 3, 4).reshape(-1, 16, c)
def bc4(v):                                               # (n, 16) uint8
    hi, lo = v.max(1).astype(int), v.min(1).astype(int); d = np.maximum(hi - lo, 1); k = np.rint((hi[:, None] - v.astype(int)) * 7 / d[:, None]).astype(np.uint64)
    code = np.where(k == 0, 0, np.where(k == 7, 1, k + 1)).astype(np.uint64); bits = np.zeros(len(v), np.uint64)
    for i in range(16): bits |= code[:, i] << np.uint64(3 * i)
    return hi.astype(np.uint64) | lo.astype(np.uint64) << np.uint64(8) | bits << np.uint64(16)
def bc1(c):                                               # (n, 16, 3) uint8, four colours; ends are the extremes along the brighter-darker line
    f = c.astype(np.float32); m = f.mean(1, keepdims=True); d = f - m; ax = (d * d[..., 1:2]).sum(1); ax += 1e-3; ax /= np.linalg.norm(ax, axis=1, keepdims=True); t = (d * ax[:, None]).sum(2)
    hi = m[:, 0] + ax * t.max(1)[:, None]; lo = m[:, 0] + ax * t.min(1)[:, None]
    q = lambda v: (np.rint(np.clip(v[:, 0], 0, 255) * 31 / 255).astype(int) << 11) | (np.rint(np.clip(v[:, 1], 0, 255) * 63 / 255).astype(int) << 5) | np.rint(np.clip(v[:, 2], 0, 255) * 31 / 255).astype(int)
    a, b = q(hi), q(lo); s = a < b; a, b = np.where(s, b, a), np.where(s, a, b)
    e = lambda v: np.stack([(v >> 11) * 255 / 31, (v >> 5 & 63) * 255 / 63, (v & 31) * 255 / 31], 1)
    ea, eb = e(a), e(b); pal = np.stack([ea, eb, (2 * ea + eb) / 3, (ea + 2 * eb) / 3], 1); k = ((f[:, :, None] - pal[:, None]) ** 2).sum(3).argmin(2).astype(np.uint64); bits = np.zeros(len(c), np.uint64)
    for i in range(16): bits |= k[:, i] << np.uint64(2 * i)
    return a.astype(np.uint64) | b.astype(np.uint64) << np.uint64(16) | bits << np.uint64(32)
def pair(a, b): return np.stack([a, b], 1).tobytes()

N = 4
def picture(px, pal, tint, full=False):
    h, w = px.shape; red = (px >= 1) & (px <= 4) | (px >= 60) & (px <= 63); green = (px >= 5) & (px <= 10) | (px >= 246)
    if full: red = green = np.zeros_like(red)
    rgb = pal[px].copy(); ramp = np.zeros(256, np.uint8); ramp[1:5] = ramp[60:64] = [64, 128, 191, 255]; rgb[red] = ramp[px[red]][:, None]; hole = (px == 0) | green if not full else np.zeros_like(red)
    if hole.any() and not hole.all():                     # spread colour outward
        idx = cv2.distanceTransformWithLabels(hole.astype(np.uint8), cv2.DIST_L2, 3, labelType=cv2.DIST_LABEL_PIXEL)[1]; lut = np.zeros((idx.max() + 1, 3), np.uint8); lut[idx[~hole]] = rgb[~hole]; rgb = lut[idx]
    big = lambda x: cv2.resize(x, (w * N, h * N), interpolation=cv2.INTER_CUBIC)
    if N % 4: big = lambda x: np.pad(cv2.resize(x, (w * N, h * N), interpolation=cv2.INTER_CUBIC), ((0, -h * N % 4), (0, -w * N % 4)) + ((0, 0),) * (x.ndim - 2), 'edge')      # whole blocks of 4
    C = big(rgb); A = big((~hole * 255).astype(np.uint8))
    if tint: C = np.clip(C * np.array([.55, .8, 1.0]) + np.array([0, 20, 70]), 0, 255).astype(np.uint8)
    col = pair(bc4(blocks(A[..., None])[..., 0]), bc1(blocks(C)))
    if not red.any() and not green.any() and not hole.any(): return 1, col, b''
    if not red.any() and not green.any(): return 0, col, b''
    R, G = big((red * 255).astype(np.uint8)), big((green * 255).astype(np.uint8)); return 0, col, pair(bc4(blocks(R[..., None])[..., 0]), bc4(blocks(G[..., None])[..., 0]))

def pcx(f):
    b = f.read_bytes(); u = lambda p: struct.unpack_from('<H', b, p)[0]; w, h, line = u(8) - u(4) + 1, u(10) - u(6) + 1, u(66); out = bytearray(); i = 128
    while len(out) < line * h:
        c = b[i]; i += 1
        if c >= 192: out += b[i:i + 1] * (c - 192); i += 1
        else: out.append(c)
    return np.frombuffer(bytes(out[:line * h]), np.uint8).reshape(h, line)[:, :w], np.frombuffer(b[-768:], np.uint8).reshape(256, 3)

if __name__ == '__main__':
    a = Art(sys.argv[1]); tint = '--tint' in sys.argv; N = int(sys.argv[sys.argv.index('--scale') + 1]) if '--scale' in sys.argv else 4; g = Path(sys.argv[1]) / 'GFX'; ent = []; f = open(sys.argv[2], 'wb')
    pals = {n: pcx(g / n)[1] for n in ('LED01.PCX', 'VICTORY.PCX')}; own = {0x130: 'LED01.PCX', 0x132: 'LED01.PCX', 0x1a5: 'LED01.PCX', **{k: 'VICTORY.PCX' for k in (0x13d, 0x13e, 0x13f, 0x140, 0x141, 0x142, 0x1a6)}}
    names = [n for n in ('CREDITS.PCX', 'DEFEAT.PCX', 'LED01.PCX', 'OPTIONS.PCX', 'SPLASH.PCX', 'TITLE.PCX', 'VICTORY.PCX') if (g / n).exists()]
    todo = [(0, i) for i in range(len(a.tiles))] + [(1, i) for i in range(len(a.index)) if a.index[i][2] > 0] + [(2, i) for i in range(len(names))]; f.write(bytes(32 + 32 * len(todo)))
    def put(d): f.seek((f.tell() + 15) & ~15); p = f.tell(); f.write(d); return p
    for k, i in todo:
        px, pal = (a.tiles[i], a.pal) if k == 0 else (a.sprite(i), pals[own[i]] if i in own else a.pal) if k == 1 else pcx(g / names[i])
        fl, c, m = picture(px, pal, tint, k == 2 and names[i] != 'OPTIONS.PCX'); ent.append((k, i, px.shape[1], px.shape[0], fl, 0, put(c), put(m) if m else 0))
    s = ''.join(n + '\0' for n in names).encode(); p = put(s); f.seek(0); f.write(b'LEDHDART' + struct.pack('<6I', 1, N, len(ent), p, len(s), 0)); f.write(b''.join(struct.pack('<4H2I2Q', *e) for e in ent)); f.close(); print(len(ent), 'pictures', Path(sys.argv[2]).stat().st_size >> 20, 'MB')
