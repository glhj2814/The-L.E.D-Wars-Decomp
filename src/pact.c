/* Alliances in War of Attrition. They come about as between countries: weaker powers join against the strongest one, gifts and kept treaties earn trust, broken ones
   cost it, and an army that is beaten may lay down its arms on terms: it joins the victor's alliance and pays half of its stocks. Members see what the others see,
   help out with LED and oil, defend each other's bases and wear the uniform of the alliance: two tones for the player's, gold for another. An alliance that is left
   alone has won. The game's own bits for allies (0x8a in Player, 0x24 in UnitExtra) say who is with whom; the units keep them in saved games. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#include "warsound.h"
#define MAXP 4
#define R(p) (0x477288 + (p) * 0x8e)
#define MASK(p) M16(R(p) + 0x8a)
#define COL(p) (0x49303c + 16 * (p))                  /* the uniform, uniform.c */
enum { PEACE, PACT, SALE, TRUCE };                                 /* what an offer to the player is about: surrender, alliance */
static int g_units[MAXP], g_houses[MAXP], g_topu[MAXP], g_toph[MAXP], g_gift[MAXP], g_press_[MAXP][MAXP], g_broken, g_share = 1, g_open, g_offer, g_from, g_sure, g_told;
static u32 g_deaf[MAXP]; static int g_noes[MAXP]; static u32 g_when, g_ask[MAXP], g_said; static char g_word[160];
static const char *g_name(int p) { return army_name(p); }
static const char *g_why(int p); static u32 g_quit[MAXP], g_came; static int g_doubt[MAXP], g_mood[MAXP]; static u32 g_since[MAXP];   /* how far an army distrusts its allies, and since when it has them */
static int me(void) { return (int)M32(0x4585b4); }
/* What companies and countries did to each other in earlier wars: a line "who|whom|how often" for each betrayal, in the user folder */
static void hist_path(char *p) { _snprintf(p, MAX_PATH - 1, "%s\\large\\HISTORY.TXT", user_dir()); p[MAX_PATH - 1] = 0; }
static struct { char a[32], b[32]; int n; } g_hist[64]; static int g_nhist; static const char *hist_name(int p) { return p == (int)M32(0x4585b4) ? "You" : g_name(p); }
static void hist_load(void) { char p[MAX_PATH]; FILE *f; g_nhist = 0; hist_path(p); if (!(f = fopen(p, "r"))) return; while (g_nhist < 64 && fscanf(f, " %31[^|]|%31[^|]|%d", g_hist[g_nhist].a, g_hist[g_nhist].b, &g_hist[g_nhist].n) == 3) g_nhist++; fclose(f); }
static int hist(int p, int q) { int i; if (g_netwar) return 0; for (i = 0; i < g_nhist; i++) if (!strcmp(g_hist[i].a, hist_name(p)) && !strcmp(g_hist[i].b, hist_name(q))) return max(g_hist[i].n, 0); return 0; }     /* how often p betrayed q */
static void hist_add(int p, int q, int n) {
    if (g_netwar) return;     /* every PC remembers other wars */
    char t[MAX_PATH]; FILE *f; int i; if (war_even()) return; for (i = 0; i < g_nhist && (strcmp(g_hist[i].a, hist_name(p)) || strcmp(g_hist[i].b, hist_name(q))); i++); if (i == 64) { memmove(g_hist, g_hist + 1, sizeof g_hist - sizeof *g_hist); i = --g_nhist; }
    if (i == g_nhist) { if (n < 0) return; g_nhist++; strcpy(g_hist[i].a, hist_name(p)); strcpy(g_hist[i].b, hist_name(q)); g_hist[i].n = 0; } g_hist[i].n = min(max(g_hist[i].n + n, 0), 5); hist_path(t); if ((f = fopen(t, "w")) != NULL) { for (i = 0; i < g_nhist; i++) if (g_hist[i].n > 0) fprintf(f, "%s|%s|%d\n", g_hist[i].a, g_hist[i].b, g_hist[i].n); fclose(f); }
}
static int g_given[MAXP][MAXP];                       /* LED and oil that p gave q in this war */
static int plays(int p) { return p >= 0 && p < MAXP && M16(R(p) + 0x8c) && g_units[p] + g_houses[p] > 0; }
static int allied(int p, int q) { return p == q || (MASK(p) >> q & 1); }
static int size(int p) { return g_units[p] + 4 * g_houses[p] + (army_band(p) ? band_strength(p) : 0); }
static int bloc(int p) { int q, n = 0; for (q = 0; q < MAXP; q++) if (plays(q) && allied(p, q)) n += size(q); return n; }
static int alone(int p) { int q; for (q = 0; q < MAXP; q++) if (q != p && plays(q) && allied(p, q)) return 0; return 1; }
static int foes_left(int p, int without) { int q, n = 0; for (q = 0; q < MAXP; q++) if (q != without && plays(q) && !allied(p, q)) n++; return n; }
static int stock(int p, int r) { return max((int)M32(R(p) + 4 + 4 * r), 0) + max((int)M32(R(p) + 0x40 + 4 * r), 0); }
static int hand_over(int p, int q, int r, int n) { u32 a = R(p) + 0x40 + 4 * r, b = R(p) + 4 + 4 * r; int k; n = min(n, stock(p, r)); if (n <= 0) return 0; k = min(n, max((int)M32(a), 0)); M32(a) -= k; M32(b) -= n - k; M32(R(q) + 0x40 + 4 * r) += n; return n; }
int pact_units(int p) { return g_units[p & 3]; } int pact_houses(int p) { return g_houses[p & 3]; } int pact_size(int p) { return size(p & 3); } int pact_stock(int p, int r) { return stock(p & 3, r); } int pact_pressure(int p, int q) { return g_press_[p & 3][q & 3]; } int pact_worn(int p) { return g_topu[p & 3] ? g_units[p & 3] * 100 / g_topu[p & 3] : 100; } const char *pact_name(int p) { return g_name(p); }
static void say(const char *f, ...) { va_list v; char *p = g_word; va_start(v, f); _vsnprintf(g_word, sizeof g_word - 1, f, v); va_end(v); while ((p = strstr(p + 1, "Your ")) != NULL) if (p > g_word + 1 && p[-2] != '.') *p = 'y'; g_said = M32(0x4585cc); LOG("pact: %s", g_word); notice(g_word); }

