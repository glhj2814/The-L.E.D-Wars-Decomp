/* Smooth movement. The rules move everything about 20 times a second. Between two steps units, their smoke and shots are drawn part of the
   way from the old place to the new one. Only drawing sees those places: they are put back before anything else runs, so the rules, saved
   games and network games stay exactly the same. */
#include "host.h"
#include "settings.h"
#include "tutorial.h"
#define HOOK(a) void orig_##a(Cpu *c); void hook_##a(Cpu *c)
#define UNITS 4096
#define SHOTS 1024
#define FAR_ 40                                       /* pixels in one step; more is a jump, not a move */
typedef struct { u32 extra; s16 x, y, z, type; } Place; typedef struct { u32 path; s16 pos, x, y, z; } Shot;
static Place g_old[UNITS], g_was[UNITS], g_real[UNITS]; static Shot g_shot[SHOTS], g_swas[SHOTS]; static int g_nold, g_nshot; static u32 g_tick; static double g_at, g_len = 51, g_due;
void smooth_schedule(double due, double len) { g_due = due; g_len = len; }     /* the step now allowed was due at this time */

static u32 unit_at(int i) { return M32(0x4585f8) + i * 0x266; }
static u32 shot_at(int i) { return M32(0x458c5c) + i * 0x26; }
static int nunits(void) { s32 n = (s32)M32(0x4585fc); return n < 0 || !M32(0x4585f8) ? 0 : n > UNITS ? UNITS : n; }
static int nshots(void) { s32 n = (s32)M32(0x458c60); return n < 0 || !M32(0x458c5c) ? 0 : n > SHOTS ? SHOTS : n; }
static u32 shot_path(u32 p) { return M32(p + (M8(p + 0x12) & 2 ? 0x18 : 0x14)); }
static int g_ruled; static void step(Cpu *c, void (*f)(Cpu *)) {          /* one step of the rules: remember where everything was */
    int i, nu = nunits(), ns = nshots(); u32 t = M32(0x4585cc), p; double now;
    for (i = 0; i < nu; i++) { p = unit_at(i); g_was[i].extra = M32(p + 0x1c); g_was[i].x = M16(p + 0x222); g_was[i].y = M16(p + 0x224); g_was[i].z = M16(p + 0x25e); g_was[i].type = M16(p + 0x264); }
    for (i = 0; i < ns; i++) { p = shot_at(i); g_swas[i].path = M8(p + 0x12) & 1 ? 0 : shot_path(p); g_swas[i].pos = M16(p + 0x1e); }
    poison(1); f(c); poison(0); if (M32(0x4585cc) == t) return;             /* a network step still waits for the others */
    for (i = nshots(); i-- > 0; ) { p = shot_at(i); if (!(M8(p + 0x12) & 1) && (s16)M16(p + 0x1e) >= (s16)M16(p + 0x1c)) M8(p + 0x12) |= 1; }     /* finished shots. The original clears them away while it draws: a picture left out changed the order of the next hits, and two PCs went apart */
    memcpy(g_old, g_was, nu * sizeof *g_old); memcpy(g_shot, g_swas, ns * sizeof *g_shot); g_nold = nu; g_nshot = ns; g_tick = M32(0x4585cc);
    { static int old = -1; if (old < 0) old = g_test && getenv("LEDWARS_OLDPLACE"); if (!old) g_ruled = 1; }
    now = now_ms(); g_at = now - g_due < 20 && now >= g_due ? g_due : now;
}
void mission_hash(void);
HOOK(00416CEC) { u32 p = M32(0x45871c); int hold = M32(0x458840) != 0; if (hold) M32(0x45871c) = 1; step(c, orig_00416CEC); if (hold) M32(0x45871c) = p; if (g_ruled) { g_ruled = 0; if (g_test) mission_hash(); poison(1); war_step(); poison(0); } }     /* the mission waits while the Options screen is open; a network game cannot */
HOOK(00416B78) { step(c, orig_00416B78); if (g_ruled) { u32 r = EAX; g_ruled = 0; if (g_test) mission_hash(); poison(1); war_step(); poison(0); EAX = r; } }

