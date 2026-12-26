"""Writes a tiny 32-bit program that takes the place of LED.exe where no game is available (GitHub builds). Nothing in it comes from the game.
python tests/standin.py OUT.exe [STUBS.c]
It holds a short routine with loops, calls, a switch and flags that cross calls (tests/flow_test.c knows its result, 338), and one of each common
instruction shape for tests/insn_test.c. STUBS.c gets empty versions of the game functions that the native layer wraps."""
import os, re, struct, sys
BASE, TEXT, DATA, RELOC = 0x400000, 0x1000, 0x8000, 0x9000
code = bytearray(); labels = {}; fix = []; relocs = []          # fix: (place, label, relative)
def b(*v): code.extend(v)
def d(v): code.extend(struct.pack('<I', v & 0xffffffff))
def at(name): labels[name] = len(code)
def ref(name): relocs.append(len(code)); fix.append((len(code), name, False)); d(0)
def rel(name): fix.append((len(code), name, True)); d(0)

# ---- the routine: 10+9+...+1 = 55, doubled by a call from case 2 = 110, *3+7 through a pointer = 337, plus a carry set in another function = 338
b(0x31, 0xc0, 0xb9); d(10); at('loop'); b(0x01, 0xc8, 0x49, 0x0f, 0x85); rel('loop')
b(0xbb); d(2); b(0xff, 0x24, 0x9d); ref('table')
at('case0'); b(0x05); d(1000); b(0xe9); rel('done')
at('case1'); b(0x05); d(2000); b(0xe9); rel('done')
at('case2'); b(0xe8); rel('twice')
at('done'); b(0xba); ref('triple'); b(0xff, 0xd2); b(0xe8); rel('carry'); b(0x83, 0xd0, 0x00)          # adc eax, 0
b(0x83, 0xf8, 0x00, 0x0f, 0x84); rel('shapes')                  # never taken, but the translator follows it
b(0x50, 0x58, 0xc3)
at('twice'); b(0x01, 0xc0, 0xc3)
at('triple'); b(0x8d, 0x44, 0x40, 0x07, 0xc3)
at('carry'); b(0xf9, 0xc3)
while len(code) % 4: b(0xcc)
at('table'); [ref('case%d' % i) for i in range(3)]

# ---- instruction shapes. Memory operands: [ebx+12], [esi+edi*4+0x120], [ecx], [DATA]
MEMS = [(0x43, b'\x0c'), (0x84, b'\xbe\x20\x01\x00\x00'), (0x01, b''), (0x05, struct.pack('<I', BASE + DATA + 0x40))]
def forms(op, reg, tail=b'', regs=(1, 6), pre=b'', mem=True):
    if len(code) - max(labels.values()) > 200: n = 'part%d' % len(labels); b(0xe8); rel(n); b(0xc3); at(n)     # a new function now and then: a single huge one compiles slowly
    for r in regs: code.extend(pre + bytes(op) + bytes([0xc0 | reg << 3 | r]) + tail)
    for m, x in MEMS if mem else []: code.extend(pre + bytes(op) + bytes([m | reg << 3]) + x + tail)
at('shapes'); W = b'\x66'
for k in range(8):                                              # add or adc sbb and sub xor cmp
    for reg in (0, 2, 7):
        for o in (0, 1, 2, 3): forms([8 * k + o], reg, regs=(1, 3))
        forms([8 * k + 1], reg, pre=W); forms([8 * k + 3], reg, pre=W)
    b(8 * k + 4, 0x7f); b(8 * k + 5); d(0x12345678)
    forms([0x80], k, b'\x81', regs=(1, 6)); forms([0x81], k, b'\x21\x43\x65\x87'); forms([0x83], k, b'\xfb'); forms([0x81], k, b'\x34\x92', pre=W)
for r in (0, 1, 2, 3, 5, 6, 7): b(0x40 + r, 0x48 + r, 0x50 + r, 0x58 + r, 0x66, 0x40 + r, 0xb8 + r, 1, 2, 3, 4, 0x90)
for k in (0, 1): forms([0xfe], k); forms([0xff], k); forms([0xff], k, pre=W)
for k in (2, 3, 4, 5, 6, 7): forms([0xf6], k); forms([0xf7], k); forms([0xf7], k, pre=W)
forms([0xf6], 0, b'\x55'); forms([0xf7], 0, b'\x55\x55\x00\xff')
for o in (0x84, 0x85, 0x88, 0x89, 0x8a, 0x8b): [forms([o], reg) for reg in (0, 2, 6)]
for o in (0x89, 0x8b): forms([o], 2, pre=W)
forms([0xc6], 0, b'\x9c'); forms([0xc7], 0, b'\x01\x80\xff\x7f'); forms([0xc7], 0, b'\x01\x80', pre=W)
for o in (0x86, 0x87): forms([o], 3)
for o in (0xb6, 0xb7, 0xbe, 0xbf, 0xaf): forms([0x0f, o], 2)
forms([0x69], 2, b'\x11\x22\x03\x00'); forms([0x6b], 2, b'\xf3')
for k in (0, 1, 4, 5, 7):                                       # rol ror shl shr sar
    for n in (1, 5, 31): forms([0xc1], k, bytes([n]))
    forms([0xc0], k, b'\x03'); forms([0xd1], k); forms([0xd3], k); forms([0xd2], k, regs=(2, 6)); forms([0xc1], k, b'\x04', pre=W)
