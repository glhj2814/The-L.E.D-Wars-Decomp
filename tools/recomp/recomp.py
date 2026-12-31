"""Static recompiler: turns the player's own LED.exe (32-bit x86, Watcom) into portable C.

usage: recomp.py LED.exe OUTDIR [--parts N] [--insn-tests]

The generated C is derived from the game and must never be committed; it is made at build time.
"""
import sys, os, re, collections, zlib
from capstone import x86 as X
from pe import PE, Code

C, Z, S, O, P = 1, 2, 4, 8, 16
ALL = 31
FL = ((C, 'cf'), (Z, 'zf'), (S, 'sf'), (O, 'of'), (P, 'pf'))
CC = {  # condition -> (flags read, C expression)
    'o': (O, 'FOF'), 'no': (O, '!FOF'), 'b': (C, 'FCF'), 'ae': (C, '!FCF'), 'e': (Z, 'FZF'), 'ne': (Z, '!FZF'),
    'be': (C | Z, '(FCF|FZF)'), 'a': (C | Z, '!(FCF|FZF)'), 's': (S, 'FSF'), 'ns': (S, '!FSF'), 'p': (P, 'FPF'), 'np': (P, '!FPF'),
    'l': (S | O, '(FSF!=FOF)'), 'ge': (S | O, '(FSF==FOF)'), 'le': (Z | S | O, '(FZF|(FSF!=FOF))'), 'g': (Z | S | O, '!(FZF|(FSF!=FOF))')}
SEG = {X.X86_REG_ES, X.X86_REG_DS, X.X86_REG_SS, X.X86_REG_CS, X.X86_REG_FS, X.X86_REG_GS}
LOGIC = {'and': '&', 'or': '|', 'xor': '^', 'test': '&'}
SHIFTS = {'shl', 'sal', 'shr', 'sar', 'rol', 'ror', 'rcr', 'rcl', 'shld', 'shrd'}
PREFIXES = {0x26, 0x2e, 0x36, 0x3e, 0x64, 0x65, 0x66, 0x67, 0xf0, 0xf2, 0xf3}


class Unsupported(Exception): pass


def repeat(i):
    """0, 0xf2 or 0xf3. Read from the bytes: capstone omits F2 on movsd/stosd, where Watcom uses it as REP."""
    for b in i.bytes:
        if b in (0xf2, 0xf3): return b
        if b not in PREFIXES: break
    return 0


def shift_count(i):
    """Constant shift count, or None when it depends on CL."""
    ops = i.operands
    k = 2 if i.mnemonic in ('shld', 'shrd') else 1
    if len(ops) <= k: return 1
    return ops[k].imm & 31 if ops[k].type == X.X86_OP_IMM else None


def flag_info(i):
    """(must-define mask, use mask) of an instruction."""
    m = i.mnemonic; base = m.split()[-1]
    if m in ('add', 'sub', 'cmp', 'neg', 'and', 'or', 'xor', 'test', 'mul', 'imul', 'div', 'idiv'): return ALL, 0
    if m in ('adc', 'sbb'): return ALL, C
    if m in ('inc', 'dec'): return ALL & ~C, 0
    if m in ('rol', 'ror'): return (C | O if shift_count(i) else 0), 0
    if m in ('rcr', 'rcl'): return (C | O if shift_count(i) else 0), C
    if m in SHIFTS: return (ALL if shift_count(i) else 0), 0
    if m == 'sahf': return C | Z | S | P, 0
    if m in ('clc', 'stc'): return C, 0
    if m == 'cmc': return C, C
    if m == 'popfd': return ALL, 0
    if m == 'pushfd': return 0, ALL
    if base[:4] in ('scas', 'cmps'): return (0 if repeat(i) else ALL), 0
    if m[0] == 'j' and m not in ('jmp', 'jecxz', 'jcxz'): return 0, CC[m[1:]][0]
    if m.startswith('set'): return 0, CC[m[3:]][0]
    return 0, 0


