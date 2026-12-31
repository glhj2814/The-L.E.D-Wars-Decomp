/* CPU state and helpers used by the recompiled game code. */
#ifndef CPU_H
#define CPU_H
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <emmintrin.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;

typedef union { u32 d; u16 w; struct { u8 l, h; } b; } Reg;      /* little-endian hosts only */
typedef struct Cpu {
    Reg r[8];                       /* eax ecx edx ebx esp ebp esi edi */
    u32 cf, zf, sf, of, pf, df;
    double st[8]; u32 top; u16 fcw, fcc;
    u32 fs;                         /* guest address of the thread block */
    u32 eip;                        /* last return address popped */
    u32 trail[64]; u32 ntrail;      /* recently entered functions, for crash reports */
} Cpu;

extern u8 *g_mem;                   /* guest address 0 */
typedef void (*Fn)(Cpu *);
typedef struct { u32 addr; Fn fn; } FuncEntry;
typedef struct { u32 slot; const char *dll, *name; } ImportEntry;
extern const FuncEntry g_funcs[]; extern const int g_nfuncs; extern const u32 g_entry, g_led_crc;     /* g_led_crc: CRC-32 of the LED.exe this was translated from */
extern const ImportEntry g_imports[]; extern const int g_nimports;
void call_ind(Cpu *c, u32 target);
void trap(Cpu *c, u32 addr, const char *why);

#define EAX c->r[0].d
#define ECX c->r[1].d
#define EDX c->r[2].d
#define EBX c->r[3].d
#define ESP c->r[4].d
#define EBP c->r[5].d
#define ESI c->r[6].d
#define EDI c->r[7].d
#define AX c->r[0].w
#define CX c->r[1].w
#define DX c->r[2].w
#define BX c->r[3].w
#define SP c->r[4].w
#define BP c->r[5].w
#define SI c->r[6].w
#define DI c->r[7].w
#define AL c->r[0].b.l
#define CL c->r[1].b.l
#define DL c->r[2].b.l
#define BL c->r[3].b.l
#define AH c->r[0].b.h
#define CH c->r[1].b.h
#define DH c->r[2].b.h
#define BH c->r[3].b.h
#define FCF c->cf
#define FZF c->zf
#define FSF c->sf
#define FOF c->of
#define FPF c->pf

#define MEM(a) (g_mem + (u32)(a))
#define M8(a) (*(u8 *)MEM(a))
#define M16(a) (*(u16 *)MEM(a))
#define M32(a) (*(u32 *)MEM(a))
#define M64(a) (*(u64 *)MEM(a))
#define F32(a) (*(float *)MEM(a))
#define F64(a) (*(double *)MEM(a))
#define PUSH(v) do { u32 v_ = (v); ESP -= 4; M32(ESP) = v_; } while (0)
#define RET(n) do { c->eip = M32(ESP); ESP += 4 + (n); } while (0)
#ifdef LEDWARS_POISON                         /* test program only: every call finds a pattern in the memory below the stack, so a number that the original never sets shows up as a difference between two patterns */
extern u32 g_poison; extern int g_poison_on, g_poison_skip; void poison_stack(Cpu *c);
#define ENTER(a) (c->trail[c->ntrail++ & 63] = (a), g_poison_on ? poison_stack(c) : (void)0)
#else
#define ENTER(a) (c->trail[c->ntrail++ & 63] = (a))
#endif
#define AFTER(a) do { if (c->eip != (a)) trap(c, (a), "unbalanced return"); } while (0)

static __inline u32 parity8(u32 v) { v &= 0xff; v ^= v >> 4; return (0x9669u >> (v & 15)) & 1; }

/* ---- division ---- */
static __inline void div32(Cpu *c, u32 d, u32 at) { u64 n = ((u64)EDX << 32) | EAX; if (!d || n / d > 0xffffffffu) { trap(c, at, "divide error"); return; } EAX = (u32)(n / d); EDX = (u32)(n % d); }
static __inline void idiv32(Cpu *c, u32 d, u32 at) { s64 n = (s64)(((u64)EDX << 32) | EAX), q; if (!d || (n == INT64_MIN && d == 0xffffffffu)) { trap(c, at, "divide error"); return; } q = n / (s32)d; if (q != (s32)q) { trap(c, at, "divide error"); return; } EAX = (u32)q; EDX = (u32)(n % (s32)d); }
static __inline void div16(Cpu *c, u32 d, u32 at) { u32 n = ((u32)DX << 16) | AX; if (!d || n / d > 0xffff) { trap(c, at, "divide error"); return; } AX = (u16)(n / d); DX = (u16)(n % d); }
static __inline void idiv16(Cpu *c, u32 d, u32 at) { s32 n = (s32)(((u32)DX << 16) | AX), v = (s16)d; s64 q; if (!v) { trap(c, at, "divide error"); return; } q = (s64)n / v; if (q != (s16)q) { trap(c, at, "divide error"); return; } AX = (u16)q; DX = (u16)((s64)n % v); }
static __inline void div8(Cpu *c, u32 d, u32 at) { u32 n = AX; if (!d || n / d > 0xff) { trap(c, at, "divide error"); return; } AL = (u8)(n / d); AH = (u8)(n % d); }
static __inline void idiv8(Cpu *c, u32 d, u32 at) { s32 n = (s16)AX, v = (s8)d, q; if (!v) { trap(c, at, "divide error"); return; } q = n / v; if (q != (s8)q) { trap(c, at, "divide error"); return; } AL = (u8)q; AH = (u8)(n % v); }

