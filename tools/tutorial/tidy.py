"""The last step of make_world.py and make_ground.py: plain ground and cliffs as the game itself lays them.
Only two things are learned from the maps in the player's own copy: how often a plain tile is used, and which two pieces of a cliff may touch. The cliffs are built anew from that."""
import collections, glob, os, struct
import numpy as np
SETS = (2400, 1270, 1100)                                                       # the pieces of the cliffs on grass, sand and fields; -1 below is a cell without one
def load(f): d = open(f, 'rb').read(); w, h = struct.unpack_from('<ii', d); return np.frombuffer(d, '<i4', w * h * 2, 8)[::2].reshape(h, w)
OPEN = [2614 + 10 * j + i for j in range(4) for i in range(4)]                  # the open water of the game's own maps, laid at random
def open_water(g, wet, game, seed=8):
    """g: the tiles; wet: the tiles with water in all four corners. Some of them are the water beside bridges, with a brown strip, or surf: only OPEN belongs in the open sea, and surf along the land"""
    g = np.array(g, np.int64); sea = np.isin(g, wet) | np.isin(g, OPEN); land = ~sea; coast = np.zeros_like(sea); coast[1:] |= land[:-1]; coast[:-1] |= land[1:]; coast[:, 1:] |= land[:, :-1]; coast[:, :-1] |= land[:, 1:]
    n = np.array([sum(int((m == t).sum()) for m in (load(f) for f in glob.glob(os.path.join(game, '*', '*.MAP')))) for t in OPEN], float); at = sea & ~np.isin(g, OPEN) & ((g >= 3900) | ~coast)
    g[at] = np.random.default_rng(seed).choice(OPEN, int(at.sum()), p=n / n.sum()); print('open water', int(at.sum()), 'of', int(sea.sum()), 'laid anew'); return lone_marks(g, game, OPEN, n / n.sum())
MARKS = {3988: ((-1, -1), (-1, 0), (0, -1)), 4245: ((-1, 0), (-1, 1), (0, 1)), 4251: ((-1, 0), (-1, 1), (0, -1), (0, 1), (1, -1), (1, 0)), 4028: ((-1, -1), (-1, 0), (0, -1), (0, 1), (1, 0), (1, 1))}
PLAIN = (4321, 4055)                                                            # they look like open water and let the same units pass as the MARKS
def lone_marks(g, game, wet, p, seed=9):
    """water with a brown corner (MARKS: where the neighbours that share it lie) in the middle of the sea: PLAIN, if none of those neighbours is land, shore or bridge. Then the surf that lay beside it is open water too"""
    col = np.frombuffer(open(os.path.join(game, 'STATIC', 'COL.000'), 'rb').read(), np.uint8); mark = np.isin(g, list(MARKS)); sea = (col[g] == 5) | mark; H, W = g.shape; rng = np.random.default_rng(seed); done = np.zeros_like(mark)
    inside = lambda y, x: 0 <= y < H and 0 <= x < W
    for y, x in np.argwhere(mark): done[y, x] = all(not inside(y + j, x + i) or sea[y + j, x + i] for j, i in MARKS[int(g[y, x])])
    land = ~sea | mark & ~done; surf = [(y, x) for y, x in np.argwhere((col[g] == 5) & ~np.isin(g, wet)) if any(done[max(y - 1, 0):y + 2, max(x - 1, 0):x + 2].ravel()) and not land[max(y - 1, 0):y + 2, max(x - 1, 0):x + 2].any()]
    g[done] = rng.choice(PLAIN, int(done.sum()))
    for y, x in surf: g[y, x] = rng.choice(wet, p=p)
    print('marks in the sea', int(done.sum()), 'surf', len(surf), 'left', [(int(x), int(y)) for y, x in np.argwhere(mark & ~done)]); return g
