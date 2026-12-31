"""Lays out the great maps of War of Attrition: python make_world.py GAME_FOLDER land|sea|coast SIZE OUT.h [picture.png]
The layout is our own: a random seed, four equal quarters, and rules for deserts, fields, lakes, rivers, roads, cliffs, bridges and cactuses. The game's tiles are only looked at, to choose for every
cell the tile number whose corners and edges fit its neighbours. The result holds tile numbers, packed, and no picture of the game."""
import sys, os, glob, struct, math, zlib
import numpy as np
game, KIND, W, out = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4]; H = W; OFF = (W - 248) * 41 // 100; C = W / 2
rng = np.random.default_rng({'land': 11, 'sea': 12, 'coast': 13}[KIND])
S = os.path.join(game, 'STATIC')
pal = np.frombuffer(open(os.path.join(S, 'GAMEPAL.PAL'), 'rb').read(), np.uint8).reshape(256, 3).astype(np.float32) * 4
raw = np.frombuffer(open(os.path.join(S, 'PICLIST.2'), 'rb').read(), np.uint8).reshape(-1, 32, 32)
col = open(os.path.join(S, 'COL.000'), 'rb').read()
SOIL = {447, 448, 449, 457, 458, 459, 467, 468, 469, 477, 478, 479}
GRASS, FIELD, WATER, SAND, ROAD = range(5)
used = set()
for f in glob.glob(os.path.join(game, 'LEVELS', '*.MAP')) + glob.glob(os.path.join(game, 'MULTI', '*.MAP')):
    d = open(f, 'rb').read(); w, h = struct.unpack_from('<ii', d); used.update(np.frombuffer(d, '<i4', w * h * 2, 8)[::2].tolist())

# ---- what every corner is
Y, X = np.mgrid[0:H + 1, 0:W + 1].astype(np.float32)
def noise(cell, seed):                                                          # smooth, the same in all four quarters, -1 to 1
    r = np.random.default_rng(seed); n = int(W / cell) + 3; g = r.uniform(-1, 1, (n, n)); g = (g + np.rot90(g) + np.rot90(g, 2) + np.rot90(g, 3)) / 2; u = (X - C) / cell + (n - 1) / 2; v = (Y - C) / cell + (n - 1) / 2
    i = np.floor(u).astype(int).clip(0, n - 2); j = np.floor(v).astype(int).clip(0, n - 2); a = (u - i).clip(0, 1); b = (v - j).clip(0, 1); a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b)
    return (g[j, i] * (1 - a) + g[j, i + 1] * a) * (1 - b) + (g[j + 1, i] * (1 - a) + g[j + 1, i + 1] * a) * b
def blob(cx, cy, rx, ry, seed):
    dx, dy = (X - cx) / rx, (Y - cy) / ry; a = np.arctan2(dy, dx); return np.hypot(dx, dy) < 1 + .13 * np.sin(3 * a + seed) + .07 * np.sin(5 * a + 2 * seed)
def rot(x, y, k):
    for _ in range(k): x, y = W - y, x
    return x, y
def four(x, y, rx, ry, seed): return np.logical_or.reduce([blob(*rot(x, y, k), *((rx, ry) if k % 2 == 0 else (ry, rx)), seed) for k in range(4)])
def home(x, y): return min(math.hypot(x - a, y - b) for a, b in (rot(OFF + 34, OFF + 34, k) for k in range(4)))
want = np.zeros((H + 1, W + 1), np.int8)
homes = np.minimum.reduce([np.maximum(abs(X - a), abs(Y - b)) for a, b in (rot(OFF + 30, OFF + 30, k) for k in range(4))])     # how far from the nearest base
sand = noise(46, 1) + .45 * noise(17, 2) > .34; sand &= homes + 16 * noise(19, 6) > 66; want[sand] = SAND
spots = []                                                                      # fields: those of the bases as on the smaller maps, then all over the land
def spread(n, gap, near):
    got = 0
    for _ in range(n * 60):
        x, y = rng.uniform(8, W - 8, 2); a, b = x - C, y - C
        if not (a <= 0 and b < 0 or True) or home(x, y) < near or any(math.hypot(x - p, y - q) < gap for p, q in spots): continue
        q = [rot(x, y, k) for k in range(4)]
        if min(math.hypot(q[0][0] - p[0], q[0][1] - p[1]) for p in q[1:]) < gap: continue
        spots.extend(q); got += 1; yield x, y
        if got >= n: return
