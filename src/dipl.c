/* What only a diplomat can do, in War of Attrition (spy.c moves him, this file is about what he brings home):
     Cease-fire          two minutes in which neither side hurts the other. Shots that soldiers fire of their own accord do nothing; who orders an attack breaks his word, and all remember it.
     Prisoner exchange   up to four of the soldiers that each side has lost come home.
     Embargo             for three minutes nobody trades with that army: its extra income (econ.c) falls by two fifths and every load brings a sixth less.
   And soldiers who stand near him cannot be bribed and do not change sides. Countries, zealots and state companies have diplomats. None of it is kept in a saved game. */
#include "settings.h"
#include "tutorial.h"
#define TRUCE 2400
#define EMBARGO 3600
#define WAIT 3600                                     /* between two exchanges */
static u32 g_until[4][4], g_closed[4], g_next[4]; static int g_dead[4];
static int me(void) { return (int)M32(0x4585b4); } static int ok(int p) { return p >= 0 && p < 4; }
static u32 now_(void) { return M32(0x4585cc); }
void dipl_new_map(void) { memset(g_until, 0, sizeof g_until); memset(g_closed, 0, sizeof g_closed); memset(g_next, 0, sizeof g_next); memset(g_dead, 0, sizeof g_dead); }
int dipl_can(int p) { return !army_rebel(p) && (!army_company(p) || army_mix(p)); }
int dipl_truce(int p, int q) { return ok(p) && ok(q) && p != q && now_() < g_until[p][q] ? (int)(g_until[p][q] - now_()) : 0; }     /* ticks that are left */
int dipl_embargo(int p) { return ok(p) && now_() < g_closed[p] ? (int)(g_closed[p] - now_()) : 0; }
void dipl_lost(int p) { if (ok(p)) g_dead[p]++; }     /* a soldier on foot has fallen */
int dipl_meant(u32 a) { int p = (s16)M16(a + 0x212); return p == me() && M32(0x477288 + p * 0x8e) != 1 && !M8(M32(a + 0x1c) + 0x14) && (M16(a + 0x200) == 2 || M16(a + 0x200) == 11); }     /* the player has ordered it. The computer keeps its word */
static void cease(int p, int q) { int i; for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266, k = M16(u + 0x200); int t = (s16)M16(u + 0x248), h = (s16)M16(u + 0x202), o = -1; if ((s16)M16(u + 0x212) != p || M8(u + 0x21c) & 2) continue;
    if (k == 11 && h >= 0 && h < (int)M32(0x4586bc)) o = (s16)M16(M32(0x4586b8) + h * 0x114 + 0x92); else if (t >= 0 && t < (int)M32(0x4585fc)) o = (s16)M16(M32(0x4585f8) + t * 0x266 + 0x212); if (o == q) { M16(u + 0x248) = 0xffff; game(0x437e14, u, 0, 0, 0); } } }
