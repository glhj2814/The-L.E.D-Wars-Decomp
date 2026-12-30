"""Turns the player's own L.E.D. Wars art into art.pack (docs/hdart_format.md).

python tools/hdart/make_art.py --game GAME --models MODELS --out DIR [--scale 5] [--stub]

MODELS holds sgi.pth and riven.pth. --scale: how many times larger, 4 or 5; 5 has a line for every line of a 4K screen (2160 of 2400). --stub writes art-stub.pack with plain enlargement and needs no models.
Prints "progress NN% text" lines. The output depends only on the game files and the models.
"""
import argparse, os, subprocess, sys, time, struct
from collections import Counter, defaultdict
from pathlib import Path
import numpy as np, torch, torch.nn.functional as F
from PIL import Image
import material as M
from material import bicubic
from art import Art
from pack import Pack

N = 5                                              # enlargement, see enlarge()
def enlarge(n):
    global N
    N = n; M.enlarge(n)
TEAM = [1, 2, 3, 4, 60, 61, 62, 63]                # player colours in unit tiles
SHADOW = {5: 255, 6: 188, 7: 148, 10: 148}         # unit tiles: strength, 255 = darken by 38%
GLASS = {8: .22, 9: .30}                           # unit tiles: see-through white (wakes, glints)
BLEND_SHADOW = {1: 255, 2: 188, 3: 148, 6: 148, 7: 148, 8: 148, 9: 148, 10: 148, 246: 148, 247: 148}
BLEND_WHITE = {4: .22, 5: .30}

def fail(msg):
    print('error: ' + msg, flush=True); sys.exit(1)

def said(pct, text):
    print(f'progress {int(pct)}% {text}', flush=True)

# ---------------------------------------------------------------- picture helpers (CPU, numpy and torch)

def blur(a, sigma):
    r = int(3 * sigma) + 1
    k = torch.exp(-.5 * (torch.arange(-r, r + 1) / sigma) ** 2); k /= k.sum()
    t = F.pad(torch.from_numpy(np.ascontiguousarray(a, np.float32))[None, None], (r, r, r, r), 'replicate')
    return F.conv2d(F.conv2d(t, k.view(1, 1, 1, -1)), k.view(1, 1, -1, 1))[0, 0].numpy()

def soft(m, sigma=.75, steep=2.6):
    """Smooth enlargement of a 0/1 mask; sigma in original pixels. The border repeats, so touching tiles agree."""
    if not m.any(): return np.zeros((m.shape[0] * N, m.shape[1] * N), np.float32)
    if m.all(): return np.ones((m.shape[0] * N, m.shape[1] * N), np.float32)
    b = blur(bicubic(np.pad(m.astype(np.float32), 4, 'edge')), sigma * N)[4 * N:-4 * N, 4 * N:-4 * N]
    return ((b - .5) * steep + .5).clip(0, 1)

def spread(rgb, known, steps=12):
    """Carry edge colours outward so that the model never sees a hard border."""
    if known.all(): return rgb
    if not known.any(): return np.zeros_like(rgb)
    v = rgb.astype(np.float32) * known[..., None]; k = known.copy()
    for _ in range(steps):
        pv = np.pad(v, ((1, 1), (1, 1), (0, 0))); pk = np.pad(k.astype(np.float32), 1)
        s = sum(pv[1 + y:pv.shape[0] - 1 + y, 1 + x:pv.shape[1] - 1 + x] for y in (-1, 0, 1) for x in (-1, 0, 1))
        c = sum(pk[1 + y:pk.shape[0] - 1 + y, 1 + x:pk.shape[1] - 1 + x] for y in (-1, 0, 1) for x in (-1, 0, 1))
        new = ~k & (c > 0)
        v[new] = s[new] / c[new][:, None]; k |= new
        if k.all(): break
    v[~k] = v[k].mean(0)
    return (v + .5).astype(np.uint8)

def levels(ix, table):
    """Per-pixel value from an index -> value table, carried outward over the zero pixels."""
    t = np.zeros(256, np.float32)
    for i, v in table.items(): t[i] = v
    a = t[ix]
    return spread(np.repeat(a[..., None], 3, 2).astype(np.uint8), a > 0, 4)[..., 0].astype(np.float32)

# ---------------------------------------------------------------- the models

