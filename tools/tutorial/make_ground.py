"""Lays out the ground of our own maps: python make_ground.py GAME_FOLDER src/tutorial_map.h [picture.png]
or, for War of Attrition, python make_ground.py GAME_FOLDER src/large_land.h [picture.png] --large=land
(also sea and coast; hugeland, hugesea and hugecoast are the maps of 496 x 496)
The shapes below are our own. The game's tiles are only looked at, to choose for every cell the tile number whose corners and
edges fit its neighbours. The result holds tile numbers, no picture of the game."""
import sys, os, glob, struct, math
import numpy as np
LARGE = ([a[8:] for a in sys.argv if a.startswith('--large=')] + [''])[0]; sys.argv = [a for a in sys.argv if not a.startswith('--large')]
HUGE = LARGE.startswith('huge'); W = H = 496 if HUGE else 248 if LARGE else 64                                                    # the game counts cells in 16 bits and its enemy divides the map by 8
game, out = sys.argv[1:3]
S = os.path.join(game, 'STATIC')
pal = np.frombuffer(open(os.path.join(S, 'GAMEPAL.PAL'), 'rb').read(), np.uint8).reshape(256, 3).astype(float) * 4
raw = np.frombuffer(open(os.path.join(S, 'PICLIST.2'), 'rb').read(), np.uint8).reshape(-1, 32, 32)
col = open(os.path.join(S, 'COL.000'), 'rb').read()                             # what may stand on a tile: 2 land, 1 and 4 not for land units or buildings
soil = {447, 448, 449, 457, 458, 459, 467, 468, 469, 477, 478, 479}            # LED only grows on these

def blob(cx, cy, rx, ry, seed):
    def f(x, y):
        a = math.atan2((y - cy) / ry, (x - cx) / rx)
        return math.hypot((x - cx) / rx, (y - cy) / ry) < 1 + .13 * math.sin(3 * a + seed) + .07 * math.sin(5 * a + 2 * seed)
    return f
SOIL = [blob(33, 46, 7, 5, 1), blob(18, 31, 6, 4.5, 4), blob(52, 30, 6, 6, 2), blob(12, 9, 7, 5, 5)]
LAKE = [blob(37, 24, 8, 5.5, 3), blob(31, 6, 6, 4, 1), blob(55, 53, 6, 6, 6)]
def rot(p): return [q for x, y, rx, ry, k in p for q in ((x, y, rx, ry, k), (W - y, x, ry, rx, k), (W - x, W - y, rx, ry, k), (y, W - x, ry, rx, k))]     # four equal corners
if LARGE:
    SOIL = [blob(*q) for q in rot([(38, 24, 8, 6, 1), (24, 44, 7, 6, 4), (62, 30, 7, 7, 2), (92, 60, 9, 7, 5), (60, 92, 8, 7, 3), (112, 30, 8, 6, 6), (100, 100, 8, 8, 2)])]
    LAKE = [blob(*q) for q in rot([(80, 80, 9, 6, 3), (88, 20, 7, 8, 1), (120, 62, 13, 7, 6), (50, 62, 6, 5, 2)])]
if HUGE:                                                                        # the corners as before, and four times the room between them
    SOIL = [blob(*q) for q in rot([(38, 24, 8, 6, 1), (24, 44, 7, 6, 4), (62, 30, 7, 7, 2), (92, 60, 9, 7, 5), (60, 92, 8, 7, 3), (112, 30, 8, 6, 6), (110, 110, 9, 8, 2), (150, 58, 9, 7, 1), (58, 150, 8, 8, 4), (156, 122, 9, 8, 3),
        (200, 34, 9, 7, 5), (204, 84, 8, 8, 2), (196, 150, 10, 8, 6), (150, 200, 9, 9, 1), (240, 60, 8, 8, 3), (246, 118, 10, 8, 4), (206, 206, 11, 10, 2), (240, 176, 9, 8, 5)])]
    LAKE = [blob(*q) for q in rot([(80, 80, 9, 6, 3), (88, 20, 7, 8, 1), (120, 72, 10, 7, 6), (50, 62, 6, 5, 2), (176, 92, 14, 9, 3), (92, 176, 9, 13, 5), (176, 176, 10, 9, 1), (226, 134, 9, 13, 2), (222, 28, 9, 8, 4), (28, 110, 9, 8, 6)])]