static void halt(int p) {                             /* its attackers look for a new target, and nobody goes on shooting at a friend */
    int i; for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; int o = (s16)M16(u + 0x212), t = (s16)M16(u + 0x248), b = (s16)M16(u + 0x12), q = -1; if (M8(u + 0x21c) & 2) continue;
        if (t >= 0 && t < (int)M32(0x4585fc)) q = (s16)M16(M32(0x4585f8) + t * 0x266 + 0x212); else if (b >= 0 && b < (int)M32(0x4586bc)) q = (s16)M16(M32(0x4586b8) + b * 0x114 + 0x92);
        if (o >= 0 && o < MAXP && ((q >= 0 && q != o && q < MAXP && allied(o, q)) || (o == p && !war_man(o) && M8(u + 0x210) & 0x40))) game(0x437e14, u, 0, 0, 0); }
}
static void join(int p, int with) {                   /* p leaves its old friends and becomes the friend of all friends of the other */
    int q, m = 1 << with; for (q = 0; q < MAXP; q++) if (q != p && allied(with, q)) m |= 1 << q; war_hurt(p, with, -300); war_hurt(with, p, -300); g_doubt[p] = 0; g_since[p] = M32(0x4585cc); if (alone(with)) { g_since[with] = g_since[p]; g_doubt[with] = 0; }
    for (q = 0; q < MAXP; q++) if (q != p) { game(m >> q & 1 ? 0x42d5fc : 0x42d588, p, q, 0, 0); game(m >> q & 1 ? 0x42d5fc : 0x42d588, q, p, 0, 0); }
    for (q = 0; q < MAXP; q++) if (m >> q & 1 || q == p) { halt(q); ai_new_plan(q); }
}
static void leave(int p) { int q; for (q = 0; q < MAXP; q++) if (q != p) { game(0x42d588, p, q, 0, 0); game(0x42d588, q, p, 0, 0); } ai_new_plan(p); }
static int g_alive;     /* the armies that still had something at the last count */
static int boss(int h) { int p; if (h >= 0 && h < MAXP && war_man(h)) return h; for (p = 0; p < MAXP; p++) if (war_man(p) && allied(h, p)) return p; return -1; }     /* the person whom it concerns */
static int gifts(int p) { int q, n = 0; if (!g_netwar) return g_gift[p]; for (q = 0; q < MAXP; q++) n += OF(q, g_gift[p]); return n; }
static int friend_(int h) { int p; for (p = 0; p < MAXP; p++) if (war_man(p) && (p == h || allied(h, p))) return 1; return 0; }     /* a person leads that army, or one of its allies */
static void surrender(int p, int to) { int a, b; LOG("pact: army %d surrenders to army %d", p, to); if (p != me() && !allied(p, me())) warsound_defeat(); if (!war_man(p) && band_homeless(to)) { hand_over(p, to, 0, stock(p, 0)); hand_over(p, to, 3, stock(p, 3)); g_alive &= ~(1 << p); leave(p); band_wins(p, to); halt(to); say("%s gives up. Its base and its army belong to %s now", g_name(p), g_name(to)); return; } join(p, to); a = hand_over(p, to, 0, stock(p, 0) / 2); b = hand_over(p, to, 3, stock(p, 3) / 2); g_topu[p] = g_units[p]; g_toph[p] = g_houses[p]; say("%s surrenders to %s, joins its alliance and pays %d LED and %d oil", g_name(p), g_name(to), a, b); }

