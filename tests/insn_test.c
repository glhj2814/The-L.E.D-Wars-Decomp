/* Runs every distinct game instruction on the real CPU and in recompiled form, and compares.
   32-bit only, linked elsewhere; it restarts itself with 0x400000 reserved so the player's LED.exe image can sit at its own address. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "cpu.h"
u8 *g_mem = 0;
static int g_trapped;
void trap(Cpu *c, u32 a, const char *w) { g_trapped = 1; }
void call_ind(Cpu *c, u32 t) {}
typedef struct { u32 addr; int size; Fn fn; int base, index, scale; u32 disp; int mem; const char *text; } T;
#include "insn_tests.inc"

static struct { u32 r[8]; u32 fl; u32 host; double st[8]; u32 fcw; u32 fsw; u8 save[108]; } S;
static u8 *code; static u8 *arena;
#define ASZ 0x4000
static u32 seed = 12345;
static u32 rnd(void) { static const u32 edge[] = {0, 1, 0x7fffffff, 0x80000000, 0xffffffff, 0x8000, 0x7fff, 0xff, 0x80}; seed = seed * 1664525 + 1013904223; if ((seed >> 28) == 0) return edge[(seed >> 8) % 9]; return (seed >> 16) * 0x9E3779B1u ^ seed; }
static const T *g_cur;
static volatile int g_faulted, g_native; static u8 *g_exit;
static LONG CALLBACK veh(EXCEPTION_POINTERS *e) {       /* the original instruction faulted: resume at the stub's exit */
    if (!g_native) { static int once; if (!once++) printf("CRASH at %08x %s eip=%p addr=%p\n", g_cur ? g_cur->addr : 0, g_cur ? g_cur->text : "", e->ExceptionRecord->ExceptionAddress, (void *)e->ExceptionRecord->ExceptionInformation[1]); return EXCEPTION_CONTINUE_SEARCH; }
    g_faulted = 1; e->ContextRecord->Esp = S.host; e->ContextRecord->Eip = (DWORD)g_exit; e->ContextRecord->EFlags &= ~0x500; return EXCEPTION_CONTINUE_EXECUTION;
}
static u8 *w8(u8 *p, int v) { *p = (u8)v; return p + 1; }
static u8 *w32(u8 *p, u32 v) { *(u32 *)p = v; return p + 4; }
static u8 *movr(u8 *p, int store, int reg, void *a) { p = w8(p, store ? 0x89 : 0x8b); p = w8(p, 5 | reg << 3); return w32(p, (u32)a); }

