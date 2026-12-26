/* Rare x87 operations: 80-bit load/store, state save, classification. */
#include "cpu.h"

void fld80(Cpu *c, u32 a) {
    u64 m = M64(a); u16 se = M16(a + 8); int e = se & 0x7fff; double v;
    if (e == 0x7fff) v = (m << 1) ? NAN : INFINITY;
    else v = m ? ldexp((double)m, e - 16383 - 63) : 0.0;
    fpush(c, se & 0x8000 ? -v : v);
}

static void put80(u32 a, double v) {
    u64 b, m; u16 s; int e;
    memcpy(&b, &v, 8); s = (u16)((b >> 48) & 0x8000); e = (int)((b >> 52) & 0x7ff); m = b & 0xfffffffffffffull;
    if (e == 0x7ff) { M64(a) = 0x8000000000000000ull | (m << 11); M16(a + 8) = s | 0x7fff; return; }
    if (!e && !m) { M64(a) = 0; M16(a + 8) = s; return; }
    if (!e) { e = 1; while (!(m >> 52)) { m <<= 1; e--; } } else m |= 1ull << 52;
    M64(a) = m << 11; M16(a + 8) = (u16)(s | (e - 1023 + 16383));
}
void fstp80(Cpu *c, u32 a) { put80(a, ST(0)); FPOP(); }

void fxam(Cpu *c) {
    double v = ST(0); u16 f = signbit(v) ? 0x200 : 0;
    f |= isnan(v) ? 0x100 : isinf(v) ? 0x500 : v == 0 ? 0x4000 : isnormal(v) ? 0x400 : 0x4400;
    c->fcc = (u16)((c->fcc & ~0x4700) | f);
}
void fprem(Cpu *c) {
    double q = trunc(ST(0) / ST(1)); int k = (int)fmod(fabs(q), 8.0);
    ST(0) = fmod(ST(0), ST(1));
    c->fcc = (u16)((c->fcc & ~0x4700) | (k & 4 ? 0x100 : 0) | (k & 2 ? 0x4000 : 0) | (k & 1 ? 0x200 : 0));
}
void fnsave(Cpu *c, u32 a) {
    int i; memset(MEM(a), 0, 28);
    M32(a) = c->fcw; M32(a + 4) = FSW(); M32(a + 8) = 0;
    for (i = 0; i < 8; i++) put80(a + 28 + 10 * i, ST(i));
    fninit(c);
}
void frstor(Cpu *c, u32 a) {
    int i; c->fcw = M16(a); c->fcc = M16(a + 4) & 0x4700; c->top = 0;
    for (i = 7; i >= 0; i--) fld80(c, a + 28 + 10 * i);
    { double t[8]; u32 top = (M16(a + 4) >> 11) & 7; for (i = 0; i < 8; i++) t[i] = ST(i); c->top = top; for (i = 0; i < 8; i++) ST(i) = t[i]; }
}
