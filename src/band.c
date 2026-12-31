/* Mercenary bands in War of Attrition: a faction of its own without a base. It starts with a few soldiers, and the better they are the fewer: 1 veterans, 2 elite, 3 legends.
   A band has to take a base over: an agent who gets into a building opens the gates to those around it, and an army that surrenders to a band without a base hands over
   everything. "Band1" to "Band3" stands in the name of the player and the mark of the first soldiers in a free word of UnitExtra, so both are in saved games. */
#include "settings.h"
#include "tutorial.h"
#define R(p) (0x477288 + (p) * 0x8e)
#define NAME(p) (0x4772e0 + ((p) & 3) * 0x8e)
#define ELITE 0xe100
#define GATES 4                                       /* buildings an agent wins at once */
static int me(void) { return (int)M32(0x4585b4); } static int units(void) { return (int)M32(0x4585fc); } static u32 U(int i) { return M32(0x4585f8) + i * 0x266; } static int own(u32 u) { return (s16)M16(u + 0x212); }
static int lives(u32 u) { return !(M8(u + 0x21c) & 2) && !M16(M32(u + 0x1c) + 0x10); } static int houses(void) { return (int)M32(0x4586bc); } static u32 B(int i) { return M32(0x4586b8) + i * 0x114; } static int stands(u32 b) { return !(M8(b + 0xc8) & 2); } static int holds(u32 b) { return (s16)M16(b + 0x92); }
static int cell(u32 b) { return (s16)M16(b + 0xc6) / 32 * (int)M32(0x4585d4) + (s16)M16(b + 0xc4) / 32; }
int army_zealot(int p) { const char *s = (const char *)MEM(NAME(p)); return !strncmp(s, "Zeal", 4) && s[4] >= '/' && s[4] <= '9' ? max(s[4] - '0', 0) + 1 : 0; }     /* 1 + his faith: "Zeal0" to "Zeal9" */
int army_band(int p) { const char *s = (const char *)MEM(NAME(p)); if (army_zealot(p)) return 2; return !strncmp(s, "Band", 4) && s[4] > '0' && s[4] < '5' ? min(s[4] - '0', 3) : 0; } int army_guild(int p) { return p >= 0 && p < 4 && !strncmp((const char *)MEM(NAME(p)), "Band4", 5); }     /* the assassins */
int band_elite(u32 u) { int k = M16(M32(u + 0x1c) + 0x42); return (k & 0xff00) == ELITE ? k & 3 : 0; }
int band_damage(u32 u, int n) { static const int part[4] = {100, 160, 220, 300}; return n * part[band_elite(u)] / 100; }     /* on top of their rank */
int band_strength(int p) { int i, n = 0; for (i = 0; i < units(); i++) if (own(U(i)) == p && lives(U(i))) n += band_elite(U(i)); return n * 3; }     /* what they count for beyond their number, when armies compare themselves */
int band_homeless(int p) { int i; if (!army_band(p)) return 0; for (i = 0; i < houses(); i++) if (stands(B(i)) && holds(B(i)) == p) return 0; return 1; }
static u32 first(int p) { int i; for (i = 0; i < units(); i++) if (own(U(i)) == p && lives(U(i))) return U(i); return 0; }
int band_camp(int p, int *x, int *y) { u32 u = first(p); if (!band_homeless(p) || !u) return 0; *x = (s16)M16(u + 0x222) / 32; *y = (s16)M16(u + 0x224) / 32; return 1; }
/* ---- the faith of the zealots in their country ---- of every army, rebels too, from 0 to 9. In the mission of the zealots it stands in the name, otherwise in the buildings, +0x5a: 0x4600 | faith, for saved games. A battle won raises it, a battle lost lowers it: what the enemy loses and what they lose is weighed, and with a dozen on one side the battle is decided.
   Each step gives a zealot 5 per cent more damage and 3 less harm, and others are quicker to join them */
