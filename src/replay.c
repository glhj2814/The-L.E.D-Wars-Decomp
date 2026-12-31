/* The replay of a war of attrition, right after its end. While the war goes on, what is drawn of every unit and building is noted twice a second, together with every hit; the replay puts it back into the
   lists that the game draws from, lets the view follow the fighting (film.c) and shows the blasts. Nothing of the rules runs in it, so it shows what happened and cannot change it. It lives in memory only:
   who leaves the end screen leaves the replay. When the notes grow too large every second one is dropped. */
#include "settings.h"
#include "tutorial.h"
#include <stdlib.h>
typedef struct { s16 x, y, z, anim, d0, d1, f0, f1, a0, a1; s8 type, own; s16 off; } Man;     /* 24 bytes */
typedef struct { u32 tick; int nu, nh; Man *man; u8 *house; } Shot; typedef struct { u32 tick; s16 x, y, n; } Hit;
#define SHOTS 4096
#define HITS 200000
#define HOUSE 0x114
#define MOST (96u << 20)
static Shot *g_shot; static Hit *g_hit; static int g_n, g_nhit, g_every = 10, g_on, g_speed = 8, g_next; static u32 g_bytes; static double g_t, g_at;
static u32 U(int i) { return M32(0x4585f8) + i * 0x266; }
static void wipe(void) { int i; for (i = 0; i < g_n; i++) { free(g_shot[i].man); free(g_shot[i].house); } g_n = g_nhit = g_on = g_next = 0; g_every = 10; g_bytes = 0; }
static void thin(void) { int i, k = 0; for (i = 0; i < g_n; i++) if (i & 1) { g_bytes -= g_shot[i].nu * sizeof(Man) + g_shot[i].nh * HOUSE; free(g_shot[i].man); free(g_shot[i].house); } else g_shot[k++] = g_shot[i]; g_n = k; g_every *= 2; LOG("replay: a note every %d ticks from now on", g_every); }
void replay_hit(int x, int y, int n) { if (!g_hit || g_on || g_nhit >= HITS || n < 5) return; g_hit[g_nhit].tick = M32(0x4585cc); g_hit[g_nhit].x = (s16)x; g_hit[g_nhit].y = (s16)y; g_hit[g_nhit++].n = (s16)min(n, 9999); }
void replay_note(void) {                              /* once a tick */
    static u32 was; u32 t = M32(0x4585cc); int i, nu, nh; Shot *s; if (g_on || t == was || M32(0x4587d4)) return; if (t < was || !g_shot) { wipe(); if (!g_shot) { g_shot = calloc(SHOTS, sizeof *g_shot); g_hit = malloc(HITS * sizeof *g_hit); } if (!g_shot || !g_hit) return; } was = t; if (t % g_every) return;
    if (g_n >= SHOTS || g_bytes > MOST) thin(); nu = (int)M32(0x4585fc); nh = (int)M32(0x4586bc); s = &g_shot[g_n]; s->tick = t; s->nu = nu; s->nh = nh; s->man = malloc(nu * sizeof(Man) + 1); s->house = malloc(nh * HOUSE + 1); if (!s->man || !s->house) { free(s->man); free(s->house); return; }
    for (i = 0; i < nu; i++) { u32 u = U(i); Man *m = &s->man[i]; m->x = M16(u + 0x222); m->y = M16(u + 0x224); m->z = M16(u + 0x25e); m->anim = M16(u + 0x1d2); m->d0 = M16(u + 0x1d4); m->d1 = M16(u + 0x1d6); m->f0 = M16(u + 0x218); m->f1 = M16(u + 0x21a); m->a0 = M16(u + 0x21c); m->a1 = M16(u + 0x21e); m->type = (s8)M16(u + 0x264); m->own = (s8)M16(u + 0x212); m->off = M16(M32(u + 0x1c) + 0x10); }
    memcpy(s->house, MEM(M32(0x4586b8)), nh * HOUSE); g_bytes += nu * sizeof(Man) + nh * HOUSE; g_n++;
}
int replay_on(void) { return g_on; } double replay_time(void) { return g_t; } int replay_speed(void) { return g_speed; } int replay_has(void) { return !M32(0x4587d4) && g_n > 20; }     /* of a war over the network nothing is noted */
void replay_start(void) { if (!replay_has()) return; g_on = 1; g_t = g_shot[0].tick; g_at = now_ms(); g_next = 0; if (M32(0x4585ec)) memset(MEM(M32(0x4585ec)), 1, M32(0x4585d4) * M32(0x4585d8)); M32(0x458608) = 0xffffffff; LOG("replay: starts, %d notes, %d hits, %u KB", g_n, g_nhit, g_bytes / 1024); }
static void show(void) {
    int lo = 0, hi = g_n - 1, i, nu = (int)M32(0x4585fc), nh = (int)M32(0x4586bc); const Shot *a, *b; float k; while (lo < hi) { int m = (lo + hi + 1) / 2; if (g_shot[m].tick <= g_t) lo = m; else hi = m - 1; } a = &g_shot[lo]; b = &g_shot[min(lo + 1, g_n - 1)]; k = b->tick > a->tick ? (float)((g_t - a->tick) / (b->tick - a->tick)) : 0; k = min(max(k, 0), 1);
    for (i = 0; i < nu; i++) { u32 u = U(i); const Man *m = &a->man[i], *n = &b->man[i]; int dx, dy, same; if (i >= a->nu) { M16(u + 0x21c) |= 2; continue; } same = i < b->nu && n->type == m->type && !(n->a0 & 2); dx = same ? n->x - m->x : 0; dy = same ? n->y - m->y : 0; if (abs(dx) > 400 || abs(dy) > 400) dx = dy = 0;
        if ((s16)M16(u + 0x264) != m->type && m->type >= 0) { memcpy(MEM(u + 0x20), MEM(M32(0x4585f0) + m->type * 0x266 + 0x20), 0x1b0); memcpy(MEM(u + 0x254), MEM(M32(0x4585f0) + m->type * 0x266 + 0x254), 10); M16(u + 0x264) = m->type; }     /* the place in the list belonged to another unit then */
        M16(u + 0x222) = (u16)(m->x + (int)(dx * k)); M16(u + 0x224) = (u16)(m->y + (int)(dy * k)); M16(u + 0x25e) = m->z; M16(u + 0x1d2) = m->anim; M16(u + 0x1d4) = m->d0; M16(u + 0x1d6) = m->d1; M16(u + 0x218) = m->f0; M16(u + 0x21a) = m->f1; M16(u + 0x21c) = m->a0; M16(u + 0x21e) = m->a1; M16(u + 0x212) = m->own; M16(u + 0x226) = M16(u + 0x228) = 0; M16(M32(u + 0x1c) + 0x10) = m->off; }
    for (i = 0; i < nh; i++) { u32 h = M32(0x4586b8) + i * HOUSE; if (i < a->nh) memcpy(MEM(h), a->house + i * HOUSE, HOUSE); else M8(h + 0xc8) |= 2; }
}
int replay_frame(void) {                              /* once a drawn frame at the end screen; 1: it runs */
    double t = now_ms(), dt = min(max(t - g_at, 0), 200); int x = (g_w - 420) / 2, y = 420, all, over, i; char b[80]; static int was; if (!g_on) return 0; g_at = t; g_t += dt / 50 * g_speed; all = g_shot[g_n - 1].tick;
    for (i = 0; g_next < g_nhit && g_hit[g_next].tick <= g_t; g_next++) { film_hit(g_hit[g_next].x, g_hit[g_next].y, g_hit[g_next].n); if (i++ < 6 && g_hit[g_next].n > 9) fx_replay(g_hit[g_next].x, g_hit[g_next].y, 24 + min(g_hit[g_next].n, 300) / 8); }
    if (g_t >= all) { g_t = all; show(); g_on = 0; LOG("replay: over"); return 0; } show();
    over = ui_begin(x, y, 420, 46); sprintf(b, "Replay  %d:%02d of %d:%02d", (int)g_t / 1200, (int)g_t % 1200 / 20, all / 1200, all % 1200 / 20); ui_text(x + 24, y + 16, 1, b); { static const int fast[4] = {2, 8, 20, 40}; int at = x + 210, l; for (i = 0; i < 4; i++) { sprintf(b, "x%d", fast[i]); l = ui_width(b) + 14; if (ui_button(at, y + 12, l, b) && M32(0x48822c) == 1) g_speed = fast[i]; at += l + 4; } if (ui_button(at, y + 12, ui_width("End") + 14, "End") && M32(0x48822c) == 1) g_t = all; } ui_end(); if (M32(0x48822c) && over) M32(0x48822c) = 0; (void)was; return 1;
}