class Engine:
    """Collects pictures of the same size into batches. kind: 'sgi', 'riven', 'both' (their average), 'plain'; mix = share of the model."""
    def __init__(self, models, dev):
        self.models, self.dev, self.nets, self.jobs = models, dev, {}, defaultdict(list)

    def net(self, name):
        if name not in self.nets:
            from upscale import Upscaler
            self.nets[name] = Upscaler(str(self.models / f'{name}.pth'))
        return self.nets[name].net

    def add(self, rgb, kind, mix, done, fine=False):
        """done(y) receives the enlarged picture as float32 H,W,3 in 0..255. fine: the model works twice, see finer()."""
        if self.models is None or mix <= 0: kind, mix = 'plain', 0
        self.jobs[kind, rgb.shape[0], rgb.shape[1], fine].append((rgb, mix, done))

    @torch.inference_mode()
    def forward(self, name, batch, fine):         # B,H,W,3 uint8 -> B,N*H,N*W,3 float 0..255
        net = self.net(name)
        t = torch.from_numpy(np.ascontiguousarray(batch)).to(self.dev).permute(0, 3, 1, 2)
        t = (t.half() if self.dev == 'cuda' else t.float()) / 255
        y = net(t).clamp(0, 1)
        if N != 4: y = self.finer(net, y, t.shape[2] * N, t.shape[3] * N) if fine else F.interpolate(y.float(), scale_factor=N / 4, mode='bicubic', align_corners=False)
        return (y.float().clamp(0, 1) * 255).permute(0, 2, 3, 1).cpu().numpy()

    def finer(self, net, y, h, w, step=384, pad=16):
        """The models draw 4 times larger. For more they can work a second time, on their own picture; that is then made as small as needed.
        16 times the work: only where it shows (screens, letters, icons, effects, vehicles, soldiers). Ground and buildings get their surface at full size from material.py."""
        k = h / y.shape[2]; out = torch.zeros((y.shape[0], 3, h, w), device=y.device); H, W = y.shape[2:]
        x = F.pad(y, (pad,) * 4, 'replicate')
        size = max(1, step * step // (min(step, H) * min(step, W)))
        for y0 in range(0, H, step):
            for x0 in range(0, W, step):
                hh, ww = min(step, H - y0), min(step, W - x0)
                for i in range(0, len(x), size):
                    p = net(x[i:i + size, :, y0:y0 + hh + 2 * pad, x0:x0 + ww + 2 * pad]).float()[:, :, 4 * pad:-4 * pad, 4 * pad:-4 * pad]
                    out[i:i + size, :, round(y0 * k):round((y0 + hh) * k), round(x0 * k):round((x0 + ww) * k)] = F.interpolate(p, size=(round((y0 + hh) * k) - round(y0 * k), round((x0 + ww) * k) - round(x0 * k)), mode='area')
        return out

    def big(self, name, rgb, fine, step=256, pad=24):    # large pictures in overlapping parts, to keep memory low
        h, w = rgb.shape[:2]
        x = np.pad(rgb, ((pad, pad + step), (pad, pad + step), (0, 0)), 'edge')
        out = np.zeros((h * N, w * N, 3), np.float32)
        for y0 in range(0, h, step):
            for x0 in range(0, w, step):
                hh, ww = min(step, h - y0), min(step, w - x0)
                p = self.forward(name, x[y0:y0 + hh + 2 * pad, x0:x0 + ww + 2 * pad][None], fine)[0]
                out[y0 * N:(y0 + hh) * N, x0 * N:(x0 + ww) * N] = p[pad * N:(pad + hh) * N, pad * N:(pad + ww) * N]
        return out

    def run(self, tick):
        for (kind, h, w, fine), jobs in sorted(self.jobs.items()):
            size = 1 if h * w > 200000 else max(1, min(32, 140000 // (h * w)))
            for i in range(0, len(jobs), size):
                part = jobs[i:i + size]
                if kind == 'plain': ys = [None] * len(part)
                else:
                    nets = ('sgi', 'riven') if kind == 'both' else (kind,)
                    ys = sum(self.big(k, part[0][0], fine)[None] if h * w > 70000 else self.forward(k, np.stack([j[0] for j in part]), fine) for k in nets) / len(nets)
                for (rgb, mix, done), y in zip(part, ys):
                    b = bicubic(rgb).clip(0, 255) if mix < 1 else 0
                    done(b if y is None else y if mix >= 1 else mix * y + (1 - mix) * b)
                    tick(h, w, fine)
        self.jobs.clear()

def to8(a): return (np.clip(a, 0, 255) + .5).astype(np.uint8)

# ---------------------------------------------------------------- composing one picture from indices

def layers(ix, colour_ix, pal, unit, blend=False, edge=(.75, 2.6)):
    """ix: indices that give the shape; colour_ix: indices that give the colours (may include lower layers).
    Returns the model input and a function that turns the model output into rgba and mask."""
    z = ix > 0
    if blend:
        sh_t, gl_t = BLEND_SHADOW, BLEND_WHITE
    elif unit:
        sh_t, gl_t = SHADOW, GLASS
    else:
        sh_t, gl_t = {}, {}
    shadow = np.isin(ix, list(sh_t)); glass = np.isin(ix, list(gl_t))
    solid = z & ~shadow & ~glass
    team = np.isin(ix, TEAM) & solid if unit else np.zeros_like(z)
    cz = (colour_ix > 0) & ~np.isin(colour_ix, list(sh_t) + list(gl_t))
    rgb = pal[colour_ix].copy()
    if unit:                                       # team colour as neutral grey, 255 = the brightest shade
        t = np.isin(colour_ix, TEAM)
        grey = np.minimum(pal[colour_ix].max(2).astype(int) * 255 // max(int(pal[TEAM].max()), 1), 255)
        rgb[t] = np.repeat(grey[t][:, None], 3, 1)
    inp = spread(rgb, cz)

    def finish(y):
        sigma, steep = edge
        A = soft(solid, sigma, steep)
        mask = np.zeros(A.shape + (2,), np.float32)
        if team.any():
            R = soft(team, .5, 2.2) * (A > 0)
            y = y + (y.max(2, keepdims=True) - y) * R[..., None]
            mask[..., 0] = R
        if shadow.any():
            near = soft(shadow, .9, 1.6)
            union = soft(solid | shadow, sigma, steep)
            strength = bicubic(levels(ix, sh_t)).clip(0, 255) / 255
            mask[..., 1] = np.minimum(union, (near * 2.5).clip(0, 1)) * strength
        if glass.any():
            W = soft(glass, .6, 1.6) * bicubic(levels(ix, {i: v * 255 for i, v in gl_t.items()})).clip(0, 255) / 255
            Wa = (1 - A) * W
            total = A + Wa
            y = (y * A[..., None] + 255 * Wa[..., None]) / np.maximum(total, 1e-4)[..., None] * (total > 0)[..., None] + y * (total <= 0)[..., None]
            A = total
        rgba = np.dstack([to8(y), to8(A * 255)])
        return rgba, to8(mask * 255)
    return inp, finish

# ---------------------------------------------------------------- the game files

def load(game):
    need = ['STATIC/' + n for n in ('IMAGE_D.000', 'IMAGE_I.000', 'PICLIST.2', 'GROUPS.000', 'GAMEPAL.PAL', 'ANIMT.000', 'UNIT.000', 'BUILDING.000')]
    for n in need:
        if not (game / n).is_file(): fail(f'game file missing: {game / n}')
    if not list((game / 'LEVELS').glob('*.MAP')): fail(f'no maps in {game / "LEVELS"}')
    if not list((game / 'GFX').glob('*.PCX')): fail(f'no pictures in {game / "GFX"}')
    try:
        a = Art(game)
        groups = a.groups()
        d = (game / 'STATIC' / 'ANIMT.000').read_bytes(); n = struct.unpack_from('<i', d)[0]; p = 4; anims = []
        for _ in range(n):
            k = struct.unpack_from('<i', d, p)[0]; anims.append(struct.unpack_from(f'<{k}i', d, p + 4)); p += 4 + 4 * k
        assert p == len(d)
        maps = []
        for f in sorted((game / 'LEVELS').glob('*.MAP')) + sorted((game / 'MULTI').glob('*.MAP')):
            d = f.read_bytes(); w, h = struct.unpack_from('<ii', d)
            maps.append(np.frombuffer(d, '<i4', w * h * 2, 8)[::2].reshape(h, w))
        T = len(a.tiles)
        assert all(0 <= t < T for _, cells in groups for c in cells for t, _ in c)
    except SystemExit: raise
    except Exception as e:
        fail(f'the game files are not what was expected ({type(e).__name__}: {e})')
    return a, groups, anims, maps

BUILDINGS = ('steel', 'stone', 'wood', 'rock')
MADE_OF = {**dict.fromkeys((b'Barracks', b'Civilian buildin'), 'wood'), b'Quantum plant': 'rock',
           **dict.fromkeys((b'Cannon Tower', b'SSSAM', b'Cannon Turret', b'Rocket tower', b'Ledus logo', b'Research centre', b'Radar', b'Oil platform', b'Oil refinery',
                            b'Oil drill', b'Ship Yard', b'Repair centre', b'Refinery', b'Storage facility', b'Seed Factory', b'Advanced vehicul'), 'steel')}      # the other buildings: concrete

def made_of(look, x):
    """The look for one picture x: a building that is still a flat grey foundation is concrete, whatever it will become."""
    c = x.astype(np.float32) / 255; L = c @ M.W; grey = (c.max(2) - c.min(2) < .12 * np.maximum(c.max(2), .1)) & (L > .4)
    return 'stone' if look in BUILDINGS and grey.mean() > .2 and L[grey].std() < .07 else look

def looks(game):
    """Tile group -> what it is made of: 'metal' vehicles, 'soldier' people, and buildings by name (MADE_OF)."""
    kinds = {}
    def walk(name, size, extra, images, count, kind):
        d = (game / 'STATIC' / name).read_bytes(); p = 4
        for _ in range(struct.unpack_from('<i', d)[0]):
            h = lambda o: struct.unpack_from('<h', d, p + o)[0]
            for g in struct.unpack_from(f'<{count}h', d, p + images):
                if g >= 0: kinds[g] = kind(d[p:p + 16].split(b'\0')[0], h)
            p += size + extra(h)
        assert p == len(d)
    try:
        walk('UNIT.000', 0x2b2, lambda h: 2 * h(0x1f6) + 2 * h(0x1fe), 0x22, 160, lambda name, h: 'soldier' if h(0x14) == 1 else MADE_OF.get(name, 'metal'))
        walk('BUILDING.000', 0x114, lambda h: 4 * h(0x7a) + 2 * h(0x98) + 2 * h(0xbc) + 2 * h(0xc2), 0x24, 20, lambda name, h: MADE_OF.get(name, 'stone'))
    except (OSError, struct.error, AssertionError): fail('the lists of units and buildings are not what was expected')
    return kinds

def plan_tiles(a, groups, anims, maps):
    """Decides for every tile which surroundings it is upscaled in."""
    T = len(a.tiles)
    frames = defaultdict(list)                    # first tile -> its animation strips
    for s in anims:
        if s and all(0 <= t < T for t in s) and s not in frames[s[0]]: frames[s[0]].append(s)

    # ground: the most usual 3 x 3 neighbourhood of each tile on the shipped maps
    hoods = defaultdict(Counter)
    for m in maps:
        p = np.pad(m, 1, 'edge')
        for y in range(m.shape[0]):
            for x in range(m.shape[1]):
                if m[y, x] >= 0: hoods[int(m[y, x])][tuple(p[y:y + 3, x:x + 3].ravel().tolist())] += 1
    ground = {}
    for t in sorted(hoods):
        if t >= T: continue
        near = [Counter() for _ in range(9)]
        for h, c in hoods[t].items():
            for i in range(9): near[i][h[i]] += c
        best = max(hoods[t].items(), key=lambda kv: (sum(near[i][kv[0][i]] for i in range(9)), kv[0]))[0]
        ground[t] = [i if 0 <= i < T else t for i in best]
    for t in sorted(ground):                      # animated ground keeps the surroundings of its first frame
        for s in frames.get(t, []):
            for f in s:
                if f not in ground: ground[f] = [f if i == t else i for i in ground[t]]

    # groups and their animation frames
    zeros = (a.tiles == 0).sum((1, 2)); shade = np.isin(a.tiles, list(SHADOW) + list(GLASS)).sum((1, 2))
    best = {}                                     # tile -> (score, composite key, cell)
    comps = {}                                    # key -> (colour indices, shape indices, kind)
    for gi, (side, cells) in enumerate(groups):
        used = [t for c in cells for t, _ in c]
        if not used: continue
        terrain = all(zeros[t] < 5 and shade[t] == 0 for t in used)
        variants = max((len(frames.get(t, [])) for t in used), default=0)
        length = max((len(s) for t in used for s in frames.get(t, [])), default=1)
        deep = max(len(c) for c in cells)
        kind = 'terrain' if terrain else 'unit'
        first = a.group((side, cells))
        if not terrain and side == 1 and ((first > 0) & ~np.isin(first, list(SHADOW))).sum() < 330: kind = 'soldier'
        poses = [(0, -1)] + [(v, f) for v in range(max(variants, 1)) for f in range(length) if variants]
        for v, f in poses:
            def now(t):
                s = frames.get(t)
                return t if f < 0 or not s else s[min(v, len(s) - 1)][f % len(s[min(v, len(s) - 1)])]
            for L in range(deep):
                key = (gi, v, f, L)
                col = np.zeros((side * 32, side * 32), np.uint8); shp = col.copy(); give = []
                for i, c in enumerate(cells):
                    if not c: continue
                    y, x = divmod(i, side)
                    for j, (t, _) in enumerate(c[:L + 1]):
                        s = a.tiles[now(t)]; view = col[y * 32:y * 32 + 32, x * 32:x * 32 + 32]; view[s > 0] = s[s > 0]
                    top = now(c[min(L, len(c) - 1)][0])
                    shp[y * 32:y * 32 + 32, x * 32:x * 32 + 32] = a.tiles[top]
                    if L < len(c):
                        around = sum(1 for dy in (-1, 0, 1) for dx in (-1, 0, 1)
                                     if (dy or dx) and 0 <= y + dy < side and 0 <= x + dx < side and cells[(y + dy) * side + x + dx])
                        score = (around, len(c) == 1, f < 0, side)
                        if top not in ground and (top not in best or score > best[top][0]):
                            best[top] = (score, key, (y, x)); give.append(top)
                if give: comps[key] = (col, shp, kind)
    wanted = defaultdict(list)                    # composite -> [(tile, cell)]
    for t, (_, key, cell) in best.items(): wanted[key].append((t, cell))
    loose = [t for t in range(T) if t not in ground and t not in best]
    first = {f: t for t, strips in frames.items() for s in strips for f in s}      # frames of one animation get the same grain
    return ground, {k: (comps[k], wanted[k]) for k in sorted(wanted)}, loose, first

def solid_box(k):
    """y0, y1, x0, x1 of the filled block when it is a full rectangle with an empty margin (icons, buttons), else None."""
    ys, xs = np.flatnonzero((k > 0).any(1)), np.flatnonzero((k > 0).any(0))
    if not len(ys): return None
    b = k[ys[0]:ys[-1] + 1, xs[0]:xs[-1] + 1] > 0
    if min(b.shape) < 8 or min(b[0].mean(), b[-1].mean(), b[:, 0].mean(), b[:, -1].mean()) < .9: return None
    return ys[0], ys[-1] + 1, xs[0], xs[-1] + 1

def sprite_style(n, k):
    """-> (kind, model, model share, mask sigma, mask steepness, blend)"""
    h, w = k.shape
    if 60 <= n <= 72 or n in (77, 78): return 'fog', 'plain', 0, .9, 1.25, False
    if n in (26, 58): return 'shade', 'plain', 0, .9, 1.2, True
    if 73 <= n <= 76: return 'tree', 'sgi', .5, .6, 2.4, True
    if 254 <= n <= 265 or 284 <= n <= 289: return 'corpse', 'sgi', .5, .6, 2.2, True
    if 246 <= n <= 252 or n == 300: return 'ring', 'sgi', .5, .6, 1.8, True
    if (k > 0).all(): return 'icon', 'sgi', .65, .75, 2.6, False
    if 319 <= n <= 322: return 'raw', 'plain', 0, .35, 2.0, False
    if n in (0, 1, 421, 422) or 183 <= n <= 206: return 'marker', 'sgi', .5, .45, 2.4, False
    if 304 <= n <= 309 or 316 <= n <= 318 or 423 <= n <= 426: return 'text', 'sgi', .35, .4, 2.4, False
    if 27 <= n <= 38 or n == 59: return 'scorch', 'riven', .5, .6, 1.3, False
    if 79 <= n <= 109 or 130 <= n <= 182 or 266 <= n <= 283 or 290 <= n <= 302 or 323 <= n <= 351:
        return 'fire', 'sgi', .8, .65, 1.4, False
    if 242 <= n <= 245 or n in (356, 357) or 371 <= n <= 380: return 'smoke', 'sgi', .5, .65, 1.3, False
    if 115 <= max(h, w) and (w > 4 * h or h > 4 * w): return 'frame', 'sgi', 1, .45, 2.4, False
    if max(h, w) < 26: return 'small', 'sgi', .5, .55, 2.4, False
    return 'other', 'sgi', 1, .75, 2.6, False

# ----------------------------------------------------------------

SPRITE_PCX = {304: 'LED01', 305: 'LED01', 306: 'LED01', 316: 'LED01', 421: 'LED01', 317: 'VICTORY', 318: 'VICTORY', 422: 'VICTORY'}     # sprites shown on a screen with colours of its own
FONT_W = 288                                       # the letters lie in the left part of the font sheets; the rest is empty

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--game', required=True); ap.add_argument('--models'); ap.add_argument('--out', required=True)
    ap.add_argument('--stub', action='store_true', help='plain enlargement, no models')
    ap.add_argument('--scale', type=int, default=5, choices=(4, 5), help='how many times larger')
    o = ap.parse_args(); enlarge(o.scale)
    game, out = Path(o.game), Path(o.out)
    models = None
    if not o.stub:
        if not o.models: fail('--models is needed (the folder with sgi.pth and riven.pth)')
        models = Path(o.models)
        for n in ('sgi.pth', 'riven.pth'):
            if not (models / n).is_file(): fail(f'model file missing: {models / n}')
    start = time.time()
    torch.manual_seed(0); torch.set_num_threads(4)      # small pictures: more threads only slow it down
    torch.backends.cudnn.benchmark = False; torch.backends.cudnn.deterministic = True
    dev = 'cuda' if torch.cuda.is_available() else 'cpu'
    said(0, 'reading the game' + ('' if dev == 'cuda' else ' (no graphics card found, this will be slow)'))
    a, groups, anims, maps = load(game)
    ground, comps, loose, first = plan_tiles(a, groups, anims, maps); surface = looks(game)
    said(3, f'{len(ground)} ground tiles, {len(comps)} unit and scenery pictures, {len(loose)} single tiles')

    pal = a.pal
    sprites = [n for n, (off, s, w, h) in enumerate(a.index) if w > 0 and h > 0 and s != 0]
    pcx = sorted((game / 'GFX').glob('*.PCX'), key=lambda f: f.name.upper())
    pictures = []
    for f in pcx:
        try: pictures.append(Image.open(f).copy())
        except Exception as e: fail(f'cannot read {f}: {e}')
    keys = [(0, t, 32, 32) for t in range(len(a.tiles))]
    keys += [(1, n, a.index[n][2], a.index[n][3]) for n in sprites]
    is_font = lambda f, im: f.name.upper().startswith('FONT') and im.mode == 'P' and im.width > FONT_W
    keys += [(2, i, FONT_W if is_font(f, im) else im.width, im.height) for i, (f, im) in enumerate(zip(pcx, pictures))]
    out.mkdir(parents=True, exist_ok=True)
    path = out / ('art-stub.pack' if o.stub else 'art.pack')
    pack = Pack(path, keys, [f.name.upper() for f in pcx], dev, N)
    eng = Engine(models, dev)

    # ground tiles: the tile with 16 pixels of its usual neighbours on each side
    def ground_job(t, hood):
        ix = np.concatenate([np.concatenate(list(a.tiles[hood[r * 3:r * 3 + 3]]), 1) for r in range(3)], 0)[16:80, 16:80].copy()
        rgb = spread(pal[ix], ix > 0)             # ground is drawn opaque; the few holes take the colour next to them
        def done(y):
            y = to8(M.ground(y[8 * N:56 * N, 8 * N:56 * N], first.get(t, t), 8 * N))
            pack.add(0, t, np.dstack([y, np.full(y.shape[:2], 255, np.uint8)]))
        eng.add(rgb, 'riven', .7, done)
    for t, hood in sorted(ground.items()): ground_job(t, hood)

    # groups: upscale whole, then cut
    def comp_job(col, shp, kind, look, tiles):
        p = 8
        if kind == 'terrain':
            inp = spread(pal[col], col > 0); inp = np.pad(inp, ((p, p), (p, p), (0, 0)), 'edge')
            def done(y):
                for t, (cy, cx) in tiles:
                    part = to8(M.ground(y[cy * 32 * N:(cy * 32 + 32 + 2 * p) * N, cx * 32 * N:(cx * 32 + 32 + 2 * p) * N], first.get(t, t), p * N))
                    A = soft(a.tiles[t] > 0) if (a.tiles[t] == 0).any() else np.ones((32 * N, 32 * N), np.float32)
                    pack.add(0, t, np.dstack([part, to8(A * 255)]))
            eng.add(inp, 'riven', .7, done)
            return
        inp, finish = layers(np.pad(shp, p), np.pad(col, p), pal, True, edge=(.65, 2.4) if kind == 'soldier' else (.75, 2.6))
        look = made_of(look, inp); stone = look in BUILDINGS; x, bare = M.calm(M.even(inp) if look == 'wood' else inp, np.pad(shp, p) > 0) if stone else (inp.astype(np.float32), None); team = np.isin(np.pad(col, p), TEAM)
        def done(y):
            y = M.refine(y, x, bare)
            rgba, mask = finish(M.dress(y, x, look, team, bare) if stone else y)
            for t, (cy, cx) in tiles:
                sl = np.s_[(p + cy * 32) * N:(p + cy * 32 + 32) * N, (p + cx * 32) * N:(p + cx * 32 + 32) * N]
                pack.add(0, t, rgba[sl], mask[sl])
        eng.add(to8(x), 'both' if stone else 'sgi', 1, done, not stone)
    for (g, *_), ((col, shp, kind), tiles) in comps.items(): comp_job(col, shp, kind, surface.get(g, 'picture'), tiles)

    # tiles found in no map, group or animation
    def loose_job(t):
        s = a.tiles[t]
        obj = (s == 0).sum() >= 5 or np.isin(s, list(SHADOW) + list(GLASS)).any()
        if not obj:
            ground_job(t, [t] * 9)
            return
        inp, finish = layers(np.pad(s, 8), np.pad(s, 8), pal, True)
        def done(y):
            rgba, mask = finish(M.refine(y, inp.astype(np.float32)))
            pack.add(0, t, rgba[8 * N:-8 * N, 8 * N:-8 * N], mask[8 * N:-8 * N, 8 * N:-8 * N])
        eng.add(inp, 'sgi', 1, done, True)
    for t in loose: loose_job(t)

    own = {}
    for n, name in SPRITE_PCX.items():
        for f, im in zip(pcx, pictures):
            if f.stem.upper() == name and im.mode == 'P': own[n] = np.array((im.getpalette() + [0] * 768)[:768], np.uint8).reshape(-1, 3)
    fog_box = {}                                   # the cell all fog pieces of one size share: they are drawn side by side
    for n in sprites:
        k = a.sprite(n)
        if sprite_style(n, k)[0] == 'fog': fog_box.setdefault(k.shape, []).append(k > 0)
    for shape, ks in fog_box.items():
        u = np.any(ks, 0); ys, xs = np.flatnonzero(u.any(1)), np.flatnonzero(u.any(0)); fog_box[shape] = ys[0], ys[-1] + 1, xs[0], xs[-1] + 1

    def sprite_job(n):
        k = a.sprite(n)
        kind, model, mix, sigma, steep, blend = sprite_style(n, k); world = kind in ('fire', 'smoke', 'tree', 'scorch', 'corpse')
        p = 8; h, w = k.shape
        box = fog_box[k.shape] if kind == 'fog' else solid_box(k)
        y0, y1, x0, x1 = box or (0, h, 0, w)
        x = np.pad(k[y0:y1, x0:x1], p, 'edge' if box else 'constant')      # straight sides stay sharp, soft outlines stay soft
        cut = np.s_[p * N:-p * N, p * N:-p * N]
        margin = ((y0 * N, (h - y1) * N), (x0 * N, (w - x1) * N))
        def put(rgb, alpha, mask=None):
            rgb = np.pad(rgb[cut], margin + ((0, 0),), 'edge'); alpha = np.pad(alpha[cut], margin)
            pack.add(1, n, np.dstack([rgb, alpha]), *([] if mask is None else [np.pad(mask[cut], margin + ((0, 0),))]))
        if kind == 'fog':                          # black with a soft dithered edge
            eng.add(spread(pal[x], x > 0), model, mix, lambda y: put(to8(y), to8(soft(x > 0, sigma, steep) * 255)))
            return
        inp, finish = layers(x, x, own.get(n, pal), False, blend, (sigma, steep))
        def done(y):                               # what lies in the world is held to the original; signs, letters and icons are only made clearer
            rgba, mask = finish(M.refine(y, inp.astype(np.float32)) if world else M.picture(y) if kind in ('icon', 'other', 'frame') else y)
            put(rgba[..., :3], rgba[..., 3], mask)
        eng.add(inp, 'sgi' if world else model, 1 if world else mix, done, True)
    for n in sprites: sprite_job(n)

    def picture_job(i, f, im):
        rgb = np.array(im.convert('RGB'))
        if is_font(f, im):                         # red = the letter, alpha = the letter with its dark rim; the game gives the colours
            def shade(im):
                ix = np.array(im)[:, :FONT_W]; p = np.array((im.getpalette() + [0] * 768)[:768]).reshape(-1, 3)
                return ix > 0, p.max(1)[ix] * (ix > 0)
            inside, v = shade(im); top = np.bincount(v[inside].ravel()).argmax()
            if len(np.unique(v[inside])) < 4:      # hardly any shades: another font of the same shape has them
                for g, other in zip(pcx, pictures):
                    if is_font(g, other):
                        i2, v2 = shade(other)
                        if (i2 == inside).all() and len(np.unique(v2[i2])) >= 4: v = v2; top = np.bincount(v[inside].ravel()).argmax(); break
            v = (v * 255. / top).clip(0, 255).astype(np.uint8); rows = np.flatnonzero(inside.any(1))
            tiny = sum(1 for r in rows if r < 14) < 9
            def done(y):
                R = y.mean(2); A = np.maximum(soft(inside, .35, 2.0) * 255, R); R = R * (A > 0)
                pack.add(2, i, np.dstack([to8(np.repeat(R[..., None], 3, 2)), to8(A)]))
            eng.add(np.repeat(v[..., None], 3, 2), 'riven' if tiny else 'sgi', 1, done, True)
            return
        if f.stem.upper() == 'OPTIONS' and im.mode == 'P':            # the game leaves out colour 0 of this one
            ix = np.array(im); known = ix > 0
            def done(y): pack.add(2, i, np.dstack([to8(M.picture(y, .4)), to8(soft(known, .4, 2.4) * 255)]))
            eng.add(spread(rgb, known), 'sgi', 1, done, True)
            return
        def done(y):
            y = to8(M.picture(y, .4))
            pack.add(2, i, np.dstack([y, np.full(y.shape[:2], 255, np.uint8)]))
        eng.add(rgb, 'sgi', 1, done, True)
    for i, (f, im) in enumerate(zip(pcx, pictures)): picture_job(i, f, im)

    total = sum(len(j) for j in eng.jobs.values()); count = [0, -1, 0]; cost = lambda h, w, fine: (h * w + 3000) * (9 if fine and N != 4 else 1)
    whole = sum(cost(*k[1:]) * len(j) for k, j in eng.jobs.items())
    def tick(h, w, fine):
        count[0] += 1; count[2] += cost(h, w, fine)
        pct = 5 + 94 * count[2] // whole
        if pct != count[1]:
            count[1] = pct; said(pct, 'enlarging pictures' if count[0] < total else 'writing the file')
    said(5, f'enlarging {total} pictures')
    eng.run(tick)
    pack.close()
    q = pack.psnr()
    print('compression PSNR dB: ' + ', '.join(f'{n} {q[k]:.1f}' for k, n in ((0, 'tiles'), (1, 'sprites'), (2, 'pictures'), ('mask', 'masks')) if q[k]))
    if dev == 'cuda': print(f'peak graphics memory {torch.cuda.max_memory_reserved() / 2**30:.2f} GB')
    said(100, f'done: {path} {path.stat().st_size / 1e6:.0f} MB in {time.time() - start:.0f} s')

if __name__ == '__main__':
    try: main()
    except MemoryError: fail('not enough memory')
    except torch.cuda.OutOfMemoryError: fail('the graphics card ran out of memory')
    except RuntimeError as e:                     # a driver hiccup cannot be repaired inside one process: start over once
        if 'CUDA' not in str(e): raise
        if os.environ.get('LEDWARS_ART_AGAIN'): fail('the graphics card failed twice: ' + str(e).splitlines()[0])
        said(0, 'the graphics card failed, starting again')
        sys.exit(subprocess.call([sys.executable] + sys.argv, env=dict(os.environ, LEDWARS_ART_AGAIN='1')))
    except OSError as e: fail(str(e))
