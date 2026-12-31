"""Builds the game program from this source and your own LED.exe, with the renderer you choose, and copies it into the game folder.
Standard library only. It installs and downloads nothing: what is missing is named, with where to get it.

    python tools/build_game.py --game "C:/Games/LEDWARS" [--renderer d3d11|d3d12|vulkan|opengl] [--attrition yes|no] [--jobs N] [--dry-run]

The build is done in build/player inside the source folder. The new ledwars.exe replaces the old one only when everything
worked; the old one is kept as ledwars.old.exe. Lines "progress N% text" are for the launcher."""
import argparse, ctypes, importlib.metadata, os, re, shutil, subprocess, sys, threading
from ctypes import wintypes
from pathlib import Path
import led_exe

GET_VS = 'Get it from https://visualstudio.microsoft.com/downloads/ (Build Tools for Visual Studio, "Desktop development with C++").'
RENDERERS = 'd3d11', 'd3d12', 'vulkan', 'opengl'
MARK = 'ledwars-build.txt'              # in the build folder: it is ours and may be emptied
OUTPUT = 'ledwars.exe', 'ledwars.pdb', 'ledwars-smk.dll'

class Stop(Exception): pass

def renderers(text):
    """One renderer, or for developers several with semicolons between them."""
    if not all(r in RENDERERS for r in text.split(';')): raise argparse.ArgumentTypeError(f'{text!r}: choose from {", ".join(RENDERERS)}')
    return text

def say(pct, text): print(f'progress {int(pct)}% {text}', flush=True)

def output(cmd, env=None):
    try: r = subprocess.run(cmd, env=env, capture_output=True, timeout=120)
    except (OSError, subprocess.SubprocessError): return None
    return r.returncode, (r.stdout + r.stderr).decode('utf-8', 'replace')

def find(name, env):
    return shutil.which(name, path=env.get('PATH', ''))

def version(exe, env):
    r = output([exe, '--version'], env)
    m = r and re.search(r'(\d+)\.(\d+)', r[1])
    return (int(m[1]), int(m[2])) if m else (0, 0)

def vs_environment():
    """The variables of an x64 Visual Studio prompt and the folder of Visual Studio, or (None, None).
    A prompt that is already one is used as it is."""
    env = {k.upper(): v for k, v in os.environ.items()}
    if env.get('INCLUDE') and env.get('LIB') and env.get('VSCMD_ARG_TGT_ARCH', 'x64') == 'x64':
        cl = find('cl', env)
        r = cl and output([cl], env)
        if r and re.search(r'\bx64\b', r[1]): return env, env.get('VSINSTALLDIR')
    where = env.get('LEDWARS_VSWHERE') or os.path.join(env.get('PROGRAMFILES(X86)', r'C:\Program Files (x86)'), 'Microsoft Visual Studio', 'Installer', 'vswhere.exe')
    if not os.path.isfile(where): return None, None
    r = output([where, '-latest', '-products', '*', '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', 'installationPath', '-utf8'])
    top = r[1].strip().splitlines()[0] if r and not r[0] and r[1].strip() else ''
    bat = os.path.join(top, 'VC', 'Auxiliary', 'Build', 'vcvarsall.bat')
    if not top or not os.path.isfile(bat): return None, None
    env['VSCMD_SKIP_SENDTELEMETRY'] = '1'
    # /u: "set" writes UTF-16, so that folder names survive
    try: r = subprocess.run(f'cmd /u /d /s /c ""{bat}" x64 >nul 2>&1 && set"', env=env, capture_output=True, timeout=300)
    except (OSError, subprocess.SubprocessError): return None, None
    if r.returncode: return None, None
    got = dict(l.split('=', 1) for l in r.stdout.decode('utf-16-le', 'replace').splitlines() if '=' in l[1:])
    return ({k.upper(): v for k, v in got.items()} or None), top

