/* A smarter enemy, for War of Attrition and, if the player wants it, the campaign. The original sends every attacker to the same building alone, the moment it is
   made. Here an army gathers and comes as one wave, each time from another side; it picks a target that is worth much and guarded little; it turns back when it is
   losing; it comes home when its base is attacked; and its fast cars hunt harvesters. It only steers the original: the place it chose is swapped for ours while its
   own routine sends the unit. Everything follows from the state of the game, nothing from the clock, so a game stays repeatable. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#include <math.h>
#define CHASING 0x14                                  /* UnitExtra: 1 while it goes for a target of its own choice */
typedef struct { int attack, wave, first, fled; u32 since, seen, alarm; int x, y, tx, ty, ax, ay, near_, all, cars, hx, hy, goal, plan, hold, ships, sail, sx, sy; const char *why; u32 ready, strike; int told, meet, mx, my; u32 met; int tac, nx, ny, prey, prey_id; u32 looked, swarm; } Front;
static Front g_front[8]; static int g_direct; static void did(const char *what, int p, int x, int y) { static int n; if (n++ < 200) LOG("ai: army %d %s at %d,%d", p, what, x, y); }
#define TX(p) (0x45a354 + (p) * 0x308)
#define TY(p) (0x45a358 + (p) * 0x308)
#define OWN(p) (0x45a364 + (p) * 0x308)      /* strength of all attackers, compared with what stands at the target */
#define HOME(p) (0x45a150 + (p) * 0x308)
#define ENEMY(p) (0x45a35c + (p) * 0x308)
static int on(void) { return large_on() || (g_set[S_SMART] && playing() && !M32(0x4587d4) && !tutorial_on()); }
#define PLOTS 5
typedef struct { float went[PLOTS]; int tried[PLOTS], now, care, turned, on; double hit, lost; u32 since, open; } Mind;
static Mind g_mind[4]; static double g_hit[4], g_lost[4]; 
static int g_wages[4], g_bank[4]; static u32 g_bought[4];
static void forget(void);
void ai_new_map(void) { memset(g_front, 0, sizeof g_front); forget(); memset(g_bank, 0, sizeof g_bank); memset(g_wages, 0, sizeof g_wages); memset(g_mind, 0, sizeof g_mind); memset(g_hit, 0, sizeof g_hit); memset(g_lost, 0, sizeof g_lost); memset(g_bought, 0, sizeof g_bought); }
int ai_old(int p) { static int mask = -1; if (mask < 0) { const char *s = getenv("LEDWARS_SCRIPT") ? getenv("LEDWARS_AIOLD") : NULL; mask = s ? atoi(s) : 0; } if (mask >= 100) { int t = war_pals(0) ? war_pals(0) | 1 : 9; return p >= 0 && p < 4 && (t >> p & 1) == (mask == 100); } return mask >> p & 1; }     /* for test scripts: these armies think as they did before, to compare */