class Emit:
    """Emits C for one instruction. `live` is the set of flags read later."""
    def __init__(self, code): self.code = code; self.pe = code.pe

    def ea(self, i, op):
        m = op.mem; t = []
        if m.segment == X.X86_REG_FS: t.append('c->fs')
        if m.segment == X.X86_REG_GS: raise Unsupported('gs')
        if m.base: t.append(i.reg_name(m.base).upper())
        if m.index: t.append(i.reg_name(m.index).upper() + ('*%d' % m.scale if m.scale > 1 else ''))
        d = m.disp & 0xffffffff
        if d or not t: t.append('0x%xu' % d)
        return '+'.join(t)

    def rd(self, i, op, size=None):
        sz = size or op.size
        if op.type == X.X86_OP_REG: return i.reg_name(op.reg).upper()
        if op.type == X.X86_OP_IMM: return '0x%xu' % (op.imm & ((1 << 8*sz)-1))
        return 'M%d(%s)' % (sz*8, self.ea(i, op))

    def wr(self, i, op, e):
        if op.type == X.X86_OP_REG: return '%s=%s;' % (i.reg_name(op.reg).upper(), e)
        return 'M%d(%s)=%s;' % (op.size*8, self.ea(i, op), e)

    @staticmethod
    def zsp(live, r, bits):
        o = ''
        if live & Z: o += 'FZF=(%s==0);' % r
        if live & S: o += 'FSF=(%s>>%d);' % (r, bits-1)
        if live & P: o += 'FPF=parity8(%s);' % r
        return o

    def insn(self, i, live):
        m = i.mnemonic; ops = i.operands; base = m.split()[-1]
        rd, wr = (lambda k: self.rd(i, ops[k])), (lambda k, e: self.wr(i, ops[k], e))
        b = ops[0].size*8 if ops else 32
        T, ST = 'u%d' % b, 's%d' % b
        seg = [op for op in ops if op.type == X.X86_OP_REG and op.reg in SEG]
        if any(op.type == X.X86_OP_REG and op.reg in SEG for op in ops):
            if m == 'push': return 'PUSH(0x2bu);'
            if m == 'pop': return 'ESP+=4;'
            if m == 'mov' and ops[0].reg in SEG: return ';'
            if m == 'mov': return wr(0, '0x2bu')
            raise Unsupported('segment')
        op0 = next((x for x in i.bytes if x not in PREFIXES), 0)
        if 0xd8 <= op0 <= 0xdf: return self.x87(i)
        if m == 'mov':
            return wr(0, rd(1))
        if m == 'push':
            v = rd(0) if ops[0].type != X.X86_OP_IMM else '0x%xu' % (ops[0].imm & 0xffffffff)
            if ops[0].size == 2 and ops[0].type != X.X86_OP_IMM: return '{u16 t=%s;ESP-=2;M16(ESP)=t;}' % rd(0)
            return '{u32 t=%s;PUSH(t);}' % v
        if m == 'pop':
            if ops[0].size == 2: return '{u16 t=M16(ESP);ESP+=2;%s}' % wr(0, 't')
            return '{u32 t=M32(ESP);ESP+=4;%s}' % wr(0, 't')
        if m == 'lea': return wr(0, '(%s)(%s)' % (T, self.ea(i, ops[1])))
        if m in ('add', 'sub', 'cmp', 'adc', 'sbb'):
            sub = m != 'add' and m != 'adc'; cin = m in ('adc', 'sbb')
            o = '{%s a=%s,b=%s,r=(%s)(a%sb%s);' % (T, rd(0), rd(1), T, '-' if sub else '+', ('-FCF' if sub else '+FCF') if cin else '')
            if live & C:
                if cin: o += 'FCF=' + ('((u64)a<(u64)b+FCF);' if sub else '(u32)(((u64)a+b+FCF)>>%d);' % b)
                else: o += 'FCF=(a<b);' if sub else 'FCF=(r<a);'
            if live & O: o += 'FOF=((%s)>>%d)&1;' % ('(a^b)&(a^r)' if sub else '(a^r)&(b^r)', b-1)
            o += self.zsp(live, 'r', b)
            return o + (wr(0, 'r') if m != 'cmp' else '') + '}'
        if m in LOGIC:
            if m == 'xor' and rd(0) == rd(1) and ops[0].type == X.X86_OP_REG and not live: return wr(0, '0')
            o = '{%s r=(%s)(%s%s%s);' % (T, T, rd(0), LOGIC[m], rd(1))
            if live & C: o += 'FCF=0;'
            if live & O: o += 'FOF=0;'
            return o + self.zsp(live, 'r', b) + (wr(0, 'r') if m != 'test' else '') + '}'
        if m in ('inc', 'dec'):
            o = '{%s r=(%s)(%s%s1);' % (T, T, rd(0), '+' if m == 'inc' else '-')
            if live & O: o += 'FOF=(r==(%s)%s);' % (T, '1u<<%d' % (b-1) if m == 'inc' else '((1u<<%d)-1)' % (b-1)) if m == 'dec' else 'FOF=(r==(%s)(1u<<%d));' % (T, b-1)
            return o + self.zsp(live, 'r', b) + wr(0, 'r') + '}'
        if m == 'neg':
            o = '{%s a=%s,r=(%s)(0-a);' % (T, rd(0), T)
            if live & C: o += 'FCF=(a!=0);'
            if live & O: o += 'FOF=(r==(%s)(1u<<%d));' % (T, b-1)
            return o + self.zsp(live, 'r', b) + wr(0, 'r') + '}'
        if m == 'not': return wr(0, '(%s)~%s' % (T, rd(0)))
        if m in SHIFTS: return self.shift(i, live, b, T, ST)
        if m == 'imul':
            if len(ops) == 1:
                if b == 32: return '{s64 p=(s64)(s32)EAX*(s32)%s;EAX=(u32)p;EDX=(u32)((u64)p>>32);%s}' % (rd(0), self.co(live, 'p!=(s32)p'))
                if b == 16: return '{s32 p=(s32)(s16)AX*(s16)%s;AX=(u16)p;DX=(u16)((u32)p>>16);%s}' % (rd(0), self.co(live, 'p!=(s16)p'))
                return '{s32 p=(s32)(s8)AL*(s8)%s;AX=(u16)p;%s}' % (rd(0), self.co(live, 'p!=(s8)p'))
            a, d = (0, 1) if len(ops) == 2 else (1, 2)
            return '{s64 p=(s64)(%s)%s*(%s)%s;%s%s}' % (ST, rd(a), ST, rd(d), self.co(live, 'p!=(%s)p' % ST), wr(0, '(%s)p' % T))
        if m == 'mul':
            if b == 32: return '{u64 p=(u64)EAX*%s;EAX=(u32)p;EDX=(u32)(p>>32);%s}' % (rd(0), self.co(live, 'EDX!=0'))
            if b == 16: return '{u32 p=(u32)AX*%s;AX=(u16)p;DX=(u16)(p>>16);%s}' % (rd(0), self.co(live, 'DX!=0'))
            return '{u32 p=(u32)AL*%s;AX=(u16)p;%s}' % (rd(0), self.co(live, 'AH!=0'))
        if m in ('div', 'idiv'): return '%s%d(c,%s,0x%xu);' % (m, b, rd(0), i.address)
        if m == 'cdq': return 'EDX=(u32)((s32)EAX>>31);'
        if m == 'cwde': return 'EAX=(u32)(s32)(s16)AX;'
        if m == 'cbw': return 'AX=(u16)(s16)(s8)AL;'
        if m == 'cwd': return 'DX=(u16)((s16)AX>>15);'
        if m == 'movsx': return wr(0, '(%s)(s%d)%s' % (T, ops[1].size*8, rd(1)))
        if m == 'movzx': return wr(0, rd(1))
        if m == 'xchg': return '{%s t=%s;%s%s}' % (T, rd(0), wr(0, rd(1)), wr(1, 't')) if ops[0].type == X.X86_OP_REG and ops[1].type == X.X86_OP_REG else self.xchgm(i, T)
        if m.startswith('set'): return wr(0, '(u8)(%s)' % CC[m[3:]][1])
        if base[:4] in ('movs', 'stos', 'scas', 'cmps', 'lods') and base[4:] in 'bwd':
            n = {'b': 1, 'w': 2, 'd': 4}[base[4:]]; rep = repeat(i)
            if 0x67 in i.prefix or 0x64 in i.prefix: raise Unsupported('string prefix')
            if base[:4] in ('scas', 'cmps'): return '%s%s(c,%d%s);' % ('rep_' if rep else '', base[:4], n, (',%d' % (0 if rep == 0xf2 else 1)) if rep else '')
            return '%s%s(c,%d);' % ('rep_' if rep else '', base[:4], n)
        if m == 'cld': return 'c->df=0;'
        if m == 'std': return 'c->df=1;'
        if m == 'clc': return 'FCF=0;'
        if m == 'stc': return 'FCF=1;'
        if m == 'cmc': return 'FCF=!FCF;'
        if m == 'sahf': return 'FCF=AH&1;FPF=(AH>>2)&1;FZF=(AH>>6)&1;FSF=(AH>>7)&1;'
        if m in ('nop', 'wait'): return ';'
        if m == 'leave': return 'ESP=EBP;EBP=M32(ESP);ESP+=4;'
        if m == 'enter' and ops[1].imm == 0: return 'PUSH(EBP);EBP=ESP;ESP-=0x%xu;' % ops[0].imm
        if m == 'les': return '{u32 t=%s;%s}' % ('M32(%s)' % self.ea(i, ops[1]), wr(0, 't'))
        if m == 'pushal': return '{u32 t=ESP;PUSH(EAX);PUSH(ECX);PUSH(EDX);PUSH(EBX);PUSH(t);PUSH(EBP);PUSH(ESI);PUSH(EDI);}'
        raise Unsupported(m)

    def co(self, live, e):
        return ('{u32 f=(%s);%s%s}' % (e, 'FCF=f;' if live & C else '', 'FOF=f;' if live & O else '')) if live & (C | O) else ''

    def xchgm(self, i, T):
        a, b = i.operands; r, m = (a, b) if a.type == X.X86_OP_REG else (b, a)
        return '{u32 e=%s;%s t=M%d(e);M%d(e)=%s;%s}' % (self.ea(i, m), T, m.size*8, m.size*8, self.rd(i, r), self.wr(i, r, 't'))

    def shift(self, i, live, b, T, ST):
        m = i.mnemonic; ops = i.operands; n = shift_count(i); rd0 = self.rd(i, ops[0])
        if n == 0: return ';'
        cnt = 'u32 n=%s;' % ('CL&31' if n is None else str(n)); W = lambda e: self.wr(i, ops[0], e)
        o = '{%s' % cnt + ('if(n)' if n is None else '') + '{%s a=%s,r;' % (T, rd0)
        if m in ('shl', 'sal'):
            o += 'r=(%s)((u64)a<<n);' % T
            if live & C: o += 'FCF=(u32)(((u64)a<<n)>>%d)&1;' % b
            if live & O: o += 'FOF=(r>>%d)^((u32)(((u64)a<<n)>>%d)&1);' % (b-1, b)
        elif m == 'shr':
            o += 'r=(%s)(a>>n);' % T
            if live & C: o += 'FCF=(a>>(n-1))&1;'
            if live & O: o += 'FOF=a>>%d;' % (b-1)
        elif m == 'sar':
            o += 'r=(%s)((%s)a>>n);' % (T, ST)
            if live & C: o += 'FCF=((%s)a>>(n-1))&1;' % ST
            if live & O: o += 'FOF=0;'
        elif m in ('rol', 'ror'):
            o += 'u32 k=n&%d;r=k?(%s)((a%sk)|(a%s(%d-k))):a;' % (b-1, T, *(('<<', '>>') if m == 'rol' else ('>>', '<<')), b)
            if live & C: o += 'FCF=%s;' % ('r&1' if m == 'rol' else 'r>>%d' % (b-1))
            if live & O: o += 'FOF=%s;' % ('(r>>%d)^(r&1)' % (b-1) if m == 'rol' else '((r>>%d)^(r>>%d))&1' % (b-1, b-2))
            return o + W('r') + '}}'
        elif m in ('rcr', 'rcl'):
            if m == 'rcr': o += 'r=a;while(n--){u32 k=r&1;r=(%s)((r>>1)|(FCF<<%d));FCF=k;}FOF=((r>>%d)^(r>>%d))&1;' % (T, b-1, b-1, b-2)
            else: o += 'r=a;while(n--){u32 k=(r>>%d)&1;r=(%s)((r<<1)|FCF);FCF=k;}FOF=(r>>%d)^FCF;' % (b-1, T, b-1)
            return o + W('r') + '}}'
        else:
            if b != 32: raise Unsupported(m)
            s = self.rd(i, ops[1])
            if m == 'shld': o += 'u32 s=%s;r=(a<<n)|(s>>(32-n));' % s + ('FCF=(a>>(32-n))&1;' if live & C else '')
            else: o += 'u32 s=%s;r=(a>>n)|(s<<(32-n));' % s + ('FCF=(a>>(n-1))&1;' if live & C else '')
            if live & O: o += 'FOF=(a^r)>>31;'
        return o + self.zsp(live, 'r', b) + W('r') + '}}'

    def x87(self, i):
        by = bytes(i.bytes)
        while by[0] in PREFIXES: by = by[1:]
        op, mr = by[0], by[1]; r = (mr >> 3) & 7; k = mr & 7; e = None
        A = ('ST(0)=ST(0)+%s;', 'ST(0)=ST(0)*%s;', 'fcom(c,ST(0),%s);', 'fcom(c,ST(0),%s);FPOP();',
             'ST(0)=ST(0)-%s;', 'ST(0)=%s-ST(0);', 'ST(0)=ST(0)/%s;', 'ST(0)=%s/ST(0);')
        if mr < 0xc0:
            mem = next(o for o in i.operands if o.type == X.X86_OP_MEM); e = self.ea(i, mem)
            src = {0xd8: 'F32(%s)', 0xda: '(double)(s32)M32(%s)', 0xdc: 'F64(%s)', 0xde: '(double)(s16)M16(%s)'}.get(op)
            if src: return A[r] % (src % e)
            t = {(0xd9, 0): 'fpush(c,F32(%s));', (0xd9, 2): 'F32(%s)=tofloat(c,ST(0));', (0xd9, 3): 'F32(%s)=tofloat(c,ST(0));FPOP();',
                 (0xd9, 5): 'c->fcw=M16(%s);', (0xd9, 7): 'M16(%s)=c->fcw;',
                 (0xdb, 0): 'fpush(c,(double)(s32)M32(%s));', (0xdb, 2): 'M32(%s)=fist32(c);', (0xdb, 3): 'M32(%s)=fist32(c);FPOP();',
                 (0xdb, 5): 'fld80(c,%s);', (0xdb, 7): 'fstp80(c,%s);',
                 (0xdd, 0): 'fpush(c,F64(%s));', (0xdd, 2): 'F64(%s)=ST(0);', (0xdd, 3): 'F64(%s)=ST(0);FPOP();',
                 (0xdd, 4): 'frstor(c,%s);', (0xdd, 6): 'fnsave(c,%s);', (0xdd, 7): 'M16(%s)=FSW();',
                 (0xdf, 0): 'fpush(c,(double)(s16)M16(%s));', (0xdf, 2): 'M16(%s)=fist16(c);', (0xdf, 3): 'M16(%s)=fist16(c);FPOP();',
                 (0xdf, 5): 'fpush(c,(double)(s64)M64(%s));', (0xdf, 7): 'M64(%s)=fist64(c);FPOP();'}.get((op, r))
            if not t: raise Unsupported('x87 mem %x/%d' % (op, r))
            return t % e
        s = 'ST(%d)' % k
        if op == 0xd8: return A[r] % s
        if op in (0xdc, 0xde) and r not in (2, 3):
            f = {0: '{0}={0}+ST(0);', 1: '{0}={0}*ST(0);', 4: '{0}=ST(0)-{0};', 5: '{0}={0}-ST(0);', 6: '{0}=ST(0)/{0};', 7: '{0}={0}/ST(0);'}[r].format(s)
            return f + ('FPOP();' if op == 0xde else '')
        if op == 0xde and mr == 0xd9 or op == 0xda and mr == 0xe9: return 'fcom(c,ST(0),ST(1));FPOP();FPOP();'
        if op == 0xd9:
            if r == 0: return '{double t=%s;fpush(c,t);}' % s
            if r == 1: return '{double t=ST(0);ST(0)=%s;%s=t;}' % (s, s)
            t = {0xd0: ';', 0xe0: 'ST(0)=-ST(0);', 0xe1: 'ST(0)=fabs(ST(0));', 0xe4: 'fcom(c,ST(0),0.0);', 0xe5: 'fxam(c);',
                 0xe8: 'fpush(c,1.0);', 0xe9: 'fpush(c,3.32192809488736234787);', 0xea: 'fpush(c,1.44269504088896340736);',
                 0xeb: 'fpush(c,3.14159265358979323846);', 0xec: 'fpush(c,0.30102999566398119521);', 0xed: 'fpush(c,0.69314718055994530942);',
                 0xee: 'fpush(c,0.0);', 0xf0: 'ST(0)=exp2(ST(0))-1.0;', 0xf1: 'ST(1)=ST(1)*log2(ST(0));FPOP();',
                 0xf2: 'ST(0)=tan(ST(0));c->fcc&=~0x400;fpush(c,1.0);', 0xf3: 'ST(1)=atan2(ST(1),ST(0));FPOP();',
                 0xf8: 'fprem(c);', 0xfa: 'ST(0)=sqrt(ST(0));', 0xfc: 'ST(0)=frnd(c,ST(0));', 0xfd: 'ST(0)=ldexp(ST(0),(int)ST(1));',
                 0xfe: 'ST(0)=sin(ST(0));c->fcc&=~0x400;', 0xff: 'ST(0)=cos(ST(0));c->fcc&=~0x400;'}.get(mr)
            if t: return t
        if op == 0xdb and mr == 0xe2: return ';'
        if op == 0xdb and mr == 0xe3: return 'fninit(c);'
        if op == 0xdd:
            if r == 0: return ';'
            if r == 2: return '%s=ST(0);' % s
            if r == 3: return '%s=ST(0);FPOP();' % s
            if r == 4: return 'fcom(c,ST(0),%s);' % s
            if r == 5: return 'fcom(c,ST(0),%s);FPOP();' % s
        if op == 0xdf and mr == 0xe0: return 'AX=FSW();'
        raise Unsupported('x87 %x %x' % (op, mr))


