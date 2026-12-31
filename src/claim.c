/* Claims to land in War of Attrition. An envoy who stands still beside LED or oil lays a claim to the land around him: a square of 23 cells, three for each army at the most.
   Lawyers do it for companies: every claim makes the company's own troops stronger. Diplomats do it for countries: every claim makes the ALLIES stronger, keeps them from treason and
   opens trade, which gives all of them a tenth of their costs back. Whoever is not a friend builds three times as slowly on claimed land. He can buy the claim with an envoy of his own
   (a counteroffer), or take it: twice as many fighters as the owner has there, for half a minute. A lawyer who wins a negotiation gets mercenaries a quarter cheaper instead of trade.
   A claim stands in a word of its owner's buildings that the game does not use, +0x5c: 0x8000 | x / 4 << 7 | y / 4 (an eighth on maps wider than 508), so saved games keep it, and an army without a building has none. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#define MOST 3
#define REACH 11                                      /* cells to each side */
#define PAPERS 200                                    /* ticks the envoy needs */
#define SIEGE 600
#define DEAL 3600                                     /* ticks an agreement lasts: three minutes */
typedef struct { int x, y; u32 siege; int by; } Claim;
static Claim g_claim[4][MOST]; static int g_n[4], g_told; static u32 g_deal[4], g_trade[4], g_tick, g_no[4]; static int g_up[4];
static struct { s16 x, y; } g_bad[4][8]; static int g_bads[4], g_to[4][2];     /* fields that an envoy could not reach, and where the last one was sent */
static int me(void) { return (int)M32(0x4585b4); } static int units(void) { return (int)M32(0x4585fc); } static u32 U(int i) { return M32(0x4585f8) + i * 0x266; } static int own(u32 u) { return (s16)M16(u + 0x212); }
static int houses(void) { return (int)M32(0x4586bc); } static u32 B(int i) { return M32(0x4586b8) + i * 0x114; } static int stands(u32 b) { return !(M8(b + 0xc8) & 2); } static int holds(u32 b) { return (s16)M16(b + 0x92); }
static int lives(u32 u) { return !(M8(u + 0x21c) & 2) && !M16(M32(u + 0x1c) + 0x10); } static int ux(u32 u) { return (s16)M16(u + 0x222) / 32; } static int uy(u32 u) { return (s16)M16(u + 0x224) / 32; }
static int plays(int p) { return p >= 0 && p < 4 && M16(0x477288 + p * 0x8e + 0x8c) && pact_size(p) > 0; }
static int friends(int p, int q) { return p == q || (M16(0x477288 + p * 0x8e + 0x8a) >> q & 1); }
static int in(const Claim *c, int x, int y, int more) { return abs(c->x - x) <= REACH + more && abs(c->y - y) <= REACH + more; }
int claim_army(int p) { return plays(p) && !army_rebel(p) && !army_band(p); }     /* countries and companies: bands and zealots know no law */
static void changed(void) { M32(0x458868) = 1; }      /* the minimap shows them */
static int part(void) { return M32(0x4585d4) > 508 ? 8 : 4; }
static void keep(void) { int i, p, n[4] = {0}; for (i = 0; i < houses(); i++) { u32 b = B(i); p = holds(b); if (p < 0 || p > 3 || !stands(b)) continue; M16(b + 0x5c) = (u16)(n[p] < g_n[p] ? 0x8000 | g_claim[p][n[p]].x / part() << 7 | g_claim[p][n[p]].y / part() : 0); n[p]++; } }
void claim_new_map(void) {
    int i; memset(g_claim, 0, sizeof g_claim); memset(g_n, 0, sizeof g_n); memset(g_deal, 0, sizeof g_deal); memset(g_trade, 0, sizeof g_trade); memset(g_no, 0, sizeof g_no); memset(g_up, 0, sizeof g_up); g_tick = 0; g_told = 0; memset(g_bads, 0, sizeof g_bads); memset(g_to, 0, sizeof g_to);
    for (i = 0; i < houses(); i++) { u32 b = B(i); int p = holds(b), v = M16(b + 0x5c); if (p < 0 || p > 3 || !stands(b) || !(v & 0x8000) || g_n[p] >= MOST) continue; g_claim[p][g_n[p]].x = (v >> 7 & 127) * part() + part() / 2; g_claim[p][g_n[p]++].y = (v & 127) * part() + part() / 2; }
}
int claim_side(int p) { int q, n = 0; for (q = 0; q < 4; q++) if (q == p || (plays(q) && friends(p, q))) n += g_n[q]; return n; }     /* with his allies */
int claim_give(int p, int n); int claim_count(int p) { return p >= 0 && p < 4 ? g_n[p] : 0; }
static int find(int x, int y, int more, int *k) { int p, i; for (p = 0; p < 4; p++) for (i = 0; i < g_n[p]; i++) if (in(&g_claim[p][i], x, y, more)) { *k = i; return p; } return -1; }
static int fields(int x, int y) { int i, j, n = 0, w = (int)M32(0x4585d4), h = (int)M32(0x4585d8); for (j = max(y - REACH, 0); j <= min(y + REACH, h - 1); j++) for (i = max(x - REACH, 0); i <= min(x + REACH, w - 1); i++) { u32 c = M32(0x4585dc) + 8 * (j * w + i) + 4; n += M8(c) != 0; n += 10 * (M8(c + 3) != 0); } return n; }
/* ---- what they are good for ---- */
static int backing(int p) { int q, n = 0; if (p < 0 || p > 3 || !plays(p)) return 0; if (army_company(p) && !army_band(p)) n = g_n[p]; for (q = 0; q < 4; q++) if (q != p && army_country(q) && friends(p, q)) n += g_n[q]; return min(n, MOST); }
int claim_force(int p) { return 6 * backing(p); }     /* per cent more damage */
int claim_shield(int p) { return 3 * backing(p); }    /* and less harm */
int claim_trust(int p) { int q, n = 0; for (q = 0; q < 4; q++) if (q != p && army_country(q) && friends(p, q)) n += 3 * g_n[q] + 4 * (M32(0x4585cc) < g_trade[q]); return min(n, 12); }     /* how much harder it is to tempt army p */
int claim_trade(int p) { int q, ally = 0, on = 0; if (!claim_army(p) || army_company(p)) return 0; for (q = 0; q < 4; q++) if (plays(q) && friends(p, q)) { ally |= q != p; on |= army_country(q) && (g_n[q] || M32(0x4585cc) < g_trade[q]); } return ally && on; }     /* countries only: a tenth of all costs comes back */
int claim_deal(int p) { return p >= 0 && p < 4 && M32(0x4585cc) < g_deal[p]; }     /* mercenaries cost a quarter less */
/* ---- laying, buying and losing them ---- */
static int cost(int p) { return 2000 + 1000 * g_n[p]; }
static int offer_(int q) { return 4000 + 1000 * g_up[q]; }                            /* what army q wants for a claim: more after every refusal */
static void drop(int p, int k) { memmove(&g_claim[p][k], &g_claim[p][k + 1], (MOST - 1 - k) * sizeof(Claim)); g_n[p]--; keep(); changed(); }
static void add(int p, int x, int y) { Claim *c = &g_claim[p][g_n[p]++]; memset(c, 0, sizeof *c); c->x = x; c->y = y; c->by = -1; keep(); changed(); }
int claim_give(int p, int n) { if (g_n[p] >= MOST) return 0; add(p, 40 + n * 5, 40); return 1; }     /* test scripts */
static void sell(int p, int q, int k, int led) {      /* army p buys the claim of army q */
    int x = g_claim[q][k].x, y = g_claim[q][k].y; char b[160]; if (!pact_pay(p, led)) return; pact_pay(q, -led); drop(q, k); if (g_n[p] < MOST) add(p, x, y); g_up[q] = 0; LOG("claim: army %d buys the claim of army %d at %d,%d for %d LED", p, q, x, y, led);
    if (p == me()) { sprintf(b, "%s takes your %d LED. The claim is yours", pact_name(q), led); pact_news(b); } else if (q == me()) { sprintf(b, "%s pays you %d LED for your claim", pact_name(p), led); pact_news(b); }
}
static int g_buyer = -1, g_sale, g_led; void claim_answer(int yes) { int p = g_buyer, k = g_sale; g_buyer = -1; if (p < 0 || !yes || !plays(p) || k >= g_n[me()]) { if (p >= 0) g_no[p] = M32(0x4585cc) + 2400; return; } sell(p, me(), k, g_led); }
void claim_mine(void) { g_buyer = -1; g_sale = g_led = 0; MINE(g_buyer); MINE(g_sale); MINE(g_led); }
static int bad(int p, int x, int y) { int i; for (i = 0; i < min(g_bads[p], 8); i++) if (abs(g_bad[p][i].x - x) < 6 && abs(g_bad[p][i].y - y) < 6) return 1; return 0; }
static int free_(int x, int y) { return !(M8(M32(0x4585e8) + (y * M32(0x488248) + x) * 0x1a) & 0x31); }
int claim_go(u32 u) {                                 /* to the nearest LED or oil that nobody claims, or whose claim he can buy; 0: there is none, 1: he is there, 2: on his way */
    int p = own(u), X = ux(u), Y = uy(u), x, y, i, j, k, q, d, best = 1 << 30, bx = 0, by = 0, w = (int)M32(0x4585d4), h = (int)M32(0x4585d8); q = find(X, Y, 0, &k); if (fields(X, Y) >= 12 && (q >= 0 ? !friends(p, q) : find(X, Y, REACH, &k) < 0)) return 1;
    for (y = 8; y < h - 8; y += 5) for (x = 8; x < w - 8; x += 5) { d = max(abs(x - X), abs(y - Y)); if (d >= best || bad(p, x, y) || (!g_netwar && p == me() && !M8(M32(0x4585ec) + y * w + x))) continue; if ((q = find(x, y, 0, &k)) >= 0) { if (friends(p, q) || pact_stock(p, 0) < offer_(q) + 2000) continue; d += 60; if (d >= best) continue; } else if (find(x, y, REACH, &k) >= 0 || g_n[p] >= MOST) continue; if (fields(x, y) < 20) continue;
        for (j = -3; j < 4; j++) for (i = -3; i < 4; i++) if (free_(x + i, y + j) && fields(x + i, y + j) >= 16) { best = d; bx = x + i; by = y + j; i = j = 9; } }
    if (best == 1 << 30) { g_to[p][0] = 0; return 0; } g_to[p][0] = bx; g_to[p][1] = by; game(0x437e14, u, 0, 0, 0); game(0x401fd4, u, bx, by, 0); LOG("claim: a diplomat of army %d goes from %d,%d to %d,%d", p, X, Y, bx, by); return 2;
}
void claim_terms(char *b) { sprintf(b, "We offer you %d LED for your claim. If you refuse, we may come with soldiers instead of papers.", g_led); }
const char *claim_here(u32 u, char *b) {              /* what an envoy could do where he stands */
    int p = own(u), k, q = find(ux(u), uy(u), 0, &k); if (q == p) return "This land is claimed by you. Rivals build three times as slowly here."; if (q >= 0 && friends(p, q)) { sprintf(b, "Your ally %s has a claim to this land.", pact_name(q)); return b; }
    if (q >= 0) { sprintf(b, "%s claims this land. Your counteroffer: %d LED. Or take it by force with twice as many fighters.", pact_name(q), offer_(q)); return b; }
    sprintf(b, army_company(p) ? "He goes to the nearest LED or oil. For %d LED the land is yours by law: your troops hit harder, rivals build slowly there." : "He goes to the nearest LED or oil. For %d LED your allies hit harder and stay loyal, trade is cheaper, rivals build slowly there.", cost(p)); return b;
}
static void word(int p, const char *s) { if (p == me()) pact_news(s); }
int claim_go(u32 u); static int astray(u32 u, int p) {   /* he was sent to a field and did not get there: another one */
    if (!g_to[p][0]) return 0; g_bad[p][g_bads[p] & 7].x = (s16)g_to[p][0]; g_bad[p][g_bads[p]++ & 7].y = (s16)g_to[p][1]; LOG("claim: a diplomat of army %d stands at %d,%d and cannot reach %d,%d", p, ux(u), uy(u), g_to[p][0], g_to[p][1]); g_to[p][0] = 0; return g_bads[p] < 20 && claim_go(u) == 2;
}
void claim_start(int p, int x, int y) { if (g_n[p] < MOST) { add(p, x, y); LOG("claim: army %d holds the land at %d,%d from the start, %d fields", p, x, y, fields(x, y)); } }
int claim_lay(u32 u) {                                /* the papers are ready; 1: it is settled, one way or the other */
    int p = own(u), x = ux(u), y = uy(u), k, q = find(x, y, 0, &k), led; char b[180]; if (!claim_army(p)) return 1;
    if (q >= 0 && friends(p, q)) { word(p, q == p ? "You have a claim to this land already" : "Your ally has a claim to this land already"); return 1; }
    if (q >= 0) { led = offer_(q); if (pact_stock(p, 0) < led) { word(p, "You cannot pay for that counteroffer"); return 1; } if (!war_cpu(q)) { int w = war_as(q); if (g_buyer < 0 && M32(0x4585cc) >= g_no[p]) { g_buyer = p; g_sale = k; g_led = led; pact_deal(p); LOG("claim: army %d offers the player %d LED for a claim", p, led); } war_as(w); return 1; }
        war_hurt(q, p, 5); if (war_any(100) < min(max(75 - war_grudge(q, p) / 6 + (pact_stock(q, 0) < 3000 ? 20 : 0), 15), 95)) sell(p, q, k, led); else { g_up[q] = min(g_up[q] + 1, 4); LOG("claim: army %d refuses the counteroffer of army %d", q, p); sprintf(b, "%s refuses your counteroffer and wants %d LED now", pact_name(q), offer_(q)); word(p, b); } return 1; }
    if (find(x, y, REACH, &k) >= 0) { word(p, "Too close to other claimed land. Go a little further away"); return 1; }
    if (fields(x, y) < 12) { if (astray(u, p)) return 0; word(p, "There is no LED or oil here that a claim would be worth"); return 1; } if (g_n[p] >= MOST) { word(p, "Three claims are all that a court accepts"); return 1; }
    led = cost(p); if (!pact_pay(p, led)) { sprintf(b, "A claim costs %d LED", led); word(p, b); return 1; } g_to[p][0] = 0; add(p, x, y); LOG("claim: army %d claims the land at %d,%d for %d LED, %d fields, %d claims", p, x, y, led, fields(x, y), g_n[p]);
    for (q = 0; q < 4; q++) if (q != p && plays(q) && !friends(p, q)) war_hurt(q, p, 10);
    if (p == me()) pact_news(army_company(p) ? "The land is yours by law. All your troops fight harder" : "The claim stands. Your allies fight harder, and trade makes everything cheaper"); else { sprintf(b, "%s lays a claim to land", pact_name(p)); if (intel_knows(p)) notice(b); } return 1;
}
void claim_talks(int p, int q) {                      /* an envoy of army p has spoken with army q */
    char b[200]; int k, ally = 0; u32 t = M32(0x4585cc); if (!claim_army(p) || !plays(q)) return;
    if (!army_company(p)) { for (k = 0; k < 4; k++) ally |= k != p && plays(k) && friends(p, k); if (!friends(p, q) || !ally) return; g_trade[p] = t + DEAL; pact_calm(q, p); LOG("claim: army %d has a trade treaty with army %d", p, q); if (p == me()) { sprintf(b, "Trade treaty with %s: for three minutes a tenth of all costs comes back, and it trusts you more", pact_name(q)); pact_news(b); } return; }
    if (!friends(p, q) && war_any(100) >= min(max(60 - war_grudge(q, p) / 6, 15), 60)) { LOG("claim: army %d, no agreement with army %d", p, q); if (p == me()) { sprintf(b, "%s signs nothing. Your lawyer can try again", pact_name(q)); pact_news(b); } return; }
    g_deal[p] = t + DEAL; LOG("claim: army %d has an agreement with army %d", p, q); if (!friends(p, q)) intel_report(p, q);     /* its books are a part of the files */
    if (p == me()) { sprintf(b, "%s signs. For three minutes mercenaries cost you a quarter less%s", pact_name(q), friends(p, q) ? "" : ", and its books are open to you"); pact_news(b); } else if (war_cpu(p) && spy_hired(p) < 20 && pact_stock(p, 0) > hire_ask(p) + 5000) spy_mercs(p, hire_ask(p), 60);
}
/* ---- once a tick ---- */
static void sieges(void) {                            /* every second */
    int p, k, i, n[4]; char b[160]; for (p = 0; p < 4; p++) { if (g_n[p] && !claim_army(p)) { g_n[p] = 0; keep(); changed(); continue; }
        for (k = 0; k < g_n[p]; k++) { Claim *c = &g_claim[p][k]; int by = -1, guard = 0, q; memset(n, 0, sizeof n); for (i = 0; i < units(); i++) { u32 u = U(i); if (own(u) >= 0 && own(u) < 4 && lives(u) && (s16)M16(u + 0x1ea) > 0 && in(c, ux(u), uy(u), 0)) n[own(u)]++; }
            for (q = 0; q < 4; q++) if (friends(p, q)) guard += n[q]; else if (n[q] > 4 && (by < 0 || n[q] > n[by])) by = q; if (by < 0 || n[by] <= 2 * guard) { c->siege = 0; c->by = -1; continue; }
            if (c->by != by) { c->by = by; c->siege = M32(0x4585cc); if (p == me()) { sprintf(b, "%s is taking your claimed land by force", pact_name(by)); notice(b); } continue; } if (M32(0x4585cc) - c->siege < SIEGE) continue;
            { int x = c->x, y = c->y; drop(p, k--); if (claim_army(by) && g_n[by] < MOST) add(by, x, y); war_hurt(p, by, 40); LOG("claim: hostile takeover, army %d takes the claim of army %d at %d,%d", by, p, x, y); if (p == me()) { sprintf(b, "Hostile takeover: %s has your claim", pact_name(by)); notice(b); } else if (by == me()) { sprintf(b, claim_army(by) ? "Hostile takeover: the claim of %s is yours" : "The claim of %s is worth nothing now", pact_name(p)); notice(b); } } } }
}
static void back(int p, u32 costs, const char *what) { int k, s, sum = 0; for (k = 0; k < 4; k++) { s = max((s16)M16(costs + 2 * k), 0) / 10; sum += s; if (s) M32(0x477288 + p * 0x8e + 0x40 + 4 * k) += s; } if (sum) LOG("claim: trade gives army %d %d back on a new %s", p, sum, what); }
void claim_built(int p, u32 type) { if (claim_trade(p)) back(p, type + 0x1dc, "unit"); }
void claim_frame(void) {
    u32 t = M32(0x4585cc); int i, k, q; if (t == g_tick) return; g_tick = t;
    for (i = 0; i < houses(); i++) { u32 b = B(i); int p = holds(b); if (!stands(b) || (s16)M16(b + 0xf8) < 1 || p < 0 || p > 3) continue;     /* it goes up */
        if (M16(b + 0x5e) != 0x5472) { M16(b + 0x5e) = 0x5472; if (claim_trade(p)) back(p, M32(0x4586b0) + (s16)M16(b + 0xde) * 0x114 + 0x6c, "building"); }
        q = find((s16)M16(b + 0xc4) / 32, (s16)M16(b + 0xc6) / 32, 0, &k); if (q < 0 || friends(p, q)) continue; if (t % 3) M16(b + 0xf8)++;     /* two of three days in court */
        if (p == me() && !g_told) { char s[160]; g_told = 1; sprintf(s, "%s claims this land: building takes three times as long", pact_name(q)); notice(s); } }
    if (t % 20 == 9) { g_told = 0; for (i = 0; i < houses(); i++) if (stands(B(i)) && holds(B(i)) == me() && (s16)M16(B(i) + 0xf8) > 0) g_told = 1; sieges(); if (t % 100 == 9) keep(); }
}
/* ---- on the map ---- */
int claim_edge(int x, int y) { int p, i; for (p = 0; p < 4; p++) for (i = 0; i < g_n[p]; i++) { int a = abs(g_claim[p][i].x - x), b = abs(g_claim[p][i].y - y); if (max(a, b) == REACH) return p; } return -1; }     /* for the minimap */
void claim_draw(void) {                               /* posts along the border, in the colours of the owner */
    int p, i, k, w = (int)M32(0x4585d4), h = (int)M32(0x4585d8); for (p = 0; p < 4; p++) for (i = 0; i < g_n[p]; i++) for (k = -REACH; k <= REACH; k += 2) { Claim *c = &g_claim[p][i]; int s; for (s = 0; s < 4; s++) { int x = s < 2 ? c->x + k : c->x + (s == 2 ? -REACH : REACH), y = s < 2 ? c->y + (s ? REACH : -REACH) : c->y + k; if (s > 1 && abs(k) == REACH) continue; if (x < 0 || y < 0 || x >= w || y >= h || !M8(M32(0x4585ec) + y * w + x)) continue; ui_post(x * 32 + 16 - (int)M32(0x458484), y * 32 + 16 - (int)M32(0x458488), 0x49303c + 16 * p, abs(k) == REACH); } }
}
void claim_test(int what) {                           /* test scripts: 1 the chosen agent lays a claim at once, 2 every envoy of the others does, 3 the claims */
    int i, p; if (what < 3) for (i = 0; i < units(); i++) if (lives(U(i)) && (s16)M16(U(i) + 0x264) == 12 && (own(U(i)) == me()) == (what == 1)) claim_lay(U(i));
    for (p = 0; p < 4; p++) { LOG("claim: army %d %s, %d claims, force +%d, harm -%d, trust %d, trade %d, deal %d", p, army_company(p) ? "company" : "country", g_n[p], claim_force(p), claim_shield(p), claim_trust(p), claim_trade(p), claim_deal(p)); for (i = 0; i < g_n[p]; i++) LOG("claim: at %d,%d", g_claim[p][i].x, g_claim[p][i].y); }
}