ISLE = []
if LARGE == 'hugesea':                                                          # islands on the way, land bridges along the edges
    def sea(x, y):
        a = math.atan2(y - W / 2, x - W / 2); return math.hypot(x - W / 2, y - W / 2) < 213 + 13 * math.cos(4 * a) + 3 * math.sin(8 * a + 1) + 2 * math.sin(28 * a)
    LAKE = [sea]; ISLE = [blob(*q) for q in [(W / 2, W / 2, 20, 16, 2)] + rot([(176, 236, 12, 9, 1), (196, 180, 9, 11, 4), (150, 160, 7, 6, 3), (248, 120, 11, 8, 5)])]
if LARGE == 'hugecoast':
    LAKE = [blob(*q) for q in [(462, 248, 150, 130, 2), (320, 240, 40, 52, 5), (80, 248, 16, 12, 3), (176, 150, 16, 10, 1), (176, 350, 14, 12, 4), (240, 60, 12, 9, 6), (240, 440, 12, 9, 2)]]; ISLE = [blob(420, 244, 16, 12, 3), blob(370, 200, 9, 9, 1), blob(384, 290, 9, 11, 2)]
if LARGE == 'sea':                                                              # wide at the corners' harbours, land bridges in the middle of each side
    def sea(x, y):
        a = math.atan2(y - W / 2, x - W / 2); return math.hypot(x - W / 2, y - W / 2) < 88 + 18 * math.cos(4 * a) + 2.5 * math.sin(8 * a + 1) + 1.5 * math.sin(20 * a)
    LAKE = [sea]; ISLE = [blob(*q) for q in [(W / 2, W / 2, 11, 9, 2)] + rot([(92, 120, 6, 5, 1), (104, 88, 5, 6, 4)])]
if LARGE == 'coast':                                                            # a bay that two of the four corners share
    LAKE = [blob(*q) for q in [(230, 124, 62, 56, 2), (176, 118, 20, 26, 5), (40, 124, 9, 7, 3), (92, 74, 9, 6, 1), (92, 176, 8, 7, 4)]]; ISLE = [blob(212, 122, 9, 7, 3), blob(186, 104, 5, 5, 1), blob(192, 142, 5, 6, 2)]
kind = lambda x, y: 0 if any(f(x, y) for f in ISLE) else 2 if LARGE and any(f(x, y) for f in LAKE) else 1 if any(f(x, y) for f in SOIL) else 2 if any(f(x, y) for f in LAKE) else 0
want = np.array([[kind(x, y) for x in range(W + 1)] for y in range(H + 1)])
if LARGE:                                                                       # no field right at the water: there are no tiles for it
    wet = want == 2
    for _ in range(3): wet = wet | np.roll(wet, 1, 0) | np.roll(wet, -1, 0) | np.roll(wet, 1, 1) | np.roll(wet, -1, 1)
    want[(want == 1) & wet] = 0

used = set()
for f in glob.glob(os.path.join(game, 'LEVELS', '*.MAP')) + glob.glob(os.path.join(game, 'MULTI', '*.MAP')):
    d = open(f, 'rb').read(); w, h = struct.unpack_from('<ii', d)
    used.update(np.frombuffer(d, '<i4', w * h * 2, 8)[::2].tolist())
ref = [np.array(c, float) for c in ((31, 58, 20), (36, 17, 6), (47, 57, 78))]
cand = {}
for t in sorted(u for u in used if 0 <= u < len(raw)):
    p = pal[raw[t]]; k = []
    for y, x in ((0, 0), (0, 26), (26, 0), (26, 26)):
        m = p[y:y + 6, x:x + 6].reshape(-1, 3).mean(0); e = [np.linalg.norm(m - r) for r in ref]
        k.append(int(np.argmin(e)) if min(e) < (34 if int(np.argmin(e)) == 2 else 22) else -1)
    if -1 in k or (2 not in k and col[t] & 5): continue                       # nothing that looks like grass and still blocks the way
    if len(set(k)) == 1:
        e = np.linalg.norm(p.reshape(4, 8, 4, 8, 3).mean((1, 3)) - ref[k[0]], axis=2)
        if e.max() > (40 if k[0] == 2 else 16) or (k[0] == 1 and t not in soil): continue
    cand.setdefault(tuple(k), []).append(t)
