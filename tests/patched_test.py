"""Do the programs start in a folder where a patch for the 1997 game left its 32-bit DLLs? python tests/patched_test.py OUTDIR ledwars.exe ledwars-launcher.exe
Such patches bring winmm.dll, dsound.dll, ddraw.dll, d3d11.dll, dxgi.dll and others; Windows' own 32-bit ones stand for them here. Needs no game: ledwars.exe says that it finds none and ends."""
import ctypes, os, shutil, struct, subprocess, sys
from pathlib import Path
out, game, launcher = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3]); bad = 0
shutil.rmtree(out, ignore_errors=True); out.mkdir(parents=True)
ctypes.windll.kernel32.SetErrorMode(3)                  # no message box when a program cannot start; ours take this over
def check(what, ok, text=''):
    global bad
    bad += not ok; print('ok  ' if ok else 'FAIL', what, '' if ok else text)

def flag_at(d):
    """Where a 64-bit program says from which folders its DLLs may come (DependentLoadFlags)."""
    pe = struct.unpack_from('<I', d, 60)[0]; n, o = struct.unpack_from('<H', d, pe + 6)[0], struct.unpack_from('<H', d, pe + 20)[0]
    rva = struct.unpack_from('<I', d, pe + 24 + 112 + 8 * 10)[0]
    for i in range(n):
        size, va, rs, rp = struct.unpack_from('<4I', d, pe + 24 + o + 40 * i + 8)
        if va <= rva < va + rs: return rp + rva - va + 78
there = [n for n in ('winmm', 'dsound', 'ddraw', 'd3d8', 'd3d9', 'd3d11', 'd3d12', 'dxgi', 'opengl32', 'msimg32', 'version', 'winhttp', 'xinput1_4')
         if (Path(os.environ['SystemRoot']) / 'SysWOW64' / (n + '.dll')).is_file()]
for n in there: shutil.copyfile(Path(os.environ['SystemRoot']) / 'SysWOW64' / (n + '.dll'), out / (n + '.dll'))
print('32-bit DLLs in the folder:', *there)
(out / 'empty.txt').write_text('')
env = dict(os.environ, LEDWARS_SCRIPT=str(out / 'empty.txt'), LEDWARS_USERDIR=str(out / 'userdata'), LEDWARS_LOG=str(out / 'log.txt'), LEDWARS_DIR=str(out))
def start(exe):
    """The exit code, or None if it still runs after a few seconds."""
    p = subprocess.Popen([str(exe)], cwd=out, env=env)
    try: return p.wait(8) & 0xffffffff
    except subprocess.TimeoutExpired: p.kill(); p.wait(); return None

d = bytearray(game.read_bytes()); at = flag_at(d)
check('ledwars.exe takes DLLs from Windows only', struct.unpack_from('<H', d, at)[0] == 0x800, d[at:at + 2].hex())
(out / 'ledwars.exe').write_bytes(d); code = start(out / 'ledwars.exe')
log = (out / 'log.txt').read_text() if (out / 'log.txt').is_file() else ''
check('it starts there', code == 1 and 'not found' in log, f'exit code {code}, log: {log}')
d[at:at + 2] = b'\0\0'; (out / 'without.exe').write_bytes(d); code = start(out / 'without.exe')
check('without that it would not, so this test sees the fault', code == 0xc000007b, f'exit code {code}')
shutil.copyfile(launcher, out / 'ledwars-launcher.exe'); code = start(out / 'ledwars-launcher.exe')
check('the launcher starts there', code is None, f'exit code {code}')
print('failures', bad); sys.exit(bad != 0)
