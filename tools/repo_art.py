"""Draws the pictures of the GitHub page in the mood of the game's menus: python tools/repo_art.py
Rusted metal, black insets, blue gauge lights and letters made of glowing lamps. Everything is drawn here from numbers: no file of the game is read,
the letters are our own 5 x 7 lamp matrix and the banner is a scene of our own, not the game's logo. Letters are shapes, because GitHub loads no fonts.
Writes docs/assets/*.svg. social.svg is the source of the social preview (1280 x 640), which is made into a PNG by hand; see docs/architecture_map.md."""
import os, random
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'docs', 'assets')
FONT = {c: r.split() for c, r in {
    'A': '01110 10001 10001 11111 10001 10001 10001', 'B': '11110 10001 10001 11110 10001 10001 11110', 'C': '01111 10000 10000 10000 10000 10000 01111',
    'D': '11110 10001 10001 10001 10001 10001 11110', 'E': '11111 10000 10000 11110 10000 10000 11111', 'F': '11111 10000 10000 11110 10000 10000 10000',
    'G': '01111 10000 10000 10011 10001 10001 01111', 'H': '10001 10001 10001 11111 10001 10001 10001', 'I': '11111 00100 00100 00100 00100 00100 11111',
    'J': '00111 00010 00010 00010 00010 10010 01100', 'K': '10001 10010 10100 11000 10100 10010 10001', 'L': '10000 10000 10000 10000 10000 10000 11111',
    'M': '10001 11011 10101 10101 10001 10001 10001', 'N': '10001 11001 10101 10101 10011 10001 10001', 'O': '01110 10001 10001 10001 10001 10001 01110',
    'P': '11110 10001 10001 11110 10000 10000 10000', 'Q': '01110 10001 10001 10001 10101 10010 01101', 'R': '11110 10001 10001 11110 10100 10010 10001',
    'S': '01111 10000 10000 01110 00001 00001 11110', 'T': '11111 00100 00100 00100 00100 00100 00100', 'U': '10001 10001 10001 10001 10001 10001 01110',
    'V': '10001 10001 10001 10001 10001 01010 00100', 'W': '10001 10001 10001 10101 10101 11011 10001', 'X': '10001 10001 01010 00100 01010 10001 10001',
    'Y': '10001 10001 01010 00100 00100 00100 00100', 'Z': '11111 00001 00010 00100 01000 10000 11111',
    '0': '01110 10001 10011 10101 11001 10001 01110', '1': '00100 01100 00100 00100 00100 00100 01110', '2': '01110 10001 00001 00110 01000 10000 11111',
    '3': '11110 00001 00001 01110 00001 00001 11110', '4': '00010 00110 01010 10010 11111 00010 00010', '5': '11111 10000 11110 00001 00001 10001 01110',
    '6': '01110 10000 10000 11110 10001 10001 01110', '7': '11111 00001 00010 00100 01000 01000 01000', '8': '01110 10001 10001 01110 10001 10001 01110',
    '9': '01110 10001 10001 01111 00001 00001 01110', '&': '01100 10010 10100 01000 10101 10010 01101', '/': '00001 00001 00010 00100 01000 10000 10000',
    '-': '00000 00000 00000 11111 00000 00000 00000', '.': '0 0 0 0 0 0 1', ':': '0 0 1 0 0 1 0', ' ': '000 000 000 000 000 000 000'}.items()}
def width(s, u): return (sum(len(FONT[c][0]) + 1 for c in s) - 1) * u
def n(v): return ('%.2f' % v).rstrip('0').rstrip('.')
def letters(s, x, y, u, lamps=False):                  # the path of a word: whole strokes, or single lamps with a gap between them
    d = ''
    for c in s:
        for j, row in enumerate(FONT[c]):
            i = 0
            while i < len(row):
                k = i
                while k < len(row) and row[k] == '1' and (k == i or not lamps): k += 1
                if k > i: w = (k - i) * u * (.84 if lamps else 1); h = u * (.84 if lamps else 1); d += 'M%s %sh%sv%sh-%sz' % (n(x + i * u), n(y + j * u), n(w), n(h), n(w))
                i = max(k, i + 1)
        x += (len(FONT[c][0]) + 1) * u
    return d
def grid(s, x, y, u):                                  # the lamps that are off
    d = ''
    for c in s:
        if c not in ' .': d += ''.join('M%s %sh%sv%sh-%sz' % (n(x + i * u), n(y + j * u), n(u * .84), n(u * .84), n(u * .84)) for j in range(7) for i in range(5) if FONT[c][j][i] == '0')
        x += (len(FONT[c][0]) + 1) * u
    return d