water = np.zeros_like(sand); field = np.zeros_like(sand)
for q in [(38, 24, 8, 6, 1), (24, 44, 7, 6, 4), (62, 30, 7, 7, 2), (92, 60, 9, 7, 5), (60, 92, 8, 7, 3)]: field |= four(q[0] + OFF, q[1] + OFF, *q[2:]); spots.extend(rot(q[0] + OFF, q[1] + OFF, k) for k in range(4))
for x, y in spread(int((W / 100) ** 2 * 2.2), 26, 88): field |= four(x, y, rng.uniform(6, 11), rng.uniform(6, 10), rng.uniform(0, 6))
if KIND == 'land':
    for x, y in spread(int((W / 100) ** 2 * .9), 24, 70): water |= four(x, y, rng.uniform(6, 13), rng.uniform(5, 11), rng.uniform(0, 6))
    river = np.abs(noise(70, 7) + .25 * noise(21, 8)) ; river = river < .022 * 70 / 46; water |= river & (homes > 56) & (noise(30, 9) > -.22)     # gaps in the rivers are the ways across
elif KIND == 'sea':
    a = np.arctan2(Y - C, X - C); far = np.hypot(X - C, Y - C); r = math.hypot(C - OFF - 78, C - OFF - 78); side = C - 26
    edge = r + (side - r) * (1 + np.cos(4 * a)) / 2 + 4 * np.sin(8 * a + 1) + 3 * np.sin(28 * a) + 8 * noise(24, 3); water = far < edge
    isle = noise(60, 4) + .35 * noise(18, 5) > .46; isle &= far < edge - 30; isle |= blob(C, C, W / 26, W / 32, 2); water &= ~isle; field &= ~(far < edge) | isle
else:
    bay = blob(W - 34, C, W * .25, max(C - OFF - 74, W * .13), 2) | blob(W * .7, C - 6, W * .09, W * .12, 5) | ((X > W - W * .22) & (np.abs(Y - C) < W * .16 + 6 * noise(20, 3))); isle = noise(34, 6) > .5
    water = bay & ~(isle & blob(W * .82, C, W * .12, W * .1, 1))
    for x, y in spread(int((W / 100) ** 2 * .5), 26, 70): water |= four(x, y, rng.uniform(6, 12), rng.uniform(5, 10), rng.uniform(0, 6))
    river = np.abs(noise(70, 7) + .25 * noise(21, 8)) < .022 * 70 / 46; water |= river & (homes > 56) & (noise(30, 9) > -.22) & (X < W * .66)
def grow(m, n):
    m = m.copy()
    for _ in range(n): p = np.pad(m, 1); m = p[1:-1, 1:-1] | p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]
    return m
road = np.zeros_like(sand)                                                      # from every base to the middle and to its neighbours, winding
def way(x0, y0, x1, y1, seed):
    n = int(math.hypot(x1 - x0, y1 - y0) * 2); t = np.linspace(0, 1, n); s = np.sin(t * math.pi); nx, ny = -(y1 - y0), x1 - x0; w = (.05 * np.sin(t * 9 + seed) + .025 * np.sin(t * 23 + 2 * seed)) * s
    px, py = x0 + (x1 - x0) * t + nx * w, y0 + (y1 - y0) * t + ny * w; at = None
    for x, y in zip(np.round(px / 7) * 7, np.round(py / 7) * 7):                # the game's roads run level and upright, one corner wide, with bends
        if at is None: at = (x, y); continue
        while at != (x, y):
            n = (at[0] + np.sign(x - at[0]) * 7, at[1]) if at[0] != x and (at[1] == y or abs(x - at[0]) >= abs(y - at[1])) else (at[0], at[1] + np.sign(y - at[1]) * 7)
            for i in range(8):
                for k in range(4): u, v = rot(at[0] + (n[0] - at[0]) * i / 7, at[1] + (n[1] - at[1]) * i / 7, k); road[int(min(max(v, 4), H - 4)), int(min(max(u, 4), W - 4))] = True
            at = n