/* fill enough x87 slots for the highest st(i) the instruction names */
static int depth_of(const char *s) { int d = 4; if (strstr(s, "st(4)") || strstr(s, "st(5)") || strstr(s, "st(6)")) d = 7; if (strstr(s, "st(7)")) d = 8; return d; }
static void build(const T *t, int x87) {
    u8 *p = code; int i;
    p = w8(p, 0x60); p = movr(p, 1, 4, &S.host);
    if (x87) { p = w8(p, 0xdb); p = w8(p, 0xe3); p = w8(p, 0xd9); p = w8(p, 0x2d); p = w32(p, (u32)&S.fcw); for (i = depth_of(t->text) - 1; i >= 0; i--) { p = w8(p, 0xdd); p = w8(p, 5); p = w32(p, (u32)&S.st[i]); } }
    p = w8(p, 0xff); p = w8(p, 0x35); p = w32(p, (u32)&S.fl); p = w8(p, 0x9d);
    for (i = 0; i < 8; i++) p = movr(p, 0, i, &S.r[i]);
    memcpy(p, (void *)t->addr, t->size); p += t->size;
    for (i = 0; i < 8; i++) p = movr(p, 1, i, &S.r[i]);
    p = movr(p, 0, 4, &S.host); p = w8(p, 0x9c); p = w8(p, 0x8f); p = w8(p, 5); p = w32(p, (u32)&S.fl);
    if (x87) { p = w8(p, 0xdf); p = w8(p, 0xe0); p = w8(p, 0xa3); p = w32(p, (u32)&S.fsw); p = w8(p, 0xdd); p = w8(p, 0x35); p = w32(p, (u32)S.save); }
    g_exit = p; p = w8(p, 0xfc); p = w8(p, 0x61); p = w8(p, 0xc3);
}
static u32 fmask(const char *m) {                       /* architecturally undefined flags are skipped */
    u32 f = 0x8d5 & ~0x10;
    if (!strncmp(m, "imul", 4) || !strncmp(m, "mul", 3)) return 0x801;
    if (strstr(m, "div")) return 0;
    if (!strncmp(m, "sh", 2) || !strncmp(m, "sa", 2) && m[2] != 'h' || !strncmp(m, "ro", 2) || !strncmp(m, "rc", 2)) return f & ~0x800;
    return f;
}
int main(int argc, char **argv) {
    int i, k, n = sizeof tests / sizeof tests[0], fails = 0, runs = 0, bad = 0; FILE *f; u8 *im, *a2; IMAGE_NT_HEADERS *nt; long sz; u8 *file;
    im = (u8 *)0x400000;
    if (!getenv("INSN_CHILD")) {                       /* reserve the game's address range before the loader can use it */
        STARTUPINFOA si = {sizeof si}; PROCESS_INFORMATION pi; DWORD rc = 3; void *got;
        SetEnvironmentVariableA("INSN_CHILD", "1");
        if (!CreateProcessA(0, GetCommandLineA(), 0, 0, TRUE, CREATE_SUSPENDED, 0, 0, &si, &pi)) return 3;
        got = VirtualAllocEx(pi.hProcess, im, 0xa0000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (!got) { printf("cannot reserve image range: %lu\n", GetLastError()); TerminateProcess(pi.hProcess, 3); return 3; }
        ResumeThread(pi.hThread); WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &rc); return (int)rc;
    }
    f = fopen(argv[1], "rb"); if (!f) return 2; fseek(f, 0, 2); sz = ftell(f); rewind(f); file = malloc(sz); fread(file, 1, sz, f); fclose(f);
    nt = (void *)(file + ((IMAGE_DOS_HEADER *)file)->e_lfanew);
    { IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt); for (i = 0; i < nt->FileHeader.NumberOfSections; i++) memcpy(im + s[i].VirtualAddress, file + s[i].PointerToRawData, s[i].SizeOfRawData); }
    setvbuf(stdout, 0, _IONBF, 0); AddVectoredExceptionHandler(1, veh);
    code = VirtualAlloc(0, 4096, MEM_COMMIT, PAGE_EXECUTE_READWRITE); arena = VirtualAlloc(0, ASZ, MEM_COMMIT, PAGE_READWRITE); a2 = malloc(ASZ);
    for (k = argc > 3 ? atoi(argv[2]) : 0; k < n; k += argc > 3 ? atoi(argv[3]) : 1) {
        const T *t = &tests[k]; int x87 = t->text[0] == 'f', str = strstr(t->text, "movs") && !strstr(t->text, "movsx") || strstr(t->text, "stos") || strstr(t->text, "scas") || strstr(t->text, "lods"); int bf = 0, it;
        g_cur = t; build(t, x87);
        for (it = 0; it < 200 && !bf; it++) {
            Cpu c0, *c = &c0; u32 in[8], ea = 0, faulted = 0; u8 glob[16], gn[16]; double st0[8]; int depth = 4;
            memset(c, 0, sizeof *c); for (i = 0; i < 8; i++) in[i] = rnd();
            in[4] = (u32)arena + 0x2000 + (rnd() & 0x3fc);
            if (strstr(t->text, "div") && !x87) { in[2] = (it & 1) ? (u32)((s32)in[0] >> 31) : rnd() & 0xff; if (it & 2) in[0] &= 0xffff; }
            if (str) { in[6] = (u32)arena + 0x1000 + (rnd() & 0x7ff); in[7] = (u32)arena + 0x1000 + (rnd() & 0x7ff); in[1] = rnd() & 63; }
            if (t->mem && !str && strncmp(t->text, "lea", 3)) {
                ea = (u32)arena + 0x1000 + (rnd() & 0xffc);
                if (t->index >= 0) in[t->index] = rnd() & 0xff;
                if (t->base >= 0 && t->base != 4) in[t->base] = ea - t->disp - (t->index >= 0 ? (t->index == t->base ? 0 : in[t->index] * t->scale) : 0);
                if (t->index >= 0 && t->index == t->base) in[t->base] = (ea - t->disp) / (1 + t->scale);
                else if (t->base < 0 && t->index >= 0) in[t->index] = (ea - t->disp) / t->scale;
                ea = t->disp + (t->base >= 0 ? in[t->base] : 0) + (t->index >= 0 ? in[t->index] * t->scale : 0);
                if (t->base == 4 && t->disp > 0x1000) { bf = -1; break; }      /* large frames: arena too small */
                if (t->index >= 0 && t->base < 0 && !(ea >= (u32)arena && ea < (u32)arena + ASZ - 16)) { bf = -1; break; }
            }
            for (i = 0; i < ASZ; i += 4) *(u32 *)(arena + i) = rnd();
            if (x87) { depth = depth_of(t->text); for (i = 0; i < depth; i++) S.st[i] = st0[i] = ((s32)rnd() >> (rnd() & 31)) / (double)(1 << (rnd() & 7)); S.fcw = 0x27f | ((rnd() & 3) << 10); if (ea && strstr(t->text, "qword") && t->text[1] != 'i') *(double *)ea = ((s32)rnd()) / 16.0; if (ea && strstr(t->text, "dword") && t->text[1] != 'i') *(float *)ea = (float)(((s32)rnd()) / 16.0); if (ea && strstr(t->text, "xword")) { long long q = (u32)rnd() | 0x80000000; *(u64 *)ea = q << 32; *(u16 *)(ea + 8) = (u16)(16383 + (rnd() & 31)); } }
            memcpy(a2, arena, ASZ); if (ea) memcpy(glob, (void *)ea, 16);
            memcpy(S.r, in, 32); S.fl = 0x202 | (rnd() & 0x8d5 & ~0x10);
            for (i = 0; i < 8; i++) c->r[i].d = in[i];
            c->cf = S.fl & 1; c->pf = S.fl >> 2 & 1; c->zf = S.fl >> 6 & 1; c->sf = S.fl >> 7 & 1; c->of = S.fl >> 11 & 1;
            if (x87) { c->fcw = (u16)S.fcw; c->top = (8 - depth) & 7; for (i = 0; i < depth; i++) ST(i) = st0[i]; }
            g_faulted = 0; g_native = 1; ((void (*)(void))code)(); g_native = 0; faulted = g_faulted; if (faulted) __asm { fninit }
            if (ea) memcpy(gn, (void *)ea, 16);
            { static u8 an[ASZ]; memcpy(an, arena, ASZ); memcpy(arena, a2, ASZ); if (ea) memcpy((void *)ea, glob, 16);
              g_trapped = 0; t->fn(c); runs++;
              if (faulted || g_trapped) { if ((!!faulted) != g_trapped) bf = 1; if (ea) memcpy((void *)ea, glob, 16); if (bf) printf("FAULT MISMATCH %08x %s native=%d ours=%d\n", t->addr, t->text, faulted, g_trapped); continue; }
              if (strncmp(t->text, "fnsave", 6) && memcmp(an, arena, ASZ)) { int j; for (j = 0; an[j] == arena[j]; j++); if (!(x87 && strstr(t->text, "xword"))) { bf = 1; printf("MEM %08x %s at +%x native=%08x ours=%08x\n", t->addr, t->text, j, *(u32 *)(an + (j & ~3)), *(u32 *)(arena + (j & ~3))); } }
              if (ea && memcmp(gn, (void *)ea, 16) && !bf) { bf = 1; printf("GMEM %08x %s\n", t->addr, t->text); }
              if (ea) memcpy((void *)ea, glob, 16); }
            for (i = 0; i < 8 && !bf; i++) if (S.r[i] != c->r[i].d) { if (x87 && i == 0 && ((S.r[0] ^ EAX) & 0x4500) == 0) continue; bf = 1; printf("REG %08x %s r%d native=%08x ours=%08x in=%08x\n", t->addr, t->text, i, S.r[i], c->r[i].d, in[i]); }
            { u32 ofl = c->cf | c->pf << 2 | c->zf << 6 | c->sf << 7 | c->of << 11, m = fmask(t->text); if (!x87 && !bf && ((ofl ^ S.fl) & m)) { bf = 1; printf("FLAGS %08x %s native=%03x ours=%03x\n", t->addr, t->text, S.fl & m, ofl & m); } }
            if (x87 && !bf && ((S.fsw >> 11 & 7) != c->top || (strstr(t->text, "com") || strstr(t->text, "ftst")) && ((S.fsw ^ c->fcc) & 0x4500))) { bf = 1; printf("FSW %08x %s native=%04x ours top=%u cc=%04x\n", t->addr, t->text, S.fsw & 0xffff, c->top, c->fcc); }
            if (x87 && !bf) for (i = 0; i < (c->top ? 8 - (int)c->top : 8); i++) {      /* values left on the x87 stack */
                static double worst; long double_ok; double nv, ov = ST(i), d; u8 *q = S.save + 28 + 10 * i; u32 save_top = c->top; double keep = c->st[(c->top - 1) & 7];
                fld80(c, (u32)q); nv = ST(0); c->st[c->top] = keep; c->top = save_top;
                d = fabs(nv - ov); double_ok = d == 0 || (nv != nv && ov != ov) || nv == ov || d <= fabs(nv) * 4.5e-16;
                if (!double_ok) { bf = 1; printf("ST%d %08x %s native=%.17g ours=%.17g fcw=%x\n", i, t->addr, t->text, nv, ov, c->fcw); }
            }
        }
        if (bf > 0) fails++; else if (bf < 0) bad++;
    }
    printf("shapes %d, runs %d, skipped %d, FAILED %d\n", n, runs, bad, fails);
    return fails != 0;
}
