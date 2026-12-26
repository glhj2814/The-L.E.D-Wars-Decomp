"""Sets up the optional AI tools in <user folder>\\ai, only what was ticked. Standard library only.
--plan lists what there is and never touches the network. --install downloads from the addresses in hdart/ai_tools.json,
checks every SHA-256 before use and installs into its own venv. The system Python is not changed."""
import argparse, hashlib, io, json, os, shutil, struct, subprocess, sys, time, urllib.request, zipfile
from pathlib import Path

MARK = 'ledwars-ai.txt'
MARGIN = 300 * 10**6                    # kept free on the disk on top of what is needed
DEEPEST = 165                           # longest path inside the folder, a header file of PyTorch

class Stop(Exception): pass

def say(pct, text): print(f'progress {int(pct)}% {text}', flush=True)
def size(n): return f'{n / 1e9:.2f} GB' if n >= 1e9 else f'{n / 1e6:.1f} MB'

def sha(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        while b := f.read(1 << 20): h.update(b)
    return h.hexdigest()

def good(path, f):
    """Is path exactly the file f names?"""
    return path.is_file() and path.stat().st_size == f['size'] and sha(path) == f['sha256']

class Setup:
    def __init__(self, a):
        self.list = json.loads(Path(a.list).read_text(encoding='utf-8'))
        self.dir, self.variant, self.have = Path(a.dir).resolve(), a.variant, [Path(p) for p in a.have or []]
        self.cp = f'cp3{sys.version_info[1]}'
        self.vpy = self.dir / 'venv' / 'Scripts' / 'python.exe'
        try: self.state = json.loads((self.dir / 'installed.json').read_text(encoding='utf-8'))
        except (OSError, ValueError): self.state = {}
        if not (self.dir / 'venv' / 'ready').is_file() or not self.vpy.is_file():
            self.state = {k: v for k, v in self.state.items() if not any(self.is_wheel(f) for f in self.files(k))}

    def files(self, comp):
        return [f for f in self.list['files'] if f['comp'] == comp and f['py'] in (self.cp, 'any') and f['variant'] in (self.variant, 'any')]

    @staticmethod
    def is_wheel(f): return f['name'].endswith('.whl')

    def mark(self, comp): return [f['sha256'] or ''.join(sorted(f['members'].values())) for f in self.files(comp)]

    def installed(self, comp):
        if self.state.get(comp) != self.mark(comp): return False
        for f in self.files(comp):
            if 'members' in f:
                if not all((self.dir / f['dest'] / m).is_file() for m in f['members']): return False
            elif 'dest' in f and not ((self.dir / f['dest']).is_file() and (self.dir / f['dest']).stat().st_size == f['size']): return False
        return True

    def local(self, f):
        """A copy already on this PC: a file, or for a zip the folder that holds its members."""
        for h in self.have:
            if 'members' in f:
                for d in (h / f['dest'], h / f['dest'] / 'src' / f['prefix'].rstrip('/')):
                    if all((d / m).is_file() and sha(d / m) == v for m, v in f['members'].items()): return d
            else:
                for p in ([h / f['dest']] if 'dest' in f else []) + [h / f['name']]:
                    if good(p, f): return p
        return None

    def complete(self, f):      # downloaded in an earlier try
        return 'members' not in f and good(self.dir / 'dl' / f['name'], f)

    def plan(self):
        print(f'py\t3.{sys.version_info[1]}\t{self.variant}')
        for key, c in self.list['components'].items():
            fs = self.files(key)
            if not fs: continue
            state = 1 if self.installed(key) else 2 if all(self.local(f) for f in fs) else 0
            down = 0 if state else sum(f['size'] for f in fs if not self.local(f))
            disk = c['disk'].get(self.variant, c['disk'].get('any', 0))
            hosts = sorted({f['url'].split('/')[2] for f in fs})
            lic = c.get('licence_' + self.variant, c['licence'])
            print('comp', key, down, 0 if state == 1 else disk, state, c['title'], ', '.join(hosts), lic, sep='\t')
        for x in self.list['features']:
            print('feat', x['id'], x['name'], int(all(self.installed(c) for c in x['comps'])), ','.join(x['comps']), x['what'], sep='\t')

    def record(self):
        (self.dir / 'installed.json').write_text(json.dumps(self.state), encoding='utf-8')
        done = [x['id'] for x in self.list['features'] if all(self.installed(c) for c in x['comps'])]
        t = self.dir / 'installed.tmp'
        t.write_text(''.join(f'feature {i}\n' for i in done), encoding='ascii'); t.replace(self.dir / 'installed.txt')

    # ---- downloading ----
    def fetch(self, f, report):
        """To dl/name. A part that is already there is continued; only a checked file gets the real name."""
        url, out = f['url'], self.dir / 'dl' / f['name']
        part = out.with_name(out.name + '.part')
        if not (url.startswith('https://') or url.startswith('http://127.0.0.1')): raise Stop('refused an address that is not https: ' + url)
        exact = 'members' not in f
        if exact and good(out, f): return out
        limit = f['size'] if exact else 5 * 10**6
        why, tries, best = '', 0, 0
        while tries < 4:
            have = part.stat().st_size if exact and part.is_file() else 0
            if have > limit: part.unlink(); have = 0
            if not exact or have < limit:
                try:
                    q = urllib.request.Request(url, headers={'User-Agent': 'ledwars-setup', **({'Range': f'bytes={have}-'} if have else {})})
                    with urllib.request.urlopen(q, timeout=60) as r:
                        if have and not (r.status == 206 and r.headers.get('Content-Range', '').startswith(f'bytes {have}-')): have = 0
                        with open(part, 'ab' if have else 'wb') as w:
                            got = have
                            while b := r.read1(1 << 20):
                                got += len(b)
                                if got > limit: raise Stop(f'{f["name"]}: the server sent something else than expected. Nothing was used.')
                                w.write(b); report(got)
                except Stop:
                    part.unlink(missing_ok=True); raise
                except Exception as e:                  # broken or refused connection: try again from where it stopped
                    why = str(e)
            got = part.stat().st_size if part.is_file() else 0
            if exact and got == limit or not exact and got and not why: break
            tries = 0 if exact and got > best else tries + 1; best = max(best, got)
            why = why or 'the connection broke off'
            print(f'  {f["name"]}: {why}; trying again', flush=True); why = ''
            time.sleep(float(os.environ.get('LEDWARS_AI_WAIT', '3')))
        else:
            raise Stop(f'The download of {f["name"]} failed. Check the internet connection and press Set up again; it continues where it stopped.')
        if exact and sha(part) != f['sha256']:
            part.unlink(); raise Stop(f'{f["name"]} has the wrong SHA-256, so it was deleted and not used.')
        part.replace(out); return out

    # ---- installing ----
    def check_room(self, comps):
        need = 0
        for c in comps:
            need += self.list['components'][c]['disk'].get(self.variant, self.list['components'][c]['disk'].get('any', 0))
            for f in self.files(c):
                if self.is_wheel(f) and not self.complete(f) and not self.local(f):
                    p = self.dir / 'dl' / (f['name'] + '.part'); need += f['size'] - (p.stat().st_size if p.is_file() else 0)
        at = self.dir
        while not at.exists(): at = at.parent
        free = shutil.disk_usage(at).free
        if free < need + MARGIN: raise Stop(f'Not enough free space on {at.anchor} for this: {size(need + MARGIN)} needed, {size(free)} free. Nothing was downloaded.')

    def check_path(self):
        if len(str(self.dir)) + DEEPEST < 260: return
        try:
            import winreg
            with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r'SYSTEM\CurrentControlSet\Control\FileSystem') as k:
                if winreg.QueryValueEx(k, 'LongPathsEnabled')[0]: return
        except OSError: pass
        raise Stop(f'The folder path is too long for PyTorch: {self.dir}. Move the launcher to a shorter path. Nothing was downloaded.')

    def venv(self):
        if (self.dir / 'venv' / 'ready').is_file() and self.vpy.is_file(): return
        import venv
        venv.EnvBuilder(clear=True, with_pip=True).create(self.dir / 'venv')
        (self.dir / 'venv' / 'ready').write_text('ok')

    def pip(self, wheels):
        tmp = self.dir / 'dl' / 'tmp'; tmp.mkdir(exist_ok=True)
        env = dict(os.environ, TMP=str(tmp), TEMP=str(tmp), PIP_CONFIG_FILE=os.devnull)
        cmd = [str(self.vpy), '-I', '-m', 'pip', '--isolated', '--disable-pip-version-check', 'install', '--no-index', '--no-deps',
               '--no-cache-dir', '--ignore-installed', '--no-warn-script-location'] + [str(w) for w in wheels]
        r = subprocess.run(cmd, env=env, stdin=subprocess.DEVNULL, capture_output=True, text=True, errors='replace')
        if r.returncode:
            print(r.stdout, r.stderr, flush=True)
            raise Stop('Installing failed: ' + (r.stderr.strip().splitlines() or ['see hd_tools.log'])[-1])

    def put(self, f, src):
        """A model file or the listed members of a zip, from a checked download or a copy on this PC."""
        if 'members' not in f:
            out = self.dir / f['dest']; out.parent.mkdir(parents=True, exist_ok=True)
            if src.parent == self.dir / 'dl': src.replace(out)
            else:
                t = out.with_name(out.name + '.part'); shutil.copyfile(src, t)
                if not good(t, f): t.unlink(); raise Stop(f'{f["name"]} could not be copied correctly.')
                t.replace(out)
            return
        try: z = zipfile.ZipFile(src) if src.is_file() else None
        except zipfile.BadZipFile: raise Stop(f'{f["name"]} is damaged, so nothing from it was used.')
        data = {}
        for m, want in f['members'].items():          # only these names, only with these contents
            try: b = z.read(f['prefix'] + m) if z else (src / m).read_bytes()
            except KeyError: raise Stop(f'{f["name"]} does not hold {m}. Nothing from it was used.')
            if hashlib.sha256(b).hexdigest() != want: raise Stop(f'{m} in {f["name"]} has the wrong SHA-256. Nothing from it was used.')
            data[m] = b
        for m, b in data.items():
            out = self.dir / f['dest'] / m; out.parent.mkdir(parents=True, exist_ok=True); out.write_bytes(b)

    def install(self, features):
        known = {x['id']: x['comps'] for x in self.list['features']}
        if not features or any(i not in known for i in features): raise Stop('nothing to install was named')
        comps = [c for c in self.list['components'] if any(c in known[i] for i in features) and not self.installed(c)]
        if self.dir.is_dir() and any(self.dir.iterdir()) and not (self.dir / MARK).is_file():
            raise Stop(f'{self.dir} already holds other files. It is left alone.')
        if not comps:
            if (self.dir / MARK).is_file(): self.record()
            say(100, 'Everything ticked is already installed.'); return
        self.check_path(); self.check_room(comps)
        (self.dir / 'dl').mkdir(parents=True, exist_ok=True)
        (self.dir / MARK).write_text('AI tools for the L.E.D. Wars remaster. Remove them with the button in the launcher.\n')

        jobs = [(c, f, self.local(f)) for c in comps for f in self.files(c)]
        total = sum(f['size'] for _, f, src in jobs if not src) or 1
        done, last, got = 0, [0.0], {}
        for c, f, src in jobs:
            title = self.list['components'][c]['title'].split(',')[0]
            if src: got[f['name']] = src; continue
            def report(n, f=f, title=title, done=done):
                if time.time() - last[0] < .3 and n < f['size']: return
                last[0] = time.time()
                say(min(85, 85 * (done + n) / total), f'Downloading {title}: {size(n)} of {size(f["size"])}')
            say(85 * done / total, f'Downloading {title}')
            got[f['name']] = self.fetch(f, report); done += f['size']

        if any(self.is_wheel(f) for _, f, _ in jobs):
            say(86, 'Making a Python environment of its own'); self.venv()
        for i, c in enumerate(comps):
            say(88 + 11 * i / len(comps), 'Installing ' + self.list['components'][c]['title'].split(',')[0])
            self.state.pop(c, None)
            wheels = [got[f['name']] for f in self.files(c) if self.is_wheel(f)]
            if wheels: self.pip(wheels)
            for f in self.files(c):
                if not self.is_wheel(f): self.put(f, got[f['name']])
            self.state[c] = self.mark(c); self.record()
        shutil.rmtree(self.dir / 'dl', ignore_errors=True)
        say(100, 'Installed')

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--list', default=str(Path(__file__).resolve().parent / 'hdart' / 'ai_tools.json'))
    ap.add_argument('--dir', required=True); ap.add_argument('--variant', choices=['cu126', 'cpu'], default='cu126')
    ap.add_argument('--have', action='append', help='folder that may already hold some of the files')
    g = ap.add_mutually_exclusive_group(required=True); g.add_argument('--plan', action='store_true'); g.add_argument('--install')
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    if sys.implementation.name != 'cpython' or not (3, 10) <= sys.version_info[:2] <= (3, 13) or struct.calcsize('P') != 8:
        print('error: needs 64-bit Python 3.10 to 3.13'); return 3
    try:
        s = Setup(a)
        if a.plan: s.plan()
        else: s.install([x for x in a.install.split(',') if x])
    except Stop as e:
        print('error:', e, flush=True); return 1
    except Exception as e:                  # the launcher shows the last line
        print('error: ' + str(e), flush=True); return 1
    return 0

if __name__ == '__main__': sys.exit(main())
