/* The troops that only one kind of army has, in the build menu of the original: behind the soldiers of a barracks and the vehicles of a factory stand those of the player's own side, with the
   picture of the unit and the badge of what it is. They cost LED only, one at a time in every building, and wait beside it when they are ready. What is still being trained when a game is saved
   is lost, but it is paid for when it is ready, not before */
#include "cpu.h"
#include "settings.h"
#include "tutorial.h"
#include "people.h"
enum { MERCS, KILLER, VETERANS, AGENT_, GUARD, FAITHFUL, FIGHTERS, GUARD_TANK, PROTOTYPE, RAIDER, OATH_TANK, STOLEN_TANK, SUBS };
#define T(k) (M32(0x4585f0) + (k) * 0x266)
#define MAN 16
#define ROCKET 19
#define AGENT 12
static const struct { const char *name, *what; s16 type, pct, secs; } g_sub[SUBS] = {
    {"Mercenaries", "Five men who fight for money. They hit harder, and want their pay every minute", MAN, 0, 10}, {"Assassin", "Kills soldiers with one blow and hunts leaders. The dearest man of all", MAN, 0, 20},
    {"Veterans", "Two sergeants of your band. They have seen worse", ROCKET, 500, 12}, {"Agent", "", AGENT, 0, 8}, {"Loyal guard", "Three men who love their country. They fight harder, and never for money", MAN, 450, 12},
    {"The faithful", "Two zealots. Every victory makes them stronger", MAN, 450, 12}, {"Volunteers", "Four people from the street with old rifles, nearly for nothing", MAN, 200, 8},
    {"Guard tank", "The heavy tank of the state guard, with thicker armour", 1, 170, 20}, {"Prototype", "A heavy tank from your laboratory, with a stronger gun", 1, 190, 20}, {"Raider", "A light tank, stripped for speed, with a veteran crew", 0, 170, 12},
    {"Oath tank", "A heavy tank with a crew of zealots. Others will follow it", 1, 170, 20}, {"Stolen tank", "A heavy tank of your old masters. It has been hit, but it runs, and it is cheap", 1, 55, 12}};