static double part(void) { double a; if (!g_set[S_SMOOTH] || g_tick != M32(0x4585cc)) return 1; a = (now_ms() - g_at) / g_len; return a < 0 ? 0 : a > 1 ? 1 : a; }
static s16 mix(int a, int b, double k) { return (s16)floor(a + (b - a) * k + 0.5); }
double smooth_now(void) { if (replay_on()) return replay_time(); return M32(0x4585cc) + (g_tick == M32(0x4585cc) ? part() : 0); }
static double g_part = 1;
static int on = -1; int smooth_kept;                  /* smoke that would have left the view; test runs report it */
static void note(void) {                              /* test aid: LEDWARS_SMOOTHLOG=1 writes where moving units are drawn */
    int i; u32 p; if (on < 0) on = getenv("LEDWARS_SMOOTHLOG") != NULL; if (!on || g_tick != M32(0x4585cc)) return;
    for (i = 0; i < min(nunits(), g_nold); i++) { p = unit_at(i); if (g_old[i].extra == M32(p + 0x1c) && M32(p + 0x1d6) >> 16 && (M16(p + 0x226) || M16(p + 0x228))) LOG("drawn unit %d tick %u at %d %d", i, g_tick, (s16)M16(p + 0x222), (s16)M16(p + 0x224)); }
}
HOOK(004398BC) {                                      /* queue the pictures of all units */
    int i, n = min(nunits(), g_nold); u32 p; double k = g_part = part(); if (k >= 1) { note(); rank_draw(1); spy_draw(1); orig_004398BC(c); spy_draw(0); return; }
    for (i = 0; i < n; i++) {
        const Place *o = &g_old[i]; Place *r = &g_real[i]; p = unit_at(i); r->x = M16(p + 0x222); r->y = M16(p + 0x224); r->z = M16(p + 0x25e); r->extra = M32(p + 0x1c); r->type = 0;
        if (o->extra != r->extra || o->type != (s16)M16(p + 0x264) || (o->x == r->x && o->y == r->y && o->z == r->z) || abs(o->x - r->x) > FAR_ || abs(o->y - r->y) > FAR_) continue;
        r->type = 1; M16(p + 0x222) = mix(o->x, r->x, k); M16(p + 0x224) = mix(o->y, r->y, k); M16(p + 0x25e) = mix(o->z, r->z, k);
    }
    note(); rank_draw(1); spy_draw(1); orig_004398BC(c); spy_draw(0);
    for (i = 0; i < n; i++) if (g_real[i].type) { p = unit_at(i); M16(p + 0x222) = g_real[i].x; M16(p + 0x224) = g_real[i].y; M16(p + 0x25e) = g_real[i].z; }
}
HOOK(00428F38) {                                      /* queue one picture: smoke stays with the unit it belongs to */
    if (M32(ESP) == 0x435097 && g_part < 1) {
        int i, n = min(nunits(), g_nold);
        for (i = 0; i < n; i++) { u32 e = g_real[i].extra; if (g_real[i].type && e && M32(e + 0x18) == ESI && M32(unit_at(i) + 0x1c) == e) { const Place *o = &g_old[i], *r = &g_real[i];
            EAX += mix(o->x, r->x, g_part) - r->x; EDX += mix(o->y, r->y, g_part) - r->y - (mix(o->z, r->z, g_part) - r->z); break; } }
        /* the game has already found it to be in view, and its drawing code runs away with a picture that is not: keep a line of it there */
        { u32 x = EAX, y = EDX; EAX = (u32)max(1 - (s32)EBX, min((s32)EAX, (s32)M32(0x45859c) - 1)); EDX = (u32)max(1 - (s32)ECX, min((s32)EDX, (s32)M32(0x4585a0) - 1)); smooth_kept += EAX != x || EDX != y; }
    }
    orig_00428F38(c);
}
HOOK(004435D8) {                                      /* draw the shots; this runs after the step, not before it */
    static struct { u32 at, path; s16 pos, v[3]; } keep[SHOTS]; int i, j, nk = 0, n = min(nshots(), g_nshot); double k = part(); u32 p, q;
    if (k < 1) for (i = 0; i < n; i++) {
        s16 pos; p = shot_at(i); pos = M16(p + 0x1e); if (M8(p + 0x12) & 1 || !g_shot[i].path || g_shot[i].path != shot_path(p) || pos <= g_shot[i].pos || g_shot[i].pos < 1) continue;
        keep[nk].at = p; keep[nk].path = 0; keep[nk].pos = pos;
        if (!(M8(p + 0x12) & 2)) M16(p + 0x1e) = mix(g_shot[i].pos, pos, k);          /* one point per pixel */
        else if (pos == g_shot[i].pos + 1 && pos < (s16)M16(p + 0x1c)) {              /* one point per step */
            q = M32(p + 0x18) + 6 * pos; keep[nk].path = q; for (j = 0; j < 3; j++) { keep[nk].v[j] = M16(q + 2 * j); M16(q + 2 * j) = mix((s16)M16(q - 6 + 2 * j), keep[nk].v[j], k); }
        } else continue;
        nk++;
    }
    if (on > 0) for (i = 0; i < nk; i++) { p = keep[i].at; q = shot_path(p) + (keep[i].path ? 6 : 4) * (s16)M16(p + 0x1e); LOG("drawn unit %d tick %u at %d %d", 5000 + (int)((p - M32(0x458c5c)) / 0x26), g_tick, (s16)M16(q), (s16)M16(q + 2)); }
    { int cx = (int)EAX, cy = (int)EDX; fx_shots(c); weather_draw(cx, cy); }
    for (i = 0; i < nk; i++) if (keep[i].path) for (j = 0; j < 3; j++) M16(keep[i].path + 2 * j) = keep[i].v[j]; else M16(keep[i].at + 0x1e) = keep[i].pos;
}
