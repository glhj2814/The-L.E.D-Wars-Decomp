/* Controls that later strategy games made common: selecting by kind, the next idle worker, jumping to the selection, and a mouse where the left
   button only selects and the right one only gives orders. Everything ends in the game's own selection marks and orders, so its rules, saved
   games and network games do not notice. The original mouse is still there (Mouse buttons on the Controls page). */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#define MAXSEL 1024
static s32 g_list[MAXSEL]; static int g_n; static double g_mode2;     /* waiting for the network orders that mark the units */
static u32 at(int i) { return M32(0x4585f8) + i * 0x266; }
static int count(void) { s32 n = (s32)M32(0x4585fc); return n < 0 || !M32(0x4585f8) ? 0 : n; }
static int me(void) { return (s32)M32(0x4585b4); }
static int alive(int i) { u32 u; if (i < 0 || i >= count()) return 0; u = at(i); return !(M8(u + 0x21c) & 2) && !M16(M32(u + 0x1c) + 0x10); }     /* not dead, not inside a transport */
static int mine(int i) { return alive(i) && (s16)M16(at(i) + 0x212) == me(); }
static int marked(int i) { return mine(i) && (M16(at(i) + 0x236) >> me() & 1); }
static int single(void) { s32 i = (s32)M32(0x458608); return mine(i) ? i : -1; }
static int several(void) { return M32(0x458604) == 2; }
static int in_view(int i) { int x = (s16)M16(at(i) + 0x222) - (int)M32(0x458484), y = (s16)M16(at(i) + 0x224) - (int)M32(0x458488); return x > -8 && y > -8 && x < (int)M32(0x45859c) + 8 && y < (int)M32(0x4585a0) + 8; }
static int building(int i) { return i >= 0 && i < (int)M32(0x4586bc) && !(M8(M32(0x4586b8) + i * 0x114 + 0xc8) & 2) && (s16)M16(M32(0x4586b8) + i * 0x114 + 0x92) == me(); }

static u32 game(u32 fn, u32 a, u32 d, u32 b, u32 x, int n, u32 s) { Cpu *c = cur_cpu(); Reg sv[8]; u32 r; int t = war_out(); memcpy(sv, c->r, sizeof sv); EAX = a; EDX = d; EBX = b; ECX = x; r = guest_call(fn, n, s); war_back(t); memcpy(c->r, sv, sizeof sv); return r; }
static void order(u32 code, u32 a, u32 b, u32 v) { game(0x425cac, code, a, b, me(), 1, v); }
/* An order out of the rules of a war over the network: every PC finds it by itself in the same step, so it is carried out at once and never sent */
static int at_once(u32 fn, u32 code, int p, int unit, u32 v) {
    Cpu *c = cur_cpu(); u32 s = (ESP - 256) & ~15u, was = ESP; if (!war_ruling()) return 0; memset(MEM(s), 0, 24); M32(s) = order_code(code, (u32)unit, 0xffff, v); M32(s + 4) = M32(0x4585cc); M16(s + 8) = (u16)unit; M16(s + 10) = 0xffff; M16(s + 12) = (u16)p; M16(s + 14) = (u16)v;
    ESP = s - 64; game(fn, s, 0, 0, 0, 0, 0); ESP = was; return 1;
}
void rts_attack(int p, int unit, int target) { if (at_once(0x426694, 0xc9, p, unit, (u32)target)) return; game(0x425cac, 0xc9, (u32)unit, 0xffff, (u32)p, 1, (u32)target); }     /* the order a player gives with the mouse */
void rts_storm(int p, int unit, int house) { at_once(0x426a04, 0xd3, p, unit, (u32)house); }
void rts_march(int p, int unit, u32 cell) { if (at_once(0x426438, 200, p, unit, cell)) return; game(0x425cac, 200, (u32)unit, 0xffff, (u32)p, 1, cell); }
void rts_goto(u32 cell) { order(200, M32(0x458608), 0xffff, cell); }     /* test scripts: the selected unit goes there */
static void answer(int i) { u32 v = game(0x410174, (u32)(s32)(s16)M16(M32(at(i) + 0x1c) + 0x16), me(), 0, 0, 0, 0); if (v) game(0x411708, v, 0, 0, 0, 0, 0); }     /* the unit's voice */