/* ---- string instructions ---- */
#define STEP(n) (c->df ? (u32)0 - (n) : (u32)(n))
static __inline void movs(Cpu *c, u32 n) { u32 v = 0; memcpy(&v, MEM(ESI), n); memcpy(MEM(EDI), &v, n); ESI += STEP(n); EDI += STEP(n); }
/* The inner loops of the game's blitters, all turns but the last at once: the original instructions do that one, so registers, flags and
   the dead part of the stack end up exactly as they would have (BULK in tools/recomp/recomp.py). */
static __inline void movs8(Cpu *c) {                  /* movsd, eight times */
    int i; if (!c->df && EDI - ESI >= 32) { __m128i a = _mm_loadu_si128((const __m128i *)MEM(ESI)), b = _mm_loadu_si128((const __m128i *)MEM(ESI + 16)); _mm_storeu_si128((__m128i *)MEM(EDI), a); _mm_storeu_si128((__m128i *)MEM(EDI + 16), b); ESI += 32; EDI += 32; }
    else for (i = 0; i < 8; i++) movs(c, 4);
}
#define APART(n) (EDI - ESI >= (n) && ESI - EDI >= (n))
void way_none(int s); void way_first(int s, u32 cell); void way_leave(int s, u32 cell); void way_take(int s, u32 cell); u32 way_place(int s, u32 cell); void way_new_map(void); u32 way_head(int s, u32 cell); u32 way_aim(int s, u32 cell, u32 straight, u32 mask); void way_fail(int s, u32 mask); int way_known(u32 unit, int x, int y, u32 mask); extern u32 g_way_ask[4];     /* src/way.c */
void cell_set(u32 unit, u32 field, u32 cell); u32 cell_get(u32 unit, u32 field); void work_set(u32 extra, u32 cell); u32 work_get(u32 extra); u32 cell_near(u32 low, u32 unit); u32 cell_row(u32 low, int row); u32 order_cell(u32 order, int slot); u32 order_code(u32 code, u32 a, u32 b, u32 d);     /* src/cells.c */
void page_copy(Cpu *c);                               /* src/settings_ui.c */
static __inline void bulk_copy(Cpu *c, u32 size) { u32 n = (ECX - 1) * size; if (ECX > 1 && ECX < 0x100000 && APART(n + 4)) { memcpy(MEM(EDI), MEM(ESI), n); ESI += n; EDI += n; ECX = 1; } }
static __inline void bulk_holes(Cpu *c, int fill) {   /* colour 0 is a hole; fill: every other pixel becomes AL */
    u32 n = ECX - 1, i = 0; const u8 *s = MEM(ESI); u8 *d = MEM(EDI), al = AL; const __m128i z = _mm_setzero_si128(), a = _mm_set1_epi8((char)al); if (ECX < 2 || ECX > 0x100000 || !APART(n + 4)) return;
    for (; i + 16 <= n; i += 16) { __m128i p = _mm_loadu_si128((const __m128i *)(s + i)), m = _mm_cmpeq_epi8(p, z), q = _mm_loadu_si128((const __m128i *)(d + i)); _mm_storeu_si128((__m128i *)(d + i), _mm_or_si128(_mm_and_si128(m, q), _mm_andnot_si128(m, fill ? a : p))); }
    for (; i < n; i++) if (s[i]) d[i] = fill ? al : s[i]; ESI += n; EDI += n; ECX = 1;
}
static __inline void bulk_unit(Cpu *c, int step) {    /* 1 to 4 are the player's colours, 5 to 10 shades of what is below */
    u32 n = ECX - 1, i, own = M32(0x493038u), shade = M32(0x48825cu), p = ESI, last = 0, was = 0; u8 *d = MEM(EDI); if (ECX < 2 || ECX > 0x100000) return;
    for (i = 0; i < n; i++, p += step) { u32 a = M8(p); if (!a) continue; was = a; if (a <= 4) a = M8(own + 4 * (a - 1)); else if (a <= 10) { a = M8(M32(shade + 4 * (a - 4)) + d[i]); last = p; } d[i] = (u8)a; }
    if (last) M32(ESP - 4) = last; if (was) { FOF = 0; FSF = was < 4; } ESI = p; EDI += n; ECX = 1;
}
static __inline void stos(Cpu *c, u32 n) { memcpy(MEM(EDI), &EAX, n); EDI += STEP(n); }
static __inline void lods(Cpu *c, u32 n) { memcpy(&EAX, MEM(ESI), n); ESI += STEP(n); }
static __inline void rep_movs(Cpu *c, u32 n) {
    u32 len = ECX * n;
    if (!c->df && (EDI - ESI >= len)) { memmove(MEM(EDI), MEM(ESI), len); ESI += len; EDI += len; ECX = 0; }
    else while (ECX) { movs(c, n); ECX--; }
}
static __inline void rep_stos(Cpu *c, u32 n) { while (ECX) { stos(c, n); ECX--; } }
static __inline void cmp_flags(Cpu *c, u32 a, u32 b, u32 n) {
    u32 sh = n * 8 - 1, m = n == 4 ? 0xffffffffu : (1u << (n * 8)) - 1, r = (a - b) & m;
    FCF = a < b; FZF = r == 0; FSF = r >> sh; FOF = (((a ^ b) & (a ^ r)) >> sh) & 1; FPF = parity8(r);
}
static __inline void scas(Cpu *c, u32 n) { u32 a = 0, b = 0; memcpy(&a, &EAX, n); memcpy(&b, MEM(EDI), n); EDI += STEP(n); cmp_flags(c, a, b, n); }
static __inline void cmps(Cpu *c, u32 n) { u32 a = 0, b = 0; memcpy(&a, MEM(ESI), n); memcpy(&b, MEM(EDI), n); ESI += STEP(n); EDI += STEP(n); cmp_flags(c, a, b, n); }
static __inline void rep_scas(Cpu *c, u32 n, u32 eq) { while (ECX) { scas(c, n); ECX--; if (FZF != eq) break; } }
static __inline void rep_cmps(Cpu *c, u32 n, u32 eq) { while (ECX) { cmps(c, n); ECX--; if (FZF != eq) break; } }