static int strongest(int not_) { int q, b = -1; for (q = 0; q < MAXP; q++) if (plays(q) && !allied(not_, q) && (b < 0 || bloc(q) > bloc(b) || (bloc(q) == bloc(b) && size(q) > size(b)))) b = q; return b; }
static int beaten(int p, int by, int hard) { int k = war_kind(p); return (g_units[p] * 100 < g_topu[p] * (army_band(p) ? (hard ? 15 : 25) : army_company(p) ? (hard ? 20 : 34) : hard ? (k < 2 ? 22 : k == 2 || k == 4 ? 38 : 30) : 45) || g_houses[p] * 100 < g_toph[p] * (hard ? 40 : 60)) && size(p) * 2 < bloc(by); }
int pact_failing(int p) { p &= 3; return pact_worn(p) < 45 || g_houses[p] * 2 < g_toph[p]; }     /* the leader fails, or the country is close to its end */
static int rebels(int p, int by) {                    /* a beaten army that would rather go on in the hills than give up: decided once */
    int q, i; if (army_rebel(p)) return 1; if (war_even() || war_man(p)) return 0; if (!g_mood[p]) g_mood[p] = war_any(100) < (war_kind(p) == 1 ? 50 : army_company(p) ? 12 : 30) + min(hire_count(p) * 200 / max(g_units[p], 1), 40) ? 1 : -1;     /* the more devoted soldiers, the likelier */ if (g_mood[p] < 0) return 0;
    leave(p); army_type(p, 2); lead_cause(p); for (q = 0; q < MAXP; q++) if (q != p) war_hurt(q, p, 60); war_hurt(p, by, 300); say("%s: we will never surrender to %s. The war goes on from the hills", g_name(p), g_name(by));
    for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if (M8(b + 0xc8) & 2 || (s16)M16(b + 0x92) != p) continue; for (q = 0; q < 8; q++) spy_place(q & 1 ? 19 : 16, p, (s16)M16(b + 0xc4) / 32 + 2, (s16)M16(b + 0xc6) / 32 + 4); break; }     /* the first volunteers */
    ai_turn_on(p, by); return 1;
}
static const char *refuses(int p, int from) {        /* why army p does not want this alliance, or NULL */
    int q, all = 0, s = 0, h = strongest(p); for (q = 0; q < MAXP; q++) if (plays(q)) all += size(q);
    if (war_lesson() && from == me() && g_gift[p] > 0) return NULL; if (army_rebel(p)) return "will fight until the end. Rebels talk to nobody"; if (army_zealot(p) && army_company(from)) return "will never stand beside soldiers of fortune"; if (army_zealot(from) && army_company(p)) return "takes no part in the wars of zealots"; if (!alone(p)) return "is loyal to its allies"; if (!foes_left(from, p)) return "is the last enemy. It can only surrender"; if ((bloc(from) + size(p)) * 100 > all * 78) return "fears that you would rule everything";
    if (h >= 0 && !allied(h, from) && bloc(h) * 10 > size(p) * 11) s += 45;     /* a common, stronger enemy */
    if (size(p) * 10 < bloc(from) * 8) s += 20; s += min(OF(from, g_gift[p]) / 50, 60); if (war_man(from)) s -= 40 * OF(from, g_broken); s -= min(g_press_[p][from] / 40, 40) + war_grudge(p, from) / 5; if (war_kind(p) == 0) s -= 20; if (war_kind(p) == 2 || war_kind(p) == 4) s += 15;
    if (s >= 40) return NULL; return war_grudge(p, from) > 100 ? "has not forgiven what was done to it. Gifts would help" : war_man(from) && OF(from, g_broken) ? "does not trust you after the broken treaty" : g_press_[p][from] > 800 ? "will not talk while your army stands at its base" : "sees no reason yet. Gifts would help";
}
static void count(void) {
    int i, p, q; memset(g_units, 0, sizeof g_units); memset(g_houses, 0, sizeof g_houses); for (p = 0; p < MAXP; p++) for (q = 0; q < MAXP; q++) g_press_[p][q] -= g_press_[p][q] / 16;
    for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if (!(M8(b + 0xc8) & 2) && (p = (s16)M16(b + 0x92)) >= 0 && p < MAXP) if (M16(b + 0xde) != 23) g_houses[p]++; }
    for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; int k, near_ = 0; if (M8(u + 0x21c) & 2 || (q = (s16)M16(u + 0x212)) < 0 || q >= MAXP) continue; g_units[q]++; M16(M32(u + 0x1c) + 0x24) = MASK(q);
        if ((s16)M16(u + 0x1ea) > 0) for (k = 0; k < (int)M32(0x4586bc); k++) { u32 b = M32(0x4586b8) + k * 0x114; p = (s16)M16(b + 0x92); if (p < 0 || p >= MAXP || p == q || near_ >> p & 1 || M8(b + 0xc8) & 2 || allied(p, q)) continue;
            if (abs((s16)M16(b + 0xc4) - (s16)M16(u + 0x222)) < 400 && abs((s16)M16(b + 0xc6) - (s16)M16(u + 0x224)) < 400) { near_ |= 1 << p; g_press_[p][q] += 4; if (M32(0x4585cc) % 100 == 0) war_hurt(p, q, 1); } } }
    for (p = 0; p < MAXP; p++) { g_topu[p] = max(g_topu[p], g_units[p]); g_toph[p] = max(g_toph[p], g_houses[p]); }
    for (p = 0; p < MAXP; p++) if (plays(p)) g_alive |= 1 << p; else if (g_alive >> p & 1) { g_alive &= ~(1 << p); if (p != me() && !allied(p, me())) warsound_defeat(); }
}
int pact_side(int p) { return p >= MAXP || !g_when || alone(p) ? 0 : allied(me(), p) ? 1 : 2; }     /* 0 no alliance, 1 the player's, 2 another */
void pact_new_map(int saved) {                        /* a saved game: the units know their friends */
    int i, p, q; g_alive = 0; memset(g_units, 0, sizeof g_units); memset(g_houses, 0, sizeof g_houses); memset(g_topu, 0, sizeof g_topu); memset(g_toph, 0, sizeof g_toph); memset(g_gift, 0, sizeof g_gift); memset(g_press_, 0, sizeof g_press_); memset(g_ask, 0, sizeof g_ask); memset(g_doubt, 0, sizeof g_doubt); memset(g_mood, 0, sizeof g_mood); memset(g_given, 0, sizeof g_given); hist_load(); memset(g_quit, 0, sizeof g_quit); memset(g_since, 0, sizeof g_since); memset(g_deaf, 0, sizeof g_deaf); memset(g_noes, 0, sizeof g_noes);
    g_broken = g_open = g_offer = g_sure = g_told = 0; g_share = 1; g_when = g_said = 0; g_word[0] = 0; if (!saved) return;
    for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; if (!(M8(u + 0x21c) & 2) && (p = (s16)M16(u + 0x212)) >= 0 && p < MAXP) MASK(p) |= M16(M32(u + 0x1c) + 0x24) & ~(1 << p) & 15; }
    for (p = 0; p < MAXP; p++) for (q = 0; q < MAXP; q++) if (MASK(p) >> q & 1) MASK(q) |= 1 << p;
}

static void offer(int kind, int p, int to) {
    int k; if (to < 0 || to >= MAXP || OF(to, g_offer) || war_cpu(to)) return;     /* the computer plays for him: nobody could answer */ k = war_as(to); g_offer = kind + 1; g_from = p; g_came = M32(0x4585cc); if (kind == PEACE) g_quit[p] = g_came + 2400; else g_ask[p] = g_came + 2400; LOG("pact: %s offers %s", g_name(p), kind == PEACE ? "its surrender" : kind == TRUCE ? "a cease-fire" : kind == SALE ? "LED for a claim" : "an alliance"); war_as(k); }