static void take(int i) { int k; for (k = 0; k < g_n; k++) if (g_list[k] == i) return; if (g_n < MAXSEL) g_list[g_n++] = i; }
static void take_selected(void) { int i; if (several()) { for (i = 0; i < count(); i++) if (marked(i)) take(i); } else if ((i = single()) >= 0) take(i); }
static void clear(void) {
    int i; if (M32(0x4587d4)) { if (several()) order(0xd5, 0, 0, 0); } else for (i = 0; i < count(); i++) M16(at(i) + 0x236) &= ~(1 << me());
    M32(0x458604) = 0; M32(0x458608) = M32(0x4586c4) = 0xffffffff; M32(0x458830) = 0; M32(0x458c4c) = M32(0x458c50) = 0xffffffff; g_mode2 = 0;
}
static void select_list(void) {
    int i; clear(); if (!g_n) return; if (g_n == 1) M32(0x458608) = g_list[0];
    else if (!M32(0x4587d4)) { for (i = 0; i < g_n; i++) M16(at(g_list[i]) + 0x236) |= 1 << me(); M32(0x458604) = 2; }
    else { for (i = 0; i < g_n && i < 60; i++) order(0xdd, g_list[i], 0, 1); g_mode2 = now_ms() + 3000; }     /* in a network game all players have to hear of it */
    answer(g_list[0]);
}
static void look_at(int x, int y) { x -= (int)M32(0x45859c) / 2; y -= (int)M32(0x4585a0) / 2; M32(0x45872c) = max(x, 0); M32(0x458730) = max(y, 0); M32(0x45873c) = 1; }
static void look_at_unit(int i) { look_at((s16)M16(at(i) + 0x222), (s16)M16(at(i) + 0x224)); }

static void same(const u8 *type, int everywhere) { int i, t; for (i = 0; i < count(); i++) if (mine(i) && (t = (s16)M16(at(i) + 0x264)) >= 0 && t < 256 && type[t] && (everywhere || in_view(i))) take(i); }
void rts_key(int k) {
    static double last; static int lastk, idle = -1; static u8 type[256]; double t = now_ms(); int i, again = k == lastk && t - last < 1500, n; last = t; lastk = k;
    if (!playing() || M32(0x458840) || M32(0x45871c) || M32(0x45847c)) return; M32(0x458c14) = 0xffffffff; g_n = 0;
    switch (k) {
    case 1: if (!again) { memset(type, 0, sizeof type); take_selected(); if (!g_n && mine((s32)M32(0x458600))) take((s32)M32(0x458600)); for (i = 0; i < g_n; i++) type[M16(at(g_list[i]) + 0x264) & 255] = 1; n = g_n; g_n = 0; if (!n) { notice("Select a unit first"); return; } }     /* twice: on the whole map */
        same(type, again); select_list(); break;
    case 2: for (i = 0; i < count(); i++) if (mine(i) && (s16)M16(at(i) + 0x1ea) > 0 && (s16)M16(at(i) + 0x1f6) > 0) take(i); if (g_n) select_list(); else notice("No fighting units"); break;
    case 3: for (i = 0; i < count(); i++) if (mine(i) && in_view(i)) take(i); if (g_n) select_list(); break;
    case 4: for (n = count(), i = 1; i <= n; i++) { int q = (idle + i + n) % n; u32 u = at(q); if (mine(q) && ((s16)M16(u + 0x264) == 20 || M8(u + 0x210) & 12) && !M16(u + 0x200) && !M16(u + 0x226) && !M16(u + 0x228)) { idle = q; take(q); select_list(); look_at_unit(q); return; } } notice("No idle workers"); break;
    case 5: take_selected(); if (g_n) look_at_unit(g_list[0]); else if (building((s32)M32(0x4586c4))) { u32 b = M32(0x4586b8) + M32(0x4586c4) * 0x114; long long cell = (s32)game(0x40a678, b, 0, 0, 0, 0, 0); if (cell >= 0 && M32(0x4585d4)) look_at((int)(cell % M32(0x4585d4)) * 32 + 32, (int)(cell / M32(0x4585d4)) * 32 + 32); } break;
    case 6: if (large_on()) lead_do(1); else notice("Only armies in War of Attrition have a leader"); break;
    }
}
int rts_double(void) {                                /* 1: a double click on an own unit takes all of its type in view */
    int h = (s32)M32(0x458600); u8 type[256] = {0}; if (!playing() || M32(0x458840) || M32(0x45871c) || M32(0x45883c) || M32(0x458c14) != 0xffffffff || !mine(h)) return 0;
    type[M16(at(h) + 0x264) & 255] = 1; g_n = 0; if (M32(0x4586d0)) take_selected(); same(type, 0); select_list(); return 1;
}

