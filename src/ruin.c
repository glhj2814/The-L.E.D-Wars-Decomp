/* Bases that are being destroyed: a badly damaged building smokes and burns, one that dies goes up in several blasts, and its ruin burns on for a while.
   All with the game's own animations. Pictures only: they use no number of the game's random generator, so network games and replays do not notice. */
#include "settings.h"
#include "tutorial.h"
#include "hdart.h"
#define MOST 500                                      /* the list of effects at 0x488a00 grows as needed; ours stop here, for the speed */
#define SMOKE M32(0x458cb4)
#define IMPACT(k) M32(0x458c64 + 4 * (k))             /* five kinds of hits */
#define DEATH(k) M32(0x458c78 + 4 * (k))              /* fifteen kinds of explosions */
typedef struct { int x, y, size, left; } Ruin;        /* pixels, cells, ticks */
typedef struct { int x, y, id, flip, size; u32 at, stay; } Wreck; static Wreck g_wreck[64]; static int g_nw;     /* what is left lying, with the modern art: pictures 4000 and up of modern.pack */
static Ruin g_ruin[24]; static u32 g_r = 1;
static int any(int n) { g_r = g_r * 1103515245 + 12345; return (int)(g_r >> 16 & 0x7fff) % max(n, 1); }
static int room(void) { int i, n = MOST; u32 l = M32(0x488a00); for (i = 0; l && i < (int)M32(0x458af0); i++) if (M32(l + 4 * i)) n--; return n; }
static int seen(int x, int y) {                       /* near the picture and not under the fog */
    int cx = (int)M32(0x458484), cy = (int)M32(0x458488), w = (int)M32(0x4585d4), h = (int)M32(0x4585d8); if (x < cx - 64 || y < cy - 64 || x > cx + g_w + 64 || y > cy + GH + 64 || x < 0 || y < 0 || x / 32 >= w || y / 32 >= h) return 0;
    return !M32(0x4585ec) || M8(M32(0x4585ec) + y / 32 * w + x / 32) != 0;
}
static void show(int x, int y, int z, u32 anim, int delay, int rounds) {
    u32 e; if (anim > 4096 || !seen(x, y)) return; e = game(0x434e84, x, y, z, anim); if (e) { M32(e + 0x38) = delay; M32(e + 0x18) *= rounds; }
}
void ruin_new_map(void) { fx_new_map(); memset(g_ruin, 0, sizeof g_ruin); memset(g_wreck, 0, sizeof g_wreck); }
static void leave(int x, int y, int id, int flip, int size, u32 stay) { Wreck *w = &g_wreck[g_nw++ & 63]; w->x = x; w->y = y; w->id = id; w->flip = flip; w->size = size; w->at = M32(0x4585cc); w->stay = stay; }
void ruin_unit(u32 u) {                               /* a vehicle dies: src/fx.c. 4000 + 5 x type + direction */
    int t = (s16)M16(u + 0x264), d = (s16)M16(u + 0x22a) & 7; if (t < 0 || t > 39) return;     /* ships and soldiers have no such picture */ leave((s16)M16(u + 0x222) + 16, (s16)M16(u + 0x224) + 16, 4000 + 5 * t + (d > 4 ? 8 - d : d), d > 4, 1, 500);
}
void orig_004167E0(Cpu *c); void hook_004167E0(Cpu *c) {     /* the ground is painted, next come the flowers. EAX, EDX: the view */
    int i, k, n = (int)M32(0x4586bc), cx = (int)EAX, cy = (int)EDX; u32 now = M32(0x4585cc); for (i = 0; i < 64; i++) { Wreck *w = &g_wreck[i]; int age = (int)(now - w->at), left = (int)w->stay - age; if (!w->stay) continue; if (age < 0 || left <= 0) { w->stay = 0; continue; } if (!seen(w->x, w->y)) continue;
        for (k = 0; w->size > 1 && k < n; k++) { u32 b = M32(0x4586b8) + k * 0x114; int x = (s16)M16(b + 0xc4), y = (s16)M16(b + 0xc6), s = (s16)M16(b + 0x20) * 32, r = w->size * 16; if (!(M8(b + 0xc8) & 2) && x < w->x + r && y < w->y + r && x + s > w->x - r && y + s > w->y - r) { w->stay = 0; break; } }     /* somebody builds here */
        if (w->stay) hd_wreck(w->id, w->x - cx, w->y - cy, w->flip, min(age / 6.f, min(left / 60.f, 1))); }
    orig_004167E0(c);
}
void orig_004418E0(Cpu *c); void hook_004418E0(Cpu *c) {     /* a building explodes; EAX: the building */
    u32 b = EAX; int x = (s16)M16(b + 0xc4), y = (s16)M16(b + 0xc6), n = (s16)M16(b + 0x20), kind = (s16)M16(b + 0xfc), i, k, best = 0; orig_004418E0(c); if (n > 0 && n < 9) fx_building(x, y, n); if (n < 1 || n > 8) return;
    if (kind < 0 || kind > 14) kind = 0;
    if (seen(x + n * 16, y + n * 16)) for (i = 0; i < n * n + 2 && room() > 0; i++) show(x + any(n * 32) - 16, y + any(n * 32) - 16, 6 + any(20), i % 3 ? DEATH(kind) : IMPACT(any(5)), 12 + i * 40 / (n * n + 2) + any(8), 1);     /* the stores go up one after another */
    for (k = 0; k < 24; k++) if (g_ruin[k].left < g_ruin[best].left) best = k; g_ruin[best].x = x; g_ruin[best].y = y; g_ruin[best].size = n; g_ruin[best].left = 240 + 40 * n; leave(x + n * 16, y + n * 16, 4200 + (s16)M16(b + 0xde), 0, n, 1200);
}
void ruin_tick(void) {
    static int t; static u32 last; int i, k, n; if (M32(0x4585cc) == last) return; last = M32(0x4585cc); t++; if (room() < 0) return;     /* called more than once in a tick */
    for (i = 0; i < 24; i++) if (g_ruin[i].left > 0) { Ruin *r = &g_ruin[i]; int s = r->size * 32; r->left--;
        if ((t + i) % max(4, 12 - r->size) == 0) show(r->x + any(s), r->y + any(s), 4, SMOKE, 0, 1); if (r->left > 80 && any(18) == 0) show(r->x + any(s), r->y + any(s), 4, IMPACT(any(5)), 0, 1); }
    for (i = 0, n = (int)M32(0x4586bc); i < n; i++) { u32 b = M32(0x4586b8) + i * 0x114; int hp, full, s; if ((t + i) % 9 || M8(b + 0xc8) & 2 || (s16)M16(b + 0xf8) > 0) continue; hp = (s16)M16(b + 0x64); full = (s16)M16(b + 0x66); if (full < 1 || hp * 2 >= full) continue;
        s = (s16)M16(b + 0x20) * 32; for (k = 0; k < (hp * 4 < full ? 2 : 1); k++) show((s16)M16(b + 0xc4) + s / 5 + any(s * 3 / 5), (s16)M16(b + 0xc6) + s / 5 + any(s * 3 / 5), 10, SMOKE, any(6), 1);
        if (hp * 4 < full && any(5) == 0) show((s16)M16(b + 0xc4) + s / 5 + any(s * 3 / 5), (s16)M16(b + 0xc6) + s / 5 + any(s * 3 / 5), 10, IMPACT(any(5)), 0, 1); }
}
