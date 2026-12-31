/* Turrets and rocket towers. The building of one turns into a unit that cannot move (types 22 and 23) as soon as it is ready, so neither the fortification of buildings nor the
   upgrades of vehicles reach it. Here they get both: three levels of fortification, each half of the first strength more, repairs bit by bit, and three levels of better guns, each a
   quarter more damage, the last one also a longer range. UnitExtra +0x46 keeps it in saved games: 0x5400 | fortification | guns << 2 | which work goes on << 4 | steps left << 5 */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#define MAXU 4096
#define LEVELS 3
#define TAG 0x5400
#define STEPS 7                                       /* of 28 ticks: ten seconds */
#define EACH 28
static u16 g_mend[MAXU]; static u32 g_tick;           /* who is being repaired; a loaded game asks again */
static int me(void) { return (int)M32(0x4585b4); } static int units(void) { return min((int)M32(0x4585fc), MAXU); } static u32 U(int i) { return M32(0x4585f8) + i * 0x266; }
static int own(u32 u) { return (s16)M16(u + 0x212); } static int kind(u32 u) { return (s16)M16(u + 0x264); } static u32 model(u32 u) { return M32(0x4585f0) + kind(u) * 0x266; } static int at(u32 u) { return (int)((u - M32(0x4585f8)) / 0x266); }
static int hp(u32 u) { return (s16)M16(u + 0x1e6); } static int full(u32 u) { return max((s16)M16(u + 0x1e8), 1); } static u16 id(u32 u) { return max(M16(M32(u + 0x1c) + 0x26), 1); }
int tower(u32 u) { return (kind(u) == 22 || kind(u) == 23) && !(M8(u + 0x21c) & 2) && hp(u) > 0; }
int tower_wake(void) {                               /* a building that was put on the map ready made has never turned into its gun: flag 0x80 says that it should */
    int i, n = 0; for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if (M8(b + 0xc8) & 2 || !(M8(b + 0xc8) & 0x80) || (s16)M16(b + 0xf8) > 0) continue; game(0x407ac0, b, 0, 0, 0); n++; } LOG("tower: %d turrets are ready to fire", n); return n;
}
static int note(u32 u) { int v = M16(M32(u + 0x1c) + 0x46); return (v & 0xff00) == TAG ? v & 255 : 0; } static void write(u32 u, int v) { M16(M32(u + 0x1c) + 0x46) = (u16)(TAG | v); }
static int level(u32 u, int k) { return note(u) >> 2 * k & 3; } static int work(u32 u) { return note(u) >> 5; }     /* k 0: walls, 1: guns */
static int worth(u32 u) { return max((s16)M16(model(u) + 0x1dc), 400); }
static int price(u32 u, int k) { int l = level(u, k), c = worth(u) * (l + 2) / 4; return k ? c * 6 / 5 / (rnd_level(own(u), 1) > l ? 2 : 1) : c; }     /* what the Research centre has developed is half as dear */
static int fits(u32 u, int k) { return level(u, k) < LEVELS && !work(u); }
static int bill(u32 u, int have) { return worth(u) * 2 / 5 * max(full(u) - have, 0) / full(u); }
static int mending(u32 u) { return g_mend[at(u)] == id(u); } int tower_busy(u32 u) { return tower(u) && (mending(u) || work(u)); }
static void strong(u32 u) {                           /* as strong as its levels and its rank say; never weaker */
    int r = rank_of(u), top = min((s16)M16(model(u) + 0x1e8) * (4 + r) / 4 * (2 + level(u, 0)) / 2, 30000), g = ((s16)M16(model(u) + 0x1ea) * (4 + r + level(u, 1)) + 2) / 4, was = full(u);
    if (top > was) { M16(u + 0x1e8) = (u16)top; M16(u + 0x1e6) = (u16)(hp(u) + top - was); } if (g > (s16)M16(u + 0x1ea)) M16(u + 0x1ea) = (u16)g; M16(u + 0x1ec) = (u16)((s16)M16(model(u) + 0x1ec) + (level(u, 1) == LEVELS));
}
static int begin(u32 u, int k) { int c = price(u, k); if (!tower(u) || !fits(u, k) || !pact_pay(own(u), c)) return 0; write(u, note(u) & 15 | k << 4 | STEPS << 5); LOG("tower: army %d %s a tower of type %d, level %d, for %d LED", own(u), k ? "arms" : "fortifies", kind(u), level(u, k) + 1, c); return c; }
static void step(u32 u) {
    int w = work(u), k = note(u) >> 4 & 1, l; char b[120], n[17]; if (!w) return; if (w > 1) { write(u, note(u) & 31 | (w - 1) << 5); return; }
    l = level(u, k) + 1; write(u, k ? (note(u) & 3) | l << 2 : (note(u) & 12) | l); strong(u); memcpy(n, MEM(u), 16); n[16] = 0; LOG("tower: type %d of army %d has %s %d, strength %d of %d, fire %d, range %d", kind(u), own(u), k ? "guns" : "walls", l, hp(u), full(u), (s16)M16(u + 0x1ea), (s16)M16(u + 0x1ec));
    if (own(u) == me()) { sprintf(b, k ? "%s: guns %d of %d are ready" : "%s: fortification %d of %d is ready", n, l, LEVELS); notice(b); }
}
static void mend(u32 u) {
    int had = hp(u), now = min(had + max(full(u) / 40, 1), full(u)), p = own(u); char b[120], n[17]; memcpy(n, MEM(u), 16); n[16] = 0; if (had >= full(u)) { g_mend[at(u)] = 0; return; }
    if (!pact_pay(p, bill(u, had) - bill(u, now))) { g_mend[at(u)] = 0; if (p == me()) { sprintf(b, "Not enough LED to go on repairing: %s", n); notice(b); } return; }
    M16(u + 0x1e6) = (u16)now; if (now >= full(u)) { g_mend[at(u)] = 0; LOG("tower: type %d of army %d is repaired", kind(u), p); if (p == me()) { sprintf(b, "%s is repaired", n); notice(b); } }
}
static int single(void) { return g_netwar ? large_on() : playing() && !M32(0x4587d4) && !M32(0x458840) && !M32(0x45847c); }
static void computer(int p) {                         /* repairs what is badly hit; the rich improve one after the other */
    int i, n = 0; u32 best = 0; for (i = 0; i < units(); i++) { u32 u = U(i); if (!tower(u) || own(u) != p) continue; if (hp(u) * 4 < full(u) * 3 && pact_stock(p, 0) > 1500) g_mend[i] = id(u); if ((fits(u, 0) || fits(u, 1)) && !war_any(++n)) best = u; }
    if (best) { int k = level(best, 1) < level(best, 0) || !fits(best, 0); if (fits(best, k) && pact_stock(p, 0) > 7000 + price(best, k)) begin(best, k); }
}
void tower_frame(void) {                              /* once per tick */
    u32 t = M32(0x4585cc); int i, p; if (!single() || t == g_tick) return; if (t < g_tick) memset(g_mend, 0, sizeof g_mend); g_tick = t;
    if (t % EACH == 9) for (i = 0; i < units(); i++) if (tower(U(i))) { step(U(i)); if (note(U(i))) strong(U(i)); }
    if (t % 10 == 6) for (i = 0; i < units(); i++) { u32 u = U(i), x = M32(u + 0x1c), e; if (!(M8(u + 0x21c) & 2) && x && hp(u) * 2 >= full(u) && (e = M32(x + 0x18)) != 0) { M32(e + 0x34) = 1; M32(x + 0x18) = 0; } }     /* repaired: no more smoke. The game itself only looks at that in its repair bay */
    if (t % 10 == 6) for (i = 0; i < units(); i++) if (g_mend[i] && tower(U(i)) && mending(U(i))) mend(U(i));
    if (large_on() && t > 200 && t % 50 == 21) { p = (int)(t / 50 % 4); if (war_cpu(p)) computer(p); }
}
int tower_level(u32 u, int k) { return tower(u) ? level(u, k) : 0; }
int tower_shine(u32 u) { return tower(u) ? (level(u, 0) + level(u, 1) + 1) / 2 : 0; }     /* 0 to 3: how much steel shows */
int tower_mend(int go) { int i, sum = 0; for (i = 0; i < units(); i++) if (tower(U(i)) && own(U(i)) == me() && hp(U(i)) < full(U(i)) && !mending(U(i))) { sum += max(bill(U(i), hp(U(i))), 1); if (go) g_mend[i] = id(U(i)); } return sum; }     /* what it costs to repair all of the player's */
static int every(int k, int go, int *sum) { int i, n = 0; *sum = 0; for (i = 0; i < units(); i++) if (tower(U(i)) && own(U(i)) == me() && fits(U(i), k)) { int c = price(U(i), k); if (go && !begin(U(i), k)) continue; n++; *sum += c; } return n; }
static u32 chosen(void) { int i = (int)M32(0x458608); return M32(0x458604) != 2 && i >= 0 && i < units() && tower(U(i)) && own(U(i)) == me() ? U(i) : 0; }
void tower_do(int what) {                             /* 0 repair or stop, 1 fortify, 2 better guns, 3 and 4 the same for all towers; 5 to 8 for test scripts */
    u32 u = chosen(); int i, n, sum; char b[120]; if (what < 5 && war_send(TO_TOWER, what, 0)) return; if (what == 3 || what == 4) { n = every(what - 3, 1, &sum); if (n) sprintf(b, what == 3 ? "%d towers are being fortified for %d LED" : "%d towers get better guns for %d LED", n, sum); else strcpy(b, "Not enough LED"); notice(b); return; }
    if (what > 4) { if (!getenv("LEDWARS_SCRIPT")) return; for (i = n = 0; i < units(); i++) if (tower(U(i)) && own(U(i)) == me()) { u32 v = U(i); if (what == 6) { M16(v + 0x1e6) = (u16)max(full(v) / 3, 1); game(0x4416ac, v, 0, 0, 0); LOG("tower: test, smoke %d", M32(M32(v + 0x1c) + 0x18) != 0); } if (what == 7 && !n++) M16(M32(v + 0x1c) + 0x20) = 3; if (what == 5) LOG("tower: mine, smoke %d, type %d, walls %d, guns %d, strength %d of %d, fire %d, range %d, rank %d, shine %d", M32(M32(v + 0x1c) + 0x18) != 0, kind(v), level(v, 0), level(v, 1), hp(v), full(v), (s16)M16(v + 0x1ea), (s16)M16(v + 0x1ec), rank_of(v), rnd_shine(v)); } return; }
    if (!u) return; if (what == 0) g_mend[at(u)] = mending(u) || hp(u) >= full(u) ? 0 : id(u); else if (what < 3 && fits(u, what - 1) && !begin(u, what - 1)) notice("Not enough LED");
}
void tower_panel(void) {                              /* while an own turret or rocket tower is selected */
    static int was, began; int held = M32(0x48823c) & 1, w = 480, x = (g_w - w) / 2, y = 30, over, hit = -1, k, n, sum, guns = large_on(); u32 u; char b[120], s[17]; if (!single() || tutorial_on() || !(u = chosen())) { was = held; return; }
    y = ui_mid(guns ? 118 : 92); if (guns && rank_ready(u)) y = ui_mid(70 + 118) + 70; over = ui_begin(x, y, w, guns ? 118 : 92); if (!was) began = held ? over : 1; was = held; memcpy(s, MEM(u), 16); s[16] = 0; ui_text(x + 28, y + 12, 1, s); sprintf(b, "Strength %d of %d, damage %d", hp(u), full(u), (s16)M16(u + 0x1ea)); ui_text(x + w - 28 - ui_width(b), y + 12, hp(u) * 2 < full(u) ? 1 : 2, b);
    if (mending(u)) strcpy(b, "Stop repair"); else if (hp(u) < full(u)) sprintf(b, "Repair: %d LED", max(bill(u, hp(u)), 1)); else strcpy(b, "No damage"); if (ui_button(x + 28, y + 36, ui_width(b) + 20, b)) hit = 0;
    sprintf(b, "Walls %d, guns %d of %d", level(u, 0), level(u, 1), LEVELS); if (!guns) sprintf(b, "Level %d of %d", level(u, 0), LEVELS); ui_text(x + w - 28 - ui_width(b), y + 37, 3, b);
    for (k = 0; k <= guns; k++) { int Y = y + 62 + 26 * k; if (work(u) && (note(u) >> 4 & 1) == k) sprintf(b, k ? "New guns: %d s" : "Fortifying: %d s", (work(u) * EACH * 10 + 195) / 196); else if (level(u, k) >= LEVELS) strcpy(b, k ? "Best guns" : "Fully fortified"); else sprintf(b, k ? "Better guns: %d LED" : "Fortify: %d LED", price(u, k)); if (ui_button(x + 28, Y, ui_width(b) + 20, b)) hit = 1 + k;
        n = every(k, 0, &sum); if (n > 1) { sprintf(b, "All %d towers: %d LED", n, sum); if (ui_button(x + w - 48 - ui_width(b), Y, ui_width(b) + 20, b)) hit = 3 + k; } }
    ui_end(); if (M32(0x48822c) && over) { if (M32(0x48822c) == 1 && began && hit >= 0) tower_do(hit); M32(0x48822c) = 0; }
}
