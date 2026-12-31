/* Ways to win in War of Attrition. Destroying every enemy always wins; besides that every role has two goals of its own. What has to be held for some minutes is no secret: as soon as
   the time runs, the player's enemies turn on him. How many have fallen or been converted stands in four unused bytes behind the name of player 5, so saved games keep it.
   Before the war the player chooses in the briefing: every way, only war, only one of the goals of his role, or holding out for twenty minutes. The choice stands in the same four bytes. */
#include "settings.h"
#include "tutorial.h"
#define COUNT (0x477288 + 4 * 0x8e + 0x60)
enum { COUNTRY, COMPANY, BAND, ZEALOTS, REBELS = 7, MIXED, ROWS };
typedef struct { const char *name, *what, *won; int need, hold; } Goal;      /* hold: seconds */
static const Goal g_goal[ROWS][2] = {
    {{"Rule the fields", "Claim LED or oil fields, together with your allies, and hold them for three minutes", "Victory. The richest fields of the valley are yours by law.", 3, 180}, {"Unite the valley", "Make every army that is left your ally", "Victory. Your alliance has won the war.", 0, 0}},
    {{"Own the market", "Pile up 100000 LED and keep them for two minutes", "Victory. The LED market belongs to your company.", 100000, 120}, {"Win in court", "Let your lawyers claim three fields and hold them for three minutes", "Victory. The courts have given the valley to your company.", 3, 180}},
    {{"Become a corporation", "Own eight buildings and 30000 LED, and keep both for three minutes", "Victory. Your band is a corporation now, with LED enough to live for ever.", 8, 180}, {"Make a name", "Destroy 120 enemies", "Victory. Everybody in the valley fears the name of your band.", 120, 0}},
    {{"Restore the empire", "Own half of all buildings in the valley, at least eight, and hold them for three minutes", "Victory. The empire of your fathers stands again.", 50, 180}, {"Win their hearts", "Bring 50 enemies over to your cause", "Victory. The people of the valley follow you.", 50, 0}},
    /* wars that companies take part in are about the market, not about land or faith */
    {{"Corner the market", "Own two thirds of all LED in store in the valley, at least 40000, and keep it for two minutes", "Victory. Who wants to live longer buys from you now. There is nobody else left.", 66, 120}, {"Win in court", "Let your lawyers claim three fields and hold them for three minutes", "Victory. The courts have given the valley to your company.", 3, 180}},
    {{"Corner the market", "Own two thirds of all LED in store in the valley, at least 40000, and keep it for two minutes", "Victory. Who wants to live longer buys from you now. There is nobody else left.", 66, 120}, {"Ruin the rivals", "Raid, steal and burn until no rival has 2000 LED left, for one minute", "Victory. Your rivals are bankrupt. You buy what is left of them for nothing.", 0, 60}},
    {{"Break the monopoly", "Own more LED than all enemy companies together, claim fields, and hold both for three minutes", "Victory. The companies are broken. For once a country has the last word.", 3, 180}, {"Unite the valley", "Make every army that is left your ally", "Victory. Your alliance has won the war.", 0, 0}},
    /* rebels cannot win a battle of lines: they strike, vanish and live from what they take */
    {{"Bleed them white", "Destroy 90 enemies in raids and keep 25000 LED in your hideout for two minutes", "Victory. They have lost too much for too little. The columns turn round and go home.", 90, 120}, {"Raise the people", "Win 40 enemies over to your side", "Victory. There is nobody left who would fire at you.", 40, 0}},
    {{"Rule the fields", "Claim LED or oil fields, together with your allies, and hold them for three minutes", "Victory. Law and land are yours. The two were the same office all along.", 3, 180}, {"Own the market", "Pile up 100000 LED and keep them for two minutes", "Victory. The state is rich, and the state is you.", 100000, 120}}};