for o in (0xa4, 0xac): forms([0x0f, o], 2, b'\x07'); forms([0x0f, o + 1], 2, regs=(3, 6))
for k in range(16): forms([0x0f, 0x90 + k], 0)
forms([0x8d], 2, regs=()); b(0x99, 0x98, 0x66, 0x99, 0x66, 0x98, 0x9e, 0xf8, 0xf9, 0xf5)
b(0xa4, 0xa5, 0xaa, 0xab, 0xf3, 0xa4, 0xf3, 0xa5, 0xf3, 0xaa, 0xf3, 0xab, 0xae, 0xf2, 0xae, 0xf3, 0xae)
for k in range(8): forms([0xd8], k, regs=()); forms([0xdc], k, regs=())       # float and double arithmetic with memory
for o, k in ((0xd9, 0), (0xdd, 0), (0xdb, 0), (0xdf, 0), (0xdf, 5), (0xd9, 2), (0xd9, 3), (0xdd, 2), (0xdd, 3), (0xdb, 2), (0xdb, 3), (0xdf, 3), (0xdf, 7)): forms([o], k, regs=())
for k in (0, 1, 4, 5, 6, 7): b(0xd8, 0xc1 | k << 3, 0xdc, 0xc1 | k << 3, 0xde, 0xc1 | k << 3)
b(0xd9, 0xc9, 0xd9, 0xc1, 0xd9, 0xe0, 0xd9, 0xe1, 0xd9, 0xe8, 0xd9, 0xee, 0xd9, 0xfa, 0xd9, 0xfc, 0xde, 0xd9, 0xc3)

for place, name, relative in fix:
    v = labels[name] - place - 4 if relative else BASE + TEXT + labels[name]; struct.pack_into('<i' if relative else '<I', code, place, v)
assert len(code) < DATA - TEXT
pages = {}
for r in relocs: pages.setdefault((TEXT + r) & ~4095, []).append(0x3000 | (TEXT + r) & 4095)
rel_data = b''.join(struct.pack('<II', p, 8 + 2 * (len(v) + len(v) % 2)) + struct.pack('<%dH' % len(v), *v) + b'\0\0' * (len(v) % 2) for p, v in sorted(pages.items()))
pad = lambda x: bytes(x) + bytes(-len(x) % 512)
I = DATA + 0x100                                                # one import: ExitProcess
imports = struct.pack('<5I', I + 40, 0, 0, I + 56, I + 48) + bytes(20) + struct.pack('<4I', I + 72, 0, I + 72, 0) + b'KERNEL32.dll'.ljust(16, b'\0') + b'\0\0ExitProcess\0'
secs = [(b'.text', TEXT, pad(code), 0x60000020), (b'.data', DATA, pad(b'\x11' * 256 + imports), 0xc0000040), (b'.reloc', RELOC, pad(rel_data), 0x42000040)]
dirs = [(0, 0)] * 16; dirs[1] = (DATA + 0x100, 40); dirs[5] = (RELOC, len(rel_data))
opt = struct.pack('<HBB9I6H4I2H6I', 0x10b, 1, 0, 0x7000, 0x400, 0, TEXT, TEXT, DATA, BASE, 4096, 512, 4, 0, 0, 0, 4, 0, 0, 0xa000, 1024, 0, 2, 0, 1 << 20, 4096, 1 << 20, 4096, 0, 16) + b''.join(struct.pack('<II', *x) for x in dirs)
head = b'MZ' + bytes(58) + struct.pack('<I', 64) + b'PE\0\0' + struct.pack('<HHIIIHH', 0x14c, len(secs), 0, 0, 0, len(opt), 0x102) + opt; where = 1024; body = b''
for name, va, data, fl in secs: head += struct.pack('<8sIIIIIIHHI', name, len(data), va, len(data), where, 0, 0, 0, 0, fl); where += len(data); body += data
open(sys.argv[1], 'wb').write(head + bytes(1024 - len(head)) + body)
if len(sys.argv) > 2:
    src = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src'); need = set()
    for f in os.listdir(src): need |= set(re.findall(r'\borig_[0-9A-F]{8}\b', open(os.path.join(src, f), encoding='utf8').read()))
    open(sys.argv[2], 'w', newline='\n').write('#include "cpu.h"\n' + ''.join('void %s(Cpu *c) { trap(c, 0, "no game"); }\n' % n for n in sorted(need)))
