import sys, collections
from pe import PE, Code
pe = PE(sys.argv[1]); c = Code(pe)
cov = set()
for a, i in c.insn.items(): cov.update(range(a, a+i.size))
cov |= {x for s in c.tslots for x in range(s, s+4)}
print('funcs', len(c.funcs), 'insns', len(c.insn), 'bad', [hex(b) for b in c.bad], 'covered', len(cov), 'of', pe.t1-pe.t0)
print('mnemonics', ' '.join('%s:%d' % x for x in sorted(collections.Counter(i.mnemonic for i in c.insn.values()).items())))
odd = [i for i in c.insn.values() if any(s in i.op_str for s in ('fs:', 'gs:', 'es:', 'cs:', 'ss:')) and not i.mnemonic.split()[-1][:4] in ('movs','stos','scas','cmps') or i.mnemonic in ('les','lds','enter','leave','int3','sahf','clc','cmc','stc','rcr','frstor','fnsave','retf','hlt','int','in','out','cli','fpatan','frndint','std','cpuid') or 'qword' in i.op_str and i.mnemonic[:2] == 'fi' or 'xword' in i.op_str or i.op_str in ('ds','es','ss','cs','fs','gs') ]
for i in sorted(odd, key=lambda i: i.address): print(hex(i.address), i.mnemonic, i.op_str)
print('tables', [(hex(a), hex(t), min(c.entries[a], default=-1), len(c.entries[a])) for a, t in c.tables.items()])
# unreached relocated pointers and gaps
t = collections.defaultdict(list)
for r in pe.relocs:
    v = pe.u32(r)
    if pe.text(v) and v not in cov: t[v].append(hex(r))
print('unreached ptrs', len(t), [(hex(v), l[:2]) for v, l in sorted(t.items())][:40])
g = []; s = None
for a in range(pe.t0, pe.t1+1):
    f = a < pe.t1 and a not in cov
    if f and s is None: s = a
    if not f and s is not None: g.append((a-s, hex(s))); s = None
print('gaps', sum(x[0] for x in g), sorted(g, reverse=True)[:25])
# overlapping instructions
prev = None
for a in sorted(c.insn):
    if prev and prev.address+prev.size > a: print('overlap', hex(prev.address), prev.mnemonic, prev.op_str, '|', hex(a), c.insn[a].mnemonic, c.insn[a].op_str)
    prev = c.insn[a]