way(OFF + 48, OFF + 50, C - 4, C - 4, 1); way(OFF + 54, OFF + 38, W - OFF - 54, OFF + 38, 2)
if KIND == 'coast': road &= ~grow(bay, 2)
bridges = []                                                                    # where a straight road meets a river: level (x, y, 0) or upright (x, y, 1)
if KIND != 'sea':
    wet = water.copy(); water &= ~grow(road, 2)                                 # a road is a ford, or
    for up in (0, 1):
        r_, w_ = (road.T, wet.T) if up else (road, wet); v = water.T if up else water; f_ = field.T if up else field; s_ = want.T if up else want
        for y in range(16, H - 16):
            for x in np.nonzero(w_[y])[0]:
                if x < 16 or x > W - 16 or not r_[y, x - 6:x + 7].all() or w_[y, x - 5] or w_[y, x + 5] or (r_[y - 6:y - 1, x - 6:x + 7]).any() or (r_[y + 2:y + 7, x - 6:x + 7]).any(): continue
                q = (y, x, 1) if up else (x, y, 0)
                if any(math.hypot(q[0] - b[0], q[1] - b[1]) < 40 for b in bridges) or home(q[0], q[1]) < 60: continue
                bridges.append(q); v[y - 11:y + 12, x - 7:x + 8] = False; f_[y - 14:y + 15, x - 10:x + 11] = False; s_[y - 14:y + 15, x - 10:x + 11] = GRASS; v[y - 11:y + 12, x - 1:x + 2] = True
field &= ~grow(water, 4); field &= ~grow(road, 4); road &= ~grow(water, 3) | np.logical_or.reduce([(abs(X - b[0]) < 6) & (abs(Y - b[1]) < 6) for b in bridges] + [np.zeros_like(road)]) & ~water; want[field] = FIELD; want[road] = ROAD; want[water] = WATER
for a in ((X < 3) | (Y < 3) | (X > W - 3) | (Y > H - 3),): want[a & (want != WATER)] = GRASS

# ---- the tiles that fit such corners
ref = np.array([(31, 58, 20), (39, 19, 7), (47, 57, 78), (111, 64, 32), (82, 66, 43)], np.float32); cap = (22, 22, 34, 22, 25); cand = {}
for t in sorted(u for u in used if 0 <= u < len(raw)):
    p = pal[raw[t]]; k = []
    for y, x in ((0, 0), (0, 26), (26, 0), (26, 26)):
        e = np.linalg.norm(ref - p[y:y + 6, x:x + 6].reshape(-1, 3).mean(0), axis=1); i = int(e.argmin()); k.append(i if e[i] < cap[i] else -1)
    if -1 in k or (WATER not in k and col[t] != 2): continue
    if len(set(k)) == 1:
        e = np.linalg.norm(p.reshape(4, 8, 4, 8, 3).mean((1, 3)) - ref[k[0]], axis=2)
        if e.max() > (40 if k[0] == WATER else 18) or (k[0] == FIELD and t not in SOIL): continue
    cand.setdefault(tuple(k), []).append(t)
for k, v in {(0, 0, 4, 4): range(3430, 3434), (4, 4, 0, 0): range(3440, 3444), (0, 4, 0, 4): (3437, 3447, 3457, 3467, 3477, 3487), (4, 0, 4, 0): (3438, 3448, 3458, 3468, 3478, 3488)}.items(): cand[k] = [t for t in v if t in used]     # the straight roads
for k in ((4, 4, 4, 0), (4, 0, 4, 4), (0, 4, 4, 4), (4, 4, 0, 4)):              # the bends: the nearest there is
    best = []
    for t in sorted(used):
        if not 3430 <= t < 3560 or col[t] != 2: continue
        p = pal[raw[t]]; q = [p[y:y + 6, x:x + 6].reshape(-1, 3).mean(0) for y, x in ((0, 0), (0, 26), (26, 0), (26, 26))]; best.append((sum(np.linalg.norm(a - ref[i]) for a, i in zip(q, k)), t))
    cand[k] = [t for e, t in sorted(best)[:2]]
