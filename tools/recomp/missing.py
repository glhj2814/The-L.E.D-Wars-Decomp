"""List functions absent from a Ghidra export, including never-called code found in gaps.
usage: missing.py LED.exe ghidra_export.c out.csv"""
import sys, re
from pe import PE, Code
pe = PE(sys.argv[1]); c = Code(pe)
have = {int(x, 16) for x in re.findall(r'^// \S+ @ ([0-9a-f]{8})', open(sys.argv[2], encoding='latin1').read(), re.M)}
live = {f for f in c.funcs if f in c.insn and not 0x429a60 <= f <= 0x429ab0}      # that range is GUID data
strings = [(m.start(), m.end()) for m in re.finditer(rb'[\x20-\x7e]{8,}\0', bytes(pe.img))]
ptrs = {pe.u32(r) for r in pe.relocs}
dead = set(); 
def covered():
    s = set(c.tslots)
    for a, i in c.insn.items(): s.update(range(a, a+i.size))
    return s
cov = covered(); a = pe.t0
while a < pe.t1:
    if a in cov or a in c.tslots or a in pe.relset: a += 1 if a not in pe.relset else 4; continue
    b = pe.img[a-pe.base]
    if b in (0, 0x90, 0xcc) or pe.img[a-pe.base:a-pe.base+2] in (b'\x8b\xc0', b'\x8d\x40', b'\x8b\xd2'): a += 1; continue
    # trial decode: must reach a ret/jmp through sane instructions
    p, n, ok = a, 0, False
    while pe.text(p) and n < 4000 and p not in cov:
        i = next(c.md.disasm(bytes(pe.img[p-pe.base:p-pe.base+16]), p), None)
        if i is None or i.mnemonic in ('in', 'out', 'insb', 'outsb', 'insd', 'outsd', 'arpl', 'bound', 'aaa', 'aas', 'daa', 'das', 'hlt', 'iretd', 'into', 'lds', 'retf', 'lcall', 'ljmp', 'cli', 'sti', 'salc', 'int1', 'popal'): break
        n += 1; p += i.size
        if i.mnemonic in ('ret', 'jmp'): ok = True; break
    if ok and n >= 3 and pe.img[a-pe.base] in (0x50,0x51,0x52,0x53,0x55,0x56,0x57,0x83,0x81,0x8b,0x89,0xa1,0x68,0x31,0xb8,0xe8,0x80,0x66,0xc7,0xba,0xbb,0xb9,0xd9,0xdb,0x3b,0x85,0x8d,0xa3,0x2e,0xc8,0x30,0x29,0x88,0x8a,0x3d,0x39,0xc6):
        nb = len(c.bad); before = set(c.funcs); c.trace([a]); dead.add(a); dead |= {f for f in c.funcs-before if f in c.insn}; cov = covered()
    else: a += 1
new = sorted((live | dead)-have)
# stack bytes popped by the callee, from its ret instructions
from recomp import Func
c.funcs |= dead
with open(sys.argv[3], 'w') as f:
    f.write('address,kind,stack_bytes,size\n')
    for x in new:
        fn = Func(c, x); r = [c.insn[y].operands[0].imm if c.insn[y].operands else 0 for y in fn.order if c.insn[y].mnemonic == 'ret']
        f.write('%08x,%s,%d,%d\n' % (x, 'reachable' if x in live else 'uncalled', max(r, default=0), sum(c.insn[y].size for y in fn.order)))
print('ghidra has', len(have), '| reachable missing', len([x for x in new if x in live]), '| uncalled missing', len([x for x in new if x not in live]), '| text still unexplained', pe.t1-pe.t0-len(cov))
