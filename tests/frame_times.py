"""Is every frame shown on time? frame_times.py EXE GAME HDDIR OUT WIDTHxHEIGHT SECONDS MISSION[,..] LIMIT[,..] [extra script lines, as "2700 set 4=1"]
MISSION may be 5b40: two armies of 40 units fight in view all the time.
Plays by itself (monkey.py --steady, art style AI HD) and notes when each frame was shown. A frame is late if it took more than one and a
half times its slot, so that a whole slot went by without a new picture. LIMIT 0 is unlimited: there the slots of a 240 Hz monitor count."""
import os, subprocess, sys
exe, game, hd, out, size, secs, missions, limits = sys.argv[1:9]; extra = sys.argv[9:]; secs = int(secs); here = os.path.dirname(os.path.abspath(__file__)); A = os.path.abspath; os.makedirs(out, exist_ok=True); bad = 0
for m in missions.split(','):
    m, _, army = m.partition('b')
    for lim in map(int, limits.split(',')):
        n = A(f'{out}/m{m}{army and "b" + army}-{size}-{lim}').replace('\\', '/'); t = subprocess.run([sys.executable, here + '/monkey.py', m, '2', str(secs + 9), '--steady'], capture_output=True, text=True).stdout.splitlines()
        if army:     # two armies fight in view, filled up every 2 s, while the camera moves to and fro
            t = [l for l in t if int(l.split()[0]) <= 5000] + [f'{s} battle {army}' for s in range(5200, (secs + 8) * 1000, 2000)] + [f'{s + 1000 * i + o} hold {v} {b}' for s in range(8000, (secs + 7) * 1000, 2000) for i, v in enumerate((39, 37)) for o, b in ((0, 1), (300, 0))] + ['']
        t = t[:-1] + extra + [f'8000 times {n}.txt', f'{(secs + 8) * 1000} times {n}.txt', f'{(secs + 9) * 1000} quit']; t.sort(key=lambda s: int(s.split()[0])); assert len(t) < 2048
        open(n + '.in', 'w').write('\n'.join(t) + '\n'); os.path.exists(n + '.txt') and os.remove(n + '.txt')
        env = dict(os.environ, LEDWARS_DIR=A(game), LEDWARS_HDDIR=A(hd), LEDWARS_USERDIR=n + '-user', LEDWARS_SCRIPT=n + '.in', LEDWARS_LOG=n + '.log', LEDWARS_FPS=str(lim), LEDWARS_TESTSIZE=size)
        r = subprocess.run([A(exe)], env=env, timeout=secs + 40, creationflags=subprocess.NORMAL_PRIORITY_CLASS)
        f = [tuple(map(float, l.split())) for l in open(n + '.txt')]; d = [b[0] - a[0] for a, b in zip(f, f[1:])]; w = sorted(b[1] for b in f[1:]); s = sorted(d); q = lambda v, p: v[min(len(v) - 1, int(len(v) * p))]
        slot = 1000 / (lim or 240); late = sum(x > slot * 1.5 for x in d); lost = sum(max(0, round(x / slot) - 1) for x in d) ; share = 100 * lost / (len(d) + lost if lim else sum(d) / slot); bad += share > 1 or r.returncode != 0
        print(f'mission {m}{army and f" battle {army}+{army}"} {size} limit {lim or "none"}: {1000 * len(d) / sum(d):.1f} fps, late {late} of {len(d)}, slots missed {share:.2f}%, frame ms median {q(s, .5):.2f} 99% {q(s, .99):.2f} 99.9% {q(s, .999):.2f} worst {s[-1]:.1f}; work ms median {q(w, .5):.2f} 99% {q(w, .99):.2f} worst {w[-1]:.1f}; exit {r.returncode}', flush=True)
sys.exit(bad > 0)
