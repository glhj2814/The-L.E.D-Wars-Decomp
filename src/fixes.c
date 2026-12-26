/* Faults of the original game that stop it, repaired from outside its code. */
#include "host.h"
#define HOOK(a) void orig_##a(Cpu *c); void hook_##a(Cpu *c)
/* Throwing away the units and buildings of a map. The game forgets which of them was selected or under the pointer only one frame after the
   next map is loaded, and looks at a unit that is no longer there: loading a game with a unit selected could crash. */
HOOK(0041205C) {
    orig_0041205C(c);
    M32(0x458600) = M32(0x458608) = M32(0x4586c0) = M32(0x4586c4) = M32(0x45890c) = ~0u; M32(0x458604) = 0;
    M32(0x458480) = 0;                                /* gameplay sets itself up again before its next frame */
}
