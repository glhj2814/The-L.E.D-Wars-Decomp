/* The R&D department of War of Attrition: the Research centre develops better armour and better guns for vehicles, three steps each. A step costs LED and time; from then on
   new vehicles come out improved and cost more, and those that are there can be improved for money. The strength and fire power stand in the unit itself, so the original's
   own damage, panels and saved games need nothing new; how far a vehicle is improved follows from comparing it with its type. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#define MAXU 4096
#define CENTRE 8
#define STEPS 3
static const int g_price[STEPS] = {3000, 5000, 8000}, g_time[STEPS] = {1200, 1800, 2400};     /* ticks: one minute to two */
static int g_level[4][2], g_work[4], g_off; static u32 g_done[4], g_tick; static u16 g_seen[MAXU]; static u8 g_known[MAXU], g_gift[MAXU]; static int g_fresh;
static const char *const g_what[2] = {"Armour", "Weapons"};

static int me(void) { return (int)M32(0x4585b4); } static int units(void) { return min((int)M32(0x4585fc), MAXU); } static u32 U(int i) { return M32(0x4585f8) + i * 0x266; } static u32 T(u32 u) { return M32(0x4585f0) + (s16)M16(u + 0x264) * 0x266; }
static int own(u32 u) { return (s16)M16(u + 0x212); }
static int vehicle(u32 u) { static const u8 no[] = {2, 11, 12, 16, 19, 20, 22, 23}; int i, k = (s16)M16(u + 0x264); if (M8(u + 0x21c) & 2 || k < 0 || k > 24) return 0; for (i = 0; i < (int)sizeof no; i++) if (k == no[i]) return 0; return 1; }     /* also ships and aircraft; no soldiers, towers and constructors */
static int better(int base, int step) { return (base * (4 + step) + 2) / 4; }     /* a quarter more with each step */
#define TOP (STEPS + 3)                               /* levels and ranks add up */
static int step(u32 u, int k) { int s, b = (s16)M16(T(u) + (k ? 0x1ea : 0x1e8)), v = (s16)M16(u + (k ? 0x1ea : 0x1e8)); if (b <= 0) return TOP; for (s = TOP; s > 0 && v < better(b, s); s--); return s; }     /* TOP: it has no gun */
int rnd_step(u32 u, int k) { return step(u, k); }
static int missing(u32 u, int p) { int r = rank_of(u); return max(g_level[p][0] + r - step(u, 0), 0) + max(g_level[p][1] + r - step(u, 1), 0); }
void rnd_raise(u32 u, int a, int g) {                 /* to so many steps above its type */
    int s = min(a, TOP), b = (s16)M16(T(u) + 0x1e8), was = (s16)M16(u + 0x1e8); if (s > step(u, 0)) { M16(u + 0x1e8) = (u16)better(b, s); M16(u + 0x1e6) = (u16)max((s16)M16(u + 0x1e6) * better(b, s) / max(was, 1), 1); }
    s = min(g, TOP); b = (s16)M16(T(u) + 0x1ea); if (s > step(u, 1)) M16(u + 0x1ea) = (u16)better(b, s);
}
static void improve(u32 u, int p) { rnd_raise(u, g_level[p][0] + rank_of(u), g_level[p][1] + rank_of(u)); }
static int cost(u32 u, int p, int part) { return missing(u, p) * (s16)M16(T(u) + 0x1dc) * part / 100 * (4 + rank_of(u)) / 4; }     /* a quarter more with each rank; part of the price of the vehicle, for each step */
int rnd_level(int p, int k) { return p >= 0 && p < 4 && large_on() ? g_level[p][k] : 0; }
int rnd_shine(u32 u) { int a, g; if (!vehicle(u)) return tower_shine(u); a = max(step(u, 0) - rank_of(u), 0); g = (s16)M16(T(u) + 0x1ea) > 0 ? max(step(u, 1) - rank_of(u), 0) : a; return (a + g + 1) / 2; }     /* 0 to 3: how much steel shows */
/* A single vehicle can get ahead of the research: at once and for a lot of money beside a vehicle factory or a repair centre, or for nothing when it was badly hit in battle, has
   destroyed something, and is repaired. UnitExtra +0x46 counts these upgrades, 0x5600 | 0 to 3, so that a loaded game does not take them for research */