class Func:
    def __init__(self, code, entry):
        self.entry = entry; self.addrs = set(); self.labels = set(); work = [entry]; ins = code.insn
        self.succ = {}
        while work:
            a = work.pop()
            while a not in self.addrs:
                i = ins.get(a)
                if i is None: break
                self.addrs.add(a); m = i.mnemonic; nx = a+i.size; sc = []
                def edge(t):
                    if t != entry and t in code.funcs: return
                    sc.append(t); self.labels.add(t); work.append(t)
                if m == 'jmp':
                    op = i.operands[0]
                    if op.type == X.X86_OP_IMM: edge(op.imm & 0xffffffff)
                    elif a in code.tables:
                        for t in set(code.entries[a].values()): edge(t)
                    self.succ[a] = sc; break
                if m in ('ret', 'retf', 'int3', 'hlt'): self.succ[a] = sc; break
                if m[0] == 'j' or m.startswith('loop'): edge(i.operands[0].imm & 0xffffffff)
                if nx in code.funcs and nx != entry: self.succ[a] = sc; break
                sc.append(nx); self.succ[a] = sc; a = nx
        self.order = sorted(self.addrs)
        self.out = {}

    def liveness(self, code, retlive, inlive):
        """Backward flag liveness. Returns the entry live-in mask and flags wanted from callees."""
        lin = {}; wants = {}; changed = True
        info = {}
        for a in self.order:
            i = code.insn[a]; d, u = flag_info(i); m = i.mnemonic
            if m == 'call':
                t = i.operands[0]; t = t.imm & 0xffffffff if t.type == X.X86_OP_IMM else None
                d, u = ALL, inlive.get(t, 0)
            info[a] = (d, u, m)
        mine = retlive.get(self.entry, 0)
        while changed:
            changed = False
            for a in reversed(self.order):
                d, u, m = info[a]; lo = 0
                for s in self.succ[a]: lo |= lin.get(s, 0)
                if m == 'ret': lo |= mine
                i = code.insn[a]
                if m == 'jmp' or not self.succ[a] or a+i.size in code.funcs or m[0] == 'j':     # tail transfers
                    ts = [i.operands[0].imm & 0xffffffff] if (m[0] == 'j') and i.operands[0].type == X.X86_OP_IMM else []
                    if m not in ('jmp', 'ret') : ts.append(a+i.size)
                    for t in ts:
                        if t in code.funcs and t != self.entry:
                            lo |= inlive.get(t, 0)
                            if mine: wants[t] = wants.get(t, 0) | mine
                self.out[a] = lo
                if m == 'call' and lo:
                    t = i.operands[0]
                    if t.type == X.X86_OP_IMM: t = t.imm & 0xffffffff; wants[t] = wants.get(t, 0) | lo
                li = u | (lo & ~d)
                if li != lin.get(a, 0): lin[a] = li; changed = True
        return lin.get(self.entry, 0), wants