/* ---- x87, kept in double precision ---- */
#define ST(i) c->st[(c->top + (i)) & 7]
#define FPOP() (c->top = (c->top + 1) & 7)
#define FSW() ((u16)(c->fcc | (c->top << 11)))
static __inline void fpush(Cpu *c, double v) { c->top = (c->top - 1) & 7; ST(0) = v; }
static __inline void fninit(Cpu *c) { c->top = 0; c->fcw = 0x37f; c->fcc = 0; }
static __inline void fcom(Cpu *c, double a, double b) { c->fcc = (u16)((c->fcc & ~0x4500) | (a > b ? 0 : a < b ? 0x100 : a == b ? 0x4000 : 0x4500)); }
static __inline double frnd(Cpu *c, double v) {
    switch ((c->fcw >> 10) & 3) {
    case 1: return floor(v);
    case 2: return ceil(v);
    case 3: return trunc(v);
    default: { double f = floor(v), d = v - f; return d < 0.5 ? f : d > 0.5 ? f + 1 : fmod(f, 2.0) == 0 ? f : f + 1; }
    }
}
static __inline float tofloat(Cpu *c, double v) {        /* honours the rounding mode like FST m32 */
    float f = (float)v; int rc = (c->fcw >> 10) & 3;
    if (rc && (double)f != v) {
        if (rc == 3) rc = v < 0 ? 2 : 1;
        if (rc == 1 && f > v) f = nextafterf(f, -INFINITY);
        if (rc == 2 && f < v) f = nextafterf(f, INFINITY);
    }
    return f;
}
static __inline u32 fist32(Cpu *c) { double v = frnd(c, ST(0)); return v >= -2147483648.0 && v <= 2147483647.0 ? (u32)(s32)v : 0x80000000u; }
static __inline u16 fist16(Cpu *c) { double v = frnd(c, ST(0)); return v >= -32768.0 && v <= 32767.0 ? (u16)(s16)v : 0x8000; }
static __inline u64 fist64(Cpu *c) { double v = frnd(c, ST(0)); return v >= -9223372036854775808.0 && v < 9223372036854775808.0 ? (u64)(s64)v : 0x8000000000000000ull; }
void fld80(Cpu *c, u32 a); void fstp80(Cpu *c, u32 a); void fxam(Cpu *c); void fprem(Cpu *c);
void fnsave(Cpu *c, u32 a); void frstor(Cpu *c, u32 a);
#endif