#define FIELD 0x5600
static const u8 g_wins[STEPS] = {1, 3, 6};            /* units destroyed */
static int g_saved[4]; static u8 g_low[MAXU]; static u16 g_id[MAXU];
static int field(u32 u) { int k = M16(M32(u + 0x1c) + 0x46); return (k & 0xff00) == FIELD ? min(k & 3, STEPS) : 0; }
static int upgrade(u32 u) { int f = field(u); if (rnd_shine(u) >= STEPS || f >= STEPS) return 0; rnd_raise(u, min(step(u, 0) + 1, TOP), min(step(u, 1) + 1, TOP)); M16(M32(u + 0x1c) + 0x46) = (u16)(FIELD | (M16(M32(u + 0x1c) + 0x46) & 0xfc) | (f + 1)); return 1; }
static int at_once(u32 u) { return max((s16)M16(T(u) + 0x1dc) * (120 + 40 * rnd_shine(u)) / 100 * (4 + rank_of(u)) / 4, 400); }     /* more than a new one of the plain kind */
static int workshop(u32 b) { int t = (s16)M16(b + 0xde); return !(M8(b + 0xc8) & 2) && (s16)M16(b + 0xf8) < 1 && (t == 6 || t == 7 || t == 18); }
int rnd_shop(u32 b, int do_, int *led) {              /* the vehicles beside building b, the nearest first: how many can be upgraded and for how much; do_ 1: the nearest, 2: all that can be paid */
    int i, n = 0, p = (s16)M16(b + 0x92), sum = 0; static u8 done[MAXU]; if (led) *led = 0; if (!large_on() || !workshop(b)) return 0; memset(done, 0, sizeof done);
    for (;;) { int best = -1, d = 9, c; for (i = 0; i < units(); i++) { u32 u = U(i); int e; if (done[i] || own(u) != p || !vehicle(u) || M16(M32(u + 0x1c) + 0x10) || rnd_shine(u) >= STEPS || field(u) >= STEPS) continue; e = max(abs((s16)M16(u + 0x222) - (s16)M16(b + 0xc4)), abs((s16)M16(u + 0x224) - (s16)M16(b + 0xc6))) / 32; if (e < d) { d = e; best = i; } }
        if (best < 0) break; done[best] = 1; c = at_once(U(best)); if (do_) { if (!pact_pay(p, c)) { if (do_ == 1) break; continue; } upgrade(U(best)); LOG("rnd: army %d upgrades a vehicle at once, type %d, to %d for %d LED", p, (s16)M16(U(best) + 0x264), rnd_shine(U(best)), c); } n++; sum += c; if (led && n == 1) led[1] = c; if (do_ == 1) break; }
    if (led) led[0] = sum; return n;
}
static void mended(void) {                            /* who comes back from a battle and is repaired */
    int i; char b[120], n[17]; for (i = 0; i < units(); i++) { u32 u = U(i); int hp, top, r; u16 id; if (!vehicle(u)) { g_id[i] = 0; continue; } id = M16(M32(u + 0x1c) + 0x26); hp = (s16)M16(u + 0x1e6); top = max((s16)M16(u + 0x1e8), 1); if (g_id[i] != id) { g_id[i] = id; g_low[i] = 100; }
        if (hp < top) { g_low[i] = (u8)min(g_low[i], max(hp, 0) * 100 / top); continue; } r = g_low[i]; g_low[i] = 100; if (r > 60 || rnd_shine(u) >= STEPS || (s16)M16(M32(u + 0x1c) + 0x20) < g_wins[min(rnd_shine(u), STEPS - 1)] || !upgrade(u)) continue;
        memcpy(n, MEM(u), 16); n[16] = 0; LOG("rnd: %s of army %d survived, is repaired and upgraded to %d", n, own(u), rnd_shine(u)); if (own(u) == me()) { sprintf(b, "%s: repaired and upgraded after the battle", n); notice(b); } }
}
static u32 centre(int p) { int i; for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if (!(M8(b + 0xc8) & 2) && (s16)M16(b + 0x92) == p && M16(b + 0xde) == CENTRE && (s16)M16(b + 0xf8) < 1) return b; } return 0; }
void rnd_new_map(int saved) { g_fresh = 1;                         /* a saved game: the vehicles show what their army had developed, and the centre has it on file */
    int i, k; memset(g_level, 0, sizeof g_level); memset(g_work, 0, sizeof g_work); memset(g_done, 0, sizeof g_done); memset(g_known, 0, sizeof g_known); memset(g_id, 0, sizeof g_id); g_off = 0; g_tick = 0; if (!saved) return;
    for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; int p = (s16)M16(b + 0x92); if (p >= 0 && p < 4 && M16(b + 0xde) == CENTRE && M16(b + 0x4c) == 0x5244) for (k = 0; k < 2; k++) g_level[p][k] = max(g_level[p][k], min(M8(b + 0x4e + k), STEPS)); }
    for (i = 0; i < units(); i++) { u32 u = U(i); int p = own(u); g_known[i] = 1; g_seen[i] = M16(M32(u + 0x1c) + 0x26); if (p >= 0 && p < 4 && vehicle(u)) for (k = 0; k < 2; k++) if ((s16)M16(T(u) + (k ? 0x1ea : 0x1e8)) > 0) g_level[p][k] = max(g_level[p][k], min(step(u, k) - rank_of(u) - field(u), STEPS)); }
}
static void file_(int p) { int i; for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if (!(M8(b + 0xc8) & 2) && (s16)M16(b + 0x92) == p && M16(b + 0xde) == CENTRE) { M16(b + 0x4c) = 0x5244; M8(b + 0x4e) = (u8)g_level[p][0]; M8(b + 0x4f) = (u8)g_level[p][1]; } } }     /* bytes of the building that the game does not use */
static int start(int p, int k) {                      /* 0: they work on it */
    int s = g_level[p][k]; if (!centre(p)) return 2; if (g_work[p]) return 3; if (s >= STEPS) return 4; if (!pact_pay(p, g_price[s])) return 1; g_work[p] = k + 1; g_done[p] = M32(0x4585cc) + g_time[s]; LOG("rnd: army %d develops %s %d", p, g_what[k], s + 1); return 0;
}
static int all(int p, int pay, int *sum) {            /* those that are there: how many can be improved, and what it costs */
    int i, n = 0; *sum = 0; for (i = 0; i < units(); i++) { u32 u = U(i); int c; if (own(u) != p || !vehicle(u) || !missing(u, p)) continue; c = cost(u, p, 30); if (pay) { if (!pact_pay(p, c)) continue; improve(u, p); } n++; *sum += c; } if (pay && n) LOG("rnd: army %d improves %d vehicles for %d LED", p, n, *sum); return n;
}
void rnd_do(int what) {                               /* the buttons: 0 armour, 1 weapons, 2 new vehicles, 3 those that are there */
    int r, s; char b[120]; if (war_send(TO_RND, what, 0)) return; if (what < 2) { r = start(me(), what); notice(r == 0 ? "The engineers are at work" : r == 1 ? "Not enough LED" : r == 2 ? "You need a Research centre" : r == 3 ? "The engineers are busy" : "There is nothing better"); }
    else if (what == 2) g_off = !g_off; else if (what == 3) { r = all(me(), 1, &s); if (r) sprintf(b, "%d vehicles improved for %d LED", r, s); else strcpy(b, "Nothing to improve, or not enough LED"); notice(b); }
}
int rnd_wants(int p) { int s = min(g_level[p & 3][0], g_level[p & 3][1]); return !centre(p & 3) || g_work[p & 3] || s >= STEPS || army_rebel(p & 3) ? 0 : g_price[s] + 3000; }     /* LED to save for the next step of research */
int rnd_busy(int p) { return g_work[p & 3] || g_level[p & 3][0] || g_level[p & 3][1]; }
void rnd_free(void) { int i; for (i = 0; i < units(); i++) if (!g_known[i] || g_seen[i] != M16(M32(U(i) + 0x1c) + 0x26)) g_gift[i] = 1; }     /* those who came without being built: nothing to give back */
void rnd_mine(void) { g_off = 0; MINE(g_off); }
void rnd_frame(void) {                                /* once per tick */
    u32 tick = M32(0x4585cc); int i, p, s; char b[120]; if (tick == g_tick) return; g_tick = tick; if (g_fresh) { g_fresh = 0; memset(g_gift, 0, sizeof g_gift); for (i = 0; i < units(); i++) g_gift[i] = 1; } combat_frame(); claim_frame(); econ_frame(); field_frame();
    for (p = 0; p < 4; p++) if (g_work[p]) { int k = g_work[p] - 1; if (!centre(p)) { g_work[p] = 0; if (p == me()) notice("The Research centre is lost, and the work with it"); } else if (tick >= g_done[p]) { g_level[p][k]++; g_work[p] = 0; file_(p); LOG("rnd: army %d has %s %d", p, g_what[k], g_level[p][k]); if (p == me()) { sprintf(b, "Research: %s level %d is ready", g_what[k], g_level[p][k]); notice(b); } } }
    if (tick % 5 == 1) mended();
    if (tick % 300 == 120) { p = (int)(tick / 300 % 4); if ((war_cpu(p)) && pact_stock(p, 0) > 12000 && !army_rebel(p)) for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if ((s16)M16(b + 0x92) == p && workshop(b) && rnd_shop(b, 1, NULL)) break; } }     /* a rich computer army */
    if (tick % 10 == 3) for (i = 0; i < units(); i++) { u32 u = U(i); u16 id = M16(M32(u + 0x1c) + 0x26); if (g_known[i] && g_seen[i] == id) continue; g_known[i] = 1; g_seen[i] = id; p = own(u); s = g_gift[i]; g_gift[i] = 0; if (!s && !spy_is_hired(u) && !(M8(u + 0x21c) & 2)) claim_built(p, T(u)); if (!s && (army_country(p) || army_mix(p)) && !spy_is_hired(u) && !(M8(u + 0x21c) & 2)) { s = max((s16)M16(T(u) + 0x1dc), 0) * (100 - army_share(p)) / 500; if (s) { pact_pay(p, -s); if (!g_saved[p & 3]) LOG("rnd: army %d is a country and pays less for its units, %d LED on the first one", p, s); g_saved[p & 3] += s; } }     /* a new one leaves the factory */
        if (p < 0 || p > 3 || !vehicle(u) || (war_man(p) && OF(p, g_off)) || !missing(u, p)) continue; s = cost(u, p, 20); if (pact_pay(p, s)) { improve(u, p); LOG("rnd: army %d builds an improved vehicle, type %d, for %d LED more", p, (s16)M16(u + 0x264), s); } }
    if (tick > 900 && tick % 300 == 200) { p = (int)(tick / 300 % 4); if ((war_cpu(p)) && centre(p) && !army_rebel(p)) { int k = g_level[p][1] < g_level[p][0] || (g_level[p][0] == g_level[p][1] && war_any(2)); if (!g_work[p] && g_level[p][k] < STEPS && pact_stock(p, 0) > g_price[g_level[p][k]] + 3000) start(p, k); else if (pact_stock(p, 0) > 10000) all(p, 1, &s); } }     /* the computer's armies */
}
static int chosen(void) { int i = (int)M32(0x4586c4); u32 b; if (i < 0 || i >= (int)M32(0x4586bc) || (int)M32(0x458608) >= 0) return 0; b = M32(0x4586b8) + i * 0x114; return !(M8(b + 0xc8) & 2) && (s16)M16(b + 0x92) == me() && M16(b + 0xde) == CENTRE && (s16)M16(b + 0xf8) < 1; }
void rnd_panel(void) {                                /* while the Research centre is selected */
    static int was, began; int held = M32(0x48823c) & 1, w = 520, x = (g_w - w) / 2, y = 30, h = 138, k, over, hit = -1, n, sum, p = me(); char b[120]; if (!chosen()) { was = held; return; }
    y = ui_mid(142 + 92); over = ui_begin(x, y, w, h); if (!was) began = held ? over : 1; was = held; ui_text(x + 28, y + 12, 1, "Research and development"); if (g_work[p]) { sprintf(b, "%s: %d s", g_what[g_work[p] - 1], (int)(g_done[p] - M32(0x4585cc)) * 10 / 196); ui_text(x + w - 28 - ui_width(b), y + 12, 2, b); }
    for (k = 0; k < 2; k++) { int s = g_level[p][k], Y = y + 34 + 24 * k; sprintf(b, "%s: level %d of %d, %d%% more", g_what[k], s, STEPS, 25 * s); ui_text(x + 28, Y + 1, 3, b); if (g_work[p] == k + 1) strcpy(b, "In development"); else if (s >= STEPS) strcpy(b, "Complete"); else sprintf(b, "Develop: %d LED", g_price[s]); if (ui_button(x + w - 48 - ui_width(b), Y, ui_width(b) + 20, b)) hit = k; }
    n = all(p, 0, &sum); strcpy(b, g_off ? "New vehicles: Standard" : "New vehicles: Improved"); if (ui_button(x + 28, y + 86, ui_width(b) + 20, b)) hit = 2; if (n) { sprintf(b, "Improve all %d vehicles: %d LED", n, sum); if (ui_button(x + w - 48 - ui_width(b), y + 86, ui_width(b) + 20, b)) hit = 3; }
    ui_text(x + 28, y + 112, 4, "An improved vehicle costs a fifth more for each level."); ui_end(); if (M32(0x48822c) && over) { if (M32(0x48822c) == 1 && began && hit >= 0) rnd_do(hit); M32(0x48822c) = 0; }
}