def part(g, b): return np.where((g >= b) & (g < b + 100), g - b, -1)
def tidy(g, game, plain, seed=7):
    """g: the tiles; plain: a list of sets of tiles that may stand in for each other"""
    g = np.array(g, np.int64); rng = np.random.default_rng(seed); maps = [load(f) for f in sorted(glob.glob(os.path.join(game, 'LEVELS', '*.MAP')) + glob.glob(os.path.join(game, 'MULTI', '*.MAP')))]; H, W = g.shape; say = []
    many = collections.Counter()
    for m in maps: many.update(m.ravel().tolist())
    fill = []
    for s in plain:
        s = sorted(s); n = np.array([many[t] for t in s], float)
        if n.sum() < 1: continue
        p = n / n.sum(); at = np.isin(g, s); g[at] = rng.choice(s, int(at.sum()), p=p); fill.append((set(s), s, p))
    for b in SETS:
        side = collections.Counter(); down = collections.Counter()
        for m in maps:
            q = part(m, b)
            if (q < 0).all(): continue
            side.update(zip(q[:, :-1].ravel().tolist(), q[:, 1:].ravel().tolist())); down.update(zip(q[:-1].ravel().tolist(), q[1:].ravel().tolist()))
        pieces = range(80); below = {a: [c for c in pieces if down[a, c]] for a in pieces}; cols = []     # 80 on: walls that run up and down; ours do not
        def grow(c):
            if len(c) > 1 and down[c[-1], -1]: cols.append(tuple(c))
            if len(c) < 5:
                for n in below[c[-1]]: grow(c + [n])
        for a in pieces:
            if down[-1, a]: grow([a])
        def joins(a, c, dy):                                                    # column c to the right of a, its top dy lower
            if not a or not c: q = a or c; return min(side[(t, -1) if a else (-1, t)] for t in q)
            lo, hi = min(0, dy), max(len(a), dy + len(c)); return min(side[a[i] if 0 <= i < len(a) else -1, c[i - dy] if 0 <= i - dy < len(c) else -1] for i in range(lo, hi) if 0 <= i < len(a) or 0 <= i - dy < len(c))
        start = [c for c in cols if joins((), c, 0)]; stop = {c for c in cols if joins(c, (), 0)}
        after = {a: [(c, dy) for c in cols for dy in range(-3, 4) if joins(a, c, dy)] for a in cols}
        def wall(w, h, tries=400):
            best = None
            for _ in range(tries):
                if not start: break
                c = start[int(rng.integers(len(start)))]; run = [(c, 0)]; y = 0
                while len(run) < w and after[c]:
                    c, dy = after[c][int(rng.integers(len(after[c])))]; y += dy; run.append((c, y)); top = min(t for _, t in run); low = max(t + len(k) for k, t in run)
                    if low - top > h: run.pop(); break
                while run and run[-1][0] not in stop: run.pop()
                if len(run) > 2 and (best is None or len(run) > len(best)): best = run
                if best and len(best) >= w - 1: break
            return best
        q = part(g, b); seen = np.zeros((H, W), bool); wrong = done = 0
        for y0, x0 in zip(*np.nonzero(q >= 0)):
            if seen[y0, x0]: continue
            seen[y0, x0] = True; todo = [(int(y0), int(x0))]; body = []; bad = False
            while todo:
                y, x = todo.pop(); body.append((y, x)); t = int(q[y, x])
                for v, u in ((y, x - 1), (y, x + 1), (y - 1, x), (y + 1, x)):
                    n = int(q[v, u]) if 0 <= v < H and 0 <= u < W else -1; bad |= not (side[(n, t) if u < x else (t, n)] if v == y else down[(n, t) if v < y else (t, n)])
                    if n >= 0 and not seen[v, u]: seen[v, u] = True; todo.append((v, u))
            if not bad: continue
            wrong += 1; ys = [y for y, _ in body]; xs = [x for _, x in body]; y, x = min(ys), min(xs); h, w = max(ys) + 1 - y, max(xs) + 1 - x; box = g[y:y + h, x:x + w]; near = collections.Counter(int(t) for t in g[y - 1:y + h + 1, x - 1:x + w + 1].ravel())
            f = max(fill, key=lambda f: sum(n for t, n in near.items() if t in f[0])); own = q[y:y + h, x:x + w] >= 0
            free = own | np.isin(box, f[1]); box[own] = rng.choice(f[1], int(own.sum()), p=f[2])     # what the old one stood on, and plain ground around it
            for n in range(40):
                r = wall(max(w - n // 4, 3), h, 60 if n else 400)
                if not r: continue
                top = min(t for _, t in r); tall = max(t + len(c) for c, t in r) - top; at = int(rng.integers(h - tall + 1)) if n else (h - tall) // 2; by = int(rng.integers(w - len(r) + 1)) if n else 0
                cells = [(at + t - top + k, by + i, v) for i, (c, t) in enumerate(r) for k, v in enumerate(c)]
                if all(free[a, c] for a, c, _ in cells):
                    for a, c, v in cells: g[y + a, x + c] = b + v
                    done += 1; break
        say.append('%d: %d wrong, %d built anew' % (b, wrong, done))
    print('tidy', '; '.join(say)); return g
