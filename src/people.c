/* War of Attrition between people: what they decide on the pages and panels of the mode.
   A press of a button goes to every PC as one more kind of order beside those of the original, and all carry it out in the same step, together with the other rules (war_step in large.c).
   The rules of the mode were written for one person, who is "me". So an order is carried out as the person who gave it: for that time the local player's number is his, and what the
   mode remembers of each person (offers, promises, plans, the state of a page) is exchanged for his. The routines of the original always see who really sits at this PC (game() in tutorial.c),
   because they uncover the map, sound and draw for him. What a page only shows stays on this PC and is never sent. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#include "net.h"
#define ME M32(0x4585b4)
#define KIND 0xde                                     /* the original stores and sorts this kind, but does nothing with it. Others outside of its list never arrive */
#define MOST 48
static struct { u8 *at, *keep; u32 n; int rule; } g_part[MOST]; static int g_parts, g_new;     /* what every person has for himself; rule: it counts for the war, else it is only shown */
static int g_home, g_live = -1, g_acting, g_in, g_x, g_y; static u32 g_real[3], g_his[3];      /* whose values are in place; what is selected here, and what he had selected */
static struct { u16 what, object, player, value; u32 index; } g_todo[128]; static int g_n;
static u8 g_seen[512 * 512];                                                                    /* a bit for each person who has been near this cell */

void war_mine(void *at, u32 n, int rule) {
    int i; for (i = 0; i < g_parts && g_part[i].at != at; i++); if (i == g_parts) { if (i == MOST) { LOG("people: no room for more"); return; } g_part[i].at = at; g_part[i].n = n; g_part[i].rule = rule; g_part[i].keep = malloc(8 * n); g_parts++; }
    { int p; for (p = 0; p < 8; p++) memcpy(g_part[i].keep + p * n, at, n); }
}
void war_people_new(void) { g_new = 1; g_live = -1; g_acting = g_in = g_n = 0; }     /* a map has been loaded */
static void begin(void) { g_new = 0; g_live = g_home = (int)ME; memset(g_seen, 0, sizeof g_seen); pact_mine(); plan_mine(); duty_mine(); hire_mine(); rnd_mine(); ai_mine(); claim_mine(); sub_mine(); }

/* ---- as another person. Returns who it was before, for war_as() again; alone nothing changes ---- */
int war_as(int p) {
    int was = g_live, i; if (!g_netwar || was < 0 || p < 0 || p > 7 || p == was) return was;
    for (i = 0; i < g_parts; i++) { u32 n = g_part[i].n; memcpy(g_part[i].keep + was * n, g_part[i].at, n); memcpy(g_part[i].at, g_part[i].keep + p * n, n); } g_live = p; ME = (u32)p; return was;
}
void *war_of(int p, void *at) {                       /* the value of person p */
    int i; if (!g_netwar || g_live < 0 || p == g_live || p < 0 || p > 7) return at; for (i = 0; i < g_parts; i++) if ((u8 *)at >= g_part[i].at && (u8 *)at < g_part[i].at + g_part[i].n) return g_part[i].keep + p * g_part[i].n + ((u8 *)at - g_part[i].at); return at;
}
int war_acting(void) { return g_acting; }
int war_elsewhere(void) { return g_netwar && g_live >= 0 && g_live != g_home; }     /* what is said now is for another person's eyes */
void war_each(void (*f)(void)) { int p, k; if (!g_netwar) { f(); return; } for (p = 0; p < 4; p++) if (war_man(p)) { k = war_as(p); f(); war_as(k); } }
static void pick(u32 *s) { M32(0x458604) = s[0]; M32(0x458608) = s[1]; M32(0x4586c4) = s[2]; }
static void in(void) { g_real[0] = M32(0x458604); g_real[1] = M32(0x458608); g_real[2] = M32(0x4586c4); pick(g_his); g_in = 1; }
static void out(void) { if (g_in) pick(g_real); g_in = 0; }
int war_out(void) { int t; if (!g_netwar || g_live < 0 || (g_live == g_home && !g_in)) return -1; t = g_live | g_in << 3; out(); war_as(g_home); return t; }     /* a routine of the original is called */
void war_back(int t) { if (t < 0) return; war_as(t & 7); if (t >> 3) in(); }
int war_view(int *x, int *y) { if (!g_acting) return 0; *x = g_x; *y = g_y; return 1; }     /* the place he looks at, in cells */