def packages(requirements):
    """The names in requirements.txt that this Python does not have."""
    lacking = []
    for line in requirements.read_text(encoding='utf-8').splitlines():
        name = re.match(r'\s*([A-Za-z0-9._-]+)', line.split('#')[0])
        if not name: continue
        try: importlib.metadata.version(name[1])
        except importlib.metadata.PackageNotFoundError: lacking.append(name[1])
    return lacking

def tools(source):
    """Everything the build needs: (environment, cmake, ninja), or Stop after naming all that is missing."""
    missing = []                        # (short name, the whole sentence)
    env, top = vs_environment()
    if env is None:
        missing.append(('Visual Studio C++', 'Visual Studio 2022 with C++ was not found. ' + GET_VS))
        env = {k.upper(): v for k, v in os.environ.items()}
    else:
        if not find('cl', env): missing.append(('Visual Studio C++', 'The Visual C++ compiler for 64-bit programs was not found. ' + GET_VS))
        if not find('rc', env) or not any(os.path.isfile(os.path.join(d, 'windows.h')) for d in env.get('INCLUDE', '').split(';') if d):
            missing.append(('the Windows SDK', 'The Windows SDK was not found. Add it in the Visual Studio Installer, under "Desktop development with C++".'))
    shipped = Path(top or '') / 'Common7' / 'IDE' / 'CommonExtensions' / 'Microsoft' / 'CMake'
    def program(name, sub):
        p = find(name, env)
        if not p and top and (shipped / sub / (name + '.exe')).is_file(): p = str(shipped / sub / (name + '.exe'))
        return p
    cmake, ninja = program('cmake', Path('CMake') / 'bin'), program('ninja', Path('Ninja'))
    if not cmake or version(cmake, env) < (3, 20):
        missing.append(('CMake', 'CMake 3.20 or newer was not found. It comes with Visual Studio ("C++ CMake tools for Windows"), or get it from https://cmake.org/download/.'))
    if not ninja:
        missing.append(('Ninja', 'Ninja was not found. It comes with Visual Studio ("C++ CMake tools for Windows"), or get it from https://ninja-build.org/.'))
    if sys.version_info < (3, 10): missing.append(('Python 3.10', 'Python 3.10 or newer is needed. Get it from https://www.python.org/downloads/windows/.'))
    req = source / 'tools' / 'recomp' / 'requirements.txt'
    lacking = packages(req)
    if lacking:
        missing.append(('the Python package ' + ', '.join(lacking), f'The Python package {", ".join(lacking)} is missing. To add it, run: "{sys.executable}" -m pip install -r "{req}"'))
    if missing:
        for _, text in missing: print('missing: ' + text, flush=True)
        raise Stop('Cannot build yet. Missing: ' + ', '.join(n for n, _ in missing) + '.')
    env['PATH'] = os.path.dirname(ninja) + os.pathsep + env.get('PATH', '')
    return env, cmake, ninja

def running(exe):
    """Is this very program running?"""
    exe = Path(os.path.realpath(exe))                 # Windows names the real file, not the link it was started by
    k = ctypes.WinDLL('kernel32', use_last_error=True)
    class Entry(ctypes.Structure):
        _fields_ = [('size', wintypes.DWORD), ('usage', wintypes.DWORD), ('pid', wintypes.DWORD), ('heap', ctypes.c_size_t), ('module', wintypes.DWORD), ('threads', wintypes.DWORD),
                    ('parent', wintypes.DWORD), ('priority', wintypes.LONG), ('flags', wintypes.DWORD), ('name', wintypes.WCHAR * 260)]
    k.CreateToolhelp32Snapshot.restype = k.OpenProcess.restype = wintypes.HANDLE
    k.Process32FirstW.argtypes = k.Process32NextW.argtypes = [wintypes.HANDLE, ctypes.POINTER(Entry)]
    k.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR, ctypes.POINTER(wintypes.DWORD)]
    k.CloseHandle.argtypes = [wintypes.HANDLE]
    snap = k.CreateToolhelp32Snapshot(2, 0); e = Entry(); e.size = ctypes.sizeof(e); found = False
    more = k.Process32FirstW(snap, ctypes.byref(e))
    while more and not found:
        if e.name.lower() == exe.name.lower():
            h = k.OpenProcess(0x1000, False, e.pid)
            if h:
                buf = ctypes.create_unicode_buffer(32768); n = wintypes.DWORD(32768)
                if k.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(n)):
                    try: found = os.path.samefile(buf.value, exe)
                    except OSError: pass
                k.CloseHandle(h)
        more = k.Process32NextW(snap, ctypes.byref(e))
    k.CloseHandle(snap)
    return found