def word(s, cx, y, u, fill, lamps=False, more=''): return '<path d="%s" fill="%s"%s/>' % (letters(s, cx - width(s, u) / 2, y, u, lamps), fill, more)
def ramp(i, stops, box): return '<linearGradient id="%s" gradientUnits="userSpaceOnUse" %s>%s</linearGradient>' % (i, box, ''.join('<stop offset="%s" stop-color="%s"/>' % s for s in stops))
def upright(a, b): return 'x1="0" y1="%s" x2="0" y2="%s"' % (n(a), n(b))
FIRE = (0, '#e02606'), (.45, '#ff6a10'), (1, '#ffd84a')
METAL = (0, '#a3967a'), (.12, '#6f644a'), (.5, '#4c4331'), (.88, '#5f553f'), (1, '#241d13')
BLUE = (0, '#0a5cb0'), (.5, '#1fb4ff'), (1, '#e4f8ff')
RUST = '''<filter id="r" x="0" y="0" width="1" height="1" color-interpolation-filters="sRGB"><feTurbulence type="fractalNoise" baseFrequency=".07 .13" numOctaves="4" seed="%d"/>
<feColorMatrix values="1.5 0 0 0 .1 1.4 0 0 0 .1 1.1 0 0 0 .1 0 0 0 0 1"/><feBlend in="SourceGraphic" mode="multiply"/><feComposite in2="SourceAlpha" operator="in"/></filter>'''
GLOW = '<filter id="g" x="-.2" y="-.6" width="1.4" height="2.2"><feGaussianBlur stdDeviation="%s"/></filter>'
def svg(name, w, h, alt, defs, body):
    alt = alt.replace('&', '&amp;')
    t = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" width="%d" height="%d" role="img" aria-label="%s"><title>%s</title>\n<defs>%s</defs>\n%s\n</svg>\n' % (w, h, w, h, alt, alt, defs, body)
    open(os.path.join(OUT, name + '.svg'), 'w', encoding='utf8', newline='\n').write(t); return len(t)
def plate(x, y, w, h, c, extra=''):                    # a metal plate with cut corners
    p = 'M%s %sH%sL%s %sV%sL%s %sH%sL%s %sV%sz' % tuple(map(n, (x + c, y, x + w - c, x + w, y + c, y + h - c, x + w - c, y + h, x + c, x, y + h - c, y + c)))
    return '<path d="%s" fill="url(#m)" stroke="#120c07" stroke-width="1.5" filter="url(#r)"/><path d="M%s %sH%s" stroke="#e3d8bd" stroke-opacity=".5" fill="none"/>%s' % (p, n(x + c), n(y + 1.5), n(x + w - c), extra)