/* ---- who knows which land. The original only keeps that for the person at this PC ---- */
int war_seen(int p, int x, int y) { int w = (int)M32(0x4585d4); if (!g_netwar) return M8(M32(0x4585ec) + y * w + x); return x >= 0 && y >= 0 && x < w && y * w + x < (int)sizeof g_seen && g_seen[y * w + x] >> p & 1; }
static void look(int p, int x, int y) { int w = (int)M32(0x4585d4), h = min((int)M32(0x4585d8), (int)sizeof g_seen / max(w, 1)), X, Y; if (p < 0 || p > 3 || !war_man(p)) return; for (Y = max(y - 9, 0); Y < min(y + 10, h); Y++) for (X = max(x - 9, 0); X < min(x + 10, w); X++) g_seen[Y * w + X] |= (u8)(1 << p); }
static void sight(void) {
    u32 t = M32(0x4585cc); int i; for (i = (int)(t % 20); i < (int)M32(0x4585fc); i += 20) { u32 u = M32(0x4585f8) + i * 0x266; if (!(M8(u + 0x21c) & 2)) look((s16)M16(u + 0x212), (s16)M16(u + 0x222) / 32, (s16)M16(u + 0x224) / 32); }
    if (t % 20 == 1) for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if (!(M8(b + 0xc8) & 2)) look((s16)M16(b + 0x92), (s16)M16(b + 0xc4) / 32, (s16)M16(b + 0xc6) / 32); }
}