void dipl_agree(int p, int q) {                       /* both sides hold their fire */
    char b[160]; if (!ok(p) || !ok(q)) return; g_until[p][q] = g_until[q][p] = now_() + TRUCE; war_hurt(p, q, -20); war_hurt(q, p, -20); cease(p, q); cease(q, p); LOG("dipl: cease-fire of army %d and army %d", p, q);
    if (p != me() || M32(0x477288 + p * 0x8e) == 1) ai_new_plan(p); if (q != me() || M32(0x477288 + q * 0x8e) == 1) ai_new_plan(q);
    if (p == me() || q == me()) { sprintf(b, "Cease-fire with %s for two minutes. Who attacks first breaks his word", pact_name(p == me() ? q : p)); pact_news(b); }
}
void dipl_break(int p, int q) {                       /* army p attacks all the same */
    int r; char b[160]; if (!dipl_truce(p, q)) return; g_until[p][q] = g_until[q][p] = 0; war_hurt(q, p, 120); for (r = 0; r < 4; r++) if (r != p && r != q) war_hurt(r, p, 40); LOG("dipl: army %d breaks the cease-fire with army %d", p, q);
    if (p == me()) sprintf(b, "You have broken the cease-fire with %s. Nobody will forget it soon", pact_name(q)); else if (q == me()) sprintf(b, "%s has broken the cease-fire", pact_name(p)); else return; pact_news(b);
}
static int home(int p, int n) {                       /* n soldiers report at a barracks */
    int i, k = 0; u32 b = 0; for (i = 0; i < (int)M32(0x4586bc); i++) { u32 h = M32(0x4586b8) + i * 0x114; int t = (s16)M16(h + 0xde); if (!(M8(h + 0xc8) & 2) && (s16)M16(h + 0x92) == p && (s16)M16(h + 0xf8) < 1 && (!b || t == 5 || t == 9)) b = h; }
    for (i = 0; b && i < n; i++) k += spy_place(i & 1 ? 19 : 16, p, (s16)M16(b + 0xc4) / 32 + 2, (s16)M16(b + 0xc6) / 32 + 4); return k;
}
static int agrees(int q, int p) {                     /* per cent: army q wants to stop for a while */
    int k = 45 - war_grudge(q, p) / 5 + (pact_size(q) * 10 < pact_size(p) * 9 ? 25 : pact_size(q) * 10 > pact_size(p) * 14 ? -20 : 0) + (pact_worn(q) < 60 ? 15 : 0) - (war_kind(q) == 0 ? 15 : 0) + (int)(M32(0x45a35c + q * 0x308) != (u32)p) * 15;
    if (army_rebel(q) || (army_zealot(q) && army_company(p)) || (army_zealot(p) && army_company(q))) return 0; return min(max(k, 5), 90);
}
void dipl_act(int p, int q, int what) {               /* the diplomat of army p stands before army q. 0 cease-fire, 1 prisoners, 2 embargo */
    char b[200]; int n, m, mine = p == me(); if (!ok(p) || !ok(q)) return;
    if (what == 0) {
        if (dipl_truce(p, q)) return; if (pact_side(p) && pact_side(p) == pact_side(q)) { if (mine) pact_news("They are your friends already"); return; }
        if (q == me() && M32(0x477288 + q * 0x8e) != 1) { pact_truce(p); return; }
        if (war_any(100) < agrees(q, p)) dipl_agree(p, q); else { LOG("dipl: army %d refuses a cease-fire with army %d", q, p); if (mine) { sprintf(b, "%s refuses the cease-fire", pact_name(q)); pact_news(b); } }
    } else if (what == 1) {
        if (now_() < g_next[p]) { if (mine) pact_news("There was an exchange not long ago. Send him again later"); return; } n = min(g_dead[p] / 3, 4); m = min(g_dead[q] / 3, 4);
        if (!n || army_rebel(q)) { if (mine) { sprintf(b, n ? "%s talks to nobody" : "%s holds no prisoners of yours", pact_name(q)); pact_news(b); } return; }
        g_next[p] = now_() + WAIT; n = home(p, n); m = home(q, m); g_dead[p] = max(g_dead[p] - 3 * n, 0); g_dead[q] = max(g_dead[q] - 3 * m, 0); war_hurt(q, p, -30); war_hurt(p, q, -30); LOG("dipl: army %d gets %d prisoners back, army %d %d", p, n, q, m);
        if (mine) { sprintf(b, "%d of your soldiers come home, and %d of %s", n, m, pact_name(q)); pact_news(b); } else if (q == me()) { sprintf(b, "%s exchanges prisoners with you: %d of your soldiers come home", pact_name(p), m); pact_news(b); }
    } else {
        if (pact_side(p) && pact_side(p) == pact_side(q)) { if (mine) pact_news("He will not ruin your own friends"); return; } g_closed[q] = now_() + EMBARGO; war_hurt(q, p, 60); LOG("dipl: army %d gets an embargo against army %d", p, q);
        if (mine) { sprintf(b, "Embargo: for three minutes nobody trades with %s", pact_name(q)); pact_news(b); } else if (q == me()) { sprintf(b, "%s has talked everybody into an embargo against you, for three minutes", pact_name(p)); pact_news(b); }
    }
}