def check_game(game):
    if not game.is_dir(): raise Stop(f'There is no LED.exe in {game}.')
    exe, text = led_exe.pick(game)
    if not exe: raise Stop(text)
    if text: print(text, flush=True)
    if running(game / 'ledwars.exe'): raise Stop('The game is running. Close it first.')
    return exe

def commands(cmake, source, build, led, a):
    define = lambda name, value: f'-D{name}={value}'
    configure = [cmake, '-G', 'Ninja', '-S', str(source), '-B', str(build), define('CMAKE_BUILD_TYPE', 'Release'), define('LEDWARS_STANDIN', 'OFF'),
                 define('LEDWARS_EXE', led.as_posix()), define('LEDWARS_RENDERERS', a.renderer), define('LEDWARS_ATTRITION', 'ON' if a.attrition == 'yes' else 'OFF'), define('Python3_EXECUTABLE', Path(sys.executable).as_posix())]
    if a.version is not None: configure.append(define('LEDWARS_VERSION', a.version))
    if a.repo is not None: configure.append(define('LEDWARS_REPO', a.repo))
    make = [cmake, '--build', str(build), '--target', 'ledwars', 'ledwars-smk', '--', '-j', str(a.jobs)]
    return configure, make

def run(cmd, env, line=None):
    """Runs a command, its output going to ours; line() sees each line. Returns the exit code."""
    p = subprocess.Popen(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
    def read():
        for raw in p.stdout:
            text = raw.decode('utf-8', 'replace').rstrip('\r\n')
            if line: line(text)
            # our own two kinds of line are not to be taken from a compiler
            print(' ' + text if text.startswith(('progress ', 'missing: ', 'error: ')) else text, flush=True)
    t = threading.Thread(target=read, daemon=True); t.start()
    code = p.wait(); t.join(10)         # a helper the compiler leaves behind may keep the pipe open
    return code

def clear(build):
    """Empties a build folder that we made."""
    if not build.exists() or not any(build.iterdir()): return
    if not (build / MARK).is_file(): raise Stop(f'{build} holds something this tool did not make. Move it away first.')
    shutil.rmtree(build)

def install(build, game, led):
    """Puts the new files into the game folder. ledwars.exe goes last and in one step, so that it is the old or the new one, whole.
    led, the copy the game was built from, is kept too: the program runs with that one, whatever is done to LED.exe later."""
    for name in OUTPUT:
        if not (build / name).is_file(): raise Stop(f'The build did not make {name}.')
    if running(game / 'ledwars.exe'): raise Stop('The game is running. Close it, then build again.')
    new = {name: game / (name + '.new') for name in OUTPUT + (led_exe.KEPT,)}
    try:
        for name in OUTPUT: shutil.copyfile(build / name, new[name])
        shutil.copyfile(led, new[led_exe.KEPT])
        for name in ('ledwars.pdb', 'ledwars-smk.dll', led_exe.KEPT):
            to = game / name
            if to.is_file() and to.read_bytes() == new[name].read_bytes(): continue
            os.replace(new[name], to)
        exe, old = game / 'ledwars.exe', game / 'ledwars.old.exe'
        if exe.is_file() and exe.read_bytes() == new['ledwars.exe'].read_bytes():
            os.utime(exe)           # nothing changed: ledwars.old.exe stays the one before; the date says it was built now
            return
        if exe.is_file(): os.replace(exe, old)
        try: os.replace(new['ledwars.exe'], exe)
        except OSError:
            if old.is_file() and not exe.exists(): os.replace(old, exe)
            raise
    except OSError as e: raise Stop(f'The game folder could not be written: {e.filename or game}: {e.strerror}')
    finally:
        for p in new.values():
            try: p.unlink()
            except OSError: pass

def build_game(a):
    source = Path(a.source or Path(__file__).resolve().parent.parent).resolve()
    if not (source / 'CMakeLists.txt').is_file() or not (source / 'tools' / 'recomp' / 'recomp.py').is_file(): raise Stop(f'{source} is not the source folder of the remaster.')
    game = Path(a.game).resolve()
    say(0, 'Checking...')
    led = check_game(game)
    env, cmake, ninja = tools(source)
    build = source / 'build' / 'player'
    configure, make = commands(cmake, source, build, led, a)
    if a.dry_run:
        print('source: %s\ngame: %s\nbuild folder: %s\ncmake: %s\nninja: %s' % (source, game, build, cmake, ninja))
        for c in (configure, make): print('would run: ' + subprocess.list2cmdline(c))
        say(100, 'Everything needed to build is here.')
        return
    try:
        cache = build / 'CMakeCache.txt'
        if cache.is_file():             # made for another place, if the source folder was moved
            m = re.search(r'^CMAKE_HOME_DIRECTORY:INTERNAL=(.*)$', cache.read_text(encoding='utf-8', errors='replace'), re.M)
            if not m or os.path.normcase(os.path.normpath(m[1])) != os.path.normcase(str(source)): clear(build)
        build.mkdir(parents=True, exist_ok=True)
        (build / MARK).write_text('Made by tools/build_game.py. This folder may be deleted.\n', encoding='utf-8')
    except OSError as e: raise Stop(f'The build folder cannot be written: {build}: {e.strerror}')
    say(2, 'Preparing the build...')
    if run(configure, env):
        say(3, 'Preparing again from the start...')     # an old cache may name a compiler that is gone
        clear(build); build.mkdir(parents=True); (build / MARK).write_text('Made by tools/build_game.py.\n', encoding='utf-8')
        if run(configure, env): raise Stop('CMake could not prepare the build.')
    say(8, 'Translating LED.exe and compiling...')
    first = []                          # the first error a compiler or linker names
    def line(text):
        m = re.match(r'\[(\d+)/(\d+)\]', text)
        if m and int(m[2]): say(8 + 87 * int(m[1]) / int(m[2]), 'Building, step %s of %s' % (m[1], m[2]))
        elif not first and re.search(r'(\berror [A-Z]+\d+|fatal error)', text): first.append(text.strip())
    if run(make, env, line): raise Stop('The build failed. ' + (first[0][-200:] if first else ''))
    say(96, 'Copying into the game folder...')
    install(build, game, led)
    say(100, 'Done. The game is built.')

def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('--game', required=True, help='the folder with your own LED.exe; the built game goes there')
    p.add_argument('--renderer', default='d3d11', type=renderers, help='what the game draws with: d3d11 (default), d3d12, vulkan or opengl')
    p.add_argument('--attrition', default='yes', choices=('yes', 'no'), help='build in the extra mode War of Attrition (default: yes)')
    p.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 2) // 2), help='compilers at the same time')
    p.add_argument('--dry-run', action='store_true', help='check everything and show the commands, build nothing')
    p.add_argument('--source', help='the source folder (default: the one this file is in)')
    p.add_argument('--version', help=argparse.SUPPRESS)
    p.add_argument('--repo', help=argparse.SUPPRESS)
    a = p.parse_args(argv)
    if a.jobs < 1: p.error('--jobs must be 1 or more')
    for stream in (sys.stdout, sys.stderr): stream.reconfigure(encoding='utf-8', errors='replace')
    try: build_game(a)
    except Stop as e:
        print('error: ' + str(e), flush=True); return 1
    except OSError as e:
        print(f'error: {e.strerror or e}: {e.filename or ""}', flush=True); return 1
    return 0

if __name__ == '__main__': sys.exit(main())