def recompile(pe, code, outdir, parts):
    em = Emit(code); funcs = {f: Func(code, f) for f in sorted(code.funcs) if f in code.insn}
    retlive, inlive = {}, {}
    todo = set(funcs)
    while todo:                                    # interprocedural fixpoint: flags crossing calls
        ch = False
        for f in funcs.values():
            li, w = f.liveness(code, retlive, inlive)
            if li != inlive.get(f.entry, 0): inlive[f.entry] = li; ch = True
            for t, x in w.items():
                if retlive.get(t, 0) | x != retlive.get(t, 0): retlive[t] = retlive.get(t, 0) | x; ch = True
        if not ch: break
    hots = []; chunks = [[] for _ in range(parts)]; load = [0]*parts; unsup = collections.Counter()
    for f in sorted(funcs.values(), key=lambda f: -len(f.order)):
        text = emit_func(f, code, em, unsup)
        if f.entry in HOT: assert f.entry not in HOOKS; hots.append(hot(text)); continue
        k = load.index(min(load)); load[k] += len(f.order); chunks[k].append(text)
    os.makedirs(outdir, exist_ok=True)
    def save(name, text):
        p = os.path.join(outdir, name)
        if not os.path.exists(p) or open(p).read() != text: open(p, 'w', newline='\n').write(text)
    for k, ch in enumerate(chunks): save('code%02d.c' % k, '#include "cpu.h"\n#include "funcs.h"\n' + '\n'.join(ch))
    save('hot.c', '#include "cpu.h"\n#include "hot.h"\n#include "funcs.h"\n' + '\n'.join(hots))
    save('funcs.h', ''.join('void f_%08X(Cpu*c);\n' % f for f in funcs))
    save('table.c', '#include "cpu.h"\n#include "funcs.h"\nconst FuncEntry g_funcs[]={\n' + ''.join('{0x%xu,f_%08X},\n' % (f, f) for f in funcs) + '};\nconst int g_nfuncs=%d;\nconst u32 g_entry=0x%xu,g_led_crc=0x%08xu;\n' % (len(funcs), pe.entry, zlib.crc32(pe.data)))
    save('imports.c', '#include "cpu.h"\nconst ImportEntry g_imports[]={\n' + ''.join('{0x%xu,"%s","%s"},\n' % (s, d, n) for s, (d, n) in sorted(pe.imports.items())) + '};\nconst int g_nimports=%d;\n' % len(pe.imports))
    print('functions %d, instructions %d, unsupported %s' % (len(funcs), sum(len(f.order) for f in funcs.values()), dict(unsup)))
    print('flags returned by functions:', {hex(k): v for k, v in retlive.items()}, 'flags taken:', {hex(k): v for k, v in inlive.items() if v})