#define DOZEN 12
static int g_scale[8], g_faith[8], g_lose[8], g_alive = -1;     /* g_lose: battles lost in a row. Three, and the faith is gone, with everything that makes a zealot strong, until the next victory */
#define LOST 3
/* Countries: every battle won makes the whole army fight harder, up to five times, 4 per cent more damage and 2 less harm each; a lost one takes a step back. Their troops cost a fifth less (rnd.c).
   Companies and bands know no victories, but they can pay for one: combat pay, a minute of 20 per cent more damage and 10 less harm, and very expensive */
static int g_vict[4]; static u32 g_paid[4], g_fight[4];
int army_country(int p) { return p >= 0 && p < 4 && !army_company(p) && !army_rebel(p) && !army_zealot(p); }
static int glory(int p) { return army_country(p) || (p >= 0 && p < 4 && army_mix(p)); }     /* who has a flag to win for; the more of him is a company, the less it is worth */
int victory_force(int p) { return glory(p) ? 4 * g_vict[p] * (100 - army_share(p)) / 100 : 0; }
int victories(int p) { return glory(p) ? g_vict[p] : 0; } int combat_paid(int p) { return p >= 0 && p < 4 && M32(0x4585cc) < g_paid[p]; }
int combat_price(int p) { return max(pact_size(p) * 60, 3000) * (150 - army_share(p) / 2) / 10000 * 100; }
int combat_pay(int p) { int c = combat_price(p); if (!army_share(p) || combat_paid(p)) return 2; if (!pact_pay(p, c)) return 1; g_paid[p] = M32(0x4585cc) + 1200; LOG("war: army %d gives combat pay, %d LED", p, c); return 0; }
void combat_gift(int p, int n) { if (p >= 0 && p < 4) g_paid[p] = max(g_paid[p], M32(0x4585cc)) + n; }
void combat_frame(void) { int p; u32 t = M32(0x4585cc); if (t % 100 != 50) return; for (p = 0; p < 4; p++) if ((war_cpu(p)) && army_share(p) && g_fight[p] && t - g_fight[p] < 200 && t > g_paid[p] + 2400 && pact_stock(p, 0) > 3 * combat_price(p)) combat_pay(p); }     /* rich computer companies in the middle of a battle */
int zealot_hates(u32 z, u32 u) { return hire_zealot(z) && !faith_lost(own(z)) && hire_firm(u); }     /* nobody is worse than who fights for money */
int faith_lost(int p) { return p >= 0 && p < 8 && (g_lose[p] >= LOST || (p < 4 && army_zealot(p) && M8(NAME(p) + 4) == '/')); }
static FILE *creed(const char *how) { char p[MAX_PATH]; _snprintf(p, MAX_PATH - 1, "%s\\large\\FAITH.TXT", user_dir()); p[MAX_PATH - 1] = 0; return fopen(p, how); }     /* missions won: up to three steps of faith at the start of the next */
static int creed_read(void) { int n = 0; FILE *f = creed("r"); if (f) { if (fscanf(f, "%d", &n) != 1) n = 0; fclose(f); } return min(max(n, 0), 3); }
int faith(int p) { int z = p >= 0 && p < 4 ? army_zealot(p) : 0; return p < 0 || p > 7 ? 0 : z ? z - 1 : g_faith[p]; }
static void store(int p) { int i, f = g_lose[p] >= LOST ? 10 : g_faith[p]; if (p < 4) f += 16 * g_vict[p]; for (i = 0; i < houses(); i++) if (holds(B(i)) == p) M16(B(i) + 0x5a) = (u16)(0x4600 | f); }
static void creed_set(int p, int f) { if (p < 4 && army_zealot(p)) { M8(NAME(p) + 4) = (u8)(g_lose[p] >= LOST ? '/' : '0' + f); return; } g_faith[p] = f; store(p); }
void faith_new_map(void) { int i; memset(g_scale, 0, sizeof g_scale); memset(g_faith, 0, sizeof g_faith); memset(g_lose, 0, sizeof g_lose); memset(g_vict, 0, sizeof g_vict); memset(g_paid, 0, sizeof g_paid); memset(g_fight, 0, sizeof g_fight); g_alive = -1; for (i = 0; i < houses(); i++) { int p = holds(B(i)); if (p >= 0 && p < 4 && stands(B(i)) && (M16(B(i) + 0x5a) & 0xff00) == 0x4600) { int f = M8(B(i) + 0x5a); g_faith[p] = (f & 15) % 10; g_lose[p] = (f & 15) == 10 ? LOST : 0; g_vict[p] = min(f >> 4, 5); } } }
void faith_split(int from, int to) { g_faith[to & 7] = faith(from); g_lose[to & 7] = faith_lost(from) ? LOST : 0; g_scale[to & 7] = 0; }     /* zealots rebel: they take their faith along */
static void faith_begin(int p) { g_scale[p] = 0; g_alive = -1; M8(NAME(p) + 4) = (u8)('0' + (!g_netwar && p == me() ? creed_read() : 0)); LOG("faith: army %d starts with %d", p, faith(p)); }
static int g_ended;     /* one victory counts once, though the end screen comes again with every frame */
void faith_end(int won) { FILE *f; int n; if (g_netwar || g_ended || !army_zealot(me()) || !won) return; g_ended = 1; n = min(creed_read() + 1, 3); if ((f = creed("w")) != NULL) { fprintf(f, "%d\n", n); fclose(f); LOG("faith: the mission is won, the next one starts with %d", n); } }
static int converts(int p, int most) {                /* the nearest enemies who come over */
    static u8 no[4096]; int i, k, n = 0, all = p < 4 && army_zealot(p), far_ = (all ? 30 : 14) * 32; memset(no, 0, sizeof no); while (most-- > 0) { int best = -1, d = far_; for (i = 0; i < min(units(), 4096); i++) { u32 u = U(i); int q = own(u); if (no[i] || !lives(u) || q == p || q < 0 || q > 3 || (p < 4 && !spy_enemy(p, q)) || (s16)M16(u + 0x264) == 12 || (s16)M16(u + 0x1ea) <= 0 || M8(u + 0x210) & 0x13 || lead_kind(u) || hire_devoted(u) || (all && hire_firm(u))) continue;     /* they do not want mercenaries */
            for (k = 0; k < units(); k++) if (own(U(k)) == p && lives(U(k)) && (all || hire_zealot(U(k)))) { int e = max(abs((s16)M16(u + 0x222) - (s16)M16(U(k) + 0x222)), abs((s16)M16(u + 0x224) - (s16)M16(U(k) + 0x224))); if (e < d) { d = e; best = i; } } }
        if (best < 0) break; no[best] = 1; if (war_any(100) < min((all ? 55 : 40) + 6 * faith(p), 95) && (p > 3 ? spy_join(U(best), p) : spy_over(U(best), p))) n++; } return n;
}
static void verdict(int p, int won) {                 /* a battle is decided */
    int f, was = faith_lost(p), n = 0, z = p < 4 && army_zealot(p); char b[160]; const char *w = z ? "Your faith" : "The faith of your zealots"; g_scale[p] = 0;
    if (glory(p)) { int v = g_vict[p]; g_vict[p] = min(max(v + (won ? 1 : -1), 0), 5); if (v != g_vict[p]) { store(p); LOG("war: army %d has %s a battle, victories %d", p, won ? "won" : "lost", g_vict[p]); if (p == me() && !hire_zealots(p)) { if (won) sprintf(b, "A battle won. Your whole army hits %d per cent harder", victory_force(p)); else strcpy(b, "A battle lost. Your army loses a part of its confidence"); pact_news(b); } } if (!hire_zealots(p)) return; }
    if (!won && was) return; g_lose[p] = won ? 0 : g_lose[p] + 1; f = won ? min(faith(p) + 1, 9) : g_lose[p] >= LOST ? 0 : max(faith(p) - g_lose[p], 0); creed_set(p, f);     /* one step up; one down, then two, then all */ if (won) n = converts(p, z ? 3 + f : 2 + f / 2); LOG("faith: army %d has %s a battle, faith %d, %d join it", p, won ? "won" : "lost", f, n); if (p != me()) return;
    if (!won && g_lose[p] >= LOST) sprintf(b, "Three battles lost in a row. %s is gone. Only a victory brings it back", w); else if (won && was) sprintf(b, "Victory at last. %s is back", w); else if (!won) sprintf(b, "A battle lost. %s falls to %d, and fewer will join you", w, f); else if (n) sprintf(b, "A battle won. %s rises to %d, and %d of the enemy join you", w, f, n); else sprintf(b, "A battle won. %s rises to %d", w, f); pact_news(b);
}
void faith_test(int p, int won) { verdict(p, won); }     /* for test scripts */
static void weigh(int p, int n) { int need; if (p >= 0 && p < 4) g_fight[p] = M32(0x4585cc); if (p < 0 || p > 7 || !(p < 4 && army_zealot(p)) && !glory(p) && !hire_zealots(p)) return; if (n < 0 && !(p < 4 && army_zealot(p))) n = (n - 1) / 2; need = max(DOZEN, p < 4 ? min(pact_size(p) / 8, 24) : 0); g_scale[p] += n; if (g_scale[p] >= need) verdict(p, 1); else if (g_scale[p] <= -need) verdict(p, 0); }     /* a large army needs a larger battle */
void faith_house(int p, int q) { if (p != q) { weigh(p, 5); weigh(q, -5); } }     /* army p has destroyed a building of army q */
void band_place(int p, int tier, int n, int (*spot)(int i, int *x, int *y)) {
    static const u8 troops[3][10] = {{1, 0, 24, 19, 3, 6, 0, 1, 24, 19}, {16, 16, 19, 16, 0, 16, 19, 16, 16, 6}, {16, 19, 1, 16, 24, 19, 16, 0, 19, 3}}; const u8 *troop = troops[army_guild(p) ? 2 : army_zealot(p) != 0];     /* mercenaries come in vehicles, zealots on foot and in numbers */ int i, x, y, had = units(); for (i = 0; i < n; i++) { spot(i, &x, &y); place_unit(troop[i % 10], p, x, y); }
    for (i = 0; i < units(); i++) if (own(U(i)) == p && lives(U(i)) && !band_elite(U(i))) { M16(M32(U(i) + 0x1c) + 0x42) = (u16)(ELITE | (M16(M32(U(i) + 0x1c) + 0x42) & 0xfc) | tier); rank_set(U(i), tier); }
    if (army_guild(p)) { int k = 0; for (i = 0; i < units(); i++) if (own(U(i)) == p && lives(U(i)) && ((s16)M16(U(i) + 0x264) == 16 || (s16)M16(U(i) + 0x264) == 19) && k++ % 2 == 0) assassin_make(U(i), 0); } if (army_zealot(p)) faith_begin(p); spot(n + 2, &x, &y); for (i = 0; i < 3; i++) spy_place(12, p, x, y); { u32 u = first(p); { int k, foot = 0; for (k = 0; k < units(); k++) foot += own(U(k)) == p && ((s16)M16(U(k) + 0x264) == 16 || (s16)M16(U(k) + 0x264) == 19); LOG("band: army %d has %d on foot", p, foot); } LOG("band: army %d has %d soldiers of class %d and no base, at %d,%d", p, units() - had, tier, u ? (s16)M16(u + 0x222) / 32 : 0, u ? (s16)M16(u + 0x224) / 32 : 0); }
}
static void take(u32 b, int p) {                      /* as the original does it for a saboteur */
    int q = holds(b), i, k = (s16)M16(b + 0x68), a = M16(b + 0xfa) != 0; if (q == p || !stands(b)) return; if (a) game(0x4069c0, b, 0, 0, 0); game(0x40827c, b, 0, 0, 0); if (k != -1) game(0x4082cc, q, (u32)(s32)(s16)M16(M32(b + 0x76) + k * 2), 0, 0);
    for (i = 0; i < 5; i++) if ((s16)M16(b + 0xec + 2 * i) > 0) M32(R(q) + 4 + 4 * i) -= (s16)M16(b + 0xec + 2 * i); M16(b + 0x92) = (u16)p; if (a) game(0x4069c0, b, 1, 0, 0); game(0x408248, b, 0, 0, 0);
    for (i = 0; i < 5; i++) if ((s16)M16(b + 0xec + 2 * i) > 0) M32(R(p) + 4 + 4 * i) += (s16)M16(b + 0xec + 2 * i); game(0x42cb40, p, b, 0, 0); game(0x42d4cc, b, 0, 0, 0);
}
void band_take(u32 b, int p) { take(b, p); }          /* a company buys it, lead.c */
static void home(int p) {                             /* the computer plans from here */
    int i, x, y; u32 h = 0x45a150 + p * 0x308; if (!army_band(p)) return; for (i = 0; i < houses(); i++) if (stands(B(i)) && holds(B(i)) == p) { M32(h) = cell(B(i)); return; } if (!M32(h) && band_camp(p, &x, &y)) M32(h) = y * M32(0x4585d4) + x;
}
int band_gates(int p, u32 b) {                        /* an agent of a band without a base is inside; how many buildings change hands */
    int q = holds(b), n = 0, i, k, d, best, x = (s16)M16(b + 0xc4), y = (s16)M16(b + 0xc6); char t[140]; while (n < GATES) { for (best = -1, d = 12 * 32, i = 0; i < houses(); i++) if (stands(B(i)) && holds(B(i)) == q && (k = max(abs((s16)M16(B(i) + 0xc4) - x), abs((s16)M16(B(i) + 0xc6) - y))) < d) { d = k; best = i; } if (best < 0) break; take(B(best), p); n++; }
    home(p); LOG("band: an agent of army %d opens %d buildings of army %d", p, n, q); weigh(p, DOZEN); if (p == me()) story_deed("Your band came without a home and took one."); if (p == me()) { sprintf(t, "Your agent opens the gates: %d buildings of %s are your base now", n, army_name(q)); pact_news(t); } else { sprintf(t, "%s has taken over a base of %s", army_name(p), army_name(q)); pact_news(t); } war_hurt(q, p, 200); return n;
}
int band_wins(int q, int p) {                         /* army q surrenders to a band without a base */
    int i, n = 0, m; for (i = 0; i < houses(); i++) if (stands(B(i)) && holds(B(i)) == q) { take(B(i), p); n++; } m = spy_turn(q, p, -1); home(p); LOG("band: army %d hands over %d buildings and %d units to army %d", q, n, m, p); weigh(p, DOZEN); return n;
}
void band_loot(int p, u32 victim) { weigh(p, 1); weigh(own(victim), -2); int n = max(assassin(victim) ? 3 * (s16)M16(M32(0x4585f0) + (s16)M16(victim + 0x264) * 0x266 + 0x1dc) : (s16)M16(victim + 0x1dc), 0) / 4;     /* the price of an assassin is that of his contract, not of what he carries */ if (band_homeless(p)) M32(R(p) + 0x40) += n; }     /* without a base they live on what they find */
void band_frame(void) {
    static u32 was; u32 tick = M32(0x4585cc); int p; g_ended = 0; if (tick == was) return; if (tick < was || tick > was + 1000) g_alive = -1; was = tick;
    if (tick % 100 == 70) { int i, q, on = 0; for (p = 0; p < 4; p++) if (army_zealot(p)) for (i = 0; i < units(); i++) if (own(U(i)) == p && lives(U(i)) && !spy_is_hired(U(i))) hire_ordain(U(i)); for (q = 0; q < 4; q++) if (M16(R(q) + 0x8c) && pact_size(q) > 0) on |= 1 << q; for (p = 0; p < 4; p++) if (g_alive >= 0 && g_alive & ~on & ~(1 << p) && on >> p & 1 && (army_zealot(p) || hire_zealots(p))) verdict(p, 1); g_alive = on; }     /* who joins them believes; an enemy army is gone */
    if (tick % 50 == 20) for (p = 0; p < 4; p++) if (M16(R(p) + 0x8c)) home(p);
}