int pact_paused(void) { return ui_reading() || (large_on() && !M32(0x4587d4) && !M32(0x45847c) && M32(R(me())) != 1 && (g_open || g_offer || war_reading())); }     /* nobody is attacked while he reads and decides */
void pact_truce(int p, int q) { offer(TRUCE, p, q); }     /* a diplomat proposes a cease-fire */
static const char *talker(int p) { return army_rebel(p) || army_band(p) ? "negotiator" : army_company(p) && !army_mix(p) ? "lawyer" : "diplomat"; }
void pact_deal(int p) { if (g_offer) { claim_answer(0); return; } offer(SALE, p, me()); }     /* a counteroffer for land that the player claims */
void pact_calm(int p, int by) { g_doubt[p & 3] = 0; war_hurt(p & 3, g_netwar ? by : me(), -40); }
/* Friends of today: an alliance holds as long as it pays. A losing side, a weak friend with full stores, old wounds and the whispers of an agent loosen it; gifts hold it together */
static int temptation(int p, int *victim) {           /* 0 loyal ... 30 */
    int q, s = 0, h = strongest(p), f = -1; for (q = 0; q < MAXP; q++) if (q != p && plays(q) && allied(p, q) && (f < 0 || size(q) < size(f))) f = q; *victim = f; if (f < 0 || h < 0) return 0;
    if (bloc(h) * 10 > bloc(p) * 13) s += war_kind(p) == 3 || war_kind(p) == 4 ? 10 : 6; if (size(f) * 10 < size(p) * 6) s += war_kind(p) == 0 || war_kind(p) == 3 || war_kind(p) == 5 ? 8 : 3; if (pact_worn(f) < 50 && pact_worn(p) > 75) s += 3;
    if (stock(p, 0) < 1500 && stock(f, 0) > 8000) s += 4; s += war_grudge(p, f) / 25 + g_doubt[p] / 5; if (war_kind(p) == 1) s -= 3; if (army_company(p)) s += 2 + (int)econ_drive(p) / 4; s += 2 * hist(f, p); if (g_given[p][f] - g_given[f][p] > 3000) s += 3; if (friend_(p)) s -= min(gifts(p) / 1000, 5); s -= claim_trust(p); return min(max(s, 1), 30);
}
static void betray(int p, int f) {
    hist_add(p, f, 1); econ_ruthless(p, 4);
    int q, all = 0, h = strongest(p), lost; for (q = 0; q < MAXP; q++) if (plays(q)) all += size(q); if (h < 0) return; lost = bloc(h) * 10 > bloc(p) * 13; for (q = 0; q < MAXP; q++) if (q != p && allied(p, q)) war_hurt(q, p, 200); g_doubt[p] = 0; g_ask[p] = M32(0x4585cc) + 3600;
    if (lost && !friend_(h) && (bloc(h) + size(p)) * 100 <= all * 85) { join(p, h); say("%s betrays %s and changes sides to %s", g_name(p), g_name(f), g_name(h)); }
    else { leave(p); say("%s betrays %s and turns its guns on its ally", g_name(p), g_name(f)); if (lost && friend_(h) && (bloc(h) + size(p)) * 100 <= all * 85) offer(PACT, p, boss(h)); }
    for (q = 0; q < MAXP; q++) halt(q); ai_turn_on(p, f);
}
/* Backstab: the player sells an ally out. Who did not keep the bargain, or has a record of treason, gets no pity from the others */
static const char *g_why(int p) {
    static char b[120]; int v, owes = g_given[me()][p] - g_given[p][me()]; if (hist(p, me())) { sprintf(b, "%s has betrayed you before", g_name(p)); return b; } if (owes > 2000) { sprintf(b, "%s owes you %d in LED and oil", g_name(p), owes); return b; }
    if (temptation(p, &v) >= 11) { sprintf(b, "%s is about to change sides", g_name(p)); return b; } if (pact_worn(p) > 80 && pact_worn(me()) < 45) { sprintf(b, "%s lets you bleed alone", g_name(p)); return b; } return NULL;
}
static void backstab(int p) {
    int q, m = me(), a, b, h, n = 0, i, just = g_why(p) != NULL; u32 u = 0; char t[160]; pact_rob(p, m, &a, &b); h = strongest(m); for (q = 0; q < MAXP; q++) if (q != m && allied(m, q)) war_hurt(q, m, just ? 60 : 200); leave(m); war_hurt(p, m, 300); g_ask[p] = M32(0x4585cc) + 6000; hist_add(m, p, 1); econ_ruthless(m, 4); if (!just) g_broken++;
    if (h >= 0) { war_hurt(h, m, -150); g_gift[h] += just ? 2000 : 1000; }     /* the enemies of a sold ally are pleased */
    for (i = 0; i < (int)M32(0x4585fc) && !u; i++) { u32 v = M32(0x4585f8) + i * 0x266; if (!(M8(v + 0x21c) & 2) && (s16)M16(v + 0x212) == m) u = v; } n = spy_turn(p, m, just ? 8 : 4);
    for (q = 0; q < MAXP; q++) halt(q); ai_turn_on(p, m); sprintf(t, "You backstab %s: %d LED, %d oil and %d of its units are yours. ", g_name(p), a, b, n); strcat(t, just ? "Few will blame you" : "Nobody will trust you now"); if (!g_netwar) story_sold(), story_deed(just ? "You sold out an ally who had not kept the bargain. The others understood." : "You sold out a loyal ally. The valley has not forgotten it."); LOG("pact: backstab of army %d, %s", p, just ? "with a reason" : "without a reason"); say("%s", t); (void)u;
}
static int loyalty(u32 tick) { int p, f, s; for (p = 0; p < MAXP; p++) { if (g_doubt[p]) g_doubt[p]--; if (war_man(p) || !plays(p) || alone(p) || tick - g_since[p] < (M32(0x4585d4) > 400 ? 14400u : 8400u)) continue; s = temptation(p, &f);     /* twelve minutes on the great maps, else seven; then only with a real reason */ if (f >= 0 && s > 5 && war_any(900) < s) { LOG("pact: army %d is tempted by %d", p, s); betray(p, f); return 1; } } return 0; }
void pact_rob(int from, int to, int *led, int *oil) { *led = hand_over(from, to, 0, min(stock(from, 0) / 3, 6000)) / 2; *oil = hand_over(from, to, 3, min(stock(from, 3) / 3, 2000)) / 2; pact_pay(to, *led); M32(R(to) + 0x40 + 12) -= *oil; war_hurt(from, to, 40); }     /* half gets lost on the way */
int pact_pay(int p, int led) { u32 a = R(p) + 0x40, b = R(p) + 4; int k; if (stock(p, 0) < led) return 0; k = min(led, max((int)M32(a), 0)); M32(a) -= k; M32(b) -= led - k; return 1; }
void pact_news(const char *s) { say("%s", s); }
void pact_poison(int q, int by) {                     /* an agent of "by" whispers in army q */
    int r, f, k = -1; if (!alone(q)) { for (r = 0; r < MAXP; r++) if (r != by && plays(r) && allied(q, r)) { g_doubt[r] = min(g_doubt[r] + 40, 100); war_hurt(q, r, 40); war_hurt(r, q, 40); } f = -1; if (!war_man(q)) { int s = temptation(q, &f); if (f >= 0 && f != by && war_any(100) < 20 + 2 * s) { betray(q, f); return; } } if (by == me()) say("The allies of %s begin to doubt each other", g_name(q)); return; }
    for (r = 0; r < MAXP; r++) if (r != q && r != by && plays(r) && !allied(q, r) && !allied(by, r) && (k < 0 || war_any(2))) k = r; if (k >= 0) { war_hurt(q, k, 120); if (!war_man(q)) ai_new_plan(q); if (by == me()) say("%s now blames %s for its losses", g_name(q), g_name(k)); } else { war_hurt(q, by, -60); if (by == me()) say("%s has no friends to lose", g_name(q)); }
}
void pact_envoy(int from, int to) {                   /* an agent as a diplomat: what he says counts like a gift */
    const char *no; if (!plays(to) || allied(from, to)) return; if (war_man(to)) { if (!army_rebel(from)) offer(PACT, from, to); return; } OF(from, g_gift[to]) += 1000; war_hurt(to, from, -40); if (!army_rebel(to) && beaten(to, from, 0)) { if (!rebels(to, from)) surrender(to, from); return; }
    if ((no = refuses(to, from)) == NULL) { join(to, from); say("%s signs a treaty with %s", g_name(to), g_name(from)); } else if (from == me()) { sprintf(g_word, "%s hears your %s, but it %s", g_name(to), talker(from), no); notice(g_word); };
}
int pact_lesson(int what, int p) { return what ? g_gift[p & 3] > 0 : g_open; }
static void waited(void) { if (g_offer && M32(0x4585cc) - g_came > 1200) { if (g_offer == SALE + 1) claim_answer(0); g_offer = 0; sprintf(g_word, "The %s of %s has left", talker(g_from), g_name(g_from)); notice(g_word); } }
static void nobody_left(void) { if (g_offer && !foes_left(me(), -1)) { claim_answer(0); g_offer = 0; } }
static void talks(u32 tick) {                         /* every ten seconds: what the computer's armies want */
    int p, q, h; if (war_lesson()) return; war_each(waited); if (loyalty(tick)) return; for (p = 0; p < MAXP; p++) { int by = -1; if (war_man(p) || !plays(p) || !foes_left(p, -1)) continue;
        for (q = 0; q < MAXP; q++) if (plays(q) && !allied(p, q) && (by < 0 || g_press_[p][q] > g_press_[p][by])) by = q; if (by >= 0 && !g_press_[p][by]) by = strongest(p);
        if (army_rebel(p)) continue; if (by >= 0 && tick > 1200 && tick > g_quit[p] && beaten(p, by, 1) && !(friend_(by) && OF(boss(by), g_offer))) { if (rebels(p, by)) return; if (friend_(by)) offer(PEACE, p, boss(by)); else { g_quit[p] = tick + 2400; surrender(p, by); } return; }
        if (tick < 3600 || !alone(p) || tick < g_ask[p] || (h = strongest(p)) < 0 || bloc(h) * 10 < size(p) * 11) continue;     /* balance of power: together against the strongest */
        for (q = 0; q < MAXP; q++) if (q != p && plays(q) && !allied(q, h) && alone(q) && tick >= g_ask[q] && war_grudge(p, q) < 100 && war_grudge(q, p) < 100 && !(war_man(q) && (OF(q, g_offer) || tick < (u32)OF(q, g_deaf[p]))) && (war_man(q) ? !refuses(p, q) : !refuses(q, p))) { g_ask[p] = tick + 2400; if (war_man(q)) offer(PACT, p, q); else { join(p, q); say("%s and %s form an alliance against %s", g_name(p), g_name(q), g_name(h)); } return; } }
}
static void aid(void) {                               /* twice a minute: who runs short gets help from the richest member, who keeps a reserve */
    int p, q, r, k, gift; for (k = 0; k < 2; k++) for (r = k ? 3 : 0, p = 0; p < MAXP; p++) { int rich = -1; if (!plays(p) || stock(p, r) >= (econ_model(p) == 2 ? 1500 : 500) || (war_man(p) && !OF(p, g_share))) continue;
        for (q = 0; q < MAXP; q++) if (q != p && plays(q) && allied(p, q) && (!war_man(q) || OF(q, g_share)) && stock(q, r) > 5000 && (rich < 0 || stock(q, r) > stock(rich, r))) rich = q;
        if (rich >= 0) { g_given[rich][p] += hand_over(rich, p, r, gift = econ_model(rich) == 2 ? 1000 : 500); LOG("pact: %s sends %s %d %s", g_name(rich), g_name(p), gift, k ? "oil" : "LED"); if (p == me() || rich == me()) { char b[120]; sprintf(b, "%s sends %s %d %s", g_name(rich), g_name(p), gift, k ? "oil" : "LED"); notice(b); } } }
}
static void sight(u32 tick) {                         /* members show each other the land */
    u32 i; int p; for (i = tick % 20; i < M32(0x4585fc); i += 20) { u32 u = M32(0x4585f8) + i * 0x266; p = (s16)M16(u + 0x212); if (p != me() && p >= 0 && p < MAXP && !(M8(u + 0x21c) & 2) && !M16(M32(u + 0x1c) + 0x10) && allied(me(), p)) game(0x4379a0, u, 0, 0, 0); }
    if (tick % 20 == 0) for (i = 0; i < M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; p = (s16)M16(b + 0x92); if (p != me() && p >= 0 && p < MAXP && !(M8(b + 0xc8) & 2) && allied(me(), p)) game(0x406790, b, 0, 0, 0); }
}
void orig_0042D3A8(Cpu *c); void hook_0042D3A8(Cpu *c) { orig_0042D3A8(c); if (EAX == 1 && large_on() && g_when && !foes_left(me(), -1)) { if (!g_told++) LOG("pact: the alliance has won"); EAX = 2; } if (EAX == 1 && large_on() && goal_won()) EAX = 2; }     /* 1: an enemy is alive, 2: victory */
int pact_won(void) { return g_told; }