static int units(void) { return (int)M32(0x4585fc); } static int houses(void) { return (int)M32(0x4586bc); }
static u32 U(int i) { return M32(0x4585f8) + i * 0x266; } static u32 B(int i) { return M32(0x4586b8) + i * 0x114; }
static int lives(u32 u) { return !(M8(u + 0x21c) & 2) && !M16(M32(u + 0x1c) + 0x10); } static int stands(u32 b) { return !(M8(b + 0xc8) & 2); }
static int ux(u32 u) { return (s16)M16(u + 0x222) / 32; } static int uy(u32 u) { return (s16)M16(u + 0x224) / 32; } static int bx(u32 b) { return (s16)M16(b + 0xc4) / 32; } static int by(u32 b) { return (s16)M16(b + 0xc6) / 32; }
static int far_(int x, int y, int X, int Y) { return max(abs(x - X), abs(y - Y)); }
static int might(u32 u) { return max((s16)M16(u + 0x1ea), 0) > 100 ? 100 * (s16)M16(u + 0x1e6) : max((s16)M16(u + 0x1ea), 0) * (s16)M16(u + 0x1e6); }
static int foe(int p, int q) { u32 r = 0x477288 + q * 0x8e; return !dipl_truce(p, q) && q >= 0 && q < 8 && q != p && M16(r + 0x8c) && !(M16(0x477288 + p * 0x8e + 0x8a) >> q & 1); }
static int power(int p, int x, int y, int r, int own) { int i, n = 0; for (i = 0; i < units(); i++) { u32 u = U(i); int q = (s16)M16(u + 0x212); if (lives(u) && (own ? q == p : foe(p, q)) && far_(ux(u), uy(u), x, y) <= r) n += might(u); } return n; }
static int send(u32 u, int p, int x, int y) {          /* with the original's own routine */
    u32 a = M32(TX(p)), b = M32(TY(p)), o = M32(OWN(p)); int r; M32(TX(p)) = x; M32(TY(p)) = y; M32(OWN(p)) = 0x7fffffff; g_direct++; r = (int)game(0x409b64, u, 0, 0, 0); g_direct--; M32(TX(p)) = a; M32(TY(p)) = b; M32(OWN(p)) = o; return r;
}
static int crops(int x, int y) { int i, j, n = 0, w = (int)M32(0x4585d4), h = (int)M32(0x4585d8); u32 m = M32(0x4585dc); for (j = max(y - 9, 0); j < min(y + 10, h); j++) for (i = max(x - 9, 0); i < min(x + 10, w); i++) { int d = M8(m + 8 * (j * w + i) + 4); if (d && d < 255) n += d; } return n; }     /* the LED that grows around there */
/* ---- strategies ---- An army tries one for each wave and remembers how it went: what it destroyed against what it lost. That memory, the situation and the character of its leader decide on the next one */
enum { MASS, RAID, SIEGE, COUNTER, FIELDS };
static const char *const g_plot[PLOTS] = {"one great attack", "quick raids", "building up first", "waiting for an opening", "taking the LED fields"};
static int mates(int p, int q); static int side(int p, int x, int y, int r, int own); static int without(int k) { static int m = -1; if (m < 0) { const char *s = getenv("LEDWARS_SCRIPT") ? getenv("LEDWARS_AINO") : NULL; m = s ? atoi(s) : 0; } return m & k; }     /* test wars: leaves out one ability, 1 fire together, 2 economy, 4 strategies, 8 giving up, 16 waiting for allies and odds, 32 striking back */
int ai_without(int k) { return without(k); }
int ai_prev(int p) { static int mask = -1; if (mask < 0) { const char *s = getenv("LEDWARS_SCRIPT") ? getenv("LEDWARS_AIPREV") : NULL; mask = s ? atoi(s) : 0; } if (mask >= 100) { int t = war_pals(0) ? war_pals(0) | 1 : 9; return p >= 0 && p < 4 && (t >> p & 1) == (mask == 100); } return p >= 0 && p < 4 && mask >> p & 1; }     /* for test scripts: these armies think as they did before the economies came */
int ai_marching(int p) { return g_front[p & 7].attack && M32(0x4585cc) - g_front[p & 7].since > 400; }
int ai_alarmed(int p) { return g_front[p & 7].alarm && M32(0x4585cc) - g_front[p & 7].alarm < 400; }
static int thinks(int p) { return !without(4) && large_on() && p >= 0 && p < 4 && !ai_old(p); } static int plot(int p) { return thinks(p) && g_mind[p].on ? g_mind[p].now : -1; }
void ai_loss(int by, int of, int worth) { if (by >= 0 && by < 4) g_hit[by] += worth; if (of >= 0 && of < 4) g_lost[of] += worth; }     /* a unit or a building is gone; worth in LED */
static int worth_of(int p) {                          /* what an army is worth in the field */
    int i, n = 0; for (i = 0; i < units(); i++) if (lives(U(i)) && (s16)M16(U(i) + 0x212) == p) n += band_damage(U(i), max(assassin(U(i)) ? 3 * (s16)M16(M32(0x4585f0) + (s16)M16(U(i) + 0x264) * 0x266 + 0x1dc) : (s16)M16(U(i) + 0x1dc), 50)); for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if (!(M8(b + 0xc8) & 2) && (s16)M16(b + 0x92) == p) n += 1000; } return n;
}
void ai_score(void) { int p; for (p = 0; p < 4; p++) LOG("ai: score army %d destroyed %.0f lost %.0f, worth %d", p, g_hit[p], g_lost[p], worth_of(p)); }
static int abroad(int q) { int i, n = 0, out = 0, w = (int)M32(0x4585d4), h; if (q < 0 || q > 7 || !w) return 0; h = (int)M32(HOME(q)); for (i = 0; i < units(); i++) { u32 u = U(i); if (!lives(u) || (s16)M16(u + 0x212) != q || (s16)M16(u + 0x1ea) <= 0) continue; n++; out += far_(ux(u), uy(u), h % w, h / w) > 45; } return n ? out * 100 / n : 0; }     /* per cent of its fighters that are far from home */
static int diggers(int p) { int i, n = 0; for (i = 0; i < units(); i++) n += lives(U(i)) && (s16)M16(U(i) + 0x212) == p && (s16)M16(U(i) + 0x264) == 5; return n; }
static void judge(int p) {                            /* the wave is over */
    Mind *m; double h, l; float r; if (!thinks(p) || !(m = &g_mind[p])->on) return; h = g_hit[p] - m->hit; l = g_lost[p] - m->lost; m->on = 0; if (h + l < 400) return; r = (float)((h - l) / (h + l)); m->went[m->now] = m->tried[m->now] ? m->went[m->now] * .5f + r * .5f : r; m->tried[m->now]++;
    m->care = min(max(m->care + (r < -.2f ? 8 : r > .2f ? -8 : 0), -15), 20); LOG("ai: army %d judges %s: destroyed %.0f, lost %.0f, care %d", p, g_plot[m->now], h, l, m->care);
}
static void think(Front *f, int p, u32 tick) {
    static const s8 likes[6][PLOTS] = {{35, 5, 0, 0, 10}, {30, 10, 0, 10, 0}, {0, 10, 25, 10, 25}, {5, 25, 5, 35, 5}, {-10, 5, 30, 25, 5}, {10, 15, 0, 5, 40}};     /* conqueror, avenger, merchant, opportunist, wary, hungry */
    static const s8 tested[PLOTS] = {-25, 12, 28, 0, -50};     /* how they did in hundreds of test wars */
    static const s8 trade[5][PLOTS] = {{0, 12, 0, 0, 18}, {-5, 25, -15, 8, 10}, {0, -5, 10, 10, 0}, {10, 0, 0, -10, 0}, {-15, 28, 0, 18, 0}};     /* what pays in his economy: econ.c */
    Mind *m = &g_mind[p]; int i, best = 0, q = (int)M32(ENEMY(p)), mine = max(pact_size(p), 1), his = max(pact_size(q & 3), 1), led = pact_stock(p, 0), d = diggers(p), s, top = -1 << 30; if (m->on) return;
    for (i = 0; i < PLOTS; i++) {
        s = likes[war_kind(p) % 6][i] + tested[i] + (int)(m->went[i] * 60) + 24 / (1 + m->tried[i]) + war_any(22);
        if (!ai_prev(p) && !without(8192)) { s += trade[econ_model(p)][i]; if (i == MASS && army_zealot(p)) s += faith_lost(p) ? -30 : 4 * faith(p); }
        if (i == MASS) s += min(max((mine * 100 / his - 115) * 3 / 4, -40), 60); if (i == RAID) s += (f->cars > 3 ? 12 : 0) + (his > mine ? 15 : 0) + (diggers(q & 3) > 3 ? 10 : 0);
        if (i == SIEGE) s += (d < 5 ? 15 : -10) + (his * 10 > mine * 12 ? 20 : 0) - (int)(tick / 600); if (i == COUNTER) s += (f->alarm && tick - f->alarm < 2400 ? 20 : 0) + abroad(q) / 4; if (i == FIELDS) s += (led < 4000 ? 15 : 0) + min(max((mine * 100 / his - 110) / 2, -30), 30);
        if (s > top) { top = s; best = i; } }
    for (i = 0; i < 4; i++) if (mates(p, i) && thinks(i) && g_mind[i].on && !g_front[i].attack && (int)M32(ENEMY(i)) == q && tick - g_mind[i].since < 1800) { best = g_mind[i].now; LOG("ai: army %d agrees on a strategy with army %d", p, i); break; }     /* allies hit together, not one after the other */
    m->now = best; m->on = 1; m->turned = 0; m->hit = g_hit[p]; m->lost = g_lost[p]; m->since = tick; m->open = 0; f->tx = 0; LOG("ai: army %d decides on %s against army %d, strength %d to %d, %d LED, memory %.1f", p, g_plot[best], q, mine, his, led, m->went[best]);
}
static int moment(Front *f, int p, u32 tick) {        /* is it time, by the strategy: 1 yes, 0 not yet */
    Mind *m = &g_mind[p]; int q = (int)M32(ENEMY(p)); u32 t = tick - m->since; if (plot(p) < 0) return 1; if (q >= 0 && q < 4 && g_front[q].attack && abroad(q) >= 35 && f->all > 15 && !(f->alarm && tick - f->alarm < 200)) return 1;     /* his army is out: now */
    if (m->now == SIEGE) return t > 1200 || f->all > 60 || pact_size(p) * 10 > pact_size(q & 3) * 16; if (m->now != COUNTER) return 1;
    if (t > 1200) return 1; if (abroad(q) >= 40 || (f->strike && tick - f->strike < 100)) { if (!m->open) { m->open = tick; LOG("ai: army %d sees an opening: %d per cent of army %d are away", p, abroad(q), q); } return 1; } return 0;
}
/* What is worth attacking: LED fields, factories and power before the rest, near before far, unguarded before guarded */
static void aim(Front *f, int p, int hx, int hy) {
    static const u8 worth[19] = {30, 60, 15, 25, 55, 35, 60, 70, 45, 45, 30, 40, 25, 30, 50, 35, 10, 45, 30}; int i, best = -1, top = -1 << 30, q = (int)M32(ENEMY(p));
    for (i = 0; i < houses(); i++) { u32 b = B(i); int t = (s16)M16(b + 0xde), s, z = plot(p); if (!stands(b) || (s16)M16(b + 0x92) != q) continue;
        s = (t >= 0 && t < 19 ? worth[t] : 5) * 10 - far_(bx(b), by(b), hx, hy) * 2 - (z >= 0 ? side(p, bx(b), by(b), 12, 0) / (z == RAID || z == FIELDS ? 10 : 18) : power(p, bx(b), by(b), 9, 0) / 40); if (z == RAID && (t == 4 || t == 2 || t == 1)) s += 250; if (z == FIELDS && t == 4) s += 200; if (large_on()) s += min(crops(bx(b), by(b)) / (pact_stock(p & 3, 0) < 6000 ? 20 : 40), 500); if (s > top) { top = s; best = i; } }
    if (thinks(p)) for (i = 0; i < 4; i++) if (mates(p, i) && thinks(i) && (int)M32(ENEMY(i)) == q && g_front[i].tx && g_front[i].goal == q + 1) { f->tx = g_front[i].tx; f->ty = g_front[i].ty; return; }     /* the target of his ally */
    if (best >= 0) { f->tx = bx(B(best)); f->ty = by(B(best)); } else { f->tx = (int)M32(TX(p)); f->ty = (int)M32(TY(p)); }
}
static int target_gone(Front *f, int p) { int i; for (i = 0; i < houses(); i++) if (stands(B(i)) && foe(p, (s16)M16(B(i) + 0x92)) && bx(B(i)) == f->tx && by(B(i)) == f->ty) return 0; return 1; }
static void tac_over(Front *f, int p); static void gather(Front *f, int p, u32 tick, const char *why) { tac_over(f, p); judge(p); f->attack = 0; f->wave++; f->since = tick + 1; f->tx = 0; LOG("ai: army %d %s with %d units", p, why, f->all); }
static void rival(int p);
static int mates(int p, int q) { return p != q && q >= 0 && q < 4 && M16(0x477288 + p * 0x8e + 0x8a) >> q & 1 && M16(0x477288 + q * 0x8e + 0x8c); }
int ai_mate(int p, int foe_) { int q; if (ai_old(p)) return 0; for (q = 0; q < 4; q++) if (mates(p, q) && g_front[q].goal == foe_ + 1) return 1; return 0; }     /* an ally of army p goes for this enemy */
/* Wars are lost when the LED runs out, and the original spends everything on soldiers. So an army with too few harvesters puts a third of its LED aside every second until it can pay for the next one */
void ai_purse(int p) { if (p >= 0 && p < 4 && g_wages[p]) { pact_pay(p, -g_wages[p]); g_wages[p] = 0; } }     /* payday: what was put aside is there again */
static void economy(int p, u32 tick) {
    int i, n = 0, all = 0, r = 0, plans = 0, want, wantr, price, k; u32 home = 0, digger = 0; if (!large_on() || p > 3 || ai_old(p) || war_lesson()) return;
    if (war_cpu(p)) { k = min(hire_need(p) * 5 / 4 - g_wages[p], pact_stock(p, 0) / 2); if (k > 0 && pact_pay(p, k)) g_wages[p] += k; }     /* the wages come first */
    for (i = 0; i < units(); i++) { u32 u = U(i); if ((s16)M16(u + 0x212) != p || M8(u + 0x21c) & 2) continue; all++; if ((s16)M16(u + 0x264) == 5) { n++; if (M16(M32(u + 0x1c) + 4) && M16(M32(u + 0x1c) + 4) != 0xffff && (!digger || war_any(2))) digger = u; } }
    for (i = 0; i < houses(); i++) { u32 b = B(i); if (!stands(b) || (s16)M16(b + 0x92) != p || (s16)M16(b + 0xde) != 4) continue; if ((s16)M16(b + 0xf8) > 0) plans++; else { r++; if (!home || war_any(2)) home = b; } }
    if (tick % 1200 < 20) LOG("ai: army %d has %d LED, %d harvesters, %d refineries, %d units", p, pact_stock(p, 0), n, r, all);
    want = r ? min((tick < 3600 ? 2 : 3) * r, 10) : 0; wantr = min((tick < 2400 ? 1 : 2) + all / 60, M32(0x4585d4) > 256 ? 4 : 3);     /* first the mines, then the army: three harvesters for every refinery */
    if (home && n >= want && r + plans < wantr) {      /* another refinery, next to the field where one of its harvesters works */
        u32 c = digger ? work_get(M32(digger + 0x1c)) : 0, w = M32(0x4585d4); int x = digger ? (int)(c % w) : bx(home), y = digger ? (int)(c / w) : by(home); price = max((s16)M16(M32(0x4586b0) + 4 * 0x114 + 0x6c), 500);
        k = min(pact_stock(p, 0) / 2, price - g_bank[p]); if (k > 0 && pact_pay(p, k)) g_bank[p] += k; if (g_bank[p] < price || tick - g_bought[p] < 300) return; g_bought[p] = tick;
        if (large_house(4, p, x, y) || large_house(4, p, bx(home), by(home))) { g_bank[p] = 0; LOG("ai: army %d builds refinery %d for %d LED at %d,%d", p, r + 1, price, x, y); } return; }
    if (n >= want) { if (g_bank[p]) { pact_pay(p, -g_bank[p]); g_bank[p] = 0; } return; }
    price = max((s16)M16(M32(0x4585f0) + 5 * 0x266 + 0x1dc), 100); k = min(pact_stock(p, 0) / 2, price - g_bank[p]); if (k > 0 && pact_pay(p, k)) g_bank[p] += k;
    if (g_bank[p] < price || tick - g_bought[p] < 200) return; if (!spy_place(5, p, bx(home) + 2, by(home) + 4)) return; g_bank[p] = 0; g_bought[p] = tick; LOG("ai: army %d buys harvester %d of %d for %d LED", p, n + 1, want, price);
}
#define CHASES(u) M16(M32((u) + 0x1c) + CHASING)      /* he has chosen his target himself */
/* Fire together: a unit that already shoots at soldiers or vehicles takes the one in its reach that falls soonest for what it is worth. An enemy at a tenth of his strength shoots as hard as a fresh one */
static int hits(u32 u, u32 v) { int i, n = (s16)M16(u + 0x1f6), k = (s16)M16(v + 0x264); u32 l = M32(u + 0x1f2); for (i = 0; l && i < n; i++) if ((s16)M16(l + 2 * i) == k) return 1; return 0; }
static int g_focus[4];
static void focus(int p, u32 tick) {
    static u16 near_[4096]; int i, j, n; for (i = 0; i < units(); i++) { u32 u = U(i), v; int t = (s16)M16(u + 0x248), r = (s16)M16(u + 0x1ec), best = -1; float top = 0, s; if ((s16)M16(u + 0x212) != p || !lives(u) || (s16)M16(u + 0x1ea) <= 0 || t < 0 || t >= units() || M8(u + 0x210) & 3 || (!war_cpu(p) && !CHASES(u))) continue;     /* a target that the player has chosen stays */
        v = U(t); if (!lives(v) || !foe(p, (s16)M16(v + 0x212)) || far_(ux(u), uy(u), ux(v), uy(v)) > r + 1) continue;
        for (n = j = 0; j < units() && n < 4096; j++) { u32 w = U(j); if (abs(ux(w) - ux(u)) <= r && abs(uy(w) - uy(u)) <= r && (ux(w) - ux(u)) * (ux(w) - ux(u)) + (uy(w) - uy(u)) * (uy(w) - uy(u)) <= r * r && lives(w) && foe(p, (s16)M16(w + 0x212)) && (s16)M16(w + 0x264) != 12 && !spy_hidden(w, p) && (j == t || hits(u, w))) near_[n++] = (u16)j; }
        for (j = 0; j < n; j++) { u32 w = U(near_[j]); s = duty_taste(u, w) * (max((s16)M16(w + 0x1ea), 0) + 5) / max((s16)M16(w + 0x1e6) + max((s16)M16(w + 0x1f0), 0), 1); if (near_[j] == t) s *= 1.3f; if (s > top) { top = s; best = near_[j]; } }
        if (best >= 0 && best != t) { M16(u + 0x248) = (u16)best; g_focus[p]++; } }
    if (tick % 1200 < 20 && g_focus[p]) { LOG("ai: army %d changed its aim %d times", p, g_focus[p]); g_focus[p] = 0; }
}
/* An attack that makes sense: allies go together, and nobody runs into an enemy who is stronger than he is */
static int go(Front *f, int p, u32 tick) {            /* he is ready: 1 attack now, 0 wait */
    int q, i, mine = 0, his, helped = 0; if (without(16) || !large_on() || p > 3 || ai_old(p)) return 1; if (!f->ready || tick < f->ready) { f->ready = tick; f->told = 0; }
    for (q = 0; q < 4; q++) if (mates(p, q) && g_front[q].goal == f->goal && f->goal) { Front *g = &g_front[q]; if (g->attack && tick - g->since < 900) helped = 1; else if (!g->attack && !g->hold && g->seen && tick - g->seen < 100 && g->all > 11 && tick - f->ready < 400 && !g->ready) { if (!f->told) { f->told = 1; LOG("ai: army %d waits for its ally, army %d", p, q); } return 0; } else if (g->ready) helped = 1; }
    for (i = 0; i < units(); i++) { u32 u = U(i); if (lives(u) && (s16)M16(u + 0x212) == p && M8(u + 0x210) & 0x40) mine += might(u); } if (helped) mine = mine * 3 / 2; his = side(p, f->tx, f->ty, 14, 0);
    if (mine * 100 < his * (60 + war_nerve(p) + (thinks(p) ? g_mind[p].care : 0)) && tick - f->ready < 1200) { if (f->told < 2) { f->told = 2; LOG("ai: army %d waits, the target is too strong: %d against %d", p, mine / 100, his / 100); } return 0; } return 1;
}
static int joins(Front *f, int p, u32 tick) {         /* an ally has just set out against the same enemy */
    int q; if (!large_on() || p > 3 || ai_old(p) || f->all < 12 || !f->goal || (f->alarm && tick - f->alarm < 200)) return 0; for (q = 0; q < 4; q++) if (mates(p, q) && g_front[q].attack && g_front[q].goal == f->goal && tick - g_front[q].since < 400) { LOG("ai: army %d joins the attack of army %d", p, q); return 1; } return 0;
}
static void guard(Front *f, int p, u32 tick) {        /* is a base attacked */
    int i;
    for (i = 0; i < houses(); i++) { u32 b = B(i); int n; if (!stands(b) || (s16)M16(b + 0x92) != p || (n = power(p, bx(b), by(b), 8, 0)) < 150) continue; if (!f->alarm || tick - f->alarm > 200) LOG("ai: army %d defends its base at %d,%d", p, bx(b), by(b)); f->alarm = tick; f->ax = bx(b); f->ay = by(b); break; }
}
/* ---- what plan.c asks for ---- */
int ai_target(int p, int q, int x, int y, int *tx, int *ty) { Front f; u32 was = M32(ENEMY(p)); int i, n = 0; for (i = 0; i < houses(); i++) n += stands(B(i)) && (s16)M16(B(i) + 0x92) == q; if (!n) return 0; memset(&f, 0, sizeof f); M32(ENEMY(p)) = q; aim(&f, p, x, y); M32(ENEMY(p)) = was; *tx = f.tx; *ty = f.ty; return 1; }
void ai_ground(int *x, int *y) { int r, i, j, w = (int)M32(0x4585d4), h = (int)M32(0x4585d8); for (r = 0; r < 20; r++) for (j = *y - r; j <= *y + r; j++) for (i = *x - r; i <= *x + r; i++) if (i > 3 && j > 3 && i < w - 4 && j < h - 4 && max(abs(i - *x), abs(j - *y)) == r && !(M8(M32(0x4585e8) + (j * M32(0x488248) + i) * 0x1a) & 0x31)) { *x = i; *y = j; return; } }     /* the nearest free land */
void ai_obey(int p) { int i; Front *f = &g_front[p & 3]; f->attack = f->tx = f->hold = 0; f->ready = 0; f->seen = 0; for (i = 0; i < units(); i++) { u32 u = U(i); if (lives(u) && (s16)M16(u + 0x212) == p && M8(u + 0x210) & 0x40) game(0x437e14, u, 0, 0, 0); } }     /* they drop what they were doing */
void ai_count(int p, int *there, int *all) { *there = g_front[p & 3].near_; *all = g_front[p & 3].all; }
int ai_gone(int x, int y, int q) { int i; for (i = 0; i < houses(); i++) if (stands(B(i)) && bx(B(i)) == x && by(B(i)) == y && (s16)M16(B(i) + 0x92) == q) return 0; return 1; }
static int side(int p, int x, int y, int r, int own) {     /* like power, with allies, and with the turrets of the enemy */
    int i, q, n = 0; for (q = 0; q < 4; q++) if (own ? q == p || mates(p, q) : 0) n += power(q, x, y, r, 1); if (own) return n; n = power(p, x, y, r, 0);
    for (i = 0; i < houses(); i++) if (stands(B(i)) && (s16)M16(B(i) + 0xde) == 16 && foe(p, (s16)M16(B(i) + 0x92)) && (s16)M16(B(i) + 0xf8) < 1 && far_(bx(B(i)), by(B(i)), x, y) <= r) n += 700; return n;
}
static int losing(Front *f, int p, u32 tick, int hx, int hy) {     /* is the fight going badly where the army really is: 1 yes, 2 the base needs it more */
    int i, n = 0, a = 0, x = 0, y = 0, mine, his; if (without(8) || !thinks(p) || !f->attack || army_band(p)) return 0;
    for (i = 0; i < units(); i++) { u32 u = U(i); if (!lives(u) || (s16)M16(u + 0x212) != p || !(M8(u + 0x210) & 0x40)) continue; a++; if (far_(ux(u), uy(u), hx, hy) < 34) continue; n++; x += ux(u); y += uy(u); }
    if (f->alarm && tick - f->alarm < 60 && tick - f->since < 900 && n * 3 < a * 2) { his = power(p, f->ax, f->ay, 14, 0); mine = side(p, f->ax, f->ay, 20, 1); if (his * 10 > mine * 12 && his > 1500) return 2; }
    if (n < 4) return 0; x /= n; y /= n; mine = side(p, x, y, 16, 1); his = side(p, x, y, 16, 0); return his > 400 && mine * 100 < his * (70 + g_mind[p].care);
}
/* ---- tactics ---- How a wave fights. Regular armies: a line of battle, armour in front, soldiers behind it and the long guns in the rear, or two wings that storm at the same moment. Rebels hit and run:
   they go for harvesters and lone vehicles, and are gone before help comes. And now and then somebody fights like animals do: ants pour over whatever their scouts have found, wolves encircle a straggler, and bees
   (see look) all turn on whoever touches the hive */