# Functions the native layer wraps: calls go to hook_ADDR in src/settings_ui.c, which can call the original as orig_ADDR.
HOOKS = {0x416cec, 0x416b78, 0x4398bc, 0x428f38, 0x4435d8,    # smooth.c
         0x43d748, 0x43f730, 0x43143c, 0x43f544, 0x43cdf4, 0x43cf34, 0x43cfd0, 0x4121ac, 0x409b64, 0x409e74, 0x4362a0, 0x42d3a8, 0x4418E0, 0x4167E0, 0x416e0c, 0x425cac, 0x436120, 0x4144c8, 0x41b6e0, 0x40fdd0, 0x40fec0, 0x43850c, 0x406f94, 0x4154b0, 0x415528, 0x431864, 0x410d34}    # rts.c, ai.c, pact.c, spy.c ...
# The same for src/hdart.c, which notes what is drawn: blitters, unpacking of sprites, start of a mission frame, briefing, credits, .PCX loading.
HOOKS |= {0x4379a0, 0x4097e4}      # field.c, econ.c
HOOKS |= {0x43e5e8, 0x4280e4}      # sub.c, people.c
HOOKS |= {0x408be4, 0x42a3b4}      # net_test.c
HOOKS |= {0x40ee4c}      # net_test.c
HOOKS |= {0x42d38c}      # tutorial.c
if os.environ.get('LEDWARS_POISON_BUILD'): HOOKS |= {0x444599}      # net_test.c, only in the test program that looks for numbers the original never sets
HOOKS |= {0x4417b0, 0x441854}      # fx.c
HOOKS |= {0x41205c, 0x4452bf, 0x4452e9, 0x4452cd, 0x4452c6, 0x4452d4, 0x445328, 0x445321, 0x4452f0, 0x448dd0, 0x415078, 0x4485b0, 0x448633, 0x44869f, 0x448726, 0x4487b7, 0x448908, 0x448a4d, 0x448ba1, 0x4164d0, 0x4334f8, 0x433f54, 0x40c354, 0x418d14, 0x42d7b8, 0x42d6b8, 0x430810, 0x430984}