void pact_do(int what, int p) {                       /* the buttons: 1 alliance, 2 gift of LED, 3 demand surrender, 4 surrender, 5 leave, 6 oil, 7 sharing, 8 accept, 9 refuse */
    const char *no; int m = me(), n; if (what < 7 && (!plays(p) || p == m)) return;
    if (g_netwar && !war_acting()) {                  /* over the network: what changes the war goes to all PCs, what only turns a page stays here */
        if ((what == 4 || what == 5 || what == 14) && g_sure != what * 8 + p) ; else if (what < 11 || what == 12 || what == 14 || what == 15 || what == 34 || what == 46) { g_sure = 0; war_send(TO_PACT, what, p); return; }
        else if (what == 13 || what == 25 || what == 33 || what == 35 || what == 38 || what == 39 || what == 42 || what == 44 || what == 50) return; }     /* test scripts */ if (what != 4 && what != 5 && what != 14) g_sure = 0;
    switch (what) {
    case 1: if (allied(m, p)) break; if ((no = refuses(p, m)) != NULL) say("%s %s", g_name(p), no); else { join(p, m); say("%s joins your alliance", g_name(p)); } break;
    case 2: case 6: n = hand_over(m, p, what == 2 ? 0 : 3, 1000); if (!n) say("You have nothing to give"); else { g_gift[p] += n; g_given[m][p] += n; war_hurt(p, m, -n / 40); say("%s thanks you for %d %s", g_name(p), n, what == 2 ? "LED" : "oil"); } break;
    case 3: if (allied(m, p)) break; if (beaten(p, m, 0)) { if (!rebels(p, m)) surrender(p, m); } else say("%s will fight on", g_name(p)); break;
    case 4: case 5: if (g_sure != what * 8 + p && !war_acting()) { g_sure = what * 8 + p; strcpy(g_word, what == 4 ? "You would join their alliance and pay half of your LED and oil. Click again to surrender." : "Everyone will trust you less. Click again to leave the alliance."); g_said = M32(0x4585cc); break; }
        g_sure = 0; if (what == 4) surrender(m, p); else { for (n = 0; n < MAXP; n++) if (n != m && allied(m, n)) war_hurt(n, m, 150); leave(m); g_broken++; say("You have left the alliance"); } break;
    case 13: if (getenv("LEDWARS_SCRIPT")) { g_mood[p & 3] = 1; rebels(p & 3, m); } break;     /* for test scripts */
    case 14: if (!allied(m, p)) break; if (g_sure != what * 8 + p && !war_acting()) { g_sure = what * 8 + p; sprintf(g_word, "%s. Click again to take stores and units.", g_why(p) ? g_why(p) : "It kept the bargain, so nobody will trust you afterwards"); g_said = M32(0x4585cc); break; } g_sure = 0; backstab(p); break;
    case 15: rank_do(1); break;
    case 7: g_share = !g_share; break;
    case 8: if (!g_offer) break; n = g_offer - 1; g_offer = 0; if (!plays(g_from)) break; if (n == SALE) claim_answer(1); else if (n == TRUCE) dipl_agree(g_from, m); else if (n == PEACE) surrender(g_from, m); else { join(g_from, m); say("%s joins your alliance", g_name(g_from)); } break;
    case 31: hire_do(10, 0); break;
    case 45: econ_toggle(); g_word[0] = 0; break;
    case 46: ai_help(); say(ai_helps() ? "Troops with nothing to do now help their comrades nearby, choose the best target and go for repairs" : "Your troops only do what you tell them"); break;
    case 32: hire_do(11, p); break;
    case 33: if (getenv("LEDWARS_SCRIPT")) faith_test(m, p); break;
    case 26: case 27: case 28: case 29: case 30: intel_do(what - 25, p); break;
    case 41: tower_do(p); break;
    case 42: lead_test(p); break;
    case 43: lead_do(p); break;
    case 47: if (!g_open) { pact_toggle(); } duty_do(p, 0); break;     /* 1 orders and bounties, 2 what they fight for */
    case 48: duty_do(p, 0); break;
    case 50: if (getenv("LEDWARS_SCRIPT")) duty_choose(); break;
    case 49: duty_do(20, p); break;
    case 40: if (p > 1 && getenv("LEDWARS_SCRIPT")) goal_test(p); else goal_toggle(); break;
    case 39: if (getenv("LEDWARS_SCRIPT")) { hire_minute(m, p); LOG("hire: test payday, paid %d, %d units left", p, pact_size(m)); } break;
    case 38: if (getenv("LEDWARS_SCRIPT")) assassin_test(p); break;
    case 36: plan_do(p, 0); break;     /* 1: the page; test scripts: 4 gather, 5 attack, 6 guard, 7 cancel */
    case 37: plan_do(2, p); break;
    case 35: if (getenv("LEDWARS_SCRIPT")) claim_test(p); break;
    case 34: n = combat_pay(m); say(n == 0 ? "Combat pay: for one minute your men fight harder" : n == 1 ? "You cannot pay that many LED" : "Your men have their combat pay already"); break;
    case 25: if (getenv("LEDWARS_SCRIPT")) fort_shop(p); break;
    case 24: if (spy_find()) { g_open = 0; g_word[0] = 0; } break;     /* the panel of the agent says where to send him */
    case 11: hire_do(1, 0); break;     /* what they ask; the page has the other offers */
    case 16: case 17: case 18: case 19: case 20: case 21: case 22: case 23: hire_do(what - 14, p); break;
    case 12: n = spy_outbid(m, p); if (n) say("%d mercenaries of %s work for you now", n, g_name(p)); else say(stock(m, 0) <= stock(p, 0) ? "They stay with %s" : "Nobody leaves %s", g_name(p)); break;
    case 10: n = spy_hire(m); say(n == 1 ? "An agent costs 1200 LED" : n == 2 ? "Agents need a barracks" : n == 3 ? "You have three agents already" : band_homeless(m) ? "Your agent waits beside your soldiers. Select him to choose his mission" : "Your agent waits at the barracks. Select him to choose his mission"); break;
    case 44: if (M32(0x4585cc) >= g_deaf[p]) offer(PACT, p, m); else LOG("pact: %s was refused and does not ask", g_name(p)); break;     /* for test scripts */
    case 9: if (g_offer) { if (g_offer == SALE + 1) claim_answer(0); else if (g_from != me()) { p = g_from; if (g_offer == PEACE + 1) { g_quit[p] = M32(0x4585cc) + 12000; war_hurt(p, m, 40); say("You refuse. %s fights on, and will not ask again soon", g_name(p)); g_offer = 0; break; }
            g_deaf[p] = ++g_noes[p] > 1 ? 0xffffffff : M32(0x4585cc) + 18000; war_hurt(p, m, 25); say(g_noes[p] > 1 ? "You refuse again. %s will not ask any more, and looks for other friends" : "You refuse. %s will not ask again for a long time", g_name(p)); g_offer = 0; break; }
        g_offer = 0; say("You refuse the offer of %s", g_name(g_from)); } break;
    }
    if (!g_netwar || war_acting()) count();
}
int pact_shaky(int p) { int v; return temptation(p & 3, &v) >= 11; } int pact_sharing(void) { return g_share; }
int pact_treason(int p) { int q, n = war_man(p) ? OF(p, g_broken) : 0; for (q = 0; q < MAXP; q++) if (q != p && M16(R(q) + 0x8c)) n += hist(p, q); return n; }     /* broken treaties and betrayals */
void pact_toggle(void) { if (duty_page()) duty_do(3, 0); if (econ_page()) econ_toggle(); if (goal_page()) goal_toggle(); if (intel_page()) intel_do(1, 0); if (hire_page()) hire_do(7, 0); if (plan_page()) plan_do(1, 0); g_open = !g_open; g_sure = 0; }