combos = {k: len(v) for k, v in cand.items()}; print('corner sets', len(combos)); print('road', {k: v for k, v in sorted(combos.items()) if ROAD in k})
code = lambda w: w[:-1, :-1] * 125 + w[:-1, 1:] * 25 + w[1:, :-1] * 5 + w[1:, 1:]
have = np.zeros(625, bool)
for a, b, c, d in cand: have[a * 125 + b * 25 + c * 5 + d] = True
want = want.astype(np.int32)
for turn in range(60):                                                          # where no tile fits, grass comes between
    bad = ~have[code(want)]; n = int(bad.sum())
    if not n: break
    m = np.zeros((H + 1, W + 1), bool)
    for dy in (0, 1):
        for dx in (0, 1): m[dy:H + dy, dx:W + dx] |= bad
    if turn < 25: m &= want != WATER; m &= rng.random(m.shape) < .7
    want[m] = GRASS
print('repaired after', turn, 'turns, left', n); 
g = np.zeros((H, W), np.int32); cd = code(want); cd = np.where(have[cd], cd, 0)
tiles = sorted({t for v in cand.values() for t in v}); index = np.full(len(raw), -1); index[tiles] = range(len(tiles))
strip = lambda q: q.mean(0).reshape(8, 4, 3).mean(1).ravel()
P = [pal[raw[t]] for t in tiles]; T, B, L, R = (np.array([strip(f(p)) for p in P], np.float32) for f in (lambda p: p[:2], lambda p: p[-2:], lambda p: p[:, :2].transpose(1, 0, 2), lambda p: p[:, -2:].transpose(1, 0, 2)))
def table(a, b): return np.stack([np.abs(b - r).mean(1) for r in a])
UP, DOWN, LEFT, RIGHT = table(T, B), table(B, T), table(L, R), table(R, L)       # how badly a tile fits the one above it, below it, left and right
rough = np.array([p.std((0, 1)).sum() for p in P]); groups = []                    # plain ground is mostly bare, a stone or a stain here and there
for k, v in cand.items():
    c = k[0] * 125 + k[1] * 25 + k[2] * 5 + k[3]; ys, xs = np.nonzero(cd == c); o = index[v]; g[ys, xs] = o[rng.integers(len(o), size=len(ys))]
    for odd in (0, 1): m = (ys + xs) % 2 == odd; groups.append((ys[m], xs[m], o, len(set(k)) == 1))
for turn in range(24):
    heat = 60 * .8 ** turn
    for ys, xs, o, pure in groups:
        for s in range(0, len(ys), 40000):
            y, x = ys[s:s + 40000], xs[s:s + 40000]
            if not len(y) or len(o) < 2: continue
            c = np.zeros((len(y), len(o)), np.float32) + (np.clip(rough[o] - np.median(rough[o]) - 1, 0, 6) * 3 if pure else 0)
            for tab, dy, dx in ((UP, -1, 0), (DOWN, 1, 0), (LEFT, 0, -1), (RIGHT, 0, 1)):
                a, b = y + dy, x + dx; ok = (a >= 0) & (a < H) & (b >= 0) & (b < W); c += tab[o][:, g[a.clip(0, H - 1), b.clip(0, W - 1)]].T * ok[:, None]
            c -= rng.gumbel(size=c.shape) * (max(heat, 46) if pure else heat) / 6; g[y, x] = o[c.argmin(1)]
g = np.array(tiles)[g]

