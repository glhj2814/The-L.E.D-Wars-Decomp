/* Runs the translated stand-in program (tests/standin.py): loops, direct and indirect calls, a switch, flags that cross calls. */
#include <stdio.h>
#include <stdlib.h>
#include "cpu.h"
u8 *g_mem; void logf_(const char *f, ...) { (void)f; }
void trap(Cpu *c, u32 a, const char *why) { (void)c; printf("FAIL trap at %08x: %s\n", a, why); exit(1); }
void call_ind(Cpu *c, u32 t) { int i; for (i = 0; i < g_nfuncs; i++) if (g_funcs[i].addr == t) { g_funcs[i].fn(c); return; } trap(c, t, "no such function"); }
int large_map(void) { return 0; }                     /* src/way.c asks; the stand-in has no maps */
int main(void) {
    static Cpu cpu; Cpu *c = &cpu; if (!(g_mem = calloc(1, 0x10000))) return 2;
    ESP = 0x8000; PUSH(0x1234); call_ind(c, g_entry);
    printf("result %u, stack %x, return %x\n", EAX, ESP, c->eip); return EAX != 338 || ESP != 0x8000 || c->eip != 0x1234;
}
