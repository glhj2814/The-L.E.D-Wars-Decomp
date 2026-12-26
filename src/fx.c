/* Blasts, shots and beams of the HD art, worked out on the graphics card. Pictures only: the rules and the game's random numbers do not notice.
   In War of Attrition everything that an army fires has the colour of its side, so that a great battle can be read: zealots purple, mercenaries acid
   green with gold, companies and countries the colour of their uniform. In the original missions the new blasts come with the modern look. */
#include "settings.h"
#include "tutorial.h"
#include "hdart.h"
#include <math.h>
#define SHOTS 1024
enum { BLAST, TRACER, BEAM, TRAIL, SPLASH, GOLDEN = 8 };      /* as in MODERN_FX in modern.h */
typedef struct { int x, y, size, seed, kind; double at; float life, rgb[3]; } Boom;
static Boom g_boom[128]; static int g_next; static struct { int x, y, who; u32 tick; } g_hit[64]; static int g_nhit;
void ruin_unit(u32 u); double smooth_now(void);                              /* src/smooth.c: the time in steps of the rules */
static float strength(void) { float k = HD_LOOK * 2; if (g_set[S_FILTER] != 4) return 0; return large_on() && k >= 0 ? 1 : k < 0 ? 0 : min(k, 1); }
int fx_replaces(int id, int w) {                      /* the flat clouds of the original explosions, where new ones are drawn; what is small, and soldiers who fall, stays */
    static u8 old[8192]; static u32 of; int k, i; if (w < 40 || strength() < 1) return 0; if (of != M32(0x458544)) { of = M32(0x458544); memset(old, 0, sizeof old);
        for (k = 0; k < 15; k++) { u32 a = M32(0x458c78 + 4 * k), q; int n; if (a > 4096 || !(q = M32(of + 4 * a))) continue; n = (int)M32(q + 4); if (k < 3) LOG("fx: explosion %d: %x %x %x %x", k, M32(q), M32(q + 4), M32(q + 8), M32(q + 12)); if (n < 1 || n > 64) n = (int)M32(q); for (i = 0; i < n && n <= 64; i++) { int f = (s16)M16(M32(q + 12) + 2 * i); if (f >= 0) old[f & 8191] = 1; } } }
    return id >= 0 && id < 8192 && old[id];
}
void fx_new_map(void) { memset(g_boom, 0, sizeof g_boom); memset(g_hit, 0, sizeof g_hit); }
static int at_sea(int x, int y) {                     /* pixels. 2 water with nothing on it, 1 water under a ship or a building, 0 land */
    int w = (int)M32(0x4585d4); u8 b; x >>= 5; y >>= 5; if (x < 0 || y < 0 || x >= w || y >= (int)M32(0x4585d8) || !M32(0x4585e8)) return 0; b = M8(M32(0x4585e8) + (y * w + x) * 0x1a); return (b & 3) != 1 ? 0 : b & 0x30 ? 1 : 2;
}
static void boom(int x, int y, int size, float life, double late, int who) {
    static const float fire[3] = {1, .42f, .08f}; Boom *b; float c[3]; int i, gold; for (i = 0; i < 128; i++) if (g_boom[i].size == size && !g_boom[i].kind && abs(g_boom[i].x - x) + abs(g_boom[i].y - y) < 10 && fabs(g_boom[i].at - smooth_now() - late) < 3) return;
    b = &g_boom[g_next++ & 127]; b->x = x; b->y = y; b->size = size; b->life = life; b->at = smooth_now() + late; b->seed = (x * 7 + y * 13 + g_next * 29) % 97; memcpy(b->rgb, fire, sizeof fire); b->kind = BLAST;
    if (large_on() && who >= 0) { gold = army_fire(who, c); for (i = 0; i < 3; i++) b->rgb[i] = fire[i] * .15f + c[i] * .85f; (void)gold; }
}
static void splash(int x, int y, int size) { Boom *b = &g_boom[g_next++ & 127]; b->x = x; b->y = y; b->size = size; b->life = 22; b->at = smooth_now(); b->seed = (x * 7 + y * 13 + g_next * 29) % 97; b->kind = SPLASH; b->rgb[0] = b->rgb[1] = b->rgb[2] = 1; }
void fx_try(int x, int y) { x += (int)M32(0x458484); y += (int)M32(0x458488); if (at_sea(x, y)) splash(x, y, 72); else boom(x, y, 60, 26, 0, -1); LOG("fx: blast at %d %d, sea %d", x, y, at_sea(x, y)); }     /* test aid */
static int shooter(int x, int y) {                    /* whose shot landed here */
    int i, n = min((int)M32(0x458c60), SHOTS), best = 48, who = -1; for (i = 0; i < n; i++) { u32 p = M32(0x458c5c) + i * 0x26; int d; if (M8(p + 0x12) & 1) continue; d = abs((s16)M16(p + 4) - x) + abs((s16)M16(p + 6) - y); if (d < best) { best = d; who = (s16)M16(p + 0x20); } } return who;
}
static int killer(int x, int y) { int i, best = 90, who = -1; for (i = 0; i < 64; i++) if (g_hit[i].tick && M32(0x4585cc) - g_hit[i].tick < 40) { int d = abs(g_hit[i].x - x) + abs(g_hit[i].y - y); if (d < best) { best = d; who = g_hit[i].who; } } return who; }
void fx_building(int x, int y, int n) {               /* pixels, cells */
    int i, who = killer(x + n * 16, y + n * 16), s = n * 32; boom(x + s / 2, y + s / 2, 60 + s, 46, 0, who); for (i = 0; i < n * n + 1 && i < 10; i++) boom(x + (i * 37 + 11) % s, y + (i * 53 + 23) % s, 44 + i * 7 % 26, 26, 6 + i * 4, who);
}
void orig_004417B0(Cpu *c); void hook_004417B0(Cpu *c) {     /* a shot lands: EAX x, EDX y, EBX height, ECX weapon */
    int x = (s16)EAX, gy = (s16)EDX, up = (s16)EBX, y = gy - up, w = (int)ECX, who = shooter(x, (s16)EDX), k = g_nhit++ & 63; g_hit[k].x = x; g_hit[k].y = y; g_hit[k].who = who; g_hit[k].tick = M32(0x4585cc) + 1; orig_004417B0(c); if (at_sea(x, gy) && up < 24) splash(x, y, w == 3 || w == 6 || w == 7 ? 84 : 52); if (up >= 24 || at_sea(x, gy) != 2) boom(x, y, w == 3 || w == 6 || w == 7 ? 46 : w == 5 || w == 8 ? 34 : 24, w == 1 || w == 2 ? 9 : 15, 0, who);
}
void orig_00441854(Cpu *c); void hook_00441854(Cpu *c) {     /* a unit dies; EAX: the unit */
    u32 u = EAX; int n = (s16)M16(u + 0x20), x = (s16)M16(u + 0x222), y = (s16)M16(u + 0x224) - (s16)M16(u + 0x25e); ruin_unit(u); orig_00441854(c); if (n > 1) boom(x + 16, y + 16, 40 + 22 * n, 26, 0, killer(x + 16, y + 16));
}
static int place(u32 p, int pos, int *x, int *y) {    /* where a shot is on its way, as draw_projectiles has it */
    int all = (s16)M16(p + 0x1c); u32 q; if (pos < 0 || pos >= all) return 0; if (M8(p + 0x12) & 2) { q = M32(p + 0x18) + 6 * pos; *x = (s16)M16(q); *y = (s16)M16(q + 2) - (s16)M16(q + 4); return 1; }
    q = M32(p + 0x14) + 4 * pos; *x = (s16)M16(q); *y = (s16)M16(q + 2) - (((s16)M16(p + 10) - (s16)M16(p + 8)) * pos / max(all, 1) + (s16)M16(p + 8)); return 1;
}
static void stroke(int kind, int ax, int ay, int bx, int by, int wide, float k, const float *rgb, int seed) {     /* from a to b, on the screen */
    float q[3]; int m = wide * 4 + 6, x = min(ax, bx), y = min(ay, by), w = abs(ax - bx), h = abs(ay - by); if (x + w < -m || y + h < -m || x > (int)M32(0x45859c) + m || y > (int)M32(0x4585a0) + m) return;
    q[0] = (float)fmod(smooth_now() / 20, 600); q[1] = (float)((int)(k * 100) + (seed & 63) / 64.f); q[2] = (float)wide; hd_fx(x - m, y - m, w + 2 * m, h + 2 * m, (bx < ax ? M_FLIP : 0) | (by < ay ? M_FLIPY : 0), kind, m, rgb, q);
}
void orig_004435D8(Cpu *c);
void fx_shots(Cpu *c) {                               /* draw the shots, each army's in its own colour. EAX, EDX: the view */
    u32 base = M32(0x458c5c); int n = (int)M32(0x458c60), cx = (int)EAX, cy = (int)EDX, i, pass, drawn = 0, war = large_on(); float k = strength(), rgb[3]; Cpu s = *c; double now = smooth_now(); if (k <= 0 || n < 0 || n > SHOTS) { orig_004435D8(c); return; } if (!base) orig_004435D8(c);
    for (pass = 0; base && pass < 2; pass++) {
        for (i = 0; i < n; i++) {
            u32 p = base + i * 0x26; int kind = (s16)M16(p + 0xe), pos = (s16)M16(p + 0x1e), all = (s16)M16(p + 0x1c), who = (s16)M16(p + 0x20), gold = 0, x, y, a, b, back, step = M8(p + 0x12) & 2; static const float tracer[3] = {1, .62f, .18f}, bolt[3] = {.25f, .6f, 1};
            if (M8(p + 0x12) & 1 || pos < 1 || pos + 1 >= all) continue; if (war && who >= 0 && who < 8) gold = army_fire(who, rgb); else memcpy(rgb, kind == 5 || kind == 8 ? bolt : tracer, sizeof rgb); if (!place(p, pos, &x, &y)) continue; x -= cx; y -= cy;
            if (kind == 5 || kind == 8) { if (!pass || !place(p, kind == 5 ? min(pos + 20, all - 1) : pos, &a, &b)) continue; stroke(BEAM | (gold ? GOLDEN : 0), (s16)M16(p) - cx, (s16)M16(p + 2) - (s16)M16(p + 8) - cy, a - cx, b - cy, 3, k, rgb, i * 7); continue; }
            if (kind == 3 || kind == 6 || kind == 7) { if (pass) continue; for (back = step ? 9 : 44; back > 0 && !place(p, pos - back, &a, &b); back--); if (back) stroke(TRAIL | (gold ? GOLDEN : 0), a - cx + 8, b - cy + 8, x + 8, y + 8, 4, k, rgb, i * 7); continue; }
            if (!pass) continue; for (back = step ? 2 : kind == 2 ? 20 : 15; back > 0 && !place(p, pos - back, &a, &b); back--); if (back) stroke(TRACER | (gold ? GOLDEN : 0), a - cx, b - cy, x, y, kind == 2 ? 3 : 2, k, rgb, i * 7);
        }
        if (!pass) { if (!n) { orig_004435D8(c); continue; } for (i = 0; i < n; i++) { u32 p = base + i * 0x26; int who = (s16)M16(p + 0x20); if (M8(p + 0x12) & 1 || (k >= 1 && ((s16)M16(p + 0xe) == 5 || (s16)M16(p + 0xe) == 8))) continue; *c = s;     /* the new beams stand in for the old thin lines */ M32(0x458c5c) = p; M32(0x458c60) = 1; hd_hue = war && who >= 0 && who < 8; if (hd_hue) army_fire(who, hd_hue_rgb); orig_004435D8(c); drawn++; } hd_hue = 0; M32(0x458c5c) = base; if (!drawn) { *c = s; M32(0x458c60) = 0; orig_004435D8(c); } M32(0x458c60) = n; }     /* all empty: once, for the way back */
    }
    for (i = 0; i < 128; i++) { Boom *b = &g_boom[i]; float q[3], t; int z; u32 f = M32(0x4585ec); if (!b->size || b->at > now + 200) continue; t = (float)((now - b->at) / b->life); if (t >= 1) { b->size = 0; continue; } if (t < 0) continue; z = b->size;
        if (b->x < cx - z || b->y < cy - z || b->x > cx + (int)M32(0x45859c) + z || b->y > cy + (int)M32(0x4585a0) + z) continue; if (f && b->x >= 0 && b->y >= 0 && b->x / 32 < (int)M32(0x4585d4) && b->y / 32 < (int)M32(0x4585d8) && !M8(f + b->y / 32 * M32(0x4585d4) + b->x / 32)) continue;
        q[0] = t; q[1] = (float)((int)(k * 100) + b->seed / 97.f); q[2] = (float)z; hd_fx(b->x - cx - z / 2, b->y - cy - z / 2, z, z, 0, b->kind, 0, b->rgb, q); }
}