static int g_click; static int button(int x, int *at, int y, const char *s, int what, int p) { int w = ui_width(s) + 20, over = ui_button(x + *at, y, w, s); if (over && g_click) pact_do(what, p); *at += w + 8; return over; }
static void screen(void) {
    static int was, began; int held = M32(0x48823c) & 1, w = 520, x = (g_w - w) / 2, y = 64, h, p, over, at, who, rows = 0; char b[200]; for (p = 0; p < MAXP; p++) rows += p != me() && M16(R(p) + 0x8c); h = g_offer ? 150 : duty_page() ? duty_height() : econ_page() ? econ_height() : goal_page() ? goal_height() : intel_page() ? intel_height() : hire_page() ? hire_height() : plan_page() ? plan_height() : 192 + rows * 54 + 24;
    if (!g_open && !g_offer) { was = held; return; } y = ui_page(h, war_lesson() ? 64 : GH); over = ui_begin(x, y, w, h); if (!was) began = held ? over : 1; was = held; g_click = M32(0x48822c) == 1 && over && began;
    if (g_offer) { int kind = g_offer - 1; char d[80]; sprintf(d, "A %s of %s", talker(g_from), g_name(g_from)); ui_text(x + 28, y + 16, 1, d);
        if (kind == SALE) claim_terms(b); ui_flow(x + 28, y + 38, w - 56, kind == SALE ? b : kind == TRUCE ? "We propose a cease-fire of two minutes. Nobody shoots, both sides count their dead, and who attacks first has broken his word before everybody." : kind == PEACE ? "We lay down our arms. Our terms: we join your alliance, wear its uniform and give you half of our LED and oil. In return you spare us." : "One power is growing too strong for either of us. Join us against it. We share sight and resources and wear one uniform.");
        at = 0; button(x + 28, &at, y + h - 40, "Accept", 8, 0); button(x + 28, &at, y + h - 40, "Refuse", 9, 0);
    } else if (duty_page()) duty_draw(x, y, w, g_click); else if (econ_page()) econ_draw(x, y, w, g_click); else if (goal_page()) goal_draw(x, y, w, g_click); else if (intel_page()) intel_draw(x, y, w, h, g_click); else if (hire_page()) hire_draw(x, y, w, g_click); else if (plan_page()) plan_draw(x, y, w, g_click); else {
        ui_text(x + 28, y + 16, 1, "Alliances"); { int z = hire_zealots(me()); if (z) sprintf(b, "You: %d units, %d very loyal, %d zealot%s, ", g_units[me()], hire_count(me()), z, z > 1 ? "s" : ""), faith_lost(me()) ? (void)strcat(b, "no faith") : (void)sprintf(b + strlen(b), "faith %d", faith(me())); else sprintf(b, "You: %d units, %d very loyal, %d buildings%s", g_units[me()], hire_count(me()), g_houses[me()], spy_spirit(me())); } ui_text(x + w - 28 - ui_width(b), y + 16, 3, b);
        for (rows = p = 0; p < MAXP; p++) { int Y = y + 40 + rows * 54; if (p == me() || !M16(R(p) + 0x8c)) continue; rows++; ui_colours(x + 28, Y, COL(p)); ui_text(x + 60, Y, 3, g_name(p));
            sprintf(b, "%s: %d units, %d buildings%s", !plays(p) ? "Destroyed" : allied(me(), p) ? (temptation(p, &who) < 5 ? "Loyal ally" : temptation(p, &who) < 11 ? "Uneasy ally" : "Shaky ally") : army_rebel(p) ? "Rebels" : alone(p) ? "At war" : "At war, allied", g_units[p], g_houses[p], spy_spirit(p)); if (plays(p) && !intel_knows(p)) { char *e = strstr(b, ": "); if (e) strcpy(e, ", strength unknown"); } if (ui_width(b) + ui_width(g_name(p)) + 100 > w && strrchr(b, ',')) *strrchr(b, ',') = 0;     /* a long name */ ui_text(x + w - 28 - ui_width(b), Y, allied(me(), p) && plays(p) ? 2 : 4, b); if (!plays(p)) continue; at = 0;
            if (allied(me(), p)) { button(x + 60, &at, Y + 20, "Send 1000 LED", 2, p); button(x + 60, &at, Y + 20, "Send 1000 oil", 6, p); button(x + 60, &at, Y + 20, "Leave", 5, p); button(x + 60, &at, Y + 20, "Backstab", 14, p); }
            else { if (spy_hired(p) && intel_knows(p)) button(x + 60, &at, Y + 20, "Outbid", 12, p); button(x + 60, &at, Y + 20, "Ally", 1, p); button(x + 60, &at, Y + 20, "Gift", 2, p); button(x + 60, &at, Y + 20, "Demand surrender", 3, p); button(x + 60, &at, Y + 20, "Surrender", 4, p); } }
        if (g_word[0]) ui_flow(x + 28, y + 40 + rows * 54, w - 56, g_word); { const char *s = lead_button(); at = 0; if (s) button(x + 28, &at, y + h - 136, s, 43, 1); button(x + 28, &at, y + h - 136, "Army orders", 47, 1); button(x + 28, &at, y + h - 136, "Beliefs", 47, 2); } at = 0; button(x + 28, &at, y + h - 112, "Economy", 45, 0); button(x + 28, &at, y + h - 112, ai_helps() ? "Idle troops: Help each other" : "Idle troops: Wait for orders", 46, 0); at = 0; button(x + 28, &at, y + h - 40, "Spy reports", 26, 0); button(x + 28, &at, y + h - 40, "Send agent", 24, 0); if (!g_netwar) button(x + 28, &at, y + h - 40, "Goals", 40, 1); if (plan_allies()) button(x + 28, &at, y + h - 40, "Plan with allies", 36, 1); { int led, n = rank_waiting(me(), &led); at = 0; button(x + 28, &at, y + h - 88, hire_level(), 31, 0); if (army_share(me()) && !combat_paid(me())) { sprintf(b, "Combat pay: %d LED", combat_price(me())); button(x + 28, &at, y + h - 88, b, 34, 0); } if (n) { sprintf(b, "Promote %d: %d LED", n, led); button(x + 28, &at, y + h - 88, b, 15, 0); } } if (at = 0, button(x + 28, &at, y + h - 64, "Hire agent: 1200 LED", 10, 0), army_zealot(me()) ? (void)0 : (void)button(x + 28, &at, y + h - 64, "Mercenaries: hire and pay", 21, 0), ui_button(x + w - 28 - ui_width("Close") - 20, y + h - 40, ui_width("Close") + 20, "Close") && g_click) g_open = 0;
    }
    ui_end(); if (M32(0x48822c) && over) M32(0x48822c) = 0;
}
void pact_sum(void) { war_mix_in(g_press_, sizeof g_press_); war_mix_in(g_given, sizeof g_given); war_mix_in(g_doubt, sizeof g_doubt); war_mix_in(g_mood, sizeof g_mood); war_mix_in(g_since, sizeof g_since); war_mix_in(g_ask, sizeof g_ask); war_mix_in(g_quit, sizeof g_quit); war_people_sum(); }
void pact_mine(void) { g_broken = g_offer = g_from = g_open = g_sure = 0; g_share = 1; g_came = g_said = 0; g_word[0] = 0; memset(g_gift, 0, sizeof g_gift); memset(g_deaf, 0, sizeof g_deaf); memset(g_noes, 0, sizeof g_noes); MINE(g_broken); MINE(g_offer); MINE(g_from); MINE(g_came); MINE(g_share); MINE(g_gift); MINE(g_deaf); MINE(g_noes); VIEW(g_open); VIEW(g_sure); VIEW(g_said); VIEW(g_word); }
void pact_rules(void) {
    u32 tick = M32(0x4585cc); if (g_when != tick + 1) { int first = !g_when; g_when = tick + 1; if (first || tick % 20 == 0) { count(); if (first) { int p, q; if (g_netwar) for (p = 0; p < MAXP; p++) { for (q = 0; q < MAXP; q++) if (p != q) game(0x42d588, p, q, 0, 0); if (plays(p)) M32(R(p) + 0x40) = war_led(p); }     /* the original makes all computer armies friends, and rich */ for (p = 0; p < MAXP; p++) for (q = p + 1; q < MAXP; q++) if (war_pals(p) >> q & 1 && plays(p) && plays(q) && alone(p) && alone(q)) { join(p, q); LOG("pact: army %d and army %d are allies from the first day", p, q); } if (!war_even()) for (p = 0; p < MAXP; p++) for (q = 0; q < MAXP; q++) if (p != q && plays(p) && plays(q) && hist(p, q)) { war_hurt(q, p, 50 * hist(p, q)); LOG("pact: army %d remembers what army %d did", q, p); if (p == me()) say("%s has not forgotten that you betrayed it", g_name(q)); } count(); } war_each(nobody_left); { int m; for (m = 0; m < MAXP; m++) if (war_man(m)) ai_guard(m); } } sight(tick); if (tick % 200 == 100) talks(tick); if (tick % 600 == 50) aid(); if (tick - g_said > 400) g_word[0] = 0; war_each(plan_frame); spy_frame(); intel_frame(); hire_frame(); rnd_frame(); rank_frame(); }
}
void pact_frame(void) {                               /* what is drawn */
    if (g_offer && getenv("LEDWARS_REFUSE")) pact_do(9, g_from); if (!war_frame()) { rank_marks(); claim_draw(); plan_mark(); war_lesson_again(); if (!g_open && !g_offer) { if (!sub_draw()) { fort_panel(); rank_panel(); spy_panel(); rnd_panel(); lead_panel(); duty_strip(); } } screen(); }
}