static const char *const g_watch[ROWS][2] = {[REBELS] = {"Keep the flame alive", "Victory. They could not put you down. The world has begun to call you by your name."}, [MIXED] = {"Stay solvent", "Victory. The state stands, the books are balanced, and the others are neither."}, [0] = {"Defend the nation", "Victory. Your country has stood its ground, and the others give up."}, {"Stay in business", "Victory. Your company has outlasted the war, and its rivals are ruined."}, {"Stay alive", "Victory. Nobody could wipe out your band. The valley leaves you alone."}, {"The long watch", "Victory. Your faithful have kept their watch over the nation, and the invaders go home."}};
/* The third way: what this war is about. Every cause of war has its own, by the three themes of the game: countries build empires and fight for all the reasons real wars have, companies climb
   over each other to the top, and mercenaries and zealots fight over what is right against whatever it takes. %s is the army on the other side of the quarrel */
enum { BORDER, OILMAN, EMPIRE, ARMS, RAZE, ROUT, STORE, LEAD, BUST, OUTSELL };
typedef struct { int kind; Goal g; } Scene;
static const Scene g_land[] = {
    {BORDER, {"Settle the border", "Claim two fields while %s holds none, for two minutes", "Victory. The border runs where you drew it.", 2, 120}},
    {OILMAN, {"Secure the oil", "Own two thirds of all oil in store, at least 30000, and keep it for two minutes", "Victory. The tanks of your nation are full, and the others walk.", 66, 120}},
    {EMPIRE, {"Build an empire", "Own three of five buildings in the valley, at least eight, and hold them for three minutes", "Victory. The valley is one country now, and it is yours.", 60, 180}},
    {ARMS, {"Win the arms race", "Keep an army twice as large as any enemy army for two minutes", "Victory. Nobody dares to fire another shot at your nation.", 200, 120}},
    {RAZE, {"Avenge the lost war", "Leave %s no more than three buildings", "Victory. The old defeat is paid back, stone by stone.", -3, 0}},
    {ROUT, {"Punish the traitors", "Leave %s fewer than eight units", "Victory. Whoever signs a treaty with you will keep it.", -7, 0}},
    {STORE, {"Feed the nation", "Bring 60000 LED into store and keep it for two minutes", "Victory. There will be no hunger this winter.", 60000, 120}},
    {LEAD, {"Found a new order", "Be first in LED, in buildings and in troops at once for two minutes", "Victory. The old order is gone. The new one bears your flag.", 3, 120}},
    {ROUT, {"Open the sea lanes", "Leave %s fewer than eight units", "Victory. Your ships sail wherever they like.", -7, 0}},
    {RAZE, {"Win a harbour", "Leave %s no more than three buildings", "Victory. Your country has its way to the sea.", -3, 0}}};
static const Scene g_firm[] = {
    {EMPIRE, {"Hostile takeover", "Own three of five buildings in the valley, at least eight, and hold them for three minutes", "Victory. The deal is closed. The owners said yes in the end.", 60, 180}},
    {BUST, {"Collect the penalty", "Leave %s fewer than 2000 LED for one minute", "Victory. The contract is settled, to the last crate.", -1999, 60}},
    {OILMAN, {"Break the oil ring", "Own two thirds of all oil in store, at least 30000, and keep it for two minutes", "Victory. From now on you set the price.", 66, 120}},
    {ROUT, {"Bury the secret", "Leave %s fewer than eight units", "Victory. Nobody is left who knows the formula, except you.", -7, 0}},
    {OUTSELL, {"Win the price war", "Own three times the LED of the richest rival, at least 40000, for two minutes", "Victory. The rivals sold below cost for too long. You did not.", 300, 120}}};
static const Scene g_top = {LEAD, {"Top of the ladder", "Be first in LED, in buildings and in troops at once for two minutes", "Victory. There is no rung above you any more.", 3, 120}},
    g_any = {BUST, {"Whatever it takes", "Raid and rob until %s has fewer than 2000 LED, for two minutes", "Victory. Their stores are empty and yours are full. Nobody asks how.", -1999, 120}}     /* a small army cannot be first in everything, but it can take everything */,
    g_right = {ROUT, {"Drive out the hirelings", "Leave %s fewer than eight units", "Victory. Those who sold every flag have left the land of those who love one.", -7, 0}},
    g_home = {RAZE, {"Take back the land", "Leave %s no more than three buildings", "Victory. Those who sold the land have none left. It is home again.", -3, 0}};