print({k: len(v) for k, v in cand.items()})
rng = np.random.default_rng(5)
def edge(t, s): p = pal[raw[t]]; q = {'t': p[:2], 'b': p[-2:], 'l': p[:, :2].transpose(1, 0, 2), 'r': p[:, -2:].transpose(1, 0, 2)}[s]; return q.mean(0).reshape(8, 4, 3).mean(1).ravel()
E = {}
def ed(t, s):
    if (t, s) not in E: E[t, s] = edge(t, s)
    return E[t, s]
missing = set(); opts = {}; EO = {}
def eds(y, x, a):
    k = (id(opts[y, x]), a)
    if k not in EO: EO[k] = np.array([ed(t, a) for t in opts[y, x]])
    return EO[k]
for y in range(H):
    for x in range(W):
        k = (want[y, x], want[y, x + 1], want[y + 1, x], want[y + 1, x + 1]); o = cand.get(tuple(int(v) for v in k))
        if not o: missing.add(tuple(map(int, k))); o = cand[(0, 0, 0, 0)]
        opts[y, x] = o
g = np.array([[opts[y, x][rng.integers(len(opts[y, x]))] for x in range(W)] for y in range(H)])
for turn in range(6 if HUGE else 9 if LARGE else 20):
    T = 60 * (.6 if HUGE else .7) ** turn
    for y, x in ((y, x) for y in range(H) for x in range(W)):
        o = opts[y, x]; c = np.zeros(len(o))
        for dy, dx, a, b in ((-1, 0, 't', 'b'), (1, 0, 'b', 't'), (0, -1, 'l', 'r'), (0, 1, 'r', 'l')):
            if 0 <= y + dy < H and 0 <= x + dx < W: c += np.abs(eds(y, x, a) - ed(g[y + dy, x + dx], b)).mean(1)
        pure = len({int(want[y, x]), int(want[y, x + 1]), int(want[y + 1, x]), int(want[y + 1, x + 1])}) == 1
        c += rng.gumbel(size=len(o)) * -(max(T, 16) if pure else T) / 6          # plain ground stays mixed, edges settle
        g[y, x] = o[int(np.argmin(c))]
from tidy import tidy, open_water
g = tidy(g, game, [cand[k, k, k, k] for k in (0, 1) if (k, k, k, k) in cand]); g = open_water(g, cand.get((2, 2, 2, 2), []), game)
if not LARGE:                                                                   # two brown corners by the upper shore of the lake that lone_marks leaves
    for y, x, was, now in ((19, 33, 4028, 4055), (20, 37, 3988, 4321)): g[y, x] = now if g[y, x] == was else g[y, x]
print('no tile for', missing)
if HUGE and LARGE != 'hugeland':                                                # where the harbours can be: the first water from the corner's side
    print('shore', [next(((x, y) for x, y in line if want[y, x] == 2), None) for line in ([(i, i) for i in range(60, 248)], [(440, i) for i in range(60, 248)], [(440, i) for i in range(436, 248, -1)])])
with open(out, 'w', newline='\n') as f:
    if LARGE: f.write('/* Made by tools/tutorial/make_ground.py: tile numbers of the War of Attrition map "%s", row by row. */\nstatic const short g_%s[%d] = {\n' % (LARGE, LARGE, W * H))
    else: f.write('/* Made by tools/tutorial/make_ground.py: tile numbers of the tutorial map, row by row. */\n#define TUT_W %d\n#define TUT_H %d\nstatic const short g_ground[%d] = {\n' % (W, H, W * H))
    for r in g: f.write(','.join(map(str, r)) + ',\n')
    f.write('};\n')
if len(sys.argv) > 3:
    from PIL import Image
    im = np.zeros((H * 8, W * 8, 3), np.uint8)
    for y in range(H):
        for x in range(W): im[y * 8:y * 8 + 8, x * 8:x * 8 + 8] = pal[raw[g[y, x]]].reshape(8, 4, 8, 4, 3).mean((1, 3))
    Image.fromarray(im).resize((1280, 1280), Image.LANCZOS).save(sys.argv[3])