# ---- cliffs, bridges and cactuses: pieces of several tiles on plain ground
taken = np.zeros((H, W), bool); taken[homes[:-1, :-1] < 44] = True; near_road = grow(road, 3)[:-1, :-1]
base = {GRASS: 2400, SAND: 1270, FIELD: 1100}
plain = lambda x, y, w, h, k: 3 < x and 3 < y and x + w < W - 4 and y + h < H - 4 and (want[y - 1:y + h + 2, x - 1:x + w + 2] == k).all() and not taken[y:y + h, x:x + w].any() and not near_road[y:y + h, x:x + w].any()
def good(ts): return all(t in used and col[t] & 5 for t in ts)
def cliff(x, y, k):                                                             # a wall with two ends: level pieces, some going down or up by one cell each
    b = base[k]; put = {(x, y): b + 6, (x + 1, y): b + 7, (x, y + 1): b + 16, (x + 1, y + 1): b + 17}; x += 2; downs = [c for c in range(9) if good((b + 20 + c, b + 30 + c, b + 40 + c))]; ups = [c for c in range(9) if good((b + 50 + c, b + 60 + c, b + 70 + c))]
    for _ in range(rng.integers(1, 4)):
        for _ in range(rng.integers(2, 7)): c = int(rng.integers(5)); put[x, y] = b + c; put[x, y + 1] = b + 10 + c; x += 1
        go = int(rng.integers(3))
        if go == 1 and downs:
            for _ in range(rng.integers(2, 6)):
                c = downs[int(rng.integers(len(downs)))]
                for j in range(3): put[x, y + j] = b + 20 + 10 * j + c
                x += 1; y += 1
        elif go == 2 and ups:
            for _ in range(rng.integers(2, 6)):
                c = ups[int(rng.integers(len(ups)))]; y -= 1
                for j in range(3): put[x, y + j] = b + 50 + 10 * j + c
                x += 1
    for i in (0, 1): put[x + i, y] = b + 8 + i; put[x + i, y + 1] = b + 18 + i
    return put
made = [0, 0, len(bridges)]
for x, y, up in bridges:
    a, b, t, w, h = (x - 2, y - 2, 4134, 4, 4) if not up else (x - 2, y - 3, 4170, 4, 6)
    for j in range(h):
        for i in range(w):
            if t + 10 * j + i in used: g[b + j, a + i] = t + 10 * j + i
    taken[b - 3:b + h + 3, a - 3:a + w + 3] = True
for _ in range(int(W * W / 60)):
    x, y = (int(v) for v in rng.integers(6, W - 40, 2)); k = int(want[y, x])
    if k not in base or (k == FIELD and rng.random() < .6): continue
    put = cliff(x, y, k) if rng.random() < .82 else {(x + i, y + j): base[k] + 6 + i + 10 * j for i in range(4) for j in range(2)}     # a wall or a small rock
    if all(plain(a, b, 1, 1, k) for a, b in put):
        for (a, b), t in put.items(): g[b, a] = t
        xs = [a for a, b in put]; ys = [b for a, b in put]; taken[max(min(ys) - 4, 0):max(ys) + 5, max(min(xs) - 4, 0):max(xs) + 5] = True; made[0] += 1
for _ in range(int(W * W / 90)):                                                # cactuses stand in small groups
    x, y = (int(v) for v in rng.integers(8, W - 8, 2))
    for _ in range(int(rng.integers(1, 5))):
        a, b = x + int(rng.integers(-4, 5)), y + int(rng.integers(-3, 4))
        if plain(a, b, 1, 1, SAND): g[b, a] = 1841 + int(rng.integers(3)); taken[b, a] = True; made[1] += 1
print('cliffs, cactuses, bridges', made, bridges[:6], 'share of water %.2f sand %.2f field %.3f' % ((want == WATER).mean(), (want == SAND).mean(), (want == FIELD).mean()))
trees = []                                                                      # small woods, the same number in every quarter; the game holds 256 trees
for _ in range(4000):
    if len(trees) >= 240: break
    x, y = rng.uniform(OFF * .5, C - 6, 2); n = int(rng.integers(4, 9)); q = [(rng.normal(0, 3.2), rng.normal(0, 2.4)) for _ in range(n)]
    if home(x, y) < 52: continue
    for k in range(4):
        for a, b in q:
            u, v = rot(x, y, k); u, v = int(u + a), int(v + b)
            if len(trees) < 240 and 6 < u < W - 6 and 6 < v < H - 6 and plain(u - 1, v - 2, 3, 4, GRASS) and not any(abs(u - c) < 2 and abs(v - d) < 2 for c, d in trees[-40:]): trees.append((u, v))