# Places where the game assumes a screen 640 wide (20 tiles, 160 groups of 4 pixels): use its own screen width variable instead.
PATCH = {0x40fe8e: 'ECX=M32(0x45859cu)>>2;', 0x40ff78: 'ECX=M32(0x45859cu)>>2;', 0x4165ea: 'DH=M8(ESI+EAX+(M32(0x45859cu)>>5));', 0x4165ee: 'ESI+=M32(0x45859cu)>>5;', 0x433612: 'EBX=ESI+(M32(0x45859cu)>>5);',
         0x4342dc: 'page_copy(c);', 0x40c3a9: 'page_copy(c);',     # the briefing and the credits copy a picture of 640x480 into a wider one
# How far the view may go. Units cannot enter the outermost tiles, and a big one on the last free tile ends 16 pixels before the edge of the map. The
# original stopped 32 short, which cut it off; the very edge shows ground that nobody can reach. At the bottom there is room for the health bars.
         0x41756d: '{s32 v=(s32)M32(0x458484u),h=(s32)(M32(0x4585d4u)*32-M32(0x45859cu))-16;if(v>h)v=h;if(v<16)v=h<16?0:16;M32(0x458484u)=(u32)v;}',
         0x4175b1: '{s32 v=(s32)M32(0x458488u),h=(s32)(M32(0x4585d8u)*32-M32(0x4585a0u))-4;if(v>h)v=h;if(v<16)v=h<16?0:16;M32(0x458488u)=(u32)v;}',
# The same edge for the jumps to the last attack, the constructor and a click on the minimap.
         0x430e5a: 'EAX=ECX;', 0x430e99: 'EAX=ECX;', 0x430f21: 'EDX=ECX;', 0x430f5b: 'EAX=ECX;', 0x4184bf: ';', 0x418515: ';', 0x4186d0: ';', 0x41871d: ';', 0x41828f: ';', 0x4182db: ';', 0x41832b: ';', 0x418377: ';', 0x4172ce: ';', 0x41731f: ';', 0x417367: ';', 0x4173b6: ';', 0x4184d1: 'EAX=0;', 0x418527: 'EAX=0;', 0x430e6c: 'EAX=0;', 0x430eab: 'EAX=0;'}

# The pixel loops of the blitters and of the copy to the screen: src/cpu.h does all turns but the last at once.
BULK = {0x40fe93: 'bulk_copy(c,4);', 0x44861d: 'bulk_copy(c,1);', 0x44870c: 'bulk_holes(c,0);', 0x44879e: 'bulk_holes(c,1);', 0x448833: 'bulk_unit(c,1);', 0x448987: 'bulk_unit(c,-1);'}
# Cell numbers of more than 16 bits, src/cells.c.
WIDE = {0x4014ac: 'ECX=(ECX-M32(0x4585e8u))/0x1au;',
        0x4014b0: ';',
        0x4019ad: 'EDX=cell_get(ESI,0x18u);',
        0x4019c4: 'EDX=cell_get(ESI,0x18u);',
        0x401a77: 'EDI*=M32(0x4585d4u);',
        0x401a85: 'cell_set(ESI,0x252u,EAX);',
        0x401aa9: 'EDI*=M32(0x4585d4u);',
        0x401ab7: 'cell_set(ESI,0x252u,EAX);',
        0x401abe: 'cell_set(ESI,0x1au,EAX);',
        0x401b2b: 'EAX*=M32(0x4585d4u);',
        0x401b3e: 'cell_set(ESI,0x252u,EDX);',
        0x401b68: 'EBX=M32(0x4585d4u);',
        0x401b7c: 'cell_set(ESI,0x252u,EDX);',
        0x401bea: 'ECX=cell_near(M16(EDX+EAX*2),ESI);',
        0x401c3d: 'EDX=cell_get(ESI,0x1au);',
        0x401c54: 'EDX=cell_get(ESI,0x1au);',
        0x401d66: 'EDX=M32(0x4585d4u);',
        0x401d7a: 'cell_set(ESI,0x252u,EDX);',
        0x401db9: 'EDI=M32(0x4585d4u);',
        0x401dcd: 'cell_set(ESI,0x252u,EDX);',
        0x401edc: 'EBX=cell_near(M16(EDX+EAX*2),ECX);',
        0x401f1c: 'EBX=cell_near(M16(EDX+EAX*2),ECX);',
        0x402029: 'ESI*=M32(0x4585d4u);',
        0x402033: 'cell_set(ECX,0x1au,EDI);',
        0x402037: 'cell_set(ECX,0x252u,EDI);',
        0x40203e: 'cell_set(ECX,0x18u,EDI);',
        0x4163b2: 'work_set(EDX,EAX);',
        0x4164a1: 'work_set(EDX,EAX);',
        0x41e6f8: 'EDX=work_get(EDX);',
        0x41e700: ';',
        0x41e71a: 'EDX=work_get(EDX);',
        0x41e71e: ';',
        0x41e88d: 'work_set(EBX,EAX);',
        0x41e97f: 'work_set(EBX,EAX);',
        0x41ea20: 'work_set(EBX,EAX);',
        0x425f91: 'ECX=order_cell(EAX,0);',
        0x425fb5: 'ECX=order_cell(EAX,1);',
        0x4264ae: 'ECX=order_cell(EBP,2);',
        0x426509: 'ECX=order_cell(EBP,2);',
        0x4265bc: 'ECX=order_cell(EBP,2);',
        0x426664: 'ECX=order_cell(EBP,2);',
        0x42719e: 'ECX=order_cell(ESI,1);',
        0x4273b9: 'EAX=order_cell(EBX,1);',
        0x4273e4: 'ECX=order_cell(EBX,1);',
        0x427417: 'ECX=order_cell(EBX,1);',
        0x42745e: 'ECX=order_cell(EBX,1);',
        0x4274d5: 'EBX=order_cell(ECX,1);',
        0x42811d: 'EAX=M32(EDX)&0xffffu;',
        0x43273b: 'EDX=work_get(EDX);',
        0x432743: ';',
        0x43275d: 'EDX=work_get(EDX);',
        0x432761: ';',
        0x4329e2: 'work_set(ECX,EAX);',
        0x435a72: 'EBX=cell_get(EAX,0x252u);',
        0x43747b: 'EDI=EAX+M32(0x4585d4u);',
        0x437482: 'M16(EDX+0x48ff56u)=(u16)EAX;M32(EDX+0x48ff58u)=EAX;',
        0x4374a4: 'EDI=M32(EDX+0x48ff58u);',
        0x43752a: 'ECX=cell_row(M16(EAX+0x48ff54u),(s16)M16(EAX+0x48ff52u)/32);',
        0x43753a: 'ECX=cell_row(M16(EAX+0x48ff56u),(s16)M16(EAX+0x48ff52u)/32);',
        0x437fe2: 'work_set(EDX,EAX);',
        0x4395c9: 'cell_set(ESI,0x252u,cell_get(ESI,0x18u));'}
