"""dis.py LED.exe start end [start end ...]: annotated disassembly"""
import sys
from pe import PE, Code
pe = PE(sys.argv[1]); c = Code(pe); a = [int(x, 16) for x in sys.argv[2:]]
for s, e in zip(a[::2], a[1::2]):
    print('---', hex(s))
    while s < e:
        i = c.insn.get(s)
        if not i: s += 1; continue
        t = i.op_str
        for o in i.operands:
            if o.type == 3 and (o.mem.disp & 0xffffffff) in pe.imports: t += '  ; ' + pe.imports[o.mem.disp & 0xffffffff][1]
        print('%x %s %s %s' % (s, bytes(i.bytes).hex(), i.mnemonic, t)); s += i.size
