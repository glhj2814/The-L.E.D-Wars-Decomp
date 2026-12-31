/* The price of mercenaries in War of Attrition. Soldiers of a country have a loyalty, 0 to 100, in bytes of UnitExtra that the game does not use. Who fights for money has none: he only
   remembers how often in a row he was paid and how many paydays were missed. Whoever pays on time keeps his men from taking another contract; after too many missed paydays they go over to an enemy or leave the war. A group that offers its service can be talked to about its price: the war,
   the employer's name and how far the group can be trusted decide what it asks and what it accepts, and who pays less than was asked gets men who are quicker to leave. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#define MAXU 4096
#define LOYAL 0x4c00
#define LINES 8
static int g_rate[4], g_restless[4], g_rely, g_refused, g_up, g_page; static u32 g_since, g_gone, g_told, g_said; static char g_word[160];
static struct { int pct; char s[60]; } g_why[LINES]; static int g_whys;
static const char *const g_rank[4] = {"Privates", "Corporals", "Sergeants", "Captains"}, *const g_pay[3] = {"Pay: half", "Pay: normal", "Pay: double"};
static int me(void) { return (int)M32(0x4585b4); } static int units(void) { return min((int)M32(0x4585fc), MAXU); } static u32 U(int i) { return M32(0x4585f8) + i * 0x266; } static int own(u32 u) { return (s16)M16(u + 0x212); }
static int lives(u32 u) { return !(M8(u + 0x21c) & 2) && !M16(M32(u + 0x1c) + 0x10); }
int hire_firm(u32 u) { int p = own(u); return !lead_kind(u) && p >= 0 && p < 4 && !army_rebel(p) && (spy_is_hired(u) || (army_mix(p) ? M16(M32(u + 0x1c) + 0x26) * 37 % 100 < army_mix(p) : army_company(p))); }     /* he fights for money */
/* The pay record of a mercenary, in the same place: 0x5900 | missed paydays << 5 | paydays in a row. How sure his employer can be of him follows from it */
#define PAID 0x5900
static int paid(u32 u) { int k = M16(M32(u + 0x1c) + 0x44); return (k & 0xff00) == PAID ? k & 31 : 2; }
static int missed(u32 u) { int k = M16(M32(u + 0x1c) + 0x44); return (k & 0xff00) == PAID ? k >> 5 & 7 : 0; }
static void record(u32 u, int row, int miss) { M16(M32(u + 0x1c) + 0x44) = (u16)(PAID | min(max(miss, 0), 7) << 5 | min(max(row, 0), 31)); }
int hire_loyal(u32 u) { if (hire_firm(u)) return min(max(min(45 + 5 * paid(u), 95) - 20 * missed(u), 0), 95); { int k = M16(M32(u + 0x1c) + 0x44); return (k & 0xff00) == LOYAL ? min(k & 255, 100) : 70; } }
static int g_must;     /* a test: the zealot goes */
/* A zealot: loyalty 100, which nobody reaches step by step. A few of the devoted become one. He fights hardest and never wavers, but when he rebels all who stand near him follow */
#define ZEAL 100
#define FOLLOW 12                                     /* so many go along with each */
int hire_zealot(u32 u) { return M16(M32(u + 0x1c) + 0x44) == (LOYAL | ZEAL); }
int hire_zealots(int p) { int i, n = 0; for (i = 0; i < units(); i++) n += own(U(i)) == p && lives(U(i)) && hire_zealot(U(i)); return n; }
void hire_sign(u32 u, int l) { if (hire_firm(u)) record(u, (l - 45) / 5, l < 35); else hire_set(u, l); }     /* a new employer: who paid well has some credit, who beat the price down has none */
void hire_set(u32 u, int l) { if (hire_firm(u) || hire_zealot(u) && l > 60) return; M16(M32(u + 0x1c) + 0x44) = (u16)(LOYAL | min(max(l, 0), ZEAL - 1)); }
void hire_ordain(u32 u) { if (!hire_zealot(u)) M16(M32(u + 0x1c) + 0x44) = LOYAL | ZEAL; }
static void ordain(u32 u) { M16(M32(u + 0x1c) + 0x44) = LOYAL | ZEAL; }
static int rival(int p) { int q, h = 0; for (q = 0; q < 4; q++) if (q != p && spy_enemy(p, q)) h = max(h, pact_size(q)); return h; }     /* the strongest enemy */
static int richest(int p) { int q, b = -1; for (q = 0; q < 4; q++) if (q != p && spy_enemy(p, q) && !army_rebel(q) && (b < 0 || pact_stock(q, 0) > pact_stock(b, 0))) b = q; return b; }
static int war(int p) { int h = rival(p), s = pact_size(p); return h && s * 10 < h * 7 ? -1 : s * 10 > h * 13 ? 1 : 0; }     /* 1: he is winning, -1: losing */
/* Exceptionally loyal soldiers, 90 and more: a quarter more damage, a fifth less harm. When their side is losing they are the ones who go on alone, as rebels. The game has room
   for eight players and War of Attrition uses four: the rebels are player 5 to 8, 4 + the army they come from, whose name reads "Rebels", so a saved game keeps them */
