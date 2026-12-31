"""Is this LED.exe version 1.15b, as far as the build needs it? python tools/led_exe.py LED.exe
Copies differ in places that do not matter (dates in the header, icons and dialogs) or by a small patch, so the parts are compared one by one with
the checksums in launcher/led_parts.h. The list it prints holds nothing of the game itself. launcher/led_exe.c does the same for the launcher."""
import re, struct, sys, zlib
from pathlib import Path

SIZE, PART, HEAD, LIMIT = 394752, 512, 0x400, 40       # with more parts changed than LIMIT it is another version or a damaged file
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
    if len(d) != SIZE: return False, [], f'This LED.exe is another version ({len(d):,} bytes). The remaster needs version 1.15b, {SIZE:,} bytes.'
    got = sums(d, HEAD + PART * (len(want) - 1))
    if got[0] != want[0]: return False, [0], 'This LED.exe has the size of version 1.15b, but is laid out differently. It is another version, a packed or a damaged copy.'
    diff = [HEAD + PART * i for i, (a, b) in enumerate(zip(got[1:], want[1:])) if a != b]
    if len(diff) > LIMIT: return False, diff, f'This LED.exe has the size of version 1.15b, but {len(diff)} of its {len(want) - 1} parts differ. It is another version or a damaged copy.'
    return True, diff, f'This LED.exe is version 1.15b with small changes ({len(diff)} of {len(want) - 1} parts). It should work, but has not been tested.' if diff else ''

if __name__ == '__main__':
    d = Path(sys.argv[1]).read_bytes(); ok, diff, text = compare(d)
    print(text or 'This LED.exe is version 1.15b.')
    if diff: print('Changed parts: ' + ' '.join('%x:%08x' % (o, zlib.crc32(d[o:o + PART])) for o in diff))
    sys.exit(not ok)