def rivets(*at): return ''.join('<circle cx="%s" cy="%s" r="3" fill="#1c150c" stroke="#a3967a"/>' % (n(x), n(y)) for x, y in at)
def inset(x, y, w, h): return '<path d="M%s %sh%sv%sh-%sz" fill="#0a0302" stroke="#1a120a" stroke-width="2"/>' % tuple(map(n, (x, y, w, h, w)))
def gauge(x, y, w, h, part, step=12):
    k = int(w // step); bar = lambda a, b: ''.join('M%s %sh%sv%sh-%sz' % (n(x + i * step), n(y), n(step * .6), n(h), n(step * .6)) for i in range(a, b)); lit = round(k * part)
    return '<path d="%s" fill="url(#b)"/><path d="%s" fill="#10253a"/>' % (bar(0, lit), bar(lit, k))

def panel(i, title, part):
    u = 4; w = width(title, u) + 56
    svg('panel_%02d' % i, 1000, 64, title, ramp('m', METAL, upright(2, 62)) + ramp('f', FIRE, upright(18, 46)) + ramp('b', BLUE, upright(22, 42)) + RUST % (i + 3) + GLOW % 3,
        plate(2, 2, 996, 60, 12) + rivets((13, 32), (987, 32)) + inset(26, 11, w, 42) + inset(w + 40, 15, 934 - w, 34) +
        word(title, 26 + w / 2, 18, u, '#ff5a10', more=' filter="url(#g)" opacity=".7"') + word(title, 26 + w / 2, 18, u, 'url(#f)') + gauge(w + 50, 22, 914 - w, 20, part))
def badge(name, left, right, colour, u=1.5):           # label on metal, value in lamps' light
    a, b = width(left, u) + 18, width(right, u) + 18 if right else 0; w = round(a + b + 6); h = 26
    return svg('badge_' + name, w, h, (left + ': ' + right) if right else left, ramp('m', METAL, upright(0, h)) + RUST % 5,
        plate(.75, .75, w - 1.5, h - 1.5, 5) + inset(3 if not right else a + 1, 4, w - 6 if not right else b + 1, h - 8) +
        word(left, 3 + a / 2, 7.75, u, '#ffb030' if not right else '#fff4d8') + (word(right, a + 1 + (b + 1) / 2, 7.75, u, colour) if right else ''))

CODE = 'ABCDEFGHJKLMNPRSTUVWXYZ0123456789'
def scene(w, h, floor, seed):                          # a wall of code, searchlights and an industrial skyline
    rnd = random.Random(seed); o = ['<path d="M0 0h%dv%dh-%dz" fill="url(#sky)"/>' % (w, h, w)]; rows = {}
    for y in range(8, floor, 17):
        for x in range(6, w, 13):
            near = max(0, 1 - (((x - w / 2) / (w * .55)) ** 2 + ((y - floor * .95) / (floor * .95)) ** 2)); v = near * 1.1 + rnd.random() * .5 - .25
            if rnd.random() < .16 or v < .1: continue
            rows.setdefault(min(3, int(v * 4)), []).append('<use href="#_%s" x="%d" y="%d"/>' % (rnd.choice(CODE), x, y))
    for k, c in enumerate(('#3d0a03', '#6b1204', '#9c1f05', '#c23a08')): o.append('<g fill="%s" opacity=".75">%s</g>' % (c, ''.join(rows.get(k, []))))
    for x, dx in ((.1, .2), (.9, -.2), (.24, -.1), (.76, .1)): o.append('<path d="M%s %dL%s 0h%sz" fill="url(#beam)"/>' % (n(x * w), floor, n((x + dx) * w - w * .035), n(w * .07)))
    for depth, colour, top in ((0, '#2a0b04', .42), (1, '#120503', .3)):
        d = 'M0 %d' % h; x = 0
        while x < w:
            s = rnd.choice((24, 36, 48, 64)); t = floor - rnd.random() * floor * top * (.35 + abs(x / w - .5) * 1.5) - 8; kind = rnd.randrange(4)
            if kind == 0: d += 'V%sH%sV%sH%s' % (n(t), n(x + s * .3), n(t + 22), n(x + s))                                       # a chimney beside its hall
            elif kind == 1: d += 'V%sL%s %sV%sL%s %sV%s' % (n(t + 14), n(x + s / 2), n(t), n(t + 14), n(x + s), n(t), n(t + 14)) # a saw-tooth roof
            elif kind == 2: d += 'V%sL%s %sH%sL%s %s' % (n(t + 26), n(x + s * .2), n(t), n(x + s * .8), n(x + s), n(t + 26))     # a cooling tower
            else: d += 'V%sH%s' % (n(t + 10), n(x + s))
            x += s
        o.append('<path d="%sV%dz" fill="%s"/>' % (d, h, colour))
    lamps = ''.join('M%d %dh4v3h-4z' % (rnd.randrange(8, w - 8), rnd.randrange(floor - 12, floor + 14)) for _ in range(60)); o.append('<path d="%s" fill="#ff9c2a" opacity=".85"/>' % lamps)
    return ''.join(o)
def poster(name, w, h, u, y, lines, foot, seed):
    title = 'THE L.E.D. WARS'; tw = width(title, u); x = (w - tw) / 2; floor = h - foot - 34; pad = u * 2.2; b = h - foot
    defs = ('<radialGradient id="sky" cx=".5" cy=".85" r=".8"><stop offset="0" stop-color="#6a1b03"/><stop offset=".45" stop-color="#260802"/><stop offset="1" stop-color="#080201"/></radialGradient>'
        '<linearGradient id="beam" x1="0" y1="1" x2="0" y2="0"><stop offset="0" stop-color="#ffb347" stop-opacity=".55"/><stop offset="1" stop-color="#ff5a10" stop-opacity="0"/></linearGradient>'
        + ramp('m', METAL, upright(y - pad * 1.6, y + 7 * u + pad * 1.6)) + ramp('m2', METAL, upright(b, h)) + ramp('f', FIRE, upright(y, y + 7 * u)) + ramp('b', BLUE, upright(b + foot * .32, b + foot * .68)) + RUST % 11 + GLOW % n(u * .8)
        + ''.join('<path id="_%s" d="%s"/>' % (c, letters(c, 0, 0, 1.4)) for c in CODE) + '<clipPath id="c"><rect width="%d" height="%d" rx="%d"/></clipPath>' % (w, h, 0 if name == 'social' else 10))
    px, py, pw, ph = x - pad * 2.2, y - pad * 1.6, tw + pad * 4.4, 7 * u + pad * 3.2; e = pad * .75
    body = '<g clip-path="url(#c)">' + scene(w, h, floor, seed) + plate(px, py, pw, ph, 16) + inset(px + e * 1.5, py + e, pw - e * 3, ph - 2 * e)
    body += rivets(*[(px + q, py + ph * r) for q in (e * .75, pw - e * .75) for r in (.25, .75)]) + '<path d="%s" fill="#2b0b04"/>' % grid(title, x, y, u)
    body += word(title, w / 2, y, u, '#ff4a08', True, ' filter="url(#g)"') + word(title, w / 2, y, u, 'url(#f)', True); at = py + ph + u * 2.2
    for s, k, c in lines: body += '<path d="M%s %sh%sv%sh-%sz" fill="#0a0302" opacity=".82"/>' % tuple(map(n, (w / 2 - width(s, k) / 2 - 4 * k, at - 2.5 * k, width(s, k) + 8 * k, 12 * k, width(s, k) + 8 * k))) + word(s, w / 2, at, k, c); at += 15 * k
    body += plate(-20, b, w + 40, foot + 20, 0).replace('url(#m)', 'url(#m2)'); k = 2 if w < 1250 else 2.4; s = 'BRING YOUR OWN COPY - NO GAME FILES'; sw = width(s, k)
    body += inset(w - sw - 60, b + foot * .2, sw + 36, foot * .6) + word(s, w - sw / 2 - 42, b + (foot - 7 * k) / 2, k, '#9be84f') + inset(24, b + foot * .2, w - sw - 104, foot * .6) + gauge(34, b + foot * .32, w - sw - 124, foot * .36, .8)
    return svg(name, w, h, 'The L.E.D. Wars: unofficial HD remaster. Bring your own copy, no game files.', defs, body + '</g>')

if __name__ == '__main__':
    print('banner', poster('banner', 1200, 420, 11, 118, [('UNOFFICIAL HD REMASTER', 4, '#fff4d8')], 50, 1997))
    print('social', poster('social', 1280, 640, 12, 176, [('UNOFFICIAL HD REMASTER', 5, '#fff4d8'), ('FOR MODERN WINDOWS PCS', 3, '#ffb030')], 70, 2026))
    for i, (t, p) in enumerate((('WHAT WE BUILT', .85), ('QUICK START', .5), ('WAR OF ATTRITION', .9), ('GRAPHICS & AUDIO', .75)), 1): panel(i, t, p)
    for b in (('release', 'RELEASE', 'V0.3.4-ALPHA', '#ff8a2a'), ('platform', 'PLATFORM', 'WINDOWS X64', '#ff5a3c'), ('renderers', 'RENDERERS', 'D3D11 / D3D12 / VULKAN / OPENGL', '#4cc4ff'),
              ('files', 'GAME FILES', 'NONE INCLUDED', '#9be84f'), ('license', 'LICENSE', 'MIT - CODE ONLY', '#ffc83c'), ('go_start', 'QUICK START', '', ''), ('go_built', 'WHAT WE BUILT', '', ''),
              ('go_attrition', 'WAR OF ATTRITION', '', ''), ('go_graphics', 'GRAPHICS & AUDIO', '', '')): badge(*b)
    s = 'END TRANSMISSION'
    svg('footer', 1000, 64, 'End transmission', ramp('m', METAL, upright(2, 62)) + ramp('f', FIRE, upright(21.5, 42.5)) + ramp('b', BLUE, upright(24, 40)) + RUST % 20,
        plate(2, 2, 996, 60, 12) + rivets((13, 32), (987, 32)) + inset(26, 13, 270, 38) + inset(310, 13, 380, 38) + inset(704, 13, 270, 38) + word(s, 500, 21.5, 3, 'url(#f)') + gauge(35, 24, 252, 16, 1) + gauge(713, 24, 252, 16, 0))