/* rebels: every reason to rise has its own end, in the order of war.c */
static const Scene g_rise[] = {
    {EMPIRE, {"Found the free state", "Own three of five buildings in the valley, at least eight, and hold them for three minutes", "Victory. A new flag flies over the valley, and it is yours.", 60, 180}},
    {STORE, {"Open the granaries", "Bring 60000 LED into store and keep it for two minutes", "Victory. Nobody in your country goes to bed hungry, for the first time in years.", 60000, 120}},
    {ROUT, {"End the war", "Leave %s fewer than eight units", "Victory. There is no army left that could be sent anywhere.", -7, 0}},
    {RAZE, {"Win back the land", "Leave %s no more than three buildings", "Victory. The contract burns, and the land belongs to those who stand on it.", -3, 0}},
    {LEAD, {"Seize the power", "Be first in LED, in buildings and in troops at once for two minutes", "Victory. The radio plays your march. In the barracks somebody hums another one.", 3, 120}},
    {BUST, {"Collect your wages", "Leave %s fewer than 2000 LED for one minute", "Victory. Paid in full, with interest.", -1999, 60}},
    {RAZE, {"Dig up the truth", "Leave %s no more than three buildings", "Victory. The mine is open, and forty names stand over its gate.", -3, 0}},
    {OUTSELL, {"Outsell the thieves", "Own three times the LED of the richest rival, at least 40000, for two minutes", "Victory. The whole world buys your harvester, from you.", 300, 120}},
    {EMPIRE, {"Buy them out", "Own three of five buildings in the valley, at least eight, and hold them for three minutes", "Victory. The other half of the board has signed. The pens were yours.", 60, 180}},
    {OILMAN, {"Take the wells", "Own two thirds of all oil in store, at least 30000, and keep it for two minutes", "Victory. The wells are yours, and the first thing you do is close the worst of them.", 66, 120}}};