PATCH.update(WIDE)
# The sorted list of the way finding without walking along it, src/way.c. [ESP+0xc] is the side that searches.
WAY = {0x40142f: 'M32(ECX+0x12u)=0x0u;way_first(M32(ESP+0xcu)&1,ECX);', 0x401482: 'way_take(M32(ESP+0xcu)&1,EAX);M32(0x45a024u)=EAX;', 0x401695: 'way_leave(M32(ESP+0xcu)&1,ECX);M16(ECX+0x4u)=AX;',
       0x4016d0: 'way_first(M32(ESP+0xcu)&1,EDI);M32(EDI+0x16u)=ECX;', 0x40181e: 'M32(0x45a018u)=way_head(M32(ESP+0xcu)&1,EDI);', 0x401861: 'M32(0x45a020u)=way_place(M32(ESP+0xcu)&1,EDI);', 0x401867: 'FZF=1;'}
WAY.update({0x401849: 'M16(ECX+0x8u)=(u16)way_aim(M32(ESP+0xcu)&1,ECX,AX,M32(ESP+0x68u));',     # the search follows the land
       0x4012ba: 'EBX=M32(ESP+0x28u);g_way_ask[0]=M32(ESP+0x14u);g_way_ask[1]=EBX;g_way_ask[2]=ECX;g_way_ask[3]=M32(ESP+0x6cu);',
       0x4012c3: 'if(EAX&&way_known(g_way_ask[0],g_way_ask[1],g_way_ask[2],g_way_ask[3]))EAX=0;{u32 r=EAX;FZF=(r==0);}',
       0x40147a: 'FZF=(EAX==0);if(!EAX)way_fail(M32(ESP+0xcu)&1,M32(ESP+0x68u));'})     # a goal that is walled off is not searched for again and again
PATCH.update(WAY)
for y in range(32):                                    # a ground tile: 32 rows of eight movsd
    PATCH[0x448a62 + 10 * y] = 'movs8(c);'
    for x in range(1, 8): PATCH[0x448a62 + 10 * y + x] = ';'


# The busiest functions of a large battle: their registers become local variables, src/hot.h
HOT = {0x401194}
def hot(text):
    text = re.sub(r'PUSH\((0x\w+)\);f_0044457C\(c\);AFTER\(\1\);', r'CHOP(\1)', text)
    def call(m):
        n = m[1]
        if n in ('fpush', 'fist32'): return m[0]           # only the numbers of the coprocessor
        if n == 'idiv32': return 'IDIV(%s)' % m[2][2:]
        return 'KEEP %s(%s);BACK ' % (n, m[2])
    out = []
    for l in text.split('\n'):
        a, _, note = l.partition(' /*'); a = re.sub(r'\b(\w+)\((c(?:,[^;]*)?)\);', call, a); assert not re.search(r'\bif\([^;]*\(c[,)]', a), l
        a = re.sub(r'\breturn;', '{KEEP return;}', a); a = re.sub(r'^(void \w+\(Cpu\*c\)\{)', r'\1HOT ', a); out.append(a + _ + note)
    return '\n'.join(out)