static struct { int house, sub; u32 from; } g_job[32]; static int g_jobs;     /* what is being trained */
static struct { int x, y, sub, on, left; } g_cell[8]; static int g_cells;
static int me(void) { return (int)M32(0x4585b4); } static u32 U(int i) { return M32(0x4585f8) + i * 0x266; } static int own(u32 u) { return (s16)M16(u + 0x212); } static int houses(void) { return (int)M32(0x4586bc); } static u32 B(int i) { return M32(0x4586b8) + i * 0x114; }
static int may(int type) { return M32(M32(0x4772f0 + me() * 0x8e) + 4 * type) != 0; }     /* he knows how to build it */
static int type(int s) { return g_sub[s].type == 1 && !may(1) ? 0 : g_sub[s].type; }
static int price(int s) { int i, n = 0; u32 t = T(type(s)); if (s == MERCS) return hire_ask(me()); if (s == KILLER) return assassin_price(); if (s == AGENT_) return 1200; for (i = 0; i < 4; i++) n += max((s16)M16(t + 0x1dc + 2 * i), 0); return max(n * g_sub[s].pct / 100, 50) / 50 * 50; }
static int makes(u32 b, int t) { int i, n = (s16)M16(b + 0x7a); u32 l = M32(b + 0x76); for (i = 0; i < n; i++) if ((s16)M16(l + 2 * i) == t) return 1; return 0; }
static int list(u32 b, int *s) {                      /* what this building trains for this side */
    int n = 0, p = me(), m = army_mix(p), k = (s16)M16(b + 0xde); if (k == 5 || k == 9) {
        if (army_rebel(p)) s[n++] = FIGHTERS; else if (army_zealot(p)) s[n++] = FAITHFUL; else if (army_band(p)) { s[n++] = VETERANS; s[n++] = KILLER; } else { s[n++] = MERCS; if (m || !army_company(p)) s[n++] = GUARD; if (army_company(p)) s[n++] = KILLER; } s[n++] = AGENT_; }
    else if (makes(b, 0) || makes(b, 1)) { if (!may(0) && !may(1)) return 0; if (army_rebel(p)) s[n++] = STOLEN_TANK; else if (army_zealot(p)) s[n++] = OATH_TANK; else if (army_band(p)) s[n++] = RAIDER; else { if (m || !army_company(p)) s[n++] = GUARD_TANK; if (m || army_company(p)) s[n++] = PROTOTYPE; } }
    return n;
}
static int put(u32 b, int t, u32 *made) {             /* one more unit of this type beside the building; 1: there it is */
    static u8 seen[4096]; int i, n = min((int)M32(0x4585fc), 4096); for (i = 0; i < n; i++) seen[i] = !(M8(U(i) + 0x21c) & 2); if (!spy_place(t, me(), (s16)M16(b + 0xc4) / 32 + 2, (s16)M16(b + 0xc6) / 32 + 4)) return 0;
    for (i = 0; i < min((int)M32(0x4585fc), 4096); i++) if ((i >= n || !seen[i]) && !(M8(U(i) + 0x21c) & 2) && own(U(i)) == me() && (s16)M16(U(i) + 0x264) == t) { *made = U(i); return 1; } return 0;
}
static const char *ready(u32 b, int s) {              /* NULL, or why there is nobody */
    static const u8 many[SUBS] = {5, 1, 2, 1, 3, 2, 4, 1, 1, 1, 1, 1}; int i, r, n = 0, c = price(s); u32 u = 0; if (pact_stock(me(), 0) < c) return "Not enough LED"; if (s == MERCS) { r = spy_mercs(me(), c, 70); return !r ? NULL : r == 3 ? "You have as many mercenaries as you can lead" : "Nobody comes"; } if (s == AGENT_) { r = spy_hire(me()); return !r ? NULL : r == 3 ? "Three agents are enough" : "Nobody comes"; }
    for (i = 0; i < many[s]; i++) if (put(b, s == GUARD && i == 2 ? ROCKET : s == VETERANS && i ? MAN : s == FIGHTERS && i == 3 ? ROCKET : type(s), &u)) { n++; switch (s) {
        case KILLER: assassin_make(u, 0); break; case VETERANS: rank_set(u, 2); break; case RAIDER: rank_set(u, 2); break; case GUARD: hire_set(u, 96); break; case FAITHFUL: hire_ordain(u); break; case OATH_TANK: hire_ordain(u); rnd_raise(u, 1, 1); break;
        case GUARD_TANK: rnd_raise(u, 2, 0); break; case PROTOTYPE: rnd_raise(u, 0, 2); break; case STOLEN_TANK: M16(u + 0x1e6) = (u16)max((s16)M16(u + 0x1e8) * 3 / 5, 1); break; } }
    if (!n) return "No room beside the building"; pact_pay(me(), c); LOG("sub: %d of %s for %d LED", n, g_sub[s].name, c); return NULL;
}
static int job(int house) { int i; for (i = 0; i < g_jobs; i++) if (g_job[i].house == house) return i; return -1; }
static int jobs_of(int p) { int i, n = 0; for (i = 0; i < g_jobs; i++) n += (s16)M16(B(g_job[i].house) + 0x92) == p; return n; }
static void order(int house, int s) {
    int i = job(house); if (i >= 0) { int same = g_job[i].sub == s; g_job[i] = g_job[--g_jobs]; notice("Cancelled"); if (same) return; } if (jobs_of(me()) >= 8 || g_jobs == 32) { notice("Too much at once"); return; } if (pact_stock(me(), 0) < price(s)) { notice("Not enough LED"); return; }
    g_job[g_jobs].house = house; g_job[g_jobs].sub = s; g_job[g_jobs++].from = M32(0x4585cc); LOG("sub: %s ordered at building %d", g_sub[s].name, house);
}
static u32 was; void sub_mine(void) { g_jobs = 0; was = 0; }
void sub_do(int s) {                                  /* the picture of one of them has been clicked, for the building that is selected */
    int h = (int)M32(0x4586c4), l[8], n, i; u32 b; if (h < 0 || h >= houses() || s < 0 || s >= SUBS) return; b = B(h); if (M8(b + 0xc8) & 2 || (s16)M16(b + 0x92) != me() || (s16)M16(b + 0xf8) >= 1 || (s16)M16(b + 0x7a) < 1) return; if (war_send_at(TO_SUB, s, 3, h, 0)) return;
    n = list(b, l); for (i = 0; i < n; i++) if (l[i] == s) { order(h, s); return; }
}
static void work(void) {
     u32 t = M32(0x4585cc); int i; if (t < was) g_jobs = 0; was = t; for (i = g_jobs - 1; i >= 0; i--) { int h = g_job[i].house, s = g_job[i].sub; u32 b = B(h); const char *no; char c[80]; int mine = 0, k; if (h < houses() && !(M8(b + 0xc8) & 2)) mine = g_netwar ? war_man((s16)M16(b + 0x92)) : (s16)M16(b + 0x92) == me(); if (!mine) { g_job[i] = g_job[--g_jobs]; continue; } if (t < g_job[i].from + 20 * g_sub[s].secs) continue;
        g_job[i] = g_job[--g_jobs]; k = war_as((s16)M16(b + 0x92)); no = ready(b, s); if (!no) { sprintf(c, "%s: ready", s == AGENT_ ? "Your agent" : g_sub[s].name); notice(c); } else notice(no); war_as(k); }
}
void orig_0043E5E8(Cpu *c); void hook_0043E5E8(Cpu *c) {     /* the panel of the building that is selected */
    int h = (int)M32(0x4586c4), s[8], n, i, at; u32 b; orig_0043E5E8(c); g_cells = 0; if (!large_on() || war_lesson() || h < 0 || h >= houses()) return; b = B(h); if (M8(b + 0xc8) & 2 || (s16)M16(b + 0x92) != me() || (s16)M16(b + 0xf8) >= 1 || (s16)M16(b + 0x7a) < 1) return;
    n = list(b, s); at = (s16)M16(b + 0x7a); for (i = 0; i < n && (at + i) / 2 < 7; i++) { int k = at + i, ic = (s16)M16(T(type(s[i])) + 0x1da), j = job(h), on; if (ic < 0) continue; on = game(0x43e02c, k, ic, M32(0x488220) + M32(0x488230), M32(0x488240) + M32(0x488234)) != 0;
        g_cell[g_cells].x = (int)M32(0x45859c) - 128 + k % 2 * 54; g_cell[g_cells].y = 32 + k / 2 * 59; g_cell[g_cells].sub = s[i]; g_cell[g_cells].left = j >= 0 && g_job[j].sub == s[i] ? 100 - min((int)(M32(0x4585cc) - g_job[j].from) * 5 / g_sub[s[i]].secs, 100) : -1; g_cell[g_cells++].on = on;
        if (on) { M32(0x45883c) = 1; if (M32(0x48822c) == 1) { M32(0x48822c) = 0; sub_do(s[i]); } } }
}
int sub_draw(void) {                                  /* over the pictures: what they are; and what they cost. 1: a hint is shown, the panel of the building waits */
    int i, hint = 0, p = me(); if (!large_on()) return 0; if (!g_netwar) work(); for (i = 0; i < g_cells; i++) { int x = g_cell[i].x, y = g_cell[i].y, s = g_cell[i].sub, X = x + 3, Y = y + 3; char c[120], w[160]; const char *n = g_sub[s].name;
        if (s == MERCS) ui_badge(X, Y, 1, 1); else if (s == KILLER) ui_role(X, Y, 6); else if (s == VETERANS || s == RAIDER) ui_badge(X, Y, 2, 1); else if (s == GUARD) ui_badge(X, Y, 3, 0); else if (s == FAITHFUL || s == OATH_TANK) ui_flame(X, Y, 1); else if (s == FIGHTERS || s == STOLEN_TANK) ui_role(X, Y, 9); else if (s == AGENT_) ui_role(X, Y, army_band(p) ? 5 : army_company(p) ? 4 : 3); else ui_tech(X, Y, 2);
        if (g_cell[i].left >= 0) ui_bar(x + 4, y + 41, 42, 100 - g_cell[i].left);
        if (!g_cell[i].on) continue; hint = 1; strcpy(w, g_sub[s].what); if (s == AGENT_) { n = army_band(p) ? "Negotiator" : army_company(p) ? "Lawyer" : army_rebel(p) || army_zealot(p) ? "Saboteur" : "Diplomat"; strcpy(w, army_mix(p) ? "Claims land, negotiates, and spies as well" : army_band(p) ? "Speaks for your band, and gets the gates opened" : army_company(p) ? "Claims land by law and bargains with rivals" : army_rebel(p) || army_zealot(p) ? "Blows up buildings, spies and negotiates" : "Makes friends, claims land, spies, and blows things up"); }
        ui_begin((int)M32(0x45859c) - 470, y, 330, 104); ui_text((int)M32(0x45859c) - 442, y + 14, 1, n); ui_flow((int)M32(0x45859c) - 442, y + 32, 276, w); sprintf(c, "%d LED%s", price(s), g_cell[i].left >= 0 ? ". Click to cancel" : ""); ui_text((int)M32(0x45859c) - 442, y + 78, pact_stock(p, 0) >= price(s) ? 4 : 2, c); ui_end(); }
    g_cells = 0; return hint;
}
void sub_frame(void) { if (g_netwar) work(); }           /* over the network the training goes on in the steps, not with the picture */
