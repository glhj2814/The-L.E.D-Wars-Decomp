"""Random but repeatable play: writes a test script (LEDWARS_SCRIPT) that starts a mission and then clicks, drags, presses keys,
changes settings, saves, loads and starts new games. monkey.py MISSION SEED SECONDS [SAVE.map] > script
Even seeds stay in the mission and take the game out of pause every second or so; odd ones do that less often, and also load and start other missions."""
import random, sys
steady = "--steady" in sys.argv; sys.argv = [a for a in sys.argv if a != "--steady"]     # for measuring: no settings are changed
m, seed, secs = (int(a) for a in sys.argv[1:4]); save = sys.argv[4] if len(sys.argv) > 4 else None
r = random.Random(seed * 100 + m); t = 5000
print(f'100 hold 27 1\n2500 hold 27 0\n2600 set 5={4 if steady else r.randint(0, 4)}\n2800 poke 45881c {m}\n3000 cmd 128\n4500 pmove 563 446\n4700 down\n4900 up\n5000 reveal')
def out(s):
    global t
    t += r.choice((20, 30, 50, 120)); print(t, s)
def click(b=''):
    x, y = r.randint(0, 863), r.randint(0, 479); out(f'move {x} {y}'); out(f'{b}down')
    if r.random() < .4: x, y = r.randint(0, 863), r.randint(0, 479); out(f'move {x} {y}')
    out(f'{b}up')
def begin(): out('pmove 563 446'); t0 = r.randint(300, 1500); wait(t0); out('down'); out('up')
def wait(ms):
    global t
    t += ms
calm = seed % 2 == 0; again = t
while t < secs * 1000:
    k = r.random()
    if calm: k *= .94
    if t > again: again = t + (1500 if calm else 4000); out('poke 458840 0'); out('poke 45871c 0')     # Esc stops the mission
    if k < .45: click()
    elif k < .6: click('r')
    elif k < .8: out(f'key {r.choice([ord(c) for c in ("ABCDEFGHIJKLMNRSTUVWXYZ0123456789" if steady else "ABCDEFGHIJKLMNPRSTUVWXYZ0123456789")] + [32, 9, 46] + ([32] * 3 if steady else [27, 13, 79, 79]) + [112, 113, 114, 115, 37, 38, 39, 40])}')
    elif k < .84: v = r.randint(37, 40); out(f'hold {v} 1'); wait(r.randint(100, 900)); out(f'hold {v} 0')
    elif k < .88: out(f'wheel {r.choice((120, -120))}')
    elif k < .94 and steady: v = r.randint(37, 40); out(f'hold {v} 1'); wait(r.randint(300, 1500)); out(f'hold {v} 0')
    elif k < .94: s, hi = r.choice(((5, 4), (28, 1), (30, 1), (6, 1), (3, 1), (26, 1))); out(f'set {s}={r.randint(0, hi)}')
    elif k < .96 and save: out(f'file {save}'); out('cmd 102'); wait(800)
    elif k < .975: out(f'poke 45881c {r.randint(1, 14)}'); out('cmd 128'); begin()
    elif k < .98: out(f'cmd {r.randint(129, 131)}'); begin()
print(secs * 1000 + 300, 'ticks'); print(secs * 1000 + 500, 'quit')
