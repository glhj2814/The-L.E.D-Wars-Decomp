"""Minimal PE32 loader and whole-program code discovery for the L.E.D. Wars executable."""
import struct, collections, bisect
import capstone
from capstone import x86 as X

class PE:
    def __init__(self, path):
        d = self.data = open(path, 'rb').read()
        pe = struct.unpack_from('<I', d, 60)[0]
        if d[:2] != b'MZ' or d[pe:pe+4] != b'PE\0\0': raise SystemExit('not a PE file: ' + path)
        n, osz = struct.unpack_from('<H', d, pe+6)[0], struct.unpack_from('<H', d, pe+20)[0]
        o = pe+24
        self.base = struct.unpack_from('<I', d, o+28)[0]
        self.entry = self.base + struct.unpack_from('<I', d, o+16)[0]
        self.size = struct.unpack_from('<I', d, o+56)[0]
        self.img = bytearray(self.size + 0x1000); self.secs = []
        for i in range(n):
            s = o+osz+40*i
            vs, va, rs, rp = struct.unpack_from('<4I', d, s+8)
            if rp: self.img[va:va+rs] = d[rp:rp+rs]          # .bss has a size but no file data
            self.secs.append((d[s:s+8].rstrip(b'\0').decode('latin1'), self.base+va, max(vs, rs)))
        self.t0, self.t1 = self.secs[0][1], self.secs[0][1]+self.secs[0][2]
        self.dirs = [struct.unpack_from('<II', d, o+96+8*i) for i in range(16)]
        self.relocs = []; p, sz = self.dirs[5]; e = p+sz
        while p < e:
            pg, bs = struct.unpack_from('<II', self.img, p)
            if not bs: break
            for k in range((bs-8)//2):
                v = struct.unpack_from('<H', self.img, p+8+2*k)[0]
                if v >> 12 == 3: self.relocs.append(self.base+pg+(v & 4095))
            p += bs
        self.relset = set(self.relocs)
        self.imports = {}; p = self.dirs[1][0]
        z = lambda r: self.img[r:self.img.index(0, r)].decode('latin1')
        while True:
            a = struct.unpack_from('<5I', self.img, p)
            if not a[3]: break
            t, slot = a[0] or a[4], self.base+a[4]; dll = z(a[3]).lower()
            while True:
                v = struct.unpack_from('<I', self.img, t)[0]
                if not v: break
                self.imports[slot] = (dll, '#%d' % (v & 0xffff) if v >> 31 else z(v+2)); t += 4; slot += 4
            p += 20
    def u32(self, a): return struct.unpack_from('<I', self.img, a-self.base)[0]
    def text(self, a): return self.t0 <= a < self.t1

class Code:
    """Follows control flow from the entry point plus every relocated code pointer."""
    def __init__(self, pe):
        self.pe = pe; self.insn = {}; self.tables = {}; self.tslots = set()
        self.funcs = {pe.entry}; self.bad = []
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); self.md.detail = True
        self.trace([pe.entry])
        for r in pe.relocs:                     # function pointers held in initialised data
            v = pe.u32(r)
            if not pe.text(r) and pe.text(v): self.funcs.add(v); self.trace([v])
        while True:                             # function pointers used as immediates in reached code
            new = set()
            for i in list(self.insn.values()):
                for op in i.operands:
                    if op.type == X.X86_OP_IMM and i.mnemonic not in ('call',) and i.mnemonic[0] != 'j':
                        v = op.imm & 0xffffffff
                        if pe.text(v) and v not in self.funcs and v not in self.tslots and i.imm_offset and i.address+i.imm_offset in pe.relset: new.add(v)
            for i in list(self.insn.values()):  # function tables kept in the code section, read by mov/call
                for op in i.operands:
                    if op.type == X.X86_OP_MEM and i.mnemonic != 'jmp' and pe.text(op.mem.disp & 0xffffffff):
                        t = op.mem.disp & 0xffffffff
                        while t in pe.relset and pe.text(pe.u32(t)) and t not in self.insn:
                            self.tslots.add(t)
                            if pe.u32(t) not in self.funcs: new.add(pe.u32(t))
                            t += 4
            if not new: break
            self.funcs |= new; self.trace(list(new))
    def trace(self, work):
        pe = self.pe
        while work:
            a = work.pop()
            while pe.text(a) and a not in self.insn:
                i = next(self.md.disasm(bytes(pe.img[a-pe.base:a-pe.base+16]), a), None)
                if i is None: self.bad.append(a); break
                self.insn[a] = i; m = i.mnemonic
                if m == 'call' or m[0] == 'j' or m.startswith('loop'):
                    op = i.operands[0]
                    if op.type == X.X86_OP_IMM:
                        t = op.imm & 0xffffffff
                        if m == 'call': self.funcs.add(t)
                        work.append(t)
                    elif m == 'jmp' and op.type == X.X86_OP_MEM and (op.mem.index or op.mem.base and pe.text(op.mem.disp & 0xffffffff)):   # base only: register already scaled
                        self.table(i, op.mem.disp & 0xffffffff, work)
                if m in ('ret', 'retf', 'jmp', 'int3', 'hlt'): break
                a += i.size
    def table(self, i, t, work):
        pe = self.pe; skip = 0
        while t+4*skip not in pe.relset and skip < 64: skip += 1
        k, ents = skip, {}
        while t+4*k in pe.relset and pe.text(pe.u32(t+4*k)) and t+4*k not in self.insn:
            if k > skip and t+4*k in self.tables.values(): break
            ents[k] = pe.u32(t+4*k); self.tslots.add(t+4*k); k += 1
        self.tables[i.address] = t; self.__dict__.setdefault('entries', {})[i.address] = ents
        work.extend(ents.values())
