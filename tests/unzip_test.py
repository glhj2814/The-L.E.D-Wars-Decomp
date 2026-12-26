"""Tests src/unzip.c with zips made by Python: python tests/unzip_test.py UNZIP_TEST_EXE OUTDIR [damaged zips to try]. Needs no game files."""
import os, random, shutil, subprocess, sys, zipfile
exe, out, n = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), int(sys.argv[3]) if len(sys.argv) > 3 else 1500
g, z = os.path.join(out, 'game'), os.path.join(out, 'z')
u = os.path.join(out, 'user')
for d in (g, u, z): shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
os.makedirs(os.path.join(g, 'GFX')); rnd = random.Random(1); bad = 0
noise = bytes(rnd.getrandbits(8) for _ in range(150000)); text = b''.join(b'line %d of a mod\r\n' % (i % 977) for i in range(30000)); skew = bytes(min(255, int(rnd.expovariate(.05))) for _ in range(90000))
data = {'gfx/a.pcx': noise, 'gfx/b.pcx': text, 'STATIC/c.000': skew, 'empty.txt': b'', 'gfx/run.bin': b'\0' * 300000, 'one.x': b'x'}
def make(name, files, how=zipfile.ZIP_DEFLATED, level=6):
    p = os.path.join(z, name)
    with zipfile.ZipFile(p, 'w', how, compresslevel=level) as f:
        for k, v in files.items(): i = zipfile.ZipInfo(k); i.compress_type = how; f.writestr(i, v, how, level)
    return p
def run(*zips): r = subprocess.run([exe, g, u, *zips], capture_output=True, text=True); return r.returncode, [l.split('|') for l in r.stdout.split('\n') if l]
def tree(d): return {os.path.relpath(os.path.join(a, x), d).replace('\\', '/'): open(os.path.join(a, x), 'rb').read() for a, _, fs in os.walk(d) for x in fs}
def check(what, ok):
    global bad; bad += not ok; print('ok  ' if ok else 'FAIL', what)
for name, how, level in [('store.zip', 0, 0)] + [('d%d.zip' % l, 8, l) for l in (0, 1, 6, 9)]:
    c, r = run(make(name, data, how, level)); check(name, c == 0 and r[0][0] == 'OK' and tree(r[0][1]) == data)
c, r = run(make('folder.zip', {'mymod/' + k: v for k, v in data.items()})); check('one extra folder is skipped', r[0][0] == 'OK' and tree(r[0][1]) == data)
c, r = run(make('gfxonly.zip', {'GFX/t.pcx': noise})); check('the game\'s own folder is kept', r[0][0] == 'OK' and tree(r[0][1]) == {'GFX/t.pcx': noise})
evil = ['../x.txt', 'a/../../x.txt', '/x.txt', 'C:/x.txt', 'a:b.txt', '..\\x.txt', 'gfx/con', 'gfx/nul.txt', 'com1.map', 'a./b.txt', 'a /b.txt', 'run.exe', 'x/Y.DLL', 'pc_settings.ini', 'a//b.txt', 'caf\u00e9.txt', 'q\n.txt']
c, r = run(make('evil.zip', dict({k: b'evil' for k in evil}, **{'gfx/good.pcx': b'good', 'comet.txt': b'fine'}))); check('hostile names are left out', r[0][0] == 'OK' and tree(r[0][1]) == {'gfx/good.pcx': b'good', 'comet.txt': b'fine'})
if bad: print('   got', sorted(tree(r[0][1])) if r[0][0] == 'OK' else r)
c, r = run(make('long.zip', {'x' * 240 + '.txt': b'1'})); check('a name too long for Windows', c == 0 and r[0][0] == 'BAD')
c, r = run(make('onlyevil.zip', {'../x.txt': b'evil'})); check('nothing useful inside', r[0][0] == 'BAD')
check('nothing outside the folder', set(os.listdir(out)) == {'game', 'user', 'z'} and not any('x.txt' in f for _, _, fs in os.walk(u) for f in fs) and os.listdir(g) == ['GFX'] and set(os.listdir(u)) == {'modcache'})
p = make('bomb.zip', {'b.bin': b'\0' * 1000000}); d = bytearray(open(p, 'rb').read()); i = d.rfind(b'PK\1\2'); d[i + 24:i + 28] = (0x3fffffff).to_bytes(4, 'little'); open(p, 'wb').write(d); c, r = run(p); check('false size', c == 0 and r[0][0] == 'BAD')
open(os.path.join(z, 'text.zip'), 'wb').write(b'not a zip at all, just text'); open(os.path.join(z, 'zero.zip'), 'wb').close(); c, r = run(os.path.join(z, 'text.zip'), os.path.join(z, 'zero.zip')); check('not a zip', c == 0 and [x[0] for x in r] == ['BAD', 'BAD'])
p = make('new.zip', {'a.txt': b'1'}); c, r1 = run(p); make('new.zip', {'a.txt': b'22'}); os.utime(p, (1e9, 1e9)); c, r2 = run(p); check('a changed zip replaces the old copy', tree(r2[0][1]) == {'a.txt': b'22'} and not os.path.exists(r1[0][1]))
small = {'gfx/a.pcx': noise[:700], 'gfx/b.pcx': text[:9000], 'c.000': skew[:3000]}; src = open(make('src.zip', small), 'rb').read(); files = []
for i in range(n):                                    # damaged copies: they must be refused or give exactly the right files, never crash
    d = bytearray(src); k = rnd.randrange(3)
    if k == 0: d = d[:rnd.randrange(len(d))]
    else:
        for _ in range(rnd.choice((1, 1, 3, 20))): d[rnd.randrange(len(d))] = rnd.randrange(256)
    q = os.path.join(z, 'f%04d.zip' % i); open(q, 'wb').write(d); files.append(q)
codes, wrong, good, refused = set(), 0, 0, 0
for i in range(0, n, 100):
    c, r = run(*files[i:i + 100]); codes.add(c); wrong += len(r) != len(files[i:i + 100])
    for a, b in r:
        if a == 'BAD': refused += 1
        else: t = tree(b); good += 1; wrong += any(v not in small.values() for v in t.values())
check('%d damaged zips: %d refused, %d still fine, %d wrong, exit codes %s' % (n, refused, good, wrong, codes), codes == {0} and not wrong)
print('failures', bad); sys.exit(bad != 0)