from tidy import tidy, open_water
g = tidy(g, game, [cand[k, k, k, k] for k in (GRASS, FIELD, SAND, ROAD) if (k, k, k, k) in cand]); g = open_water(g, cand[WATER, WATER, WATER, WATER], game)
g = g.astype('<u2'); print('trees', len(trees)); print('range', g.min(), g.max())
sea_ = shore_ = None
def shore(line): return next((p for p in line if want[p[1], p[0]] == WATER), None)
print('shores', [shore([rot(i, i, k) for i in range(OFF + 40, int(C))]) for k in range(1)], shore([(W - OFF - 60, i) for i in range(OFF + 40, int(C))]), shore([(W - OFF - 60, i) for i in range(W - OFF - 40, int(C), -1)]))
d = np.diff(g.astype(np.int32), axis=1, prepend=0); lo = (g & 255).astype(np.uint8).tobytes(); hi = (g >> 8).astype(np.uint8).tobytes(); z = zlib.compressobj(9, zlib.DEFLATED, -15); z = z.compress(lo + hi) + z.flush() if False else (lambda o: o.compress(lo + hi) + o.flush())(zlib.compressobj(9, zlib.DEFLATED, -15)); print('packed', len(z))
if out != '-':
    with open(out, 'w', newline='\n') as f:
        f.write('/* Made by tools/tutorial/make_world.py: tile numbers of the great War of Attrition map "%s", %d x %d: all lower bytes, then all upper bytes, deflated. */\n#define WORLD_%s %d\nstatic const unsigned char g_world_%s[%d] = {\n' % (KIND, W, H, KIND.upper(), W, KIND, len(z)))
        for i in range(0, len(z), 64): f.write(','.join(map(str, z[i:i + 64])) + ',\n')
        f.write('};\nstatic const short g_wood_%s[%d][2] = {%s};\n' % (KIND, len(trees), ','.join('{%d,%d}' % t for t in trees)))
        a = shore([rot(i, i, 0) for i in range(OFF + 40, int(C))]); b = shore([(W - OFF - 60, i) for i in range(OFF + 40, int(C))]); c = shore([(W - OFF - 60, i) for i in range(W - OFF - 40, int(C), -1)])
        if KIND == 'sea': f.write('static const short g_shore_sea[4][2] = {%s};     /* the harbours */\n' % ','.join('{%d,%d}' % (rot(*a, k)[0] - (k in (1, 2)), rot(*a, k)[1] - (k in (2, 3))) for k in range(4)))
        if KIND == 'coast': f.write('static const short g_shore_coast[4][2] = {{0,0},{%d,%d},{%d,%d},{0,0}};\n' % (*b, *c))
if len(sys.argv) > 5:
    from PIL import Image
    s = max(1, min(8, 6000 // W)); small = pal[raw].reshape(len(raw), 8, 4, 8, 4, 3).mean((2, 4)).clip(0, 255).astype(np.uint8); im = small[g].transpose(0, 2, 1, 3, 4).reshape(H * 8, W * 8, 3); Image.fromarray(im).resize((1400, 1400), Image.LANCZOS).save(sys.argv[5])
    for n, (x, y) in enumerate(((OFF, OFF), (int(C) - 20, int(C) - 60), (int(W * .62), int(W * .3)), (int(W * .3), int(W * .62))) if not bridges else ((OFF, OFF), (int(C) - 20, int(C) - 60), (bridges[0][0] - 24, bridges[0][1] - 24), (bridges[-1][0] - 24, bridges[-1][1] - 24))): im = pal[raw[g[y:y + 48, x:x + 48]]].clip(0, 255).astype(np.uint8).transpose(0, 2, 1, 3, 4).reshape(1536, 1536, 3); Image.fromarray(im).resize((800, 800), Image.LANCZOS).save(sys.argv[5][:-4] + '_%d.png' % n)
