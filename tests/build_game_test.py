"""Tests tools/build_game.py: python tests/build_game_test.py OUTDIR. Needs no game files and builds nothing.
A file of our own stands for LED.exe (the expected checksums are changed for it)."""
import contextlib, io, os, shutil, sys
from pathlib import Path
sys.dont_write_bytecode = True
source = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(source / 'tools'))
import build_game as bg, led_exe

out = Path(sys.argv[1]).resolve() / 'with spaces'
shutil.rmtree(out, ignore_errors=True)
game, build = out / 'the game', out / 'a build'
game.mkdir(parents=True); build.mkdir()
bad = 0

def check(what, ok, text=''):
    global bad
    bad += not ok
    print('ok  ' if ok else 'FAIL', what)
    if not ok and text: print(text)

class Out(io.StringIO):
    def reconfigure(self, **k): pass        # main() sets the encoding of its output

def run(*args):
    s, err = Out(), Out()
    with contextlib.redirect_stdout(s), contextlib.redirect_stderr(err):
        code = bg.main(list(args))
    return code, s.getvalue() + err.getvalue()

code, text = run('--game', str(game), '--dry-run')
check('no LED.exe is said', code == 1 and 'error: There is no LED.exe' in text, text)
(game / 'LED.exe').write_bytes(b'not the game')
code, text = run('--game', str(game), '--dry-run')
check('another LED.exe is refused', code == 1 and 'another version (12 bytes)' in text, text)

# a made-up program of the right size: only what the build needs counts
led = bytearray(i * 7 >> 3 & 255 for i in range(led_exe.SIZE)); led[:2] = b'MZ'; led[60:64] = (128).to_bytes(4, 'little'); led[128:132] = b'PE\0\0'
want = led_exe.sums(led, 0x5e400); led_exe.known = lambda: want
def changed(*at):
    d = bytearray(led)
    for i in at: d[i] ^= 1
    return led_exe.compare(d)
check('the same LED.exe is accepted without a word', changed() == (True, [], ''))
check('another date, checksum or icon does not matter', changed(136, 128 + 88, 0x5e400, led_exe.SIZE - 1) == (True, [], ''))
ok, parts, text = changed(0x400, 0x5ff, 0x9000)
check('a small patch is accepted and said', ok and parts == [0x400, 0x9000] and 'small changes (2 of 752 parts)' in text, text)
ok, parts, text = changed(*range(0x400, 0x400 + 512 * 41, 512))
check('many changes are refused', not ok and '41 of its 752 parts differ' in text, text)
check('the game without its patches is told which to install', '1.14b and then 1.15b' in led_exe.compare(bytes(led_exe.OLD))[2])
check('another layout is refused', not changed(128 + 24 + 16)[0])
ok, parts, text = changed(*range(0x52200, 0x57c00, 512))
check('changed texts are accepted', ok and len(parts) == 45, text)
other = led_exe.SIZE - 1
(game / 'LED.exe').write_bytes(led[:other]); (game / 'LED.BAK').write_bytes(led)
check('a patched LED.exe with a backup next to it: the backup is used', led_exe.pick(game)[0] == game / 'LED.BAK')
(game / led_exe.KEPT).write_bytes(led)
check('the kept copy comes before a backup', led_exe.pick(game)[0] == game / led_exe.KEPT)
(game / led_exe.KEPT).unlink(); (game / 'LED.BAK').unlink()
check('without one the player is told what to do', led_exe.pick(game)[0] is None and 'from before it' in led_exe.pick(game)[1])
(game / 'LED.exe').write_bytes(led)
check('a good LED.exe comes first', led_exe.pick(game) == (game / 'LED.exe', ''))

for name in ('d3d12', 'vulkan', 'd3d11;d3d12;vulkan;opengl'):
    check('renderer %s is accepted' % name, bg.renderers(name) == name)
try: bg.renderers('metal'); refused = False
except Exception: refused = True
check('another renderer is refused', refused)

# with whatever this PC has: either the plan, or a plain list of what is missing
code, text = run('--game', str(game), '--renderer', 'opengl', '--attrition', 'no', '--jobs', '3', '--dry-run', '--source', str(source))
if code == 0:
    check('dry run shows the commands', '-DLEDWARS_RENDERERS=opengl' in text and '-DLEDWARS_ATTRITION=OFF' in text and '-j 3' in text and 'progress 100%' in text and '"-DLEDWARS_EXE=' in text, text)
else:
    check('dry run names what is missing', 'missing: ' in text and 'error: Cannot build yet. Missing: ' in text, text)
check('dry run changes nothing', sorted(p.name for p in game.iterdir()) == ['LED.exe'])

# no tools at all
saved = dict(os.environ)
for name in ('INCLUDE', 'LIB', 'VSINSTALLDIR'): os.environ.pop(name, None)
os.environ['PATH'] = str(out)
os.environ['LEDWARS_VSWHERE'] = str(out / 'no vswhere.exe')
code, text = run('--game', str(game), '--dry-run', '--source', str(source))
os.environ.clear(); os.environ.update(saved)
check('missing Visual Studio, CMake and Ninja are each said, with where to get them', code == 1 and all(w in text for w in (
    'missing: Visual Studio 2022 with C++ was not found', 'visualstudio.microsoft.com', 'missing: CMake', 'cmake.org', 'missing: Ninja', 'ninja-build.org')), text)
check('and summed up in the last line', text.strip().splitlines()[-1].startswith('error: Cannot build yet. Missing: Visual Studio C++, CMake, Ninja'), text)

req = out / 'requirements.txt'
req.write_text('# a comment\nno-such-package-of-ledwars==1.0\n', encoding='utf-8')
check('a missing Python package is named', bg.packages(req) == ['no-such-package-of-ledwars'])

check('a running program is seen', bg.running(Path(sys.executable)))
check('and one that does not run is not', not bg.running(game / 'ledwars.exe'))

# copying: the old program is kept, and nothing changes unless all was built
(game / 'ledwars.exe').write_bytes(b'old program')
(build / 'ledwars.exe').write_bytes(b'new program')
(build / 'ledwars.pdb').write_bytes(b'names')
try:
    bg.install(build, game, game / 'LED.exe'); stopped = False
except bg.Stop:
    stopped = True
check('an unfinished build replaces nothing', stopped and (game / 'ledwars.exe').read_bytes() == b'old program' and not (game / 'ledwars.pdb').exists())
(build / 'ledwars-smk.dll').write_bytes(b'films')
bg.install(build, game, game / 'LED.exe')
check('the copy it was built from is kept', (game / led_exe.KEPT).read_bytes() == led)
check('the new program is in, the old one kept', (game / 'ledwars.exe').read_bytes() == b'new program' and (game / 'ledwars.old.exe').read_bytes() == b'old program')
bg.install(build, game, game / led_exe.KEPT)
check('building the same again keeps the one before', (game / 'ledwars.old.exe').read_bytes() == b'old program')
check('only our files in the game folder', sorted(p.name for p in game.iterdir()) == ['LED.exe', 'ledwars-original.dat', 'ledwars-smk.dll', 'ledwars.exe', 'ledwars.old.exe', 'ledwars.pdb'])

try:
    bg.clear(game); stopped = False
except bg.Stop:
    stopped = True
check('only a folder we made is ever emptied', stopped and (game / 'LED.exe').exists())
print('failures', bad)
sys.exit(bad != 0)
