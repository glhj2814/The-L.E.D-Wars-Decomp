"""Turns what the models draw into the finished pictures: units, buildings and effects keep the shapes and colours of the original, ground gets
natural grain. Everything is worked out from the pictures and a fixed pattern of noise, so the result is always the same."""
import functools
import numpy as np, torch, torch.nn.functional as F

W = np.array([.299, .587, .114], np.float32)
N, S = 4, 1.                                       # enlargement; sizes in enlarged pixels are written for 4x, S leads from there to N

def enlarge(n):
    global N, S
    N, S = n, n / 4; noise.cache_clear()

def blur(a, sx, sy=None, wrap=False):
    """Gaussian blur of H,W or H,W,C; wrap: the picture repeats at its borders."""
    t = torch.from_numpy(np.ascontiguousarray(a, np.float32)); flat = t.ndim == 2
    t = t[None, None] if flat else t.permute(2, 0, 1)[:, None]
    for s, dim in ((sx, 3), (sx if sy is None else sy, 2)):
        if s <= 0: continue
        r = min(int(3 * s) + 1, t.shape[dim] - 1); k = torch.exp(-.5 * (torch.arange(-r, r + 1) / s) ** 2); k /= k.sum()
        pad = (r, r, 0, 0) if dim == 3 else (0, 0, r, r)
        t = F.conv2d(F.pad(t, pad, 'circular' if wrap else 'replicate'), k.view(1, 1, 1, -1) if dim == 3 else k.view(1, 1, -1, 1))
    return (t[0, 0] if flat else t[:, 0].permute(1, 2, 0)).numpy()

def hd(a, s): return blur(a, s * S)                # for enlarged pictures
def lean(r, by, axis): return (r - np.roll(r, by, axis)) * S       # light from one side on grain