int hire_devoted(u32 u) { if (hire_firm(u)) return 0; int k = M16(M32(u + 0x1c) + 0x44); return (k & 0xff00) == LOYAL ? (k & 255) >= 90 : 0; }
int hire_zeal(u32 u) { if (hire_firm(u)) return 100; int k = M16(M32(u + 0x1c) + 0x44); if ((k & 0xff00) != LOYAL) return 100; k = min(k & 255, 100); return k == ZEAL ? faith_lost(own(u)) ? 100 : 145 : k >= 90 ? 125 : k >= 70 ? 100 + (k - 70) / 2 : 100 - (70 - k) / 5; }     /* per cent: the damage he does. The more loyal the harder he fights */
/* How loyal the player wants his troops: a goal that they come nearer to every minute. Everything else that moves loyalty goes on. It stands in his buildings, +0x58, for saved games */
#define GOAL 0x4700
static const char *const g_level[4] = {"Loyalty: Natural", "Loyalty: Low", "Loyalty: High", "Loyalty: Extreme"}; static const u8 g_goal[4] = {0, 35, 80, 96}; static int g_want = -1;
static void keep(void) { int i; for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if ((s16)M16(b + 0x92) == me()) M16(b + 0x58) = (u16)(GOAL | g_want); } }
static int want(void) { int i; if (g_want < 0 && g_netwar && !war_ruling()) return 0; if (g_want < 0) { g_want = 0; for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if ((s16)M16(b + 0x92) == me() && !(M8(b + 0xc8) & 2) && (M16(b + 0x58) & 0xff00) == GOAL) { g_want = M8(b + 0x58) & 3; break; } } } return g_want; }
const char *hire_level(void) { return g_level[want()]; }
static void drill(int by) {                           /* the player's troops come so much nearer to it; not who fights for money */
    int i, g = g_goal[want()]; if (!g) return; for (i = 0; i < units(); i++) { u32 u = U(i); int l, d, m, e; if (!lives(u) || own(u) != me() || hire_zealot(u) || hire_firm(u)) continue; l = hire_loyal(u); d = by; m = g > 80 ? 24 : 16; e = g - M16(M32(u + 0x1c) + 0x26) * 7 % m + (g < 50 ? m : 0); if (abs(l - e) > 1) hire_set(u, l < e ? min(l + d, e) : max(l - d, e)); }     /* e: every man has his own limit, so Extreme makes fanatics of one in three */
}
int hire_rebels(int p); int hire_count(int p) { int i, n = 0; for (i = 0; i < units(); i++) n += own(U(i)) == p && lives(U(i)) && hire_devoted(U(i)); return n; }
static u32 g_truce[4];
static void ready(void); static void fresh(void) { ready(); want(); }
void hire_mine(void) { g_rely = g_refused = g_up = g_page = 0; g_since = g_gone = g_said = 0; g_want = -1; g_word[0] = 0; MINE(g_rely); MINE(g_refused); MINE(g_up); MINE(g_since); MINE(g_gone); MINE(g_want); VIEW(g_page); VIEW(g_said); VIEW(g_word); }
void hire_frame(void) { int p, i; u32 t = M32(0x4585cc); if (g_netwar) war_each(fresh); for (p = 0; p < 4; p++) if (g_truce[p] && (t >= g_truce[p] || t + 600 < g_truce[p])) { g_truce[p] = 0; if (!hire_rebels(4 + p)) continue; M16(0x477288 + (4 + p) * 0x8e + 0x8a) &= ~(1 << p); M16(0x477288 + p * 0x8e + 0x8a) &= ~(16 << p); for (i = 0; i < units(); i++) if (own(U(i)) == 4 + p) M16(M32(U(i) + 0x1c) + 0x24) = M16(0x477288 + (4 + p) * 0x8e + 0x8a); LOG("hire: the rebels of player %d spare nobody now", 4 + p); } }
#define REC(p) (0x477288 + (p) * 0x8e)
int hire_rebels(int p) { return p > 3 && p < 8 && !strcmp((char *)MEM(REC(p) + 0x58), "Rebels"); }
int hire_rise(int p, int most) {                      /* the devoted of army p leave it; how many */
    static u8 go[MAXU]; int i, k, q, n = 0, z = 0, all = 0, r = 4 + p; char b[160]; memset(go, 0, sizeof go); 
    #define CAN(U) (lives(U) && own(U) == p && (s16)M16((U) + 0x1ea) > 0 && !(M8((U) + 0x210) & 0x13) && !lead_kind(U) && (s16)M16((U) + 0x264) != 12)
    for (i = 0; i < units(); i++) { u32 u = U(i); all += lives(u) && own(u) == p; if (!CAN(u) || !hire_devoted(u)) continue; if (hire_zealot(u)) { if (!g_must && war_any(100) >= 25) continue; go[i] = 2; z++; n++; }     /* he is harder to turn: three of four stay */ else if (n < most) { go[i] = 1; n++; } } if (n < 4 && !z) return 0;
    for (i = 0; i < units(); i++) if (go[i] == 2) for (k = 0; k < FOLLOW && n < all * 2 / 3; k++) { int j, best = -1, d = 20 * 32, e; u32 v = U(i); for (j = 0; j < units(); j++) { u32 u = U(j); if (go[j] || !CAN(u) || spy_is_hired(u)) continue; e = max(abs((s16)M16(u + 0x222) - (s16)M16(v + 0x222)), abs((s16)M16(u + 0x224) - (s16)M16(v + 0x224))); if (e < d) { d = e; best = j; } } if (best < 0) break; go[best] = 3; n++; }     /* his followers: troops and vehicles, however loyal they were */
     for (q = 0; q < 4; q++) if (!M32(REC(r) + 0x64 + 4 * q)) return 0;     /* lists of what he can build: the original makes them for all eight */
    if (!hire_rebels(r)) { memset(MEM(REC(r)), 0, 0x58); memset(MEM(REC(r) + 0x74), 0, 0x1a); M32(REC(r)) = 1; strcpy((char *)MEM(REC(r) + 0x58), "Rebels"); } M16(REC(r) + 0x88) = M16(REC(r) + 0x8c) = 1; M16(REC(r) + 0x8a) = (u16)(1 << r); for (q = 0; q < 8; q++) if (q != r) M16(REC(q) + 0x8a) &= ~(1 << r); M16(REC(r) + 0x8a) |= 1 << p; M16(REC(p) + 0x8a) |= 1 << r; g_truce[p] = M32(0x4585cc) + 600; faith_split(p, r);     /* nobody shoots at his comrades of yesterday while they march off */
    for (n = i = 0; i < units(); i++) { u32 u = U(i); if (!go[i] || !CAN(u) || !spy_join(u, r)) continue; if (go[i] == 2) ordain(u); else hire_set(u, go[i] == 1 ? 96 : 75); n++; }
    LOG("hire: %d devoted soldiers of army %d go on as rebels, player %d, led by %d zealots", n, p, r, z); if (n && z) { if (p == me()) sprintf(b, "A zealot leads %d of your troops and vehicles into rebellion", n); else sprintf(b, "A zealot leads %d troops and vehicles of %s into rebellion", n, pact_name(p)); notice(b); } else if (n) { sprintf(b, p == me() ? "%d of your most loyal soldiers leave you as rebels" : "%d loyal soldiers of %s fight on as rebels", n, pact_name(p)); notice(b); } return n;
}
void hire_hearts(int p) {                             /* once a minute: how loyal are those who do not fight for money, and who has had enough of losing */
    int i, w = war(p), n; if (p < 0 || p > 3 || army_zealot(p)) return;     /* zealots among themselves never waver */ for (i = 0; i < units(); i++) { u32 u = U(i); int l; if (!lives(u) || own(u) != p || hire_firm(u)) continue; l = hire_loyal(u); if ((M16(M32(u + 0x1c) + 0x44) & 0xff00) != LOYAL) l = war_any(100) < 8 ? 92 : 40 + war_any(45); hire_set(u, l + 2 * rank_of(u) + (w > 0 ? 2 : w < 0 && l < 70 ? -3 : 0)); }
    if (war_man(p)) { int k = war_as(p); drill(6); keep(); war_as(k); }
    { int z = hire_zealots(p), top = pact_size(p) / 15 + 1; for (i = 0; i < units() && z < top; i++) { u32 u = U(i); if (!lives(u) || own(u) != p || !hire_devoted(u) || hire_zealot(u) || (s16)M16(u + 0x1ea) <= 0 || war_any(100) >= 5 + faith(p)) continue; ordain(u); z++; LOG("hire: a zealot in army %d, %d now", p, z); if (p == me()) notice("One of your troops has become a zealot. He fights hardest, and others listen to him"); } }
    { static int dry[4]; int led = pact_stock(p, 0); char b[140]; if (led >= 800) dry[p] = 0; else if (!dry[p]) { dry[p] = 1; if (p == me()) strcpy(b, "You are running out of LED. Send your harvesters to the fields"); else sprintf(b, "%s is running out of LED", pact_name(p)); LOG("hire: army %d runs out of LED", p); if (intel_knows(p)) notice(b); } }     /* what every war is about */
    n = hire_count(p); LOG("hire: army %d has %d devoted soldiers", p, n); if (!army_rebel(p) && (n - hire_zealots(p) > 3 || (n && pact_failing(p) && !war_any(4))) && w < 0 && (pact_worn(p) < 65 || pact_failing(p)) && war_any(100) < (pact_failing(p) ? 60 : 30) + min(n * 60 / max(pact_size(p), 1), 30)) hire_rise(p, max(n * 2 / 3, 4));
}
int hire_wage(u32 u) { int r = rank_of(u); return (own(u) < 4 && army_guild(own(u)) ? 3 : 2) * (assassin(u) ? 100 : spy_is_hired(u) ? 10 + 10 * r : 2 + 2 * r) * (g_rate[own(u) & 3] == 0 ? 1 : g_rate[own(u) & 3] == 1 ? 2 : 4) / 4; }     /* every minute; the higher the rank the more */
static int count(int p, int *mean, int *risk, int *wages) { int i, n = 0, sum = 0; *risk = *wages = 0; for (i = 0; i < units(); i++) { u32 u = U(i); int l; if (!lives(u) || own(u) != p || !hire_firm(u)) continue; n++; sum += l = hire_loyal(u); *risk += missed(u) > 0; *wages += hire_wage(u); } *mean = n ? sum / n : 70; return n; }
static int worst(int p) { int i, m = 0; for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == p && hire_firm(U(i))) m = max(m, missed(U(i))); return m; }
static int row(int p) { int i, n = 0, s = 0; for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == p && hire_firm(U(i))) { n++; s += paid(U(i)); } return n ? s / n : 0; }     /* on average */
static void why(int *all, int pct, const char *s) { if (!pct || g_whys >= LINES) return; *all += pct; g_why[g_whys].pct = pct; strcpy(g_why[g_whys++].s, s); }
int hire_ask(int p) {                                 /* what the next five want from army p */
    int all = 100, w = war(p), q = richest(p), t = pact_treason(p), mean, risk, pay, n = count(p, &mean, &risk, &pay), y = war_man(p) ? OF(p, g_rely) : 55; g_whys = 0;
    why(&all, (y - 55) / 2, y > 55 ? "They have a good name" : "Few would trust them"); why(&all, w < 0 ? 30 : w > 0 ? -15 : 0, w < 0 ? "You are losing the war" : "You are winning the war");
    why(&all, spy_unpaid(p) ? 30 : 0, "You have missed a payday"); why(&all, min(10 * t, 30), "You have broken your word before"); why(&all, q >= 0 && pact_stock(q, 0) > pact_stock(p, 0) * 3 / 2 ? 10 : 0, "Somebody else may pay more");
    if (n > 2) why(&all, mean >= 78 ? -10 : mean < 40 ? 15 : 0, mean >= 78 ? "Your mercenaries speak well of you" : "Your mercenaries complain about you"); if (war_man(p)) why(&all, OF(p, g_up), "You offered too little"); why(&all, claim_deal(p) ? -25 : 0, "Your lawyer has an agreement"); return max(spy_price() * all / 100 / 50 * 50, 1000);
}
static int luck(int d) { int p = me(), w = war(p); return min(max(100 - 2 * d + 15 * w - 5 * (w < 0) - 25 * (spy_unpaid(p) != 0) - 5 * min(pact_treason(p), 3) + (g_rely < 45 ? 15 : g_rely > 70 ? -10 : 0) - 10 * g_refused, 5), 95); }     /* per cent: they accept d per cent less */
static void next(void) { g_rely = 20 + war_any(71); g_refused = g_up = 0; g_since = M32(0x4585cc); }
void hire_new_map(void) { int p; g_want = -1; for (p = 0; p < 4; p++) g_truce[p] = 1; /* a saved game: over */ for (p = 0; p < 4; p++) g_rate[p] = 1; memset(g_restless, 0, sizeof g_restless); g_rely = 0; g_refused = g_up = g_page = 0; g_since = g_gone = g_told = g_said = 0; g_word[0] = 0; }
static void ready(void) { u32 t = M32(0x4585cc); if (g_netwar && !war_ruling()) return;     /* chance only within a step */ if (!g_rely || t < g_since || ((g_netwar || !g_page) && t - g_since > 3600)) next(); }
static void say(const char *s) { snprintf(g_word, sizeof g_word, "%s", s); g_said = M32(0x4585cc); if (!g_page) notice(s); LOG("hire: %s", s); }
static void take(int d) {                             /* the player pays d per cent less than they ask, or more when d < 0 */
    int m = me(), ask, n, led, l; char b[160]; ready(); if (M32(0x4585cc) < g_gone) { say("They have left. Others will come by in a minute"); return; } ask = hire_ask(m); led = ask * (100 - d) / 100 / 50 * 50; l = g_rely - (d > 0 ? d * 3 / 5 : d * 3 / 5);
    if (d > 0 && pact_stock(m, 0) >= led && war_any(100) >= luck(d)) { g_refused++; g_up += 5; if (g_refused > 2) { g_gone = M32(0x4585cc) + 1200; next(); say("They have heard enough and leave. Others will come by in a minute"); } else say("They refuse, and now they ask for more"); return; }
    n = spy_mercs(m, led, l); if (!n) { sprintf(b, "Five mercenaries join you for %d LED. %s", led, l >= 70 ? "They trust you to pay" : l >= 40 ? "Pay them on time" : "Keep an eye on them"); next(); say(b); return; }
    say(n == 1 ? "You cannot pay that many LED" : n == 2 ? "Mercenaries report at a barracks. You have none, or no room beside it" : n == 3 ? "You have hired enough mercenaries" : "Your whole company fights for money already");
}
static int bonus(int p, int pay) { int i, sum = 0; for (i = 0; i < units(); i++) { u32 u = U(i); if (!lives(u) || own(u) != p || !hire_firm(u)) continue; sum += (spy_is_hired(u) ? 40 : 10) * (rank_of(u) + 1); if (pay) record(u, paid(u) + 3, missed(u) - 1); } return sum; }
void hire_do(int what, int n) {                       /* 1 pay what they ask, 2 and 3 offer less, 4 pay more, 5 a bonus, 6 the wages, 7 open or close the page; 8 and 9 for test scripts: how loyal all are, rebels */
    int m = me(), i, sum; char b[120]; if (g_netwar && what != 7 && !war_acting()) { war_send(TO_HIRE, what, 0); return; }
    switch (what) {
    case 1: take(0); break; case 2: take(20); break; case 3: take(35); break; case 4: take(-25); break;
    case 5: sum = bonus(m, 0); if (!sum) say("You have no mercenaries"); else if (!pact_pay(m, sum)) say("You cannot pay that many LED"); else { bonus(m, 1); sprintf(b, "Your mercenaries thank you for %d LED", sum); say(b); } break;
    case 6: g_rate[m] = (g_rate[m] + 1) % 3; say(g_rate[m] == 0 ? "Half pay. For your mercenaries two such paydays are a missed one" : g_rate[m] == 1 ? "Your mercenaries get their normal pay" : "Double pay. Every payday counts twice for you"); break;
    case 7: g_page = !g_page; g_word[0] = 0; if (g_page) ready(); break;
    case 10: if (army_company(m) && !army_mix(m)) { say("Mercenaries have no loyalty. Pay them on time"); break; } g_want = (want() + 1) % 4; keep(); say(!g_want ? "Your troops are as loyal as the war makes them" : g_want == 1 ? "Low loyalty: in time they fight with less zeal, but hardly anyone rebels" : g_want == 2 ? "High loyalty: in time they fight harder" : "Extreme loyalty: many turn into fanatics, and into rebels if you lose"); break;
    case 8: if (getenv("LEDWARS_SCRIPT")) for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == m) hire_sign(U(i), n); break;
    case 12: i = debt_pay(m); if (!i) say("You have no LED to pay with"); else { char t[80]; if (debt_of(m)) sprintf(t, "You pay %d LED. You still owe %d", i, debt_of(m)); else strcpy(t, "Your debts are paid"); say(t); } break;
    case 11: if (getenv("LEDWARS_SCRIPT")) for (i = sum = 0; i < units() && sum < (n < 4 ? 1 : 24); i++) if (lives(U(i)) && own(U(i)) == (n & 3) && !hire_zealot(U(i)) && (s16)M16(U(i) + 0x1ea) > 0) { ordain(U(i)); sum++; if (n < 4) { g_must = 1; LOG("hire: test, %d rebels", hire_rise(n, 4)); g_must = 0; } } break;     /* one zealot rebels */
    case 9: if (getenv("LEDWARS_SCRIPT")) { for (i = sum = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == n && sum++ < 40) hire_set(U(i), 95); hire_rise(n & 3, 30); } break;
    }
}
int hire_need(int p) { int i, pay = 0, firm = army_company(p) && !army_mix(p); for (i = 0; i < units(); i++) { u32 u = U(i); if (!lives(u) || own(u) != p) continue; pay += firm || hire_firm(u) ? hire_wage(u) : 3 * rank_of(u); } return pay; }     /* what the next payday will cost */
void hire_minute(int p, int paid_) {                   /* after payday */
    int i, n, mean, risk, pay, q = richest(p), gone = 0, left = 0, most, even = M32(0x4585cc) / 1200 & 1; char b[160]; n = count(p, &mean, &risk, &pay); most = max(n / 4, 3);
    for (i = 0; i < units(); i++) { u32 u = U(i); int m, k; if (!lives(u) || own(u) != p || !hire_firm(u) || !on_foot(u)) continue;     /* soldiers walk away; vehicles belong to the army, and only its creditors take them: debt.c */
        if (!paid_) record(u, 0, missed(u) + 1); else if (g_rate[p] == 0) record(u, paid(u), missed(u) + even); else record(u, paid(u) + g_rate[p], missed(u) - 1);     /* two half paydays are a missed one, double pay counts twice */
        m = missed(u); k = m < 3 ? 0 : m == 3 ? 20 : m == 4 ? 40 : 70; if (!k || gone + left >= most || M8(u + 0x210) & 0x11 || war_any(100) >= k) continue;
        if (q >= 0 && war_any(100) < 60 && spy_over(u, q)) gone++; else { LOG("hire: unit %d of army %d leaves the war after %d missed paydays", i, p, m); game(0x43822c, u, 0, 0, 0); left++; } }
    if (gone + left) { LOG("hire: army %d has not paid: %d mercenaries go over to army %d, %d leave the war", p, gone, q, left); if (p == me()) { if (gone) sprintf(b, "Too many missed paydays. %d mercenaries join %s, %d leave the war", gone, pact_name(q), left); else sprintf(b, "Too many missed paydays. %d of your mercenaries leave the war", left); notice(b); } else if (gone && q == me()) { sprintf(b, "%s cannot pay. %d of its mercenaries come over to you", pact_name(p), gone); notice(b); } }
    n = count(p, &mean, &risk, &pay); if (n) LOG("hire: army %d has %d mercenaries, loyalty %d, %d at risk, wages %d, rate %d", p, n, mean, risk, pay, g_rate[p]);
    if (war_cpu(p)) g_rate[p] = pact_stock(p, 0) < 800 ? 0 : mean < 50 && pact_stock(p, 0) > 6000 ? 2 : 1;     /* the computer */
    else if (p == me() && n && !gone && !left && risk * 4 > n && (!g_told || M32(0x4585cc) - g_told > 2400)) { g_told = M32(0x4585cc); notice("Your mercenaries wait for their pay. Press A to talk about it"); }
}
int hire_page(void) { return g_page; }
static int button(int x, int *at, int y, const char *s) { int w = ui_width(s) + 20, over = ui_button(x + *at, y, w, s); *at += w + 8; return over; }
int hire_height(void) { int c = army_band(me()) != 0; if (!c) { ready(); hire_ask(me()); } return (c ? 0 : 98 + 16 * g_whys) + 190 + (debt_of(me()) ? 24 : 0); }
void hire_draw(int x, int y, int w, int click) {      /* the page inside the panel of alliances */
    int m = me(), at = 0, c = army_band(m) != 0, ask, mean, risk, pay, n, hit = 0, i, Y = y + 40; char b[160]; const char *s; if (g_said && M32(0x4585cc) - g_said > 400) g_word[0] = 0;
    ui_text(x + 28, y + 16, 1, "Mercenaries"); sprintf(b, "You have %d LED", pact_stock(m, 0)); ui_text(x + w - 28 - ui_width(b), y + 16, 3, b);
    if (!c) {
        ask = hire_ask(m); i = spy_fame_rank(); if (M32(0x4585cc) < g_gone) ui_text(x + 28, Y, 4, "Nobody offers his service now. Others will come by in a minute"); else { sprintf(b, "Five %s ask for %d LED. %s", g_rank[i], ask, g_rely > 70 ? "They keep their word" : g_rely >= 45 ? "They fight for their pay" : "They sell themselves to anyone"); ui_text(x + 28, Y, 3, b); }
        for (Y += 18, i = 0; i < g_whys; i++, Y += 16) { sprintf(b, "%s: %s %d per cent", g_why[i].s, g_why[i].pct > 0 ? "up" : "down", abs(g_why[i].pct)); ui_text(x + 44, Y, g_why[i].pct > 0 ? 4 : 2, b); } Y += 4;
        #define LESS(D) (ask * (100 - (D)) / 100 / 50 * 50)
        sprintf(b, "Pay %d", ask); if (button(x + 28, &at, Y, b)) hit = 1; sprintf(b, "Offer %d", LESS(20)); if (button(x + 28, &at, Y, b)) hit = 2; sprintf(b, "Offer %d", LESS(35)); if (button(x + 28, &at, Y, b)) hit = 3; sprintf(b, "Pay %d", LESS(-25)); if (button(x + 28, &at, Y, b)) hit = 4; Y += 24;
        #define CHANCE(D) (luck(D) >= 65 ? "good" : luck(D) >= 35 ? "fair" : "poor")
        sprintf(b, "Chance for %d: %s, for %d: %s. Who gets less is quicker to betray you, who gets more is slower.", LESS(20), CHANCE(20), LESS(35), CHANCE(35)); ui_flow(x + 28, Y, w - 56, b); Y += 36;
    }
    n = count(m, &mean, &risk, &pay); s = mean >= 70 ? "They trust you to pay" : mean >= 50 ? "They expect their pay" : mean >= 30 ? "They lose patience" : "They are ready to leave"; sprintf(b, "In your service: %d. Paid %d times in a row. %s", n, row(m), s); if (!n) strcpy(b, "In your service: nobody"); ui_text(x + 28, Y, 3, b); Y += 18;
    sprintf(b, "Unpaid: %d. Missed paydays: %d. Wages: %d LED a minute", risk, worst(m), pay); ui_text(x + 28, Y, risk ? 4 : 2, b); Y += 22; at = 0; sprintf(b, "Bonus: %d LED", bonus(m, 0)); if (button(x + 28, &at, Y, b)) hit = 5; if (button(x + 28, &at, Y, g_pay[g_rate[m]])) hit = 6; if (button(x + 28, &at, Y, "Back")) hit = 7;
    if (debt_of(m)) { Y += 24; at = 0; sprintf(b, "Pay your debt: %d LED", debt_of(m)); if (button(x + 28, &at, Y, b)) hit = 12; }
    Y += 28; if (g_word[0]) ui_flow(x + 28, Y, w - 56, g_word); if (hit && click) hire_do(hit, 0);
}