enum { PLAIN, LINE, WINGS, HITRUN, ANTS, WOLVES, TACTICS }; static const char *const g_tactic[TACTICS] = {"as one crowd", "in line of battle", "in two wings", "hit and run", "like ants", "like wolves"};
static double g_tacs[TACTICS][2]; static int g_tacn[TACTICS]; static double g_from[4][2];
static int spot(int *x, int *y) { int i, j, r, w = (int)M32(0x4585d4), h = (int)M32(0x4585d8), X = *x, Y = *y; for (r = 0; r < 12; r++) for (j = -r; j <= r; j++) for (i = -r; i <= r; i++) { int a = X + i, b = Y + j; if (max(abs(i), abs(j)) != r || a < 4 || b < 4 || a > w - 5 || b > h - 5 || M8(M32(0x4585e8) + (b * M32(0x488248) + a) * 0x1a) & 0x31) continue; *x = a; *y = b; return 1; } return 0; }
static void tac_over(Front *f, int p) { double h, l; if (p > 3 || !f->attack || !f->tac) return; h = g_hit[p] - g_from[p][0]; l = g_lost[p] - g_from[p][1]; g_tacs[f->tac][0] += h; g_tacs[f->tac][1] += l; g_tacn[f->tac]++; LOG("ai: tactic of army %d %s: destroyed %.0f, lost %.0f", p, g_tactic[f->tac], h, l); }
static void tactic(Front *f, int p) {                 /* chosen when the wave sets out */
    int wild; f->tac = PLAIN; f->prey = -1; f->looked = 0; if (without(16384) || !thinks(p) || ai_prev(p)) return; wild = war_any(100);
    if (army_rebel(p)) f->tac = wild < 6 ? ANTS : wild < 34 ? WOLVES : wild < 82 ? HITRUN : WINGS; else if (army_band(p)) f->tac = wild < 25 ? WOLVES : PLAIN;
    else f->tac = wild < 3 + 5 * (army_zealot(p) != 0) ? ANTS : wild < 20 ? WOLVES : f->all > 15 && wild < 30 ? WINGS : LINE; g_from[p][0] = g_hit[p]; g_from[p][1] = g_lost[p];
}
static void place(Front *f, u32 u, int *x, int *y) {  /* where this one stands before the storm */
    int i = (int)((u - M32(0x4585f8)) / 0x266), r = (s16)M16(u + 0x1ec), d, dx = f->tx - f->mx, dy = f->ty - f->my, along, across; *x = f->mx; *y = f->my; if (f->tac == WINGS && f->nx && i & 1) { *x = f->nx; *y = f->ny; return; } if (f->tac != LINE) return;
    d = max(max(abs(dx), abs(dy)), 1); along = on_foot(u) ? 0 : r > 6 ? -4 : 3; across = i * 7 % 13 - 6; *x += (dx * along - dy * across) / d; *y += (dy * along + dx * across) / d; ai_ground(x, y);
}
static void all_go(Front *f, int p, int x, int y, int near_) { int i; for (i = 0; i < units(); i++) { u32 u = U(i); if (lives(u) && (s16)M16(u + 0x212) == p && M8(u + 0x210) & 0x40 && !(M8(u + 0x210) & 2) && far_(ux(u), uy(u), x, y) > near_) send(u, p, x, y); } (void)f; }
static int hunting(Front *f, int p, u32 tick) {       /* the target moves: 1 there is one */
    int i, n = 0, X = 0, Y = 0, best = -1, top = 1 << 30; if (!f->attack || f->tac < HITRUN || p > 3) return 0;
    if (f->prey >= 0 && f->prey < units()) { u32 v = U(f->prey); if (lives(v) && M16(M32(v + 0x1c) + 0x26) == f->prey_id && foe(p, (s16)M16(v + 0x212))) { f->tx = ux(v); f->ty = uy(v); if (f->tac != ANTS || tick - f->looked < 300) return 1; } f->prey = -1; }
    if (f->looked && tick - f->looked < 60) return 0; f->looked = tick;
    for (i = 0; i < units(); i++) { u32 u = U(i); if (lives(u) && (s16)M16(u + 0x212) == p && M8(u + 0x210) & 0x40) { n++; X += ux(u); Y += uy(u); } } if (!n) return 0; X /= n; Y /= n;
    for (i = 0; i < units(); i++) { u32 v = U(i); int k = (s16)M16(v + 0x264), s; if (!lives(v) || (s16)M16(v + 0x212) != (int)M32(ENEMY(p)) || !foe(p, (s16)M16(v + 0x212)) || M8(v + 0x210) & 3 || k == 12 || spy_hidden(v, p)) continue;
        s = far_(ux(v), uy(v), X, Y); if (s > 130) continue; if (f->tac == HITRUN) s = s / 2 + (k == 5 || k == 4 || k == 20 ? 0 : 60); if (s >= top) continue; if (f->tac != ANTS) s += side(p, ux(v), uy(v), 10, 0) / (f->tac == WOLVES ? 60 : 40); if (s < top) { top = s; best = i; } }
    if (best < 0 || top > 140) return 0; f->prey = best; f->prey_id = M16(M32(U(best) + 0x1c) + 0x26); f->tx = ux(U(best)); f->ty = uy(U(best)); all_go(f, p, f->tx, f->ty, 5); return 1;
}
/* The wave meets before the last stretch, out of reach of the enemy, and goes on together: whoever arrives one by one is beaten one by one */
static void meeting(Front *f, int p, int hx, int hy) {
    int w = (int)M32(0x4585d4), h = (int)M32(0x4585d8), d = far_(f->tx, f->ty, hx, hy), i, j, r; f->meet = f->nx = 0; if (f->tac >= HITRUN) return; if (without(64) || !thinks(p) || army_band(p) || d < 60) return;
    f->mx = f->tx + (hx - f->tx) * 26 / d; f->my = f->ty + (hy - f->ty) * 26 / d;
    if (f->tac == WINGS) { double dx = f->mx - f->tx, dy = f->my - f->ty; int a = f->tx + (int)(dx * .62 - dy * .78), b = f->ty + (int)(dy * .62 + dx * .78), e = f->tx + (int)(dx * .62 + dy * .78), g = f->ty + (int)(dy * .62 - dx * .78); a = min(max(a, 5), w - 6); b = min(max(b, 5), h - 6); e = min(max(e, 5), w - 6); g = min(max(g, 5), h - 6); if (spot(&a, &b) && spot(&e, &g)) { f->mx = a; f->my = b; f->nx = e; f->ny = g; } } for (r = 0; r < 12; r++) for (j = -r; j <= r; j++) for (i = -r; i <= r; i++) { int x = f->mx + i, y = f->my + j; if (max(abs(i), abs(j)) != r || x < 4 || y < 4 || x > w - 5 || y > h - 5 || M8(M32(0x4585e8) + (y * M32(0x488248) + x) * 0x1a) & 0x31) continue; f->mx = x; f->my = y; f->meet = 1; f->met = 0; return; }
}
static void met(Front *f, int p, u32 tick) {
    int i, n = 0, a = 0, X, Y; if (!f->attack || !f->meet) return; for (i = 0; i < units(); i++) { u32 u = U(i); if (!lives(u) || (s16)M16(u + 0x212) != p || !(M8(u + 0x210) & 0x40) || M8(u + 0x210) & 2) continue; a++; place(f, u, &X, &Y); n += far_(ux(u), uy(u), X, Y) < 13; }
    if (!f->met && n * 10 >= a * 3) f->met = tick; if (!(n * 10 >= a * 7 || (f->met && tick - f->met > 300) || tick - f->since > 1200 || (n > 3 && side(p, f->mx, f->my, 14, 0) * 2 > side(p, f->mx, f->my, 14, 1)))) return;
    f->meet = 0; LOG("ai: army %d storms from %d,%d with %d of %d", p, f->mx, f->my, n, a); for (i = 0; i < units(); i++) { u32 u = U(i); if (lives(u) && (s16)M16(u + 0x212) == p && M8(u + 0x210) & 0x40 && !(M8(u + 0x210) & 2) && (place(f, u, &X, &Y), far_(ux(u), uy(u), X, Y) < 13)) send(u, p, f->tx, f->ty); }
}
/* Nobody is thrown away: a vehicle that is badly hit leaves the battle for the repair centre, and a harvester does not wait for the tanks that come for it */
static u32 repair_place(int p); static u32 g_ran[4096]; static int g_saved[4][2];
static void care(int p, int hx, int hy, u32 tick) {
    int i; u32 b, w = M32(0x4585d4); if (!large_on() || p > 3 || ai_old(p) || ai_prev(p) || M32(0x477288 + p * 0x8e) != 1) return; b = repair_place(p);
    for (i = 0; i < min(units(), 4096); i++) { u32 u = U(i); int k, d; if ((s16)M16(u + 0x212) != p || !lives(u) || M8(u + 0x210) & 3) continue; if (g_ran[i] > tick) g_ran[i] = 0; if (g_ran[i] && tick - g_ran[i] < 400) continue; k = (s16)M16(u + 0x264); d = far_(ux(u), uy(u), hx, hy);
        if (k == 5 && !without(4096) && d > 14) { int foe_ = power(p, ux(u), uy(u), 9, 0); if (foe_ > 300 && side(p, ux(u), uy(u), 10, 1) < foe_) { g_ran[i] = tick; g_saved[p][0]++; rts_march(p, i, (u32)(hy * w + hx)); } }
        else if (b && !without(1024) && (s16)M16(u + 0x1ea) > 0 && !on_foot(u) && !lead_kind(u) && M16(u + 0x200) != 12 && (s16)M16(u + 0x1e6) * 10 < (s16)M16(u + 0x1e8) * 3 && !(g_front[p].alarm && tick - g_front[p].alarm < 100)) { g_ran[i] = tick; if (game(0x430f80, u, b, 0, 0)) g_saved[p][1]++; } }
    if (tick % 1200 < 20 && g_saved[p][0] + g_saved[p][1]) { LOG("ai: army %d called back %d harvesters and %d damaged vehicles", p, g_saved[p][0], g_saved[p][1]); g_saved[p][0] = g_saved[p][1] = 0; }
}
/* The troops of the player. Whoever has an order carries it out and nothing else. Who has none helps a comrade or a building under fire nearby and comes back afterwards; who has chosen his target himself
   takes the one that falls soonest for what it is worth; and a damaged vehicle that stands about drives to a repair centre close by. A button in the panel of alliances switches it off */