static const Scene g_crush = {ROUT, {"Put down the rebellion", "Leave %s fewer than eight units", "Victory. The rebellion is over. What caused it is still there.", -7, 0}};
#define WATCH 1200                                     /* seconds */
enum { ALL, WAR, FIRST, SECOND, LAST, THIRD };
static int g_last[ROWS], g_page, g_won, g_been[3], g_ran[3]; static u32 g_tick, g_since[3];
static int me(void) { return (int)M32(0x4585b4); }
static int role(void) { int p = me(); return army_rebel(p) ? REBELS : army_mix(p) ? MIXED : army_zealot(p) ? ZEALOTS : army_band(p) ? BAND : army_company(p) ? COMPANY : COUNTRY; }
static int war_there(int p) { return M16(0x477288 + p * 0x8e + 0x8c) != 0; }     /* an army of this war, beaten or not */
enum { AGAINST_STATE = 4, AGAINST_FIRM, STATE_AGAINST_FIRM };
static int firm(int p) { return army_company(p) && !army_band(p); }
static int row(void) {                                /* which goals: a company against others, companies among themselves, a country against companies, or those of the role */
    int k, firms = 0, others = 0, r = role(); if (r > COMPANY) return r; for (k = 0; k < 4; k++) if (k != me() && war_there(k)) { if (firm(k)) firms++; else others++; } return r == COMPANY ? firms && !others ? AGAINST_FIRM : AGAINST_STATE : firms ? STATE_AGAINST_FIRM : r;
}
static int on(void) { return large_on() && !war_lesson() && !M32(0x4587d4) && M32(0x477288 + me() * 0x8e) != 1; }
static int counted(void) { u32 v = M32(COUNT); return v >> 24 == 0x47 ? (int)(v & 0x1fff) : 0; }     /* 13 bits, then 2 for the army on the other side and 5 for the cause of war */
static int cause(void) { u32 v = M32(COUNT); return v >> 24 == 0x47 ? (int)(v >> 15 & 31) - 1 : -1; }
static int choice(void) { u32 v = M32(COUNT); return v >> 24 == 0x47 ? (int)(v >> 20 & 15) : 0; }
static void choose(int c) { if (g_netwar) return; M32(COUNT) = 0x47000000u | (u32)c << 20 | (M32(COUNT) >> 24 == 0x47 ? M32(COUNT) & 0xfffff : 0); }
static int counts(int i) { int c = choice(); return c == ALL || c == (i == 2 ? THIRD : FIRST + i); }     /* does this goal win */
/* rebels need both numbers: 6 bits for who came over, 7 for who fell */
static int fallen(void) { return counted() >> 6; }
static void add(int n) { if (role() == REBELS) n = min(n, 63 - (counted() & 63)); M32(COUNT) = 0x47000000u | (u32)choice() << 20 | (M32(COUNT) >> 24 == 0x47 ? M32(COUNT) & 0xfe000 : 0) | (u32)min(counted() + n, 0x1fff); }
void goal_kill(int by, int of) { if (on() && by == me() && of != by && role() == BAND) add(1); else if (on() && by == me() && of != by && role() == REBELS && fallen() < 127) M32(COUNT) = 0x47000000u | (u32)choice() << 20 | (M32(COUNT) >> 24 == 0x47 ? M32(COUNT) & 0xfe000 : 0) | (u32)(counted() + 64); }
void goal_join(int to) { if (on() && to == me() && (role() == ZEALOTS || role() == REBELS)) add(1); }
#define HOARD 25000                                    /* LED that rebels keep hidden */
#define CAPITAL 30000                                  /* LED that a band needs to found its corporation */
static int share(int p) { int k, n = 0; for (k = 0; k < 4; k++) n += pact_houses(k); return pact_houses(p) < 8 ? min(pact_houses(p) * 100 / max(n, 1), 49) : pact_houses(p) * 100 / max(n, 1); }     /* per cent of all buildings */
static int corner(void) { int k, all = 0, mine = pact_stock(me(), 0), n; for (k = 0; k < 4; k++) if (war_there(k)) all += pact_stock(k, 0); n = (int)(mine * 100.0 / max(all, 1)); return mine < 40000 ? min(n, 65) : n; }
static int rich(void) { int k, n = 0; for (k = 0; k < 4; k++) n += k != me() && war_there(k) && spy_enemy(me(), k) && pact_stock(k, 0) >= 2000; return M32(0x4585cc) < 6000 ? max(n, 1) : n; }     /* not in the first five minutes */
static int monopoly(void) { int k, n = 0; for (k = 0; k < 4; k++) if (k != me() && war_there(k) && firm(k) && spy_enemy(me(), k)) n += pact_stock(k, 0); return pact_stock(me(), 0) <= n; }
static int rival(void) {                              /* the army on the other side of the quarrel; if it is gone or a friend now, the largest enemy */
    int r = (int)(M32(COUNT) >> 13 & 3), k, best = -1; if (cause() < 0) r = war_rival(me()); if (r >= 0 && r != me() && war_there(r) && (spy_enemy(me(), r) || !pact_size(r))) return r;
    for (k = 0; k < 4; k++) if (k != me() && war_there(k) && spy_enemy(me(), k) && (best < 0 || pact_size(k) > pact_size(best))) best = k; return best;
}
static const Scene *scene(void) {
    int c = cause(), r = role(); if (c < 0) c = war_cause(); if (c < 0) return NULL; if (c >= 20) { if (r == REBELS && c < 20 + (int)(sizeof g_rise / sizeof *g_rise)) return &g_rise[c - 20]; if (r != REBELS && r != BAND && r != ZEALOTS && (cause() < 0 ? war_rival(me()) >= 0 : (int)(M32(COUNT) >> 13 & 3) != me())) return &g_crush; } if (r == REBELS) return &g_top; if (r == MIXED) r = c >= 10 && c <= 14 ? COMPANY : COUNTRY; if (r == BAND) return &g_any; if (r == ZEALOTS) return c == 18 ? &g_home : &g_right;
    if (r == COMPANY) return c >= 10 && c <= 14 ? &g_firm[c - 10] : c == 1 ? &g_firm[2] : &g_top; return c < 10 ? &g_land[c] : c == 12 ? &g_land[1] : &g_land[2];
}
static const Goal *goal(int i) {                      /* 0, 1: those of the role, 2: that of this war */
    static Goal g; static char what[160]; const Scene *s; char n[40]; int r; if (i < 2) return &g_goal[row()][i]; s = scene(); if (!s) return NULL; g = s->g; if (strstr(g.what, "%s")) { r = rival(); strcpy(n, r < 0 ? "the enemy" : pact_name(r)); sprintf(what, g.what, n); g.what = what; } return &g;
}
static int early(void) { return M32(0x4585cc) < (getenv("LEDWARS_SCRIPT") && getenv("LEDWARS_HOLD") ? 400u : 6000u); }     /* how a war begins is chance: the third way opens after five minutes */
static int first(int (*f)(int p)) { int k, n = f(me()); for (k = 0; k < 4; k++) if (k != me() && war_there(k) && f(k) >= n) return 0; return 1; }
static int led(int p) { return pact_stock(p, 0); }
static int far_(void) {                               /* how far he is with the third one */
    int p = me(), r = rival(), k, all = 0, most = 0, n; switch (scene()->kind) {
    case BORDER: return r >= 0 && claim_count(r) ? min(claim_side(p), 1) : claim_side(p); case EMPIRE: return pact_houses(p) < 8 ? min(share(p), 59) : share(p); case STORE: return pact_stock(p, 0);
    case OILMAN: for (k = 0; k < 4; k++) if (war_there(k)) all += pact_stock(k, 1); n = (int)(pact_stock(p, 1) * 100.0 / max(all, 1)); return pact_stock(p, 1) < 30000 ? min(n, 65) : n;
    case ARMS: for (k = 0; k < 4; k++) if (k != p && war_there(k) && spy_enemy(p, k)) most = max(most, pact_size(k)); return min(pact_size(p) * 100 / max(most, 1), 999);
    case OUTSELL: for (k = 0; k < 4; k++) if (k != p && war_there(k) && spy_enemy(p, k)) most = max(most, pact_stock(k, 0)); n = (int)min(pact_stock(p, 0) * 100.0 / max(most, 1), 999); return pact_stock(p, 0) < 40000 ? min(n, 299) : n;
    case RAZE: return r < 0 ? 0 : -pact_houses(r); case ROUT: return r < 0 ? 0 : -pact_size(r); case BUST: return r < 0 ? 0 : -pact_stock(r, 0); default: return first(led) + first(pact_houses) + first(pact_size); }
}
static int have(int i) {                              /* how far he is */
    int p = me(), n = 0, k, w = row(); if (i == 2) return far_(); if (w > ZEALOTS && w < STATE_AGAINST_FIRM && !i) return corner(); if (w == AGAINST_FIRM) return -rich(); if (w == STATE_AGAINST_FIRM && !i && monopoly()) return min(claim_side(p), 2); switch (role()) {
    case COUNTRY: if (!i) return claim_side(p); for (k = 0; k < 4; k++) n += k != p && spy_enemy(p, k); return -n;
    case COMPANY: return i ? claim_count(p) : pact_stock(p, 0); case MIXED: return i ? pact_stock(p, 0) : claim_side(p); case BAND: return i ? counted() : pact_stock(p, 0) >= CAPITAL ? pact_houses(p) : min(pact_houses(p), 7); case REBELS: return i ? counted() & 63 : pact_stock(p, 0) >= HOARD ? fallen() : min(fallen(), 89); default: return i ? counted() : share(p); }
}
static int need(int i) { int k, n = 0; if ((role() != COUNTRY && role() != MIXED) || i) return goal(i)->need; for (k = 0; k < 4; k++) n += k != me() && claim_army(k) && !spy_enemy(me(), k); return n ? 5 : 3; }     /* two armies can hold six claims, one three */
static int watch(void) { const char *e = getenv("LEDWARS_SCRIPT") ? getenv("LEDWARS_WATCH") : NULL; return e ? atoi(e) : WATCH; }
static int hold(int i) { const char *e = getenv("LEDWARS_SCRIPT") ? getenv("LEDWARS_HOLD") : NULL; return goal(i)->hold ? e ? atoi(e) : goal(i)->hold : 0; }
void goal_new_map(void) { g_page = g_won = 0; memset(g_since, 0, sizeof g_since); memset(g_been, 0, sizeof g_been); memset(g_ran, 0, sizeof g_ran); g_tick = 0; }
void goal_new_war(void) { M32(COUNT) = 0; }
void goal_next(void) { static const u8 after[6] = {WAR, FIRST, SECOND, THIRD, ALL, LAST}; int c = after[min(choice(), THIRD)]; if (c == SECOND && role() == COUNTRY) c = THIRD; if (c == THIRD && !scene()) c = LAST; choose(c); g_last[role()] = c; LOG("goal: the player chooses %d", c); }     /* the button in the briefing */
const char *goal_choice(void) { static char b[60]; int c; if (M32(COUNT) >> 24 != 0x47) choose(g_last[role()]); c = choice(); sprintf(b, "Victory: %s", c == ALL ? "every way" : c == WAR ? "war only" : c == LAST ? g_watch[role()][0] : c == THIRD ? goal(2) ? goal(2)->name : "every way" : g_goal[row()][c - FIRST].name); return b; }
void goal_frame(void) {                               /* once a second */
    u32 t = M32(0x4585cc); int i, q; char b[160]; if (t / 20 == g_tick / 20 && t >= g_tick) return; g_tick = t; if (!on() || g_won || t < 60) return;
    if (cause() < 0 && war_cause() >= 0) { int r = war_rival(me()); M32(COUNT) = 0x47000000u | (u32)choice() << 20 | (u32)(war_cause() + 1) << 15 | (u32)((r < 0 ? me() : r) & 3) << 13 | (u32)counted(); LOG("goal: this war is about \"%s\"", goal(2)->name); }
    if (choice() == LAST && (int)(t / 20) >= watch() && pact_size(me()) > 0) { g_won = 3; LOG("goal: %s, victory", g_watch[role()][0]); return; }
    for (i = 0; i < 3; i++) { const Goal *g = goal(i); int ok; if (!g || (role() == COUNTRY && i == 1) || !counts(i) || (i == 2 && early())) continue; ok = have(i) >= need(i);     /* the alliance is counted in pact.c */
        if (!ok) { if (g_since[i]) { g_since[i] = 0; LOG("goal: %s lost again", g->name); sprintf(b, "%s: no longer. The time starts anew", g->name); notice(b); } continue; }
        if (!g_since[i]) { g_since[i] = t; if (hold(i)) { int m = g->hold / 60; LOG("goal: %s, to be held for %d s", g->name, hold(i)); sprintf(b, "%s: hold it for %d minutes and you win. Your enemies know it", g->name, m); notice(b); if (!g_ran[i]) { g_ran[i] = 1; for (q = 0; q < 4; q++) if (q != me() && spy_enemy(me(), q)) ai_turn_on(q, me()); } } }
        if ((s32)(t - g_since[i]) >= hold(i) * 20) { g_won = i == 2 ? 4 : i + 1; LOG("goal: %s, victory", g->name); return; } }
}
void goal_test(int n) { int i, k = 0; if (n > 200) { M32(0x458608) = 0; for (i = 0; i < (int)M32(0x4585fc) && k < n - 200; i++) if ((s16)M16(M32(0x4585f8) + i * 0x266 + 0x212) == me()) k += claim_give(me(), i * 7); return; } if (n > 100) { add(n - 10); return; } for (i = 0; i < (int)M32(0x4586bc) && k < n; i++) { u32 b = M32(0x4586b8) + i * 0x114; if (!(M8(b + 0xc8) & 2) && (s16)M16(b + 0x92) != me()) { M16(b + 0x92) = (u16)me(); k++; } } }     /* test scripts: 2 to 100 buildings are his, 110 and more: a count, 200 + claims */
int goal_won(void) { return g_won; }
const char *goal_text(void) { return g_won == 4 ? goal(2) ? goal(2)->won : "Victory." : g_won > 2 ? g_watch[role()][1] : g_won ? g_goal[row()][g_won - 1].won : NULL; }
const char *goal_brief(void) { static char b[120]; int c = choice(); if (c == WAR) return "Victory only if every enemy falls or joins you."; if (c == LAST) return "Hold out for 20 minutes, or beat everybody sooner."; if (c != ALL) { if (c == THIRD && !goal(2)) return ""; sprintf(b, "Victory: %s, or beat everybody. Press A.", c == THIRD ? goal(2)->name : g_goal[row()][c - FIRST].name); b[9] |= 32; return b; } if (goal(2)) { sprintf(b, "This war: %s. Two more ways to win: press A.", goal(2)->name); return b; } sprintf(b, "Also victory: %s, or %s. Press A.", g_goal[row()][0].name, g_goal[row()][1].name); { char *c = strstr(b, ", or "); b[14] |= 32; if (c) c[5] |= 32; } return b; }
int goal_page(void) { return g_page; } void goal_toggle(void) { g_page = !g_page; } int goal_height(void) { return goal(2) ? 352 : 276; }
void goal_draw(int x, int y, int w, int click) {
    int i, Y = y + 44, left; char b[160]; ui_text(x + 28, y + 16, 1, "Ways to win"); ui_text(x + 28, Y, 3, "Destroy every enemy army, or make it surrender"); Y += 30;
    if (choice() == WAR) ui_flow(x + 28, Y, w - 56, "You chose war only: nothing else wins this war."); if (choice() == LAST) { left = max(watch() - (int)(M32(0x4585cc) / 20), 0); ui_text(x + 28, Y, 1, g_watch[role()][0]); ui_flow(x + 28, Y + 17, w - 56, "Hold out for 20 minutes. Your army may shrink, but it must not disappear"); sprintf(b, "%d:%02d left", left / 60, left % 60); ui_text(x + 28, Y + 49, 2, b); }
    for (i = 2; i >= 0; i--) { const Goal *g = goal(i); int n, r; if (!g || !counts(i)) continue; n = have(i); ui_text(x + 28, Y, 1, g->name); ui_flow(x + 28, Y + 17, w - 56, g->what);
        if (i == 2 && early()) sprintf(b, "This way opens five minutes after the war began"); else if (i == 2 && g_since[2] && hold(2)) { left = max(hold(2) - (int)(M32(0x4585cc) - g_since[2]) / 20, 0); sprintf(b, "Done. Hold it for %d:%02d more", left / 60, left % 60); }
        else if (i == 2 && need(2) < 0) { r = rival(); if (r >= 0 && !intel_knows(r)) sprintf(b, "How much is left there, only a spy could tell"); else sprintf(b, scene()->kind == RAZE ? "Buildings left: %d" : scene()->kind == ROUT ? "Units left: %d" : "LED left: %d", -n); }
        else if (i == 2 && scene()->kind != STORE && scene()->kind != BORDER) { if (scene()->kind == LEAD) sprintf(b, "First in %d of 3", n); else sprintf(b, "%d of %d per cent", n, need(2)); }
        else if (row() == AGAINST_FIRM && i == 1 && !g_since[1]) sprintf(b, "Rivals with 2000 LED or more: %d", -n); else if (role() == COUNTRY && i == 1) sprintf(b, n ? "Enemies left: %d" : "No enemies left", -n); else if (g_since[i] && hold(i)) { left = max(hold(i) - (int)(M32(0x4585cc) - g_since[i]) / 20, 0); sprintf(b, "%d of %d. Hold it for %d:%02d more", n, need(i), left / 60, left % 60); } else if (role() == BAND && !i) sprintf(b, "%d of 8 buildings, %d of %d LED", pact_houses(me()), pact_stock(me(), 0), CAPITAL); else if (role() == REBELS && !i) sprintf(b, "%d of 90 enemies, %d of %d LED", fallen(), pact_stock(me(), 0), HOARD); else sprintf(b, (role() == ZEALOTS || row() == AGAINST_STATE || row() == AGAINST_FIRM) && !i ? "%d of %d per cent" : "%d of %d", n, need(i)); ui_text(x + 28, Y + 49, n >= need(i) ? 4 : 2, b); Y += 76; }
    if (ui_button(x + 28, y + goal_height() - 40, ui_width("Back") + 20, "Back") && click) g_page = 0;
}