def step(a, b, v):
    t = np.clip((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

@functools.lru_cache(400)
def noise(h, w, seed, sx, sy=None):
    """Noise of mean 0 and spread 1 that repeats at the borders."""
    n = blur(np.random.RandomState(seed).standard_normal((h, w)).astype(np.float32), sx * S, (sx if sy is None else sy) * S, True); n -= n.mean(); n /= n.std() + 1e-9; n.setflags(write=False); return n

def recolour(rgb, L, new, chroma=1.):
    """The same colours at another brightness."""
    c = rgb / np.maximum(L, .02)[..., None]; g = c @ W; c = g[..., None] + (c - g[..., None]) * chroma
    return c * new[..., None]

def crisp(L, amount, s=1.1):
    """Sharper without halos: the result stays between the darkest and the brightest neighbour, or a little beyond."""
    t = torch.from_numpy(np.ascontiguousarray(L, np.float32))[None, None]; hi = F.max_pool2d(t, 5, 1, 2)[0, 0].numpy(); lo = -F.max_pool2d(-t, 5, 1, 2)[0, 0].numpy(); m = (hi - lo) * .12
    return np.clip(L + amount * (L - hd(L, s)), lo - m, hi + m)

def seamless(h, w, seed, layer, *s):
    """Noise for one tile: along the border the same in every tile, so that neighbours fit; inside one of six patterns."""
    d = lambda n: np.minimum(np.arange(n) + .5, n - np.arange(n) - .5)
    k = step(2, 22, np.minimum(d(h)[:, None], d(w)[None]) / S).astype(np.float32)
    return noise(h, w, 60 + layer, *s) * np.sqrt(1 - k) + noise(h, w, 100 + 8 * (seed % 6) + layer, *s) * np.sqrt(k)

def ground(y, seed, pad):
    """Earth, grass, rock and water, told apart by colour, with `pad` pixels of the neighbours around the tile, which are cut off.
    Colour specks melt into their surroundings, brush strokes give way to grains, blades and ripples."""
    rgb = np.clip(y, 0, 255) / 255; L = rgb @ W; cut = np.s_[pad:y.shape[0] - pad, pad:y.shape[1] - pad]
    soft = hd(rgb, 5); wide = hd(rgb, 8); g = np.maximum(wide @ W, .02)
    water = step(-.02, .10, (wide[..., 2] - wide[..., 0]) / g)[cut]; grass = (step(.02, .30, (wide[..., 1] - wide[..., 0]) / g)[cut]) * (1 - water)
    earth = step(.35, .75, (wide[..., 0] - wide[..., 2]) / g)[cut] * (1 - water) * (1 - grass); rock = 1 - water - grass - earth
    c = (soft / np.maximum(soft @ W, .02)[..., None])[cut]; base = hd(L, 5); mid = (hd(L, 1.5) - base)[cut]; fine = (crisp(L, .9) - hd(L, 1.5))[cut]; b = base[cut]; h, w = b.shape
    own = (rgb / np.maximum(L, .02)[..., None])[cut]; k = (.5 * rock)[..., None]; c = c * (1 - k) + np.clip(own, .4, 2) * k      # rock keeps more of its colours
    n = b + (.95 * water + .95 * grass + .85 * earth + 1.6 * rock) * mid + (.45 * water + .75 * grass + .65 * earth + 1.1 * rock) * fine
    N = lambda i, *s: seamless(h, w, seed, i, *s); f = 1.
    if water.max() > .01:
        r = N(1, 6, 1.7) * .6 + N(2, 2.6, .9) * .4; f = f + water * .17 * r; n = n + water * .20 * np.maximum(0, r - 1.2)
    if grass.max() > .01:
        r = N(3, .8, 2.4); f = f + grass * (.14 * lean(r, 1, 1) + .09 * N(4, 3.5))
    if (earth + rock).max() > .01:
        r = N(5, 1.) * .75 + N(6, 2.1) * .65; f = f + (.18 * earth + .22 * rock) * lean(r, (1, 1), (0, 1)) + (.065 * earth + .085 * rock) * N(7, 5)
    c = c * (1 + ((1 - water) * N(0, 10))[..., None] * np.array([.045, 0, -.035], np.float32))
    return np.clip(c * np.clip(n * (1 + .5 * (f - 1)), 0, 1)[..., None], 0, 1) * 255

def picture(y, strength=1.):
    """Screens, icons and buttons: only clearer, without grain and with their colours."""
    rgb = np.clip(y, 0, 255) / 255; L = rgb @ W; n = np.clip(crisp(L, 1.4 * strength) + .38 * strength * (hd(L, 1.8) - hd(L, 6)), 0, 1); return np.clip(recolour(rgb, L, n), 0, 1) * 255

# ---- units, buildings, effects: x is the small original H,W,3 in 0..255, y the enlarged picture

def bicubic(a):
    """H,W or H,W,C float -> N times larger"""
    t = torch.from_numpy(np.ascontiguousarray(a, np.float32)); t = t[None, None] if t.ndim == 2 else t.permute(2, 0, 1)[None]
    y = F.interpolate(t, scale_factor=N, mode='bicubic', align_corners=False)[0]; return (y[0] if np.ndim(a) == 2 else y.permute(1, 2, 0)).numpy()

def around(a, r):
    """The pixels up to r away, as the first axis."""
    p = np.pad(a, ((r, r), (r, r)) + ((0, 0),) * (a.ndim - 2), 'edge'); h, w = a.shape[:2]
    return np.stack([p[r + i:r + h + i, r + j:r + w + j] for i in range(-r, r + 1) for j in range(-r, r + 1)])

EARTH = np.array([(97, 89, 60), (93, 93, 93), (80, 80, 80), (105, 80, 56), (113, 105, 72), (80, 68, 44), (129, 121, 89), (68, 68, 68), (80, 64, 44), (48, 85, 52)])

def earth(x, solid):
    """0..1: bare earth, which the original draws with scattered dots of these ten colours. The models take those for cracks."""
    dot = (np.abs(np.rint(x)[..., None, :] - EARTH).max(3) <= 2).any(2) * solid; return step(.62, .85, around(dot, 2).sum(0) / np.maximum(around(solid, 2).sum(0), 1))

def calm(x, solid):
    """-> the picture with its dotted earth evened out, for the models, and where that is. solid: 1 where the picture is not see-through"""
    w = blur(earth(x, solid.astype(np.float32)), .8); x = x.astype(np.float32); e = (w > .35).astype(np.float32); n = blur(e, 1.7)
    if not e.any(): return x, None
    k = w * np.minimum(1, n * 1.6); s = blur(x * e[..., None], 1.7) / (n[..., None] + 1e-3); return x * (1 - k[..., None]) + s * k[..., None], k

def twice(x):
    """Scale2x: outlines follow the pixels, and nothing is invented."""
    p = np.pad(x, ((1, 1), (1, 1), (0, 0)), 'edge').astype(np.int32); c, u, d, l, r = p[1:-1, 1:-1], p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]
    e = lambda s, t: (np.abs(s - t).sum(2) < 40)[..., None]; o = np.zeros((x.shape[0] * 2, x.shape[1] * 2, 3), np.int32)
    for y0, x0, a, b, far_a, far_b in ((0, 0, l, u, d, r), (0, 1, u, r, l, d), (1, 0, d, l, r, u), (1, 1, r, d, u, l)):
        o[y0::2, x0::2] = np.where(e(a, b) & ~e(a, far_a) & ~e(b, far_b), (a + b) // 2, c)
    return o

def small(y):
    """The mean of the pixels that belong to one of the original."""
    return y.reshape(y.shape[0] // N, N, y.shape[1] // N, N, 3).mean((1, 3))

def outlines(x):
    """The original N times larger, with its steps drawn as slanted lines."""
    k = 2 if N == 4 else 3
    for _ in range(k): x = twice(x)
    if N == 2 ** k: return x.astype(np.float32)
    t = torch.from_numpy(x.astype(np.float32)).permute(2, 0, 1)[None]; return F.interpolate(t, size=((x.shape[0] >> k) * N, (x.shape[1] >> k) * N), mode='area')[0].permute(1, 2, 0).numpy()

def refine(y, x, bare=None, lines=.5):
    """Holds what a model drew to the original x: half of it is drawn straight from the original's outlines, then the same colours again when made small.
    No sharpening: added contrast looks fine in a still picture, but flickers from one animation frame to the next."""
    y = (1 - lines) * y + lines * hd(outlines(np.rint(np.clip(x, 0, 255))), .8)
    for _ in range(2): y = y + .6 * bicubic(x - small(y))
    if bare is not None:
        k = np.clip(bicubic(bare), 0, 1); h, w = k.shape; n = noise(h, w, 5, 1.) * .7 + noise(h, w, 6, 2.2) * .6
        y = y * (1 + k * (.055 * lean(n, (1, 1), (0, 1)) + .035 * noise(h, w, 7, 6)))[..., None]
    return np.clip(y, 0, 255)

# ---- what things are made of, told by the colours of the original

def even(x):
    """Broad speckled wood and canvas: specks are averaged with their own kind. Thin parts, edges and everything else stay as they are."""
    c = x.astype(np.float32) / 255; L = c @ W; mx = c.max(2); warm = ((c[..., 0] - c[..., 2] > .10) & ((mx - c.min(2)) / np.maximum(mx, .06) > .38) & (c[..., 0] > .24)).astype(np.float32)
    warm = np.maximum(warm, (around(warm, 1).mean(0) > .7).astype(np.float32)); wide = step(.80, .97, around(warm, 2).mean(0)); near = np.sort(around(L, 2), 0)
    w = (wide * (1 - step(.38, .54, near[-4] - near[3])) * warm * .9)[..., None]; x = x.astype(np.float32)
    return x * (1 - w) + blur(x * warm[..., None], 1.4) / (blur(warm, 1.4)[..., None] + 1e-3) * w

def directions(L, s, m=None):
    """Which way the lines run, as weights of 0, 45, 90 and 135 degrees: around every pixel, or with m one answer for all of m."""
    gx, gy = np.gradient(hd(L, 1.2), axis=1), np.gradient(hd(L, 1.2), axis=0); a, b = gx * gx - gy * gy, 2 * gx * gy
    a, b = (hd(a, s), hd(b, s)) if m is None else (np.full(L.shape, (a * m).sum(), np.float32), np.full(L.shape, (b * m).sum(), np.float32))
    t = .5 * np.arctan2(b, a) + np.pi / 2; w = np.stack([np.maximum(0, np.cos(2 * (t - q))) ** 10 for q in (0, np.pi / 4, np.pi / 2, 3 * np.pi / 4)]); return w / (w.sum(0) + 1e-6)

def fibres(way, seed, length, thick):
    """Long thin noise along `way`."""
    h, w = way.shape[1:]; n = h + w; z = noise(n, n, seed, length, thick); y, x = np.mgrid[0:h, 0:w]; u, v = ((x - y) * .7071).astype(int) % n, ((x + y) * .7071).astype(int) % n
    return (np.stack([z[:h, :w], z[u, v], z.T[:h, :w], z[v, u]]) * way).sum(0)

def kinds(x, team):
    """How much each pixel of the enlarged picture is glass, dark rubber, bare grey, warm (wood, canvas, brown paint), a lamp, or else paint. team: player colours."""
    c = blur(np.clip(x, 0, 255).astype(np.float32) / 255, .55); mx, mn = c.max(2), c.min(2); L = c @ W; sat = (mx - mn) / np.maximum(mx, .06); r, g, b = c[..., 0], c[..., 1], c[..., 2]
    glass = step(.04, .12, np.minimum(g, b) - r) * step(-.10, -.02, g - b) * step(.2, .4, sat); dark = (1 - step(.10, .20, L)) * (1 - glass); grey = (1 - step(.18, .34, sat)) * (1 - glass)
    k = {'glass': glass, 'dark': dark, 'grey': grey * (1 - dark), 'warm': step(.03, .10, r - b) * step(.30, .48, sat) * (1 - glass) * (1 - dark) * (1 - grey)}
    k['paint'] = np.clip(1 - sum(k.values()), 0, 1); k['lamp'] = step(.45, .7, r) * step(.3, .5, r - g) * step(.6, .8, sat)
    for n in k: k[n] = np.clip(bicubic(np.where(team, 1. if n == 'paint' else 0., k[n]).astype(np.float32)), 0, 1)
    return k

def dress(y, x, look, team, bare=None, amount=.45):
    """Gives y the surface of what it is made of: brushed and worn metal, pored concrete, grained wood, woven cloth, matt rubber, glass that reflects.
    For what stands still only: on moving units the grain would swim. look: 'metal' vehicle, 'soldier', or a building mostly of 'steel', 'stone' (concrete), 'wood' or 'rock'. The colours stay those of the original x."""
    c = np.clip(y, 0, 255) / 255; L = c @ W; h, w = L.shape; k = kinds(x, team); grey, warm, paint, dark, glass = (k[n] for n in ('grey', 'warm', 'paint', 'dark', 'glass'))
    fine, pores, stain = noise(h, w, 73, .75), noise(h, w, 74, 1.1), noise(h, w, 75, 6); lit = lean(pores, (1, 1), (0, 1)); form = hd(L, 2) - hd(L, 6); edge = np.maximum(0, L - hd(L, 1.6)); n = L.copy()
    if look == 'soldier':
        yy, xx = np.mgrid[0:h, 0:w]; cloth = 1 - glass; n = n * (1 + cloth * (.10 * np.sin((xx + yy) * 1.9 / S) * np.sin((xx - yy) * 1.9 / S) + .09 * lit + .02 * stain)) + cloth * .45 * form
    else:
        wood, rock, concrete = warm * (look == 'wood') * step(.5, .9, hd(warm, 5)), warm * (look == 'rock'), grey * (look == 'stone'); m = np.clip(grey + warm + paint - wood - rock - concrete, 0, 1); brush = fibres(directions(L, 16.), 71, 9, .6); v = 1 if look == 'metal' else .6
        n = n * (1 + m * (.10 * brush + .03 * fine + .05 * stain)) + v * m * (.8 * form + .9 * edge * step(.1, .3, L) + .34 * step(.03, .13, form + .5 * edge) * step(.22, .5, L))
        n += v * m * (1 - grey) * .22 * step(1.9, 2.4, brush + .6 * stain) * step(.02, .06, edge + .02)      # chipped paint
        n = n * (1 + concrete * (.13 * lit + .075 * stain + .04 * fine)) + concrete * (.45 * form + .2 * edge); n = n * (1 + rock * (.16 * lit + .09 * stain)) + rock * .5 * form
        if wood.max() > .01: way = directions(L, 0, wood); n = n * (1 + wood * (.17 * fibres(way, 76, 14, 1.) + .10 * fibres(way, 72, 5, 1.1) + .05 * stain)) + wood * .35 * form
    n = n * (1 + dark * .16 * lit) + glass * (.7 * form + .45 * step(.02, .09, form) * step(.1, .3, L)); q = 1 if bare is None else 1 - np.clip(bicubic(bare), 0, 1)
    d = amount * (n - L); d = d / (1 + np.abs(d) / .40)      # the stronger, the more a peak is held back: grain shows, nothing glares
    n = np.clip(L + q * (1 - k['lamp']) * d, 0, 1); o = recolour(c, L, n)
    if look in ('metal', 'steel'): s = (.35 * min(amount, 1.4) * grey * step(.35, .8, n))[..., None]; o = o * (1 - s) + n[..., None] * np.array([.95, .99, 1.05], np.float32) * s      # bare steel is a little blue
    o = np.clip(o, 0, 1) * 255; return np.clip(o + .45 * bicubic(x - small(o)), 0, 255)