static int g_help = 1; static struct { int x, y; u32 since; u16 id; } g_post[4096]; int ai_helps(void) { return g_help; } int ai_helps_of(int p) { return OF(p, g_help); } void ai_mine(void) { g_help = 1; MINE(g_help); }
void ai_help(void) { int i; g_help = !g_help; for (i = 0; i < min(units(), 4096); i++) if ((s16)M16(U(i) + 0x212) == (int)M32(0x4585b4)) memset(&g_post[i], 0, sizeof g_post[i]); }
void ai_sortie(int i, int k) { u32 u = U(i); if (i < 0 || i >= 4096) return; if (!g_post[i].since) { g_post[i].x = ux(u); g_post[i].y = uy(u); g_post[i].since = M32(0x4585cc) + 1; g_post[i].id = M16(M32(u + 0x1c) + 0x26); } rts_attack((s16)M16(u + 0x212), i, k); }     /* he comes back to his place afterwards */
static void helper(u32 tick) {
    static int n_; int m = (int)M32(0x4585b4), i, j, k, sent = 0, cx, cy; static struct { s16 unit, x, y; } cry[64]; int cries = 0; u32 b, w = M32(0x4585d4); if (!g_help || !large_on() || m > 3 || M32(0x477288 + m * 0x8e) == 1 || war_lesson() || !w) return;
    for (i = 0; i < units() && cries < 64; i++) { u32 e = U(i); int t = (s16)M16(e + 0x248), h = (s16)M16(e + 0x12); if (!lives(e) || !foe(m, (s16)M16(e + 0x212)) || (s16)M16(e + 0x1ea) <= 0 || spy_hidden(e, m)) continue;     /* enemies who shoot at one of us, or at a friend */
        if (t >= 0 && t < units() && M16(e + 0x200) == 2 && !foe(m, (s16)M16(U(t) + 0x212)) && (s16)M16(U(t) + 0x212) < 4) { cx = ux(U(t)); cy = uy(U(t)); if (far_(cx, cy, ux(e), uy(e)) > (s16)M16(e + 0x1ec) + 2) continue; }
        else if (h >= 0 && h < houses() && M16(e + 0x200) == 11 && stands(B(h)) && !foe(m, (s16)M16(B(h) + 0x92))) { cx = bx(B(h)); cy = by(B(h)); if (far_(cx, cy, ux(e), uy(e)) > (s16)M16(e + 0x1ec) + 5) continue; } else continue;
        cry[cries].unit = (s16)i; cry[cries].x = (s16)cx; cry[cries++].y = (s16)cy; }
    if (cries) focus(m, tick); b = repair_place(m);
    for (i = 0; i < min(units(), 4096) && sent < 24; i++) { u32 u = U(i); int best = -1; float top = 0; if ((s16)M16(u + 0x212) != m || !lives(u)) continue; if (g_post[i].since && (tick < g_post[i].since || g_post[i].id != M16(M32(u + 0x1c) + 0x26))) g_post[i].since = 0;
        if (M16(u + 0x200) == 2 && g_post[i].since) continue; if (M16(u + 0x200)) { g_post[i].since = 0; continue; }     /* he has an order of the player */
        if ((s16)M16(u + 0x1ea) <= 0 || M16(u + 0x226) || M16(u + 0x228) || M8(u + 0x210) & 0x11 || (s16)M16(u + 0x264) == 12 || lead_kind(u)) continue;
        if (b && !(M8(u + 0x210) & 3) && !on_foot(u) && (s16)M16(u + 0x1e6) * 2 < (s16)M16(u + 0x1e8) && far_(ux(u), uy(u), bx(b), by(b)) < 25 && (!g_ran[i] || tick - g_ran[i] > 1200 || tick < g_ran[i])) { g_ran[i] = tick; if (game(0x430f80, u, b, 0, 0)) { sent++; continue; } }
        for (j = 0; j < cries; j++) { u32 e = U(cry[j].unit); int d = far_(ux(u), uy(u), cry[j].x, cry[j].y); float s; if (d > 16 || far_(ux(u), uy(u), ux(e), uy(e)) > 22 || !hits(u, e)) continue; s = duty_taste(u, e) * 30.f / (d + 6); if (s > top) { top = s; best = j; } }
        if (best >= 0) { k = cry[best].unit; if (!g_post[i].since) { g_post[i].x = ux(u); g_post[i].y = uy(u); g_post[i].since = tick + 1; g_post[i].id = M16(M32(u + 0x1c) + 0x26); } rts_attack(m, i, k); sent++; n_++; }
        else if (g_post[i].since && tick - g_post[i].since > 60) { if (far_(ux(u), uy(u), g_post[i].x, g_post[i].y) > 3) { rts_march(m, i, (u32)(g_post[i].y * w + g_post[i].x)); sent++; } g_post[i].since = 0; } }
    if (tick % 1200 < 20 && n_) { LOG("ai: the player's troops helped each other %d times", n_); n_ = 0; }
}
static void forget(void) { memset(g_ran, 0, sizeof g_ran); memset(g_post, 0, sizeof g_post); memset(g_saved, 0, sizeof g_saved); g_help = 1; }
static void look(Front *f, int p, u32 tick) {        /* every second: where to meet, who is there, what happens at home, and whether it is time */
    int i, k, w = (int)M32(0x4585d4), h = (int)M32(0x4585d8), hx = (int)M32(HOME(p)) % w, hy = (int)M32(HOME(p)) / w, best = 1 << 30, there = 0, pq, px_, py_, mx, my, plan = large_on() && p < 4 ? plan_for(p, &pq, &px_, &py_, &mx, &my) : 0; double dx, dy, turn = (f->wave % 3 - 1) * .7, c = cos(turn), s = sin(turn);
    if (plan) { if (plan != 3) { f->goal = pq + 1; f->plan = f->wave; f->why = "as planned with you"; M32(ENEMY(p)) = pq; } f->tx = px_; f->ty = py_; } else if (hunting(f, p, tick)) ; else if (!f->tx || target_gone(f, p)) aim(f, p, hx, hy); dx = f->tx - hx; dy = f->ty - hy; f->seen = tick;
    f->x = min(max((int)(hx + .3 * (dx * c - dy * s)), 4), w - 5); f->y = min(max((int)(hy + .3 * (dx * s + dy * c)), 4), h - 5); if (plan) { f->x = mx; f->y = my; } f->near_ = f->all = f->cars = 0;
    for (i = 0; i < units(); i++) { u32 u = U(i); if (!lives(u) || (s16)M16(u + 0x212) != p) continue; k = (s16)M16(u + 0x264); if (k == 6 || k == 24) f->cars++; if (!(M8(u + 0x210) & 0x40)) continue;
        f->all++; if (far_(ux(u), uy(u), f->x, f->y) < 13) f->near_++; if (far_(ux(u), uy(u), f->tx, f->ty) < 14) there++; }
    met(f, p, tick); k = !f->alarm || tick - f->alarm > 400; guard(f, p, tick);
    if (k && f->alarm && tick - f->alarm < 20 && thinks(p) && !plan && !ai_prev(p) && !without(16384) && (!f->swarm || tick - f->swarm > 3000) && !war_any(army_zealot(p) ? 5 : 9)) { f->swarm = tick; LOG("ai: army %d defends its base like bees, %d units", p, f->all); if (f->attack) gather(f, p, tick, "comes home"); all_go(f, p, f->ax, f->ay, 6); f->strike = 0; f->fled = 1; } care(p, hx, hy, tick); if (!without(2)) economy(p, tick); if (!without(1) && large_on() && p < 4 && !ai_old(p) && M32(0x477288 + p * 0x8e) == 1) focus(p, tick);
    if (large_on() && p < 4 && !ai_old(p) && !f->attack) { if (f->alarm && tick - f->alarm < 100) f->fled = 1; else if (f->fled && f->alarm && tick - f->alarm < 600 && !plan) { int q = (int)M32(ENEMY(p)); f->fled = 0; if (!without(32) && q >= 0 && q < 4 && f->all > 15 && pact_size(p) * 10 > pact_size(q) * 9) { f->strike = tick; LOG("ai: army %d has beaten off an attack and strikes back", p); } } }
    f->ships = f->sx = f->sy = 0; if (large_on() && large_port(p, &i, &k)) { int px = i, py = k, near_ = 1 << 30, fleet = 0; for (i = 0; i < units(); i++) { u32 u = U(i); int q = (s16)M16(u + 0x212); if (!lives(u) || !(M8(u + 0x210) & 2) || M8(u + 0x210) & 1) continue; if (q == p) { f->ships++; if (far_(ux(u), uy(u), px, py) < 28) fleet++; } else if (foe(p, q) && (k = far_(ux(u), uy(u), px, py)) < near_) { near_ = k; f->sx = ux(u); f->sy = uy(u); } }     /* the nearest enemy ship */
        if (!f->sail && war_ready(p, tick) && f->ships > 3 && fleet * 10 >= f->ships * 7) { f->sail = 1; LOG("ai: army %d sends its fleet, %d ships", p, f->ships); } else if (f->sail && f->ships < 3) { f->sail = 0; LOG("ai: army %d keeps %d ships at home", p, f->ships); }
        if (f->sail && tick % 400 < 20) LOG("ai: fleet of army %d: %d ships, nearest enemy ship %d cells from its harbour", p, f->ships, f->sx ? near_ : -1); }
    f->hx = f->hy = 0; if (f->cars > 1) for (i = 0; i < units(); i++) { u32 u = U(i); k = (s16)M16(u + 0x264); if (!lives(u) || !foe(p, (s16)M16(u + 0x212)) || (k != 5 && k != 4)) continue; k = far_(ux(u), uy(u), hx, hy) + power(p, ux(u), uy(u), 6, 0) / 20; if (k < best) { best = k; f->hx = ux(u); f->hy = uy(u); } }     /* the easiest harvester */
    if (plan) {                                       /* a plan with the player goes before his own */
        f->hold = 0; if (plan != 2) { f->attack = 0; f->since = tick; return; } if (!f->attack) { f->attack = 1; f->first = max(f->all, 1); f->since = tick; f->ready = 0; LOG("ai: army %d attacks as planned, %d units, target %d,%d of player %d", p, f->all, f->tx, f->ty, pq); return; }
        if (f->all * 10 < f->first * 4) { gather(f, p, tick, "leaves the planned attack"); plan_lost(p); } return; }
    k = large_on() ? 20 : 6; if (large_on()) { int worn = pact_worn(p) < (war_kind(p) == 4 ? 60 : 45), was = f->hold; f->hold = !f->attack && f->all < 60 && ((f->alarm && tick - f->alarm < 200) || worn) && (s32)(tick - f->since) < 3000;     /* licks its wounds */
        if (f->hold && !was) LOG("ai: army %d stays at home, %d attackers", p, f->all); if (!f->attack && (s32)(tick - f->since) > 1200 && tick % 1200 < 20) f->goal = 0; rival(p); if (!f->tx) aim(f, p, hx, hy); if (pact_size(p) > pact_size((int)M32(ENEMY(p))) * 3 / 2) k = 12; if (army_band(p)) k = 6; if (thinks(p)) { think(f, p, tick); if (!f->tx) aim(f, p, hx, hy); if (!army_band(p)) k = plot(p) == RAID ? 9 : plot(p) == SIEGE ? 26 : k; } }     /* a clear lead: smaller waves, sooner */
    if (!f->attack && !f->hold && (!large_on() || war_ready(p, tick)) && (joins(f, p, tick) || (f->strike && tick - f->strike < 40) || (f->all * 5 >= k * 3 && moment(f, p, tick) && ((f->near_ >= k && f->near_ * 100 >= f->all * (large_on() ? war_patience(p) : 60)) || (s32)(tick - f->since) > 1800) && go(f, p, tick)))) { aim(f, p, hx, hy); tactic(f, p); meeting(f, p, hx, hy); f->attack = 1; f->ready = 0; f->first = f->all; f->since = tick; LOG("ai: army %d attacks %s, wave %d, %d units, %d of them together, target %d,%d of player %d", p, g_tactic[f->tac], f->wave + 1, f->all, f->near_, f->tx, f->ty, M32(ENEMY(p))); if (large_on() && f->why) { int q = (int)M32(ENEMY(p)); char b[120]; if (pact_side(p) == 1 && p != (int)M32(0x4585b4)) { sprintf(b, "%s marches on %s %s. March with them", pact_name(p), pact_name(q), f->tac ? g_tactic[f->tac] : ""); notice(b); } else if (q == (int)M32(0x4585b4) || pact_side(q) == 1) { sprintf(b, "Scouts: %s marches on %s %s", pact_name(p), q == (int)M32(0x4585b4) ? "you" : pact_name(q), f->tac >= WINGS ? g_tactic[f->tac] : f->why); notice(b); } } }
    else if (f->attack && f->tac == HITRUN && tick - f->since > 300 && (tick - f->since > 1100 || (there > 2 && side(p, f->tx, f->ty, 13, 0) * 10 > side(p, f->tx, f->ty, 13, 1) * 7))) { gather(f, p, tick, "strikes and is gone"); all_go(f, p, f->x, f->y, 12); }
    else if (tick - f->since > 200 && (k = losing(f, p, tick, hx, hy)) != 0) {
        LOG("ai: army %d gives up the attack: %s", p, k == 2 ? "its base is in danger" : "the enemy is too strong there"); gather(f, p, tick, k == 2 ? "comes home" : "turns back"); for (i = 0; i < units(); i++) { u32 u = U(i); if (lives(u) && (s16)M16(u + 0x212) == p && M8(u + 0x210) & 0x40 && far_(ux(u), uy(u), f->x, f->y) > 12) send(u, p, k == 2 ? f->ax : f->x, k == 2 ? f->ay : f->y); } }
    else if (f->attack && thinks(p) && there > 3 && !g_mind[p].turned && power(p, f->tx, f->ty, 32, 1) * 100 < power(p, f->tx, f->ty, 12, 0) * 90) {     /* harder than it looked: is there something weaker nearby */
        int q = (int)M32(ENEMY(p)), b = -1, t = power(p, f->tx, f->ty, 12, 0) * 6 / 10; g_mind[p].turned = 1; for (i = 0; i < houses(); i++) if (stands(B(i)) && (s16)M16(B(i) + 0x92) == q && far_(bx(B(i)), by(B(i)), f->tx, f->ty) < 45 && (k = power(p, bx(B(i)), by(B(i)), 12, 0)) < t) { t = k; b = i; }
        if (b >= 0) { f->tx = bx(B(b)); f->ty = by(B(b)); LOG("ai: army %d turns to a weaker place at %d,%d", p, f->tx, f->ty); for (i = 0; i < units(); i++) { u32 u = U(i); if (lives(u) && (s16)M16(u + 0x212) == p && M8(u + 0x210) & 0x40) send(u, p, f->tx, f->ty); } } }
    else if (f->attack && there > 3 && power(p, f->tx, f->ty, 32, 1) * 100 < power(p, f->tx, f->ty, 12, 0) * (large_on() ? war_nerve(p) + (ai_old(p) || p > 3 ? 0 : 15 + g_mind[p].care / 2) : 40)) {      /* far too strong: back, all that are out there */
        gather(f, p, tick, "turns back"); for (i = 0; i < units(); i++) { u32 u = U(i); if (lives(u) && (s16)M16(u + 0x212) == p && M8(u + 0x210) & 0x40 && far_(ux(u), uy(u), f->x, f->y) > 12) send(u, p, f->x, f->y); } }
    else if (f->attack && (f->all * 10 < f->first * 4 || (s32)(tick - f->since) > (plot(p) == RAID ? 1400 : 3600))) gather(f, p, tick, "gathers again");
}
static Front *front(int p) { u32 tick = M32(0x4585cc); Front *f; if (p < 0 || p > 7 || (int)M32(TX(p)) == -1 || !M32(HOME(p)) || !M32(0x4585d4)) return NULL; f = &g_front[p]; if (tick < f->seen) memset(f, 0, sizeof *f); if (!f->since) f->since = tick + 1; if (!f->seen || tick - f->seen >= 20) look(f, p, tick); return f; }

