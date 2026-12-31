"""Is this LED.exe version 1.15b, as far as the build needs it? python tools/led_exe.py LED.exe
Copies differ in places that do not matter (dates in the header, icons and dialogs) or by a small patch, so the parts are compared one by one with
the checksums in launcher/led_parts.h. The list it prints holds nothing of the game itself. launcher/led_exe.c does the same for the launcher."""
import re, struct, sys, zlib
from pathlib import Path

SIZE, PART, HEAD, LIMIT = 394752, 512, 0x400, 40       # with more parts changed than LIMIT it is another version or a damaged file
DATA = range(0x52200, 0x57c00)                          # texts and numbers, which a translation or a balance patch may change as it likes
OFFICIAL = 0x24000, 0xd16a1f8a                          # there the official patch has another style for the game's window, which our window doesn't use. Just as good
OLD = 392704                                            # the size of the game as sold and of 1.14b
KEPT = 'ledwars-original.dat'                           # the copy a game was built from, kept next to it, so that later patches of LED.exe do no harm
PARTS = Path(__file__).resolve().parent.parent / 'launcher' / 'led_parts.h'

def layout(d):
    """Checksum of the header from the entry point's record on, without the file's own checksum."""
    pe = struct.unpack_from('<I', d, 60)[0]
    if d[:2] != b'MZ' or not 64 <= pe <= HEAD - 300 or d[pe:pe + 4] != b'PE\0\0': return 0
    return zlib.crc32(d[pe + 6:pe + 8] + d[pe + 20:pe + 22] + d[pe + 24:pe + 88] + bytes(4) + d[pe + 92:HEAD])

def sums(d, end): return [layout(d)] + [zlib.crc32(d[i:i + PART]) for i in range(HEAD, end, PART)]

def known(): return [int(v, 16) for v in re.findall(r'0x([0-9a-f]{8})u', PARTS.read_text(encoding='utf-8'))]

def compare(d, want=None):
    """(can it be used, the file offsets of the changed parts, what to say; empty for an unchanged copy)"""
    want = want or known()
    if len(d) == OLD: return False, [], 'This LED.exe is older than version 1.15b. Install the two official patches, 1.14b and then 1.15b, and try again.'
    if len(d) != SIZE: return False, [], f'This LED.exe is another version ({len(d):,} bytes). The remaster needs version 1.15b, {SIZE:,} bytes.'
    got = sums(d, HEAD + PART * (len(want) - 1))
    if got[0] != want[0]: return False, [0], 'This LED.exe has the size of version 1.15b, but is laid out differently. It is another version, a packed or a damaged copy.'
    diff = [HEAD + PART * i for i, (a, b) in enumerate(zip(got[1:], want[1:])) if a != b and (HEAD + PART * i, a) != OFFICIAL]
    if sum(o not in DATA for o in diff) > LIMIT: return False, diff, f'This LED.exe has the size of version 1.15b, but {len(diff)} of its {len(want) - 1} parts differ. It is another version or a damaged copy.'
    return True, diff, f'This LED.exe is version 1.15b with small changes ({len(diff)} of {len(want) - 1} parts). It should work, but has not been tested.' if diff else ''

def pick(game):
    """The copy to build from: LED.exe, or if a patch made another version of it, the kept copy or any backup in the folder that still is 1.15b.
    (its path or None, what to say)"""
    exe = game / 'LED.exe'; why = f'There is no LED.exe in {game}.'
    if exe.is_file():
        ok, _, why = compare(exe.read_bytes())
        if ok: return exe, why
    best = None
    for p in sorted(game.iterdir(), key=lambda p: (p.name.lower() != KEPT, p.name.lower())):
        if p == exe or not p.is_file() or p.stat().st_size != SIZE: continue
        ok, diff, _ = compare(p.read_bytes())
        if ok and (best is None or len(diff) < best[0]): best = len(diff), p
    if best: return best[1], f'LED.exe is not usable here, so {best[1].name} is used, which is version 1.15b.'
    return None, why + (' If you installed another patch, put the LED.exe from before it into this folder too, under any other name.' if exe.is_file() else '')

if __name__ == '__main__':
    d = Path(sys.argv[1]).read_bytes(); ok, diff, text = compare(d)
    print(text or 'This LED.exe is version 1.15b.')
    if diff: print('Changed parts: ' + ' '.join('%x:%08x' % (o, zlib.crc32(d[o:o + PART])) for o in diff))
    sys.exit(not ok)
