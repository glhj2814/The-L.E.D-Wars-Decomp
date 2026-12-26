/* Cell numbers beyond 16 bits, for the very large maps, up to 1023 x 1023. The game keeps "row * width + column" in 16 bits in four places of a unit, in its paths and in its orders; the recompiler has those
   instructions call the functions below (WIDE in tools/recomp/recomp.py). The four bits that are missing go
     - for the goals of a unit (+0x18 and +0x1a are always the same field while +0x18 is in use, +0x252) and the place where it worked last (UnitExtra +4) into free bits of UnitExtra +0x46 and +0x42,
       which saved games keep,
     - for an order into the upper half of its 32-bit code, taken off again before the game looks at the code.
   A step of a path is always near the unit, so there the bits follow from where it stands. On maps with fewer cells everything is as in the original, bit for bit. */
#include "settings.h"
static u32 cells(void) { return M32(0x4585d4) * M32(0x4585d8); }
int cells_wide(void) { return cells() > 0x10000; }
/* where the upper four bits are: two by two, field and shift */
static const struct { u8 low, lows, high, highs; } g_bits[3] = {{0x46, 2, 0x46, 4}, {0x42, 2, 0x42, 4}, {0x46, 6, 0x42, 6}};     /* the next goal, the far goal, the last work */
static void two(u32 at, int shift, u32 v) { M16(at) = (u16)((M16(at) & ~(3 << shift)) | (v & 3) << shift); }
static void keep(u32 e, int slot, u32 at, u32 cell) {
    if (!cells_wide()) { M16(at) = (u16)cell; return; } if ((cell & 0xffff) == 0xffff && cell < cells()) cell--;     /* 0xffff means none */
    M16(at) = (u16)cell; if (cell < cells()) { two(e + g_bits[slot].low, g_bits[slot].lows, cell >> 16); two(e + g_bits[slot].high, g_bits[slot].highs, cell >> 18); }
}
static u32 full(u32 e, int slot, u32 at) { return cells_wide() ? M16(at) | (u32)(M16(e + g_bits[slot].low) >> g_bits[slot].lows & 3) << 16 | (u32)(M16(e + g_bits[slot].high) >> g_bits[slot].highs & 3) << 18 : M16(at); }
void cell_set(u32 unit, u32 field, u32 cell) { keep(M32(unit + 0x1c), field == 0x252, unit + field, cell); }
u32 cell_get(u32 unit, u32 field) { return full(M32(unit + 0x1c), field == 0x252, unit + field); }
void work_set(u32 extra, u32 cell) { keep(extra, 2, extra + 4, cell); }
u32 work_get(u32 extra) { return full(extra, 2, extra + 4); }
u32 cell_row(u32 low, int row) {                      /* the cell with these 16 bits that is nearest to a row */
    int w = (int)M32(0x4585d4), best = 1 << 30; u32 c, r = low, n = cells(); if (n <= 0x10000) return low; for (c = low; c < n; c += 0x10000) { int d = abs((int)(c / w) - row); if (d < best) { best = d; r = c; } } return r;
}
u32 cell_near(u32 low, u32 unit) { return cell_row(low, (s16)M16(unit + 0x224) / 32); }
u32 order_cell(u32 order, int slot) { static const u8 at[3] = {8, 0xa, 0xe}; return M16(order + at[slot]) | (M32(order) >> (16 + 4 * slot) & 15) << 16; }
u32 order_code(u32 code, u32 a, u32 b, u32 d) {       /* the code of an order with the upper bits of its three values */
    u32 n = cells(), v[3], i; if (n <= 0x10000) return code; v[0] = a; v[1] = b; v[2] = d; for (i = 0; i < 3; i++) if (v[i] < n) code |= (v[i] >> 16) << (16 + 4 * i); return code;
}