void ai_guard(int p) { if (p >= 0 && p < 8) guard(&g_front[p], p, M32(0x4585cc)); if (g_netwar ? war_man(p) : p == (int)M32(0x4585b4)) { int k = war_as(p); helper(M32(0x4585cc)); war_as(k); } }     /* the player's base, for the allies */
static void rival(int p) { int a_, b_, c_, d_, e_; if (p < 4 && plan_for(p, &a_, &b_, &c_, &d_, &e_)) { if (g_front[p].goal) M32(ENEMY(p)) = g_front[p].goal - 1; return; } {                            /* whom to go for: chosen for each wave, and again when things have changed */
    Front *f = &g_front[p]; int q; u32 m = 0; for (q = 0; q < 4; q++) if (foe(p, q) && M16(0x477288 + q * 0x8e + 0x88)) m |= 1u << q; if (!m) return;
    if (!f->goal || f->plan != f->wave || !(m >> (f->goal - 1) & 1)) { q = war_choose(p, m, &f->why); if (q < 0) return; if (f->goal != q + 1) f->tx = 0; f->goal = q + 1; f->plan = f->wave; LOG("ai: army %d plans against army %d %s", p, q, f->why); }
    M32(ENEMY(p)) = f->goal - 1;
} }
void ai_new_plan(int p) { if (p >= 0 && p < 4) { Front *f = &g_front[p]; f->attack = f->tx = f->goal = 0; f->since = M32(0x4585cc) + 1; rival(p); } }     /* friends and enemies have changed */
void ai_turn_on(int p, int q) { Front *f; if (p < 0 || p > 3 || !foe(p, q)) return; f = &g_front[p]; f->attack = f->tx = f->hold = 0; f->goal = q + 1; f->plan = f->wave; f->why = "to finish a former friend"; f->since = M32(0x4585cc) + 1; M32(ENEMY(p)) = q; }
void orig_00409E74(Cpu *c); void hook_00409E74(Cpu *c) {     /* choose an enemy; EAX: player. The original has everyone go for the same one: here each starts with another and changes from wave to wave */
    int p = (int)EAX; stack_clean(c); orig_00409E74(c);     /* it adds up the armies without beginning at 0 */ if (large_on() && p >= 0 && p < 4) rival(p);
}
static u32 repair_place(int p) { int i; for (i = 0; i < houses(); i++) { u32 b = B(i); if (stands(b) && (s16)M16(b + 0x92) == p && (s16)M16(b + 0xde) == 18 && (s16)M16(b + 0xf8) < 1) return b; } return 0; }
static int sailor(u32 u) {                            /* ships: together to the nearest enemy fleet, then to the enemy's harbour */
    int p = (s16)M16(u + 0x212), x, y, X = 0, Y = 0, q; Front *f; if (!(M8(u + 0x210) & 2) || M8(u + 0x210) & 1 || !large_on() || !(f = front(p)) || !large_port(p, &x, &y)) return -1;
    if (f->sail) { if (f->sx) { x = f->sx; y = f->sy; } else { for (q = 0; q < 4; q++) if (foe(p, q) && M16(0x477288 + q * 0x8e + 0x88) && large_port(q, &X, &Y)) { x = X; y = Y; if (q == (int)M32(ENEMY(p))) break; } } }
    if (far_(ux(u), uy(u), x, y) < (f->sail ? 5 : 14)) return 0; return send(u, p, x, y) != 0;
}
/* Loyal soldiers who left a losing army: no base and no plan, they go for the nearest building of anybody, all of them for the same one */
static int rebel(u32 u) {                             /* -1: he is none */
    static u32 when[8]; static int X[8], Y[8]; int p = (s16)M16(u + 0x212), i, best = 1 << 30; u32 tick = M32(0x4585cc); if (p < 4 || !large_on() || !hire_rebels(p)) return -1;
    if (!when[p] || tick < when[p] || tick - when[p] > 300) { when[p] = tick; X[p] = -1; for (i = 0; i < houses(); i++) { u32 b = B(i); int d; if (stands(b) && foe(p, (s16)M16(b + 0x92)) && (d = far_(bx(b), by(b), ux(u), uy(u)) + side(p, bx(b), by(b), 12, 0) / 60) < best) { best = d; X[p] = bx(b); Y[p] = by(b); } } if (X[p] >= 0) LOG("ai: the rebels of player %d go to %d,%d", p, X[p], Y[p]); }
    if (X[p] < 0 || far_(ux(u), uy(u), X[p], Y[p]) < 4) return 0; return send(u, p, X[p], Y[p]) != 0;
}
void orig_00409B64(Cpu *c); void hook_00409B64(Cpu *c) {     /* send one attacker that has nothing to do; EAX: the unit */
    u32 u = EAX, b, tick = M32(0x4585cc); int p = (s16)M16(u + 0x212), x, y, r; Front *f; if (!g_direct && (r = rebel(u)) >= 0) { EAX = r; RET(0); return; } if (!g_direct && (r = sailor(u)) > 0) { EAX = 1; RET(0); return; } if (g_direct || !on() || !(f = front(p))) { orig_00409B64(c); return; }
    if ((s16)M16(u + 0x1e6) * 3 < (s16)M16(u + 0x1e8) && !(M8(u + 0x210) & 1) && (b = repair_place(p)) != 0 && game(0x430f80, u, b, 0, 0)) { did("sends a unit for repair", p, bx(b), by(b)); EAX = 1; RET(0); return; }
    x = f->x; y = f->y; if (f->attack && !(!without(128) && thinks(p) && !army_band(p) && (u - M32(0x4585f8)) / 0x266 % 5 == 2 && far_(ux(u), uy(u), f->tx, f->ty) > 60)) {     /* every fifth guards the base */ x = f->tx; y = f->ty; if (f->tac == WOLVES && f->prey >= 0 && far_(ux(u), uy(u), x, y) > 9) { static const s8 ring[8][2] = {{5, 0}, {-5, 0}, {0, 5}, {0, -5}, {4, 4}, {-4, -4}, {4, -4}, {-4, 4}}; int k = (u - M32(0x4585f8)) / 0x266 % 8; x += ring[k][0]; y += ring[k][1]; ai_ground(&x, &y); } if (f->meet) { place(f, u, &x, &y); if (far_(ux(u), uy(u), x, y) < (f->tac == LINE ? 4 : 7)) { EAX = 0; RET(0); return; } } }
    if (f->alarm && tick - f->alarm < 100 && far_(ux(u), uy(u), f->ax, f->ay) < 70) { x = f->ax; y = f->ay; }     /* home first */
    else if (large_on() && (u - M32(0x4585f8)) / 0x266 & 1) { int q; for (q = 0; q < 4; q++) if (q != p && M16(0x477288 + p * 0x8e + 0x8a) >> q & 1 && g_front[q].alarm && tick - g_front[q].alarm < 100 && far_(ux(u), uy(u), g_front[q].ax, g_front[q].ay) < 130) { x = g_front[q].ax; y = g_front[q].ay; } }     /* half of them help an ally */
    if (far_(ux(u), uy(u), x, y) < (x == f->x && y == f->y ? 9 : 3)) { EAX = 0; RET(0); return; }     /* there */
    r = send(u, p, x, y); if (!r && f->attack) { orig_00409B64(c); return; } EAX = r; RET(0);     /* no way there: what the original would do */
}
void orig_004362A0(Cpu *c); static void original_step(Cpu *c) {
    stack_clean(c); orig_004362A0(c); }     /* the original compares with a number that it does not set when the unit stands in an unimportant place: it was what lay in the memory, so two PCs could part */
void hook_004362A0(Cpu *c) {     /* any fighting unit with nothing to do; EAX: the unit */
    u32 u = EAX; int k = (s16)M16(u + 0x264); Front *f; { int r = rebel(u); if (r > 0) { EAX = 1; RET(0); return; } if (!r) { original_step(c); return; } } if (sailor(u) > 0) { EAX = 1; RET(0); return; } if ((k == 6 || k == 24) && on() && (f = front((s16)M16(u + 0x212))) != NULL && f->hx && far_(ux(u), uy(u), f->hx, f->hy) > 3 && send(u, (s16)M16(u + 0x212), f->hx, f->hy)) { did("hunts a harvester", (s16)M16(u + 0x212), f->hx, f->hy); EAX = 1; RET(0); return; } original_step(c);
}