/* After the panels had their turn and before the game looks at a click on the map */
void rts_mouse(void) {
    static int was, px, py, ok, drag, nk; static s32 keep[MAXSEL]; int held = M32(0x48823c) & 1, click = (int)M32(0x48822c), modern = g_set[S_MODERN] && g_device != 2, shift = M32(0x4586d0) != 0, i, h, hb, one, far_;
    int x = (int)M32(0x488220) + (int)M32(0x488230), y = (int)M32(0x488240) + (int)M32(0x488234), press = held && !was; u32 b; was = held;
    if (g_mode2) { for (i = 0; i < count() && !marked(i); i++); if (i < count()) { M32(0x458604) = 2; g_mode2 = 0; } else if (now_ms() > g_mode2) g_mode2 = 0; }
    if (press) { px = x; py = y; drag = nk = 0; ok = 0; }
    if (M32(0x45883c) || M32(0x458c1c) || M32(0x45871c) || M32(0x458c14) != 0xffffffff || M32(0x458c18) != 0xffffffff || M32(0x458c20) != 0xffffffff || M32(0x458c38) != 0xffffffff) return;
    if (press) ok = 1; h = (s32)M32(0x458600); hb = (s32)M32(0x4586c0); one = single(); far_ = abs(x - px) > 6 || abs(y - py) > 6;
    if (drag == 1 && M32(0x4586d4) != 0xffffffff) { M32(0x491df0) = px; M32(0x491df4) = py; drag = 2; }     /* the box starts where the button went down */
    if (held && ok && !drag && far_ && (modern || shift) && (one >= 0 || several())) {     /* the original draws no box while something is selected */
        if (shift) { g_n = 0; take_selected(); nk = g_n; memcpy(keep, g_list, nk * sizeof *keep); } clear(); drag = 1; }
    if (click == 1 && ok) {
        ok = 0;
        if (nk) { g_n = 0; for (i = 0; i < nk; i++) if (mine(keep[i])) take(keep[i]); for (i = 0; i < count(); i++) if (mine(i) && M16(at(i) + 0x250)) take(i); nk = 0; select_list(); M32(0x48822c) = 0; return; }
        if (!far_ && mine(h)) {
            if (shift) { g_n = 0; take_selected(); for (i = 0; i < g_n && g_list[i] != h; i++); if (i < g_n) g_list[i] = g_list[--g_n]; else take(h); select_list(); M32(0x48822c) = 0; }
            else if (modern && (one >= 0 || several() || (s32)M32(0x458608) >= 0) && M8(at(h) + 0x210) & 0x10) { g_n = 0; take(h); select_list(); M32(0x48822c) = 0; }     /* a transport: boarding is an order. The one selected may just have got in */
        } else if (modern && (one >= 0 || several())) { clear(); if (!far_ && h < 0 && building(hb)) M32(0x4586c4) = hb; M32(0x48822c) = 0; }
    } else if (click == 2 && modern && (one >= 0 || several())) {
        int go = 1; if (mine(h)) go = (M8(at(h) + 0x210) & 0x10) != 0;
        else if (h < 0 && building(hb)) { b = M32(0x4586b8) + hb * 0x114; go = 0; if (one >= 0) { u32 u = at(one); go = M8(u + 0x210) & 12 ? M16(b + 0xde) == M16(M32(u + 0x1c) + 8) : (M8(b + 0xc8) & 0x40) != 0; } }     /* bring home, repair */
        M32(0x48822c) = go; }
}
/* A group key selects. Pressed twice, it also goes there; the original always jumped. */
void orig_0043CDF4(Cpu *c);
void hook_0043CDF4(Cpu *c) { static u32 key; static double t; double now = now_ms(); int twice = key == EAX && now - t < 500; u32 s = M32(0x4586d0); key = EAX; t = now; if (g_set[S_MODERN] && !twice) M32(0x4586d0) = 1; orig_0043CDF4(c); M32(0x4586d0) = s; tutorial_group(); }
void orig_0043CFD0(Cpu *c); void hook_0043CFD0(Cpu *c) { u32 f = M32(ESP + 4); if (f == 0x456f84 && spy_silent()) { RET(0); return; } /* "is accepting propaganda": here he was bought, or has gone his own way */ if (f == 0x457138 || f == 0x457148) M32(ESP + 8) += 1; if (f == 0x457028 && large_on()) { static u32 b; int p = (int)(M32(ESP + 8) - 0x4772e0) / 0x8e; if (!b) b = galloc(32); if (b && p >= 0 && p < 4) { strcpy((char *)MEM(b), army_name(p)); M32(ESP + 8) = b; } }     /* "Our friend ..." */
    orig_0043CFD0(c); }     /* messages: the group on key 1 was called group 0 */
void orig_0043CF34(Cpu *c); void hook_0043CF34(Cpu *c) { orig_0043CF34(c); tutorial_frame(); large_frame(); uniform_frame(); rts_mouse(); }     /* the console text: the last thing before the clicks on the map */