/* ---- the orders: which page << 11 | what is selected << 9 | what;  the unit or building, or the column he looks at;  a player (3 bits) << 13 | the row he looks at ---- */
enum { NOBODY, ONE, GROUP, HOUSE };
int war_send_at(int page, int what, int how, int object, int q) {     /* 1: it is on its way, nothing more to do here */
    Cpu *c = cur_cpu(); Reg sv[8]; int y = ((int)M32(0x458488) + (int)M32(0x4585a0) / 2) / 32; if (!g_netwar || g_acting) return 0; if (g_live < 0 || war_cpu(g_home) || pact_size(g_home) < 1) return 1;
    if (how == NOBODY) object = ((int)M32(0x458484) + (int)M32(0x45859c) / 2) / 32;
    memcpy(sv, c->r, sizeof sv); EAX = KIND; EDX = (u32)(page << 11 | how << 9 | what); EBX = (u32)(object & 0xffff); ECX = (u32)g_home; guest_call(0x425cac, 1, (u32)((q & 7) << 13 | (y & 0x1fff))); memcpy(c->r, sv, sizeof sv); return 1;
}
int war_send(int page, int what, int q) {
    int i = (int)M32(0x458608), b = (int)M32(0x4586c4); if (!g_netwar || g_acting) return 0;
    if (page == TO_PACT || page == TO_PLAN || page == TO_DUTY || page == TO_HIRE || page == TO_INTEL) return war_send_at(page, what, NOBODY, 0, q); if (M32(0x458604) == 2) return war_send_at(page, what, GROUP, 0, q); if (i >= 0) return war_send_at(page, what, ONE, i, q); return b >= 0 ? war_send_at(page, what, HOUSE, b, q) : war_send_at(page, what, NOBODY, 0, q);
}
static int pact_word(int w) { return (w > 0 && w < 11) || w == 12 || w == 14 || w == 15 || w == 34 || w == 46; }
static int carry_out(int page, int what, int q) {     /* only what a button can say; everything else about it is looked at where it is done */
    int whom = q >= 0 && q < 4; switch (page) {
    case TO_PACT: if (!whom || !pact_word(what)) return 0; pact_do(what, q); return 1;
    case TO_PLAN: if (!whom || what < 2 || what > 7) return 0; plan_do(what, q); return 1;
    case TO_DUTY: if (!whom || !((what > 9 && what < 17) || what == 20)) return 0; duty_do(what, q); return 1;
    case TO_HIRE: if (!((what > 0 && what < 7) || what == 10 || what == 12)) return 0; hire_do(what, 0); return 1;
    case TO_INTEL: if (!whom || what != 2) return 0; intel_do(what, q); return 1;
    case TO_SPY: if (!(what < 50 || (what > 199 && what < 204))) return 0; spy_mission(what); return 1;
    case TO_SUIT: if (q > 3) return 0; spy_uniform(q); return 1;
    case TO_FORT: if (what > 11) return 0; fort_do(what); return 1;
    case TO_TOWER: if (what > 4) return 0; tower_do(what); return 1;
    case TO_RND: if (what > 3) return 0; rnd_do(what); return 1;
    case TO_RANK: if (what > 1) return 0; rank_do(what); return 1;
    case TO_LEAD: if (what > 1) return 0; lead_do(what); return 1;
    case TO_KILL: assassin_do(); return 1;
    case TO_SUB: sub_do(what); return 1;
    } return 0;
}
static void act(int k) {
    int p = g_todo[k].player, page = g_todo[k].what >> 11, how = g_todo[k].what >> 9 & 3, what = g_todo[k].what & 511, object = g_todo[k].object, q = g_todo[k].value >> 13, was, ok; if (p > 3 || !war_man(p)) return; if (q == 7) q = -1;
    if ((how == ONE && object >= (int)M32(0x4585fc)) || (how == HOUSE && object >= (int)M32(0x4586bc))) return;
    g_his[0] = how == GROUP ? 2 : 0; g_his[1] = how == ONE ? (u32)object : ~0u; g_his[2] = how == HOUSE ? (u32)object : ~0u; g_x = min(object, (int)M32(0x4585d4) - 1); g_y = min(g_todo[k].value & 0x1fff, (int)M32(0x4585d8) - 1);
    was = war_as(p); g_acting = 1; in(); ok = carry_out(page, what, q); out(); g_acting = 0; war_as(was); if (g_test) { static u8 had[32][512]; if (!had[page][what]++) LOG("people: page %d, order %d for the first time, player %d at tick %d%s", page, what, p, M32(0x4585cc), ok ? "" : ": nothing that a button says"); }
}
void orig_004280E4(Cpu *c); void hook_004280E4(Cpu *c) {     /* the original carries out the orders of this step and forgets them */
    u32 i, n = min(M32(0x4585c0), 128u); int k; net_orders_whole(); if (g_netwar) for (i = 0; i < n; i++) { u32 o = 0x476048 + 20 * i, at = M32(o + 16); if (M32(o) != KIND || M16(o + 8) < 2048 || g_n == 128) continue;
        for (k = g_n++; k > 0 && (g_todo[k - 1].player > M16(o + 12) || (g_todo[k - 1].player == M16(o + 12) && g_todo[k - 1].index > at)); k--) g_todo[k] = g_todo[k - 1]; g_todo[k].what = M16(o + 8); g_todo[k].object = M16(o + 10); g_todo[k].player = M16(o + 12); g_todo[k].value = M16(o + 14); g_todo[k].index = at; }
    orig_004280E4(c);
}
void war_people(void) { int k; if (!g_netwar) return; if (g_new) begin(); if (g_live < 0) return; sight(); for (k = 0; k < g_n; k++) act(k); g_n = 0; }     /* in every step, before the other rules */
void war_people_sum(void) { int i, p; if (g_live >= 0) for (i = 0; i < g_parts; i++) if (g_part[i].rule) for (p = 0; p < 4; p++) war_mix_in(p == g_live ? g_part[i].at : g_part[i].keep + p * g_part[i].n, g_part[i].n); }
