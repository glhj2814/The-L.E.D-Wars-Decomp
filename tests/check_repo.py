"""Stops game files, translated game code and personal paths from reaching the repository: python tests/check_repo.py [--game GAMEFOLDER]
Only the kinds of text file the project uses and the JPEG screenshots in docs/screenshots are let in, and nothing whose SHA-256 is in tests/game_hashes.txt (the files of the game; a hash says nothing
about what is in them). With --game every file is also searched for pieces of your own copy, plain or written as hex or base64."""
import base64, hashlib, os, re, subprocess, sys
top = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(top); bad = []
r = subprocess.run(['git', 'ls-files', '-co', '--exclude-standard', '-z'], capture_output=True) if os.path.isdir('.git') else None
if r and r.returncode == 0: files = [f for f in r.stdout.decode('utf8').split('\0') if f and os.path.isfile(f)]
else: files = [os.path.relpath(os.path.join(p, f), top) for p, ds, fs in os.walk(top) if not set(os.path.relpath(p, top).split(os.sep)) & {'build', '__pycache__', '.git', 'userdata'} for f in fs]
if not files: sys.exit('no files found')
KINDS = set('nsi ps1 c h py java md txt json yml cmake rc svg'.split()); NAMES = {'.gitignore', '.gitattributes', 'pre-commit', 'pre-push'}
game = {bytes.fromhex(l.split()[0]): 'a file of the game' for l in open('tests/game_hashes.txt') if l[:1] not in '#\n'}; pieces = {}
def odd(b): return len(set(b)) > 9                     # not just zeros or a simple pattern
def decoded(d):                                        # what long hex and base64 texts stand for
    yield d
    for m in re.findall(rb'[A-Za-z0-9+/]{64,}', re.sub(rb'["\'\\\s,]|0x', b'', d)):
        if re.fullmatch(rb'[0-9a-fA-F]+', m): yield bytes.fromhex(m[:len(m) & ~1].decode())
        for i in range(4): yield base64.b64decode(m[i:i + (len(m) - i & ~3)])
if '--game' in sys.argv:
    for p, _, fs in os.walk(sys.argv[sys.argv.index('--game') + 1]):
        for f in fs:
            d = open(os.path.join(p, f), 'rb').read()
            if d: game[hashlib.sha256(d).digest()] = f
            for i in range(0, len(d) - 31, 16):
                if odd(d[i:i + 32]): pieces[d[i:i + 32]] = f
    print(len(game), 'game files to compare with')
for f in files:
    d = open(f, 'rb').read(); say = lambda why: bad.append('%s: %s' % (f, why))
    shot = re.fullmatch(r'docs/screenshots/[a-z0-9_]+\.jpg', f.replace(os.sep, '/')) and d[:3] == b'\xff\xd8\xff'    # screenshots of the running game, for the README
    if not shot and f.lower().rsplit('.', 1)[-1] not in KINDS and os.path.basename(f) not in NAMES: say('this kind of file does not belong here')
    if f.startswith('decomp'): say('the readable source code of the game is private')
    if b'\0' in d and not shot: say('binary file')
    if len(d) > (2 << 20 if f.replace(os.sep, '/') == 'third_party/vulkan/vulkan_core.h' else 5 << 20 if (os.path.basename(f).startswith('world_') and f.endswith('.h') or f.replace(os.sep, '/') in ('src/emblems.h', 'src/banners.h')) else 1 << 20): say('larger than 1 MB')     # our own great maps and drawings are large, and so is the Khronos header
    if hashlib.sha256(d).digest() in game: say('is the game file ' + game[hashlib.sha256(d).digest()])
    if pieces:
        hit = next((pieces[b[i:i + 32]] for b in decoded(d) for i in range(len(b) - 31) if b[i:i + 32] in pieces), None)
        if hit: say('holds a piece of the game file ' + hit)
    if re.search(rb'(?m)^void (?:f|orig)_[0-9A-F]{8}\(Cpu\*c\)\{ENTER\(0x', d): say('code translated from the game')
    if len(re.findall(rb'(?m)^// FUN_[0-9a-f]{8} @', d)) > 3 or d.count(b'undefined4 ') > 50: say('decompiler output')
    if re.search(rb'(?i)[a-z]:[\\/]+users[\\/]+(?!public\b)[a-z0-9]', d): say('path with a user name')
print('\n'.join(bad) or '%d files, nothing that must stay private' % len(files)); sys.exit(bool(bad))