def emit_func(f, code, em, unsup):
    o = ['void f_%08X(Cpu*c){ENTER(0x%xu);' % (f.entry, f.entry)]
    if f.entry in HOOKS: o = ['void hook_%08X(Cpu*c);void f_%08X(Cpu*c){hook_%08X(c);}\nvoid orig_%08X(Cpu*c){ENTER(0x%xu);' % ((f.entry,)*5)]
    if f.order[0] != f.entry: o.append('goto L_%X;' % f.entry); f.labels.add(f.entry)
    def go(t):
        if t in f.addrs and (t == f.entry or t not in code.funcs):
            f.labels.add(t); return 'goto L_%X;' % t
        if t in code.funcs and t in code.insn: return '{f_%08X(c);return;}' % t
        return '{trap(c,0x%xu,"bad jump");return;}' % t
    body = []
    for a in f.order:
        i = code.insn[a]; m = i.mnemonic; nx = a+i.size; end = False
        try:
            if m == 'call':
                op = i.operands[0]
                if op.type == X.X86_OP_IMM:
                    t = op.imm & 0xffffffff
                    s = 'PUSH(0x%xu);f_%08X(c);AFTER(0x%xu);' % (nx, t, nx) if t in code.insn else 'trap(c,0x%xu,"bad call");' % a
                else: s = '{u32 t=%s;PUSH(0x%xu);call_ind(c,t);AFTER(0x%xu);}' % (em.rd(i, op), nx, nx)
            elif m == 'jmp':
                op = i.operands[0]; end = True
                if op.type == X.X86_OP_IMM: s = go(op.imm & 0xffffffff)
                elif a in code.tables:
                    by = collections.defaultdict(list)
                    for k, t in code.entries[a].items(): by[t].append(k)
                    s = 'switch(%s%s){%sdefault:trap(c,0x%xu,"switch range");return;}' % (i.reg_name(op.mem.index).upper() if op.mem.index else '', '+(%s>>2)' % i.reg_name(op.mem.base).upper() if op.mem.base else '', ''.join(''.join('case %d:' % k for k in ks) + go(t) for t, ks in by.items()), a)
                else: s = '{u32 t=%s;call_ind(c,t);return;}' % em.rd(i, op)
            elif m == 'ret': s = 'RET(%d);return;' % (i.operands[0].imm if i.operands else 0); end = True
            elif m in ('int3', 'hlt', 'retf'): s = 'trap(c,0x%xu,"%s");return;' % (a, m); end = True
            elif m in ('jecxz',): s = 'if(!ECX)' + go(i.operands[0].imm & 0xffffffff)
            elif m == 'loop': s = 'if(--ECX)' + go(i.operands[0].imm & 0xffffffff)
            elif m == 'loopne': raise Unsupported(m)
            elif m[0] == 'j': s = 'if(%s)%s' % (CC[m[1:]][1], go(i.operands[0].imm & 0xffffffff))
            else: s = PATCH.get(a) or em.insn(i, f.out[a])
        except Unsupported as e:
            unsup[str(e)] += 1; s = 'trap(c,0x%xu,"unsupported %s");return;' % (a, e); end = True
        if not end and nx not in f.addrs or not end and nx in code.funcs and nx != f.entry: s += go(nx)
        elif not end: # next address in order must be the fallthrough
            pos = f.order.index(a) if False else None
        body.append((a, nx, end, BULK.get(a, '') + s, i))
    for k, (a, nx, end, s, i) in enumerate(body):
        if not end and nx in f.addrs and not (nx in code.funcs and nx != f.entry) and (k+1 >= len(body) or body[k+1][0] != nx): s += go(nx)
        o.append(('L_%X:' % a if a in f.labels else '') + s + ' /*%X %s %s*/' % (a, i.mnemonic, i.op_str))
    # labels are collected while emitting, so make sure late ones exist
    for k, (a, *_r) in enumerate(body):
        if a in f.labels and not o[len(o)-len(body)+k].startswith('L_%X:' % a): o[len(o)-len(body)+k] = 'L_%X:' % a + o[len(o)-len(body)+k]
    return '\n'.join(o) + '\n}'


def insn_tests(pe, code, outdir):
    """One C function per distinct instruction shape, for the native comparison test."""
    em = Emit(code); seen = {}; out = []; tab = []
    reach = set()
    for f in code.funcs:
        if f in code.insn and not 0x429a60 <= f <= 0x429ab0: reach |= Func(code, f).addrs
    for a in sorted(reach):
        i = code.insn[a]; m = i.mnemonic
        if m[0] == 'j' or m in ('call', 'ret', 'retf', 'int3', 'int', 'loopne', 'into', 'iretd', 'insb', 'sti', 'popfd', 'fnsave', 'frstor', 'fninit', 'pushal', 'enter', 'leave', 'les'): continue
        if any(o.type == X.X86_OP_REG and o.reg in SEG or o.type == X.X86_OP_MEM and o.mem.segment == X.X86_REG_FS for o in i.operands): continue
        key = (m, tuple((o.type, o.size, o.reg if o.type == X.X86_OP_REG else 0, (o.mem.base, o.mem.index, o.mem.scale) if o.type == X.X86_OP_MEM else (min(abs(o.imm), 33) if o.type == X.X86_OP_IMM else 0)) for o in i.operands), bytes(i.bytes)[:2] if m[0] == 'f' else repeat(i))
        if key in seen: continue
        seen[key] = a
        try: s = em.insn(i, ALL)
        except Unsupported as e: print('untested', hex(a), m, i.op_str, e); continue
        mem = next((o for o in i.operands if o.type == X.X86_OP_MEM), None)
        rn = lambda r: ['eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'].index(i.reg_name(r)) if r else -1
        q = (rn(mem.mem.base), rn(mem.mem.index), mem.mem.scale, mem.mem.disp & 0xffffffff) if mem and ('movs' not in m or m == 'movsx') and 'stos' not in m and 'scas' not in m or m == 'lea' and mem else (-1, -1, 1, 0)
        n = len(tab); d, u = flag_info(i)
        out.append('static void t%d(Cpu*c){%s}' % (n, s))
        tab.append('{0x%xu,%d,t%d,%d,%d,%d,0x%xu,%d,"%s %s"},' % (a, i.size, n, q[0], q[1], q[2], q[3], 1 if mem else 0, m, i.op_str))
    open(os.path.join(outdir, 'insn_tests.inc'), 'w').write('\n'.join(out) + '\nstatic const T tests[]={\n' + '\n'.join(tab) + '\n};\n')
    print('instruction shapes under test:', len(tab))


if __name__ == '__main__':
    pe = PE(sys.argv[1]); code = Code(pe); out = sys.argv[2]
    parts = int(sys.argv[sys.argv.index('--parts')+1]) if '--parts' in sys.argv else 16
    recompile(pe, code, out, parts)
    if '--insn-tests' in sys.argv: insn_tests(pe, code, out)
