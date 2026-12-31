/* The leaders. Every army of War of Attrition has one, and only one at a time: a CEO for a company, for a country the one that fits its form of rule (duty_leader): a president or, close to him, a chancellor or a chairman; an emperor or, close to him, a marshal; a director for mercenaries, an inquisitor for zealots.
   He takes a sixth of the harm and deals twice the damage. An assassin who gets a shot at him has one chance in three every half minute; if that fails, the leader has noticed him.
   Near him (NEAR cells) his army is better than elsewhere, and each kind has one thing it can do now and then, see lead_do. When he falls his army does less damage for a minute; three minutes
   later another one can be hired. Rebels do not hire: any soldier or vehicle may be the one who breaks away and becomes what his rebellion wants, and a minute after his death the most
   experienced one takes his place.
   The upper byte of the word with the mark of a band's first soldiers (band.c) says what he is, 0xea to 0xf1, so saved games keep him; bits 2 to 7 belong to cells.c */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#define R(p) (0x477288 + (p) * 0x8e)
#define WORD(u) (M32((u) + 0x1c) + 0x42)
#define MARK 0xe9
#define MAXU 4096
#define NEAR 8
#define PRICE 2000
#define SOLDIER 16                                    /* who answers a call to arms */
#define HERO 11                                       /* the leader himself: the "Led Man", the strongest soldier of the original. Wars saved before keep the soldier they had */
enum { CEO = 1, PRESIDENT, DIRECTOR, INQUISITOR, EMPEROR, CHANCELLOR, CHAIRMAN, MARSHAL, TYPES };
static int me(void) { return (int)M32(0x4585b4); } static int units(void) { return min((int)M32(0x4585fc), MAXU); } static u32 U(int i) { return M32(0x4585f8) + i * 0x266; } static int own(u32 u) { return (s16)M16(u + 0x212); } static int kind(u32 u) { return (s16)M16(u + 0x264); }
static int lives(u32 u) { return !(M8(u + 0x21c) & 2) && !M16(M32(u + 0x1c) + 0x10); } static int cx(u32 u) { return (s16)M16(u + 0x222) / 32; } static int cy(u32 u) { return (s16)M16(u + 0x224) / 32; } static int index_(u32 u) { return (int)((u - M32(0x4585f8)) / 0x266); }
static int gap(u32 a, u32 b) { return max(abs((s16)M16(a + 0x222) - (s16)M16(b + 0x222)), abs((s16)M16(a + 0x224) - (s16)M16(b + 0x224))) / 32; } static int friends(int p, int q) { return p == q || (M16(R(p) + 0x8a) >> q & 1); }
static int led(int p) { return max((int)M32(R(p) + 4), 0) + max((int)M32(R(p) + 0x40), 0); } static int computer(int p) { return war_cpu(p); } static int foot(u32 u) { int k = kind(u); return k == 2 || k == 11 || k == 12 || k == 16 || k == 19; }
static u32 g_gone[8], g_try[MAXU], g_tick, g_ready[8], g_mourn[8]; static u32 g_decree[8], g_push[8];     /* until then the whole army of an emperor, or everybody near a marshal, fights harder */
static u8 g_had[8], g_want[8], g_near[MAXU], g_loaded, g_told[8]; static s16 g_who[8];
static int rebels(int p) { return p < 4 ? army_rebel(p) : hire_rebels(p); } static int plays(int p) { return p < 4 ? M16(R(p) + 0x8c) && pact_size(p) > 0 : hire_rebels(p); }
static int fits(int p) { return army_zealot(p) ? INQUISITOR : army_band(p) || war_hired(p) ? DIRECTOR : army_company(p) ? CEO : duty_leader(p) ? duty_leader(p) : PRESIDENT; }     /* what an army that is no rebellion is led by */
int lead_kind(u32 u) { int k; if (!u || !large_on()) return 0; k = (M16(WORD(u)) >> 8) - MARK; return k > 0 && k < TYPES ? k : 0; }
static void mark(u32 u, int k) { M16(WORD(u)) = (u16)((k ? (MARK + k) << 8 : 0) | (M16(WORD(u)) & 0xfc)); }
const char *lead_title(int k) { static const char *const t[] = {"Leader", "CEO", "President", "Director", "Inquisitor", "Emperor", "Chancellor", "Chairman", "Marshal"}; return t[k > 0 && k < TYPES ? k : 0]; }
static const char *title(int p, int k) { return k == DIRECTOR && p < 4 && army_guild(p) ? "Grandmaster" : lead_title(k); }
void lead_cause(int p) { p &= 7; g_had[p] = 0; g_gone[p] = 0; g_want[p] = (u8)(p < 4 && army_kind(p) == 7 ? 4 : p < 4 && army_kind(p) == 6 ? 3 : p < 4 && army_kind(p) == 5 ? war_any(2) ? 1 : 3 : war_any(3) ? 2 : 3); }     /* rebels of a war that is on: zealots, a band, a company, a country */
void lead_new_map(int saved) { memset(g_gone, 0, sizeof g_gone); memset(g_try, 0, sizeof g_try); memset(g_had, 0, sizeof g_had); memset(g_want, 0, sizeof g_want); memset(g_ready, 0, sizeof g_ready); memset(g_mourn, 0, sizeof g_mourn); memset(g_decree, 0, sizeof g_decree); memset(g_push, 0, sizeof g_push); memset(g_near, 0, sizeof g_near); memset(g_told, 0, sizeof g_told); memset(g_who, 0xff, sizeof g_who); g_loaded = (u8)saved; g_tick = 0; }
static void name_(u32 u, int p, int k) { memset(MEM(u), 0, 16); strcpy((char *)MEM(u), title(p, k)); }     /* each unit has its own copy */
static void gear(u32 u);
static void raise(int p) {
    static const char *const why[] = {"", "and founds a company of his own", "and calls for a free country", "and wants the power, whatever it takes", "to punish those who betrayed the faith"}; char b[160], n[17]; int i, k, top = -1; u32 best = 0;
    for (i = 0; i < units(); i++) { u32 u = U(i); if (!lives(u) || own(u) != p || (s16)M16(u + 0x1ea) <= 0 || kind(u) == 12) continue; k = 10 * rank_of(u) + 4 * hire_zealot(u) + war_any(9); if (k > top) { top = k; best = u; } } if (!best) return;
    k = war_wants(p) && p < 4 ? war_wants(p) : g_want[p]; if (!k) { lead_cause(p); k = g_want[p]; } mark(best, k); M16(best + 0x1e6) = M16(best + 0x1e8); if (foot(best)) gear(best);
    memcpy(n, MEM(best), 16); n[16] = 0; LOG("lead: %s leads the rebels of player %d now, %s, %s", n, p, lead_title(k), g_had[p] ? "after the last one fell" : "the first"); if (p == me()) sprintf(b, g_had[p] ? "%s takes over as %s of your rebels" : "%s broke ranks first %s. He is your %s", n, g_had[p] ? lead_title(k) : why[k], lead_title(k)); else sprintf(b, "%s leads the rebels as their %s, %s", n, lead_title(k), why[k]); notice(b); g_had[p] = 1;
}
static int spot(int p, int *x, int *y) {              /* at a barracks, else any building, else beside his soldiers */
    int i, best = 0; if (band_camp(p, x, y)) return 1; for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; int t = (s16)M16(b + 0xde), v = t == 5 || t == 9 ? 3 : t == 11 || t == 13 ? 1 : 2; if (M8(b + 0xc8) & 2 || (s16)M16(b + 0x92) != p || (s16)M16(b + 0xf8) > 0 || v <= best) continue; best = v; *x = (s16)M16(b + 0xc4) / 32 + 2; *y = (s16)M16(b + 0xc6) / 32 + 4; }
    for (i = 0; !best && i < units(); i++) if (lives(U(i)) && own(U(i)) == p && !(M8(U(i) + 0x210) & 3)) { best = 1; *x = cx(U(i)); *y = cy(U(i)); } return best;
}
static void gear(u32 u) { M16(u + 0x1e6) = M16(u + 0x1e8) = (u16)max((s16)M16(u + 0x1e8), 60); M16(u + 0x1ea) = (u16)max((s16)M16(u + 0x1ea), 8); M16(u + 0x1ec) = (u16)max((s16)M16(u + 0x1ec), 6); }     /* what every leader on foot has at least */
static int arrive(int p) {                            /* twice as strong as others of his type, with the armour and the quick gun of a Led Man */
    static u8 was[MAXU]; int i, x, y, k = fits(p); if (!spot(p, &x, &y)) return 0; for (i = 0; i < MAXU; i++) was[i] = i < units() && !(M8(U(i) + 0x21c) & 2); if (!spy_place(HERO, p, x, y)) return 0;
    for (i = 0; i < units(); i++) { u32 u = U(i); if (was[i] || !lives(u) || own(u) != p || kind(u) != HERO) continue; mark(u, k); name_(u, p, k); gear(u); if (M32(R(p)) == 1) M8(u + 0x210) |= 0x40; LOG("lead: army %d is led by its %s, at %d,%d", p, title(p, k), cx(u), cy(u)); g_who[p] = (s16)i; g_had[p] = 1; g_gone[p] = 0; g_told[p] = 0; g_ready[p] = M32(0x4585cc) + 600; return 1; } return 0;
}
/* ---- what he does without being told ---- */
static int near_him(u32 a) { int i = index_(a); return large_on() && i >= 0 && i < MAXU ? g_near[i] : 0; }
int lead_force(u32 a) { int p = own(a), k = near_him(a), n = (p >= 0 && p < 8 && M32(0x4585cc) < g_decree[p] ? 12 : 0) + (k == CEO ? 15 : k == EMPEROR ? 8 : k == MARSHAL ? (p >= 0 && p < 8 && M32(0x4585cc) < g_push[p] ? 42 : 12) : k == CHAIRMAN ? 6 : k == INQUISITOR && (s16)M16(a + 0x1e6) * 2 < (s16)M16(a + 0x1e8) ? 25 : 0); return p >= 0 && p < 8 && M32(0x4585cc) < g_mourn[p] ? n - 15 : n; }     /* per cent more damage */
int lead_shield(u32 u) { int k = near_him(u); return k == PRESIDENT ? foot(u) ? 20 : 0 : k == CHANCELLOR ? 11 : k == EMPEROR ? 8 : k == CHAIRMAN && foot(u) ? 10 : 0; }     /* per cent less harm */
int lead_steady(u32 u) { int k = near_him(u); return k == INQUISITOR || k == EMPEROR; }
void lead_kill(u32 a, u32 u) { int n, p = own(a); if (near_him(a) != DIRECTOR || p < 0 || p > 7 || friends(p, own(u))) return; n = max((s16)M16(u + 0x1dc), 0) / 10; M32(R(p) + 0x40) += n; LOG("lead: a bounty of %d LED for army %d", n, p); }
static void surround(u32 t) {                         /* once a second: who stands near his leader */
    static u8 now_[MAXU]; int i, p, k, n[8] = {0}; memset(now_, 0, sizeof now_); for (p = 0; p < 8; p++) { u32 l; if (g_who[p] < 0) continue; l = U(g_who[p]); k = lead_kind(l); for (i = 0; i < units(); i++) if (own(U(i)) == p && lives(U(i)) && gap(l, U(i)) <= NEAR) { now_[i] = (u8)k; n[p] += (s16)M16(U(i) + 0x1ea) > 0; }
        if (k == CEO) { static u8 paid[8]; if (t % 200 < 20) paid[p] = (u8)pact_pay(p, 5 * n[p]); if (!paid[p] && led(p) < 5 * n[p]) for (i = 0; i < units(); i++) if (own(U(i)) == p) now_[i] = 0; } }     /* who is not paid does not hurry */
    memcpy(g_near, now_, sizeof g_near);
}
/* ---- and what he does when told ---- */
static const char *const g_deed[] = {"", "Hostile takeover", "Call to arms", "Better offer", "Judgement", "Imperial decree", "Common defence", "Special levy", "General offensive"}; static const int g_wait[] = {0, 2400, 3600, 2400, 1800, 3600, 2400, 3600, 2400};     /* twentieths of a second */
static int unit_ok(u32 l, u32 u) { return lives(u) && own(u) >= 0 && own(u) < 8 && !friends(own(l), own(u)) && gap(l, u) <= NEAR && !lead_kind(u) && !(M8(u + 0x210) & 0x11); }
static u32 bargain(int p, u32 l, int *price) {        /* the dearest building that is badly damaged */
    int i, top = -1; u32 best = 0; if (p > 3) return 0; for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; int q = (s16)M16(b + 0x92), c, n = (s16)M16(b + 0x20) * 16; if (M8(b + 0xc8) & 2 || q < 0 || q > 3 || friends(p, q) || (s16)M16(b + 0xf8) > 0 || (s16)M16(b + 0x64) * 5 >= (s16)M16(b + 0x66) * 2) continue;
        if (max(abs((s16)M16(b + 0xc4) + n - (s16)M16(l + 0x222)), abs((s16)M16(b + 0xc6) + n - (s16)M16(l + 0x224))) > NEAR * 32 + n) continue; c = 2 * max((s16)M16(b + 0x6c), 0); if (c > top && c <= led(p)) { top = c; best = b; } } *price = top; return best;
}
static int fee(void) { return max(spy_price() / 5, 300); }     /* what one mercenary of a hired five costs */
static u32 sinner(u32 l) {                            /* whom he aims at, else the strongest enemy near him */
    int i, t = (s16)M16(l + 0x248), top = -1; u32 best = 0; if (t >= 0 && t < units() && lives(U(t)) && own(U(t)) >= 0 && own(U(t)) < 8 && !friends(own(l), own(U(t))) && gap(l, U(t)) <= NEAR) return U(t);
    for (i = 0; i < units(); i++) { u32 u = U(i); int v; if (!lives(u) || own(u) < 0 || own(u) > 7 || friends(own(l), own(u)) || gap(l, u) > NEAR || kind(u) == 12) continue; v = max((s16)M16(u + 0x1dc), 0) + (lead_kind(u) ? 5000 : 0); if (v > top) { top = v; best = u; } } return best;
}
static void beam(u32 l, u32 u) { u16 w = M16(l + 0x1ee), f = M16(l + 0x1ea); M16(l + 0x1ee) = 5; M16(l + 0x1ea) = 2; game(0x44206c, l, u, 0, 0); M16(l + 0x1ee) = w; M16(l + 0x1ea) = f; }     /* for the eye; the blow is dealt by hand. The original divides by half of the fire power */
static const char *deed(int p, char *b) {             /* NULL: done, and b says what; else what is missing */
    u32 l = U(g_who[p]), u; int k = lead_kind(l), i, n = 0, c;
    if (k == CEO) { u = bargain(p, l, &c); if (!u) return "No enemy building below 40% strength near your CEO that you can pay for"; i = (s16)M16(u + 0x92); pact_pay(p, c); band_take(u, p); war_hurt(i, p, 60); sprintf(b, "%s takes over a building of %s for %d LED", p == me() ? "Your CEO" : pact_name(p), pact_name(i), c); return NULL; }
    if (k == PRESIDENT) { if (led(p) < 300) return "A call to arms costs 300 LED"; while (n < 6 && spy_place(SOLDIER, p, cx(l), cy(l))) n++; if (!n) return "There is no room for soldiers here"; pact_pay(p, 300); if (M32(R(p)) == 1) for (i = 0; i < units(); i++) if (own(U(i)) == p && kind(U(i)) == SOLDIER && gap(l, U(i)) < 4) M8(U(i) + 0x210) |= 0x40; sprintf(b, "%d conscripts answer the call to arms", n); return NULL; }
    if (k == EMPEROR) { if (led(p) < 500) return "An imperial decree costs 500 LED"; pact_pay(p, 500); g_decree[p] = M32(0x4585cc) + 800; sprintf(b, "The whole army of %s hits 12%% harder for 40 seconds", p == me() ? "your Emperor" : pact_name(p)); return NULL; }
    if (k == CHANCELLOR) { if (led(p) < 400) return "The common defence costs 400 LED"; for (i = 0; i < units(); i++) { int hp, top; u = U(i); if (!lives(u) || own(u) != p || gap(l, u) > 12) continue; hp = (s16)M16(u + 0x1e6); top = (s16)M16(u + 0x1e8); if (hp <= 0 || hp >= top) continue; M16(u + 0x1e6) = (u16)min(hp + top * 35 / 100, top); n++; } if (!n) return "Nobody near your Chancellor is hurt"; pact_pay(p, 400); sprintf(b, "%d units near the Chancellor are patched up", n); return NULL; }
    if (k == CHAIRMAN) { for (i = 0; i < (int)M32(0x4586bc); i++) { u32 h = M32(0x4586b8) + i * 0x114; n += !(M8(h + 0xc8) & 2) && (s16)M16(h + 0x92) == p; } if (!n) return "A levy needs buildings to collect it from"; n = min(n * 80, 1500); M32(R(p) + 0x40) += n; sprintf(b, "The special levy brings %d LED", n); return NULL; }
    if (k == MARSHAL) { if (led(p) < 400) return "A general offensive costs 400 LED"; pact_pay(p, 400); g_push[p] = M32(0x4585cc) + 600; sprintf(b, "Everybody near %s hits 30%% harder still for half a minute", p == me() ? "your Marshal" : "the enemy Marshal"); return NULL; }
    if (k == DIRECTOR) { c = 0; for (i = 0; i < units() && n < 3; i++) { u = U(i); if (!unit_ok(l, u) || !hire_firm(u) || kind(u) == 12) continue; c = 1; if (led(p) < fee()) break; if (spy_over(u, p)) { pact_pay(p, fee()); n++; } } if (!n) return c ? "You cannot pay these mercenaries" : "No enemy mercenaries near your Director"; sprintf(b, "%d enemy mercenaries take a better offer", n); return NULL; }
    u = sinner(l); if (!u) return "No enemy near your Inquisitor"; { static u32 id[16]; int m = 0, q = own(u); for (i = 0; i < units() && m < 16; i++) if (U(i) != u && unit_ok(l, U(i)) && gap(u, U(i)) <= 2 && kind(U(i)) != 12) id[m++] = U(i); beam(l, u); game(0x43850c, u, l, 5 * max((s16)M16(l + 0x1ea), 1), 0); for (i = 0; i < m; i++) if (lives(id[i]) && !friends(p, own(id[i])) && war_any(100) < 10) n += spy_over(id[i], p) != 0; war_hurt(q, p, 20); sprintf(b, "The target %s, %d of those beside it change sides", lives(u) ? "is badly hurt" : "is destroyed", n); return NULL; }
}
static int act(int p) {                               /* 1: done */
    char b[200]; const char *no; int k; if (p < 0 || p > 7 || g_who[p] < 0 || M32(0x4585cc) < g_ready[p]) return 0; k = lead_kind(U(g_who[p])); if ((no = deed(p, b)) != NULL) { LOG("lead: army %d: %s", p, no); if (p == me()) notice(no); return 0; }
    g_ready[p] = M32(0x4585cc) + g_wait[k]; LOG("lead: army %d: %s: %s", p, g_deed[k], b); if (p == me() || k == CEO) notice(b); return 1;
}
static int hurt(int p, u32 l) { int i, n = 0; for (i = 0; i < units(); i++) n += lives(U(i)) && own(U(i)) == p && gap(l, U(i)) <= 12 && (s16)M16(U(i) + 0x1e6) * 10 < (s16)M16(U(i) + 0x1e8) * 7; return n; }
static void think(int p) {                            /* the computer: is it worth it */
    u32 l = U(g_who[p]); int k = lead_kind(l), i, n = 0, c = 0; if (M32(0x4585cc) < g_ready[p]) return; for (i = 0; i < units(); i++) if (unit_ok(l, U(i)) && (s16)M16(U(i) + 0x1ea) > 0) { n++; c += hire_firm(U(i)); }
    if (k == CEO ? bargain(p, l, &i) && led(p) > i + 1000 : k == PRESIDENT ? n > 2 && led(p) > 1200 : k == EMPEROR ? (n > 2 || ai_alarmed(p) || ai_marching(p)) && led(p) > 1500 : k == CHAIRMAN ? 1 : k == CHANCELLOR ? led(p) > 900 && hurt(p, l) > 3 : k == MARSHAL ? n > 2 && led(p) > 900 : k == DIRECTOR ? c > 0 && led(p) > 3 * fee() : n > 0) act(p);
}
void lead_frame(void) {                               /* once a second */
    u32 t = M32(0x4585cc); int i, p; char b[160]; if (t < g_tick) lead_new_map(0); if (t / 20 == g_tick / 20 && t >= g_tick) return; g_tick = t; if (!large_on() || t < 60) return; memset(g_who, 0xff, sizeof g_who);
    for (i = 0; i < units(); i++) { u32 u = U(i); int k = lead_kind(u); if (!k) continue; p = own(u); if (!lives(u) || p < 0 || p > 7 || g_who[p] >= 0 || (p > 3 && !hire_rebels(p))) { mark(u, 0); continue; } if (!rebels(p) && k != fits(p)) { mark(u, fits(p)); name_(u, p, fits(p)); } g_who[p] = (s16)i; g_had[p] = 1; g_gone[p] = 0; }     /* a band that founds a company makes its director a CEO */
    for (p = 0; p < 8; p++) { int r; if (!plays(p) || g_who[p] >= 0 || (war_lesson() && p != me())) continue; r = rebels(p);     /* in the lessons the others sleep */ if (g_loaded && !r && !g_had[p]) { g_had[p] = 1; g_gone[p] = t + 1200; }
        if (!g_had[p]) { if (r) raise(p); else if (arrive(p) && p == me()) { sprintf(b, "Your %s has joined the army. Keep your soldiers close", title(p, fits(p))); notice(b); } continue; }
        if (!g_gone[p]) { g_gone[p] = t + (r ? 1200 : 3600); g_mourn[p] = t + 1200; LOG("lead: the leader of player %d is dead", p); if (r) notice(p == me() ? "Your leader has fallen. In a minute another one takes over" : "The leader of the rebels has fallen"); else { if (p == me()) sprintf(b, "Your %s has fallen. Your army fights worse for a minute", title(p, fits(p))); else sprintf(b, "The %s of %s has fallen. Its army wavers", title(p, fits(p)), pact_name(p)); notice(b); } }
        else if (t >= g_gone[p]) { if (r) { g_gone[p] = 0; raise(p); } else if (computer(p)) { if (led(p) > PRICE + 1500 && arrive(p)) pact_pay(p, PRICE); } else if (!g_told[p] && p == me()) { g_told[p] = 1; sprintf(b, "You can hire a new %s for %d LED. Press A", title(p, fits(p)), PRICE); notice(b); } } }
    g_loaded = 0; surround(t); for (p = 0; p < 8; p++) if (g_who[p] >= 0 && computer(p) && lives(U(g_who[p]))) think(p);
}
int lead_blow(u32 a, u32 u, int n, int assassin) {    /* the damage when one of the two is a leader */
    int i; u32 t = M32(0x4585cc); if (a && lead_kind(a)) n *= 2; if (!lead_kind(u)) return n; if (a && assassin) { int deal = duty_contract(a, u); i = index_(a); if (i >= 0 && i < MAXU && t >= g_try[i]) { g_try[i] = t + 600; if (war_any(100) < (deal ? 60 : 35) + 8 * army_guild(own(a))) { LOG("lead: an assassin kills the leader"); return 29999; } LOG("lead: an assassin misses the leader"); } } return max(n / 6, 1);
}
/* ---- the player's own ---- */
static int mine(void) { int p = me(); return p >= 0 && p < 8 && g_who[p] >= 0 && g_who[p] < units() && lives(U(g_who[p])) && own(U(g_who[p])) == p ? g_who[p] : -1; }
static int clock_(char *s, u32 until) { int n = ((int)(until - M32(0x4585cc)) + 19) / 20; sprintf(s, "%d:%02d", n / 60, n % 60); return n; }
const char *lead_button(void) {                       /* on the page of the alliances */
    static char b[60]; char c[16]; int p = me(); if (!large_on()) return NULL; if (mine() >= 0) { sprintf(b, "Find your %s", title(p, lead_kind(U(mine())))); return b; } if (rebels(p) || !g_had[p & 7]) return NULL; if (M32(0x4585cc) < g_gone[p]) { clock_(c, g_gone[p]); sprintf(b, "New %s in %s", title(p, fits(p)), c); } else sprintf(b, "New %s: %d LED", title(p, fits(p)), PRICE); return b;
}
void lead_do(int what) {                              /* 0: his deed; 1: find him, or hire another one */
    int p = me(), i = mine(); char b[80]; if (war_acting() && what && i >= 0) return; if ((what == 0 || i < 0) && war_send(TO_LEAD, what, 0)) return; if (what == 0) { if (i >= 0) act(p); return; }
    if (i >= 0) { u32 u = U(i); M32(0x458604) = 0; M32(0x458608) = (u32)i; M32(0x45872c) = max((s16)M16(u + 0x222) - (int)M32(0x45859c) / 2, 0); M32(0x458730) = max((s16)M16(u + 0x224) - (int)M32(0x4585a0) / 2, 0); M32(0x45873c) = 1; ui_look((int)M32(0x45872c), (int)M32(0x458730)); return; }
    if (g_test) LOG("lead: player %d wants a new leader at tick %d: rebels %d, had %d, from %d, %d LED", p, M32(0x4585cc), rebels(p), g_had[p], g_gone[p], led(p)); if (rebels(p) || !g_had[p] || !g_gone[p] || M32(0x4585cc) < g_gone[p]) return; if (led(p) < PRICE) { sprintf(b, "A new %s costs %d LED", title(p, fits(p)), PRICE); notice(b); return; } if (!arrive(p)) { notice("There is no place for them to arrive"); return; } pact_pay(p, PRICE); sprintf(b, "Your new %s has joined the army", title(p, fits(p))); notice(b); lead_frame();
}
void lead_panel(void) {                               /* while he is selected */
    static const char *const text[] = {"", "Your units near the CEO do 15% more damage, for 5 LED each every 10 seconds. The takeover buys a nearby enemy building below 40% strength for twice its price.", "Soldiers nearby take 20% less damage. The call to arms brings 6 conscripts for 300 LED.",
        "Every kill by a unit nearby pays 10% of the victim's price. The better offer hires up to 3 enemy mercenaries nearby.", "Nearby units never waver, and do 25% more damage below half health. Judgement strikes one enemy with five times the usual damage, and some beside it may join you.",
        "All units near the Emperor do 8% more damage, take 8% less and never waver. The decree makes the whole army hit 12% harder for 40 seconds, for 500 LED.",
        "All units near the Chancellor take 11% less damage. The common defence gives everybody hurt within 12 cells a third of the strength back, for 400 LED.", "Soldiers near the Chairman take 10% less damage, and everybody near does 6% more. The special levy collects 80 LED from every building, 1500 at most.",
        "All units near the Marshal do 12% more damage. The general offensive adds another 30% for half a minute, for 400 LED."};
    static int was, began, wide; int held = M32(0x48823c) & 1, i = mine(), p = me(), k, w = 420, h = wide ? 126 : 62, x = (g_w - w) / 2, y, over, on = 0, ready; char b[80], c[16]; if (i < 0 || M32(0x458604) != 0 || (int)M32(0x458608) != i || !large_on()) { was = held; return; }
    k = lead_kind(U(i)); y = GH - 48 - h; over = ui_begin(x, y, w, h); if (!was) began = held ? over : 1; was = held; sprintf(b, "Your %s", title(p, k)); ui_text(x + 28, y + 12, 1, b); sprintf(b, "Strength %d of %d", (s16)M16(U(i) + 0x1e6), (s16)M16(U(i) + 0x1e8)); ui_text(x + w - 28 - ui_width(b), y + 12, 2, b); if (wide) ui_flow(x + 28, y + 32, w - 56, text[k]); wide = over;     /* a strip below the battle; what it all means while the pointer is on it */
    ready = M32(0x4585cc) >= g_ready[p]; if (ready) on = ui_button(x + 28, y + h - 34, ui_width(g_deed[k]) + 20, g_deed[k]); else { clock_(c, g_ready[p]); sprintf(b, "%s: ready in %s", g_deed[k], c); ui_text(x + 28, y + h - 30, 4, b); } { static const char *const o = "Army orders"; int all = ui_button(x + w - 48 - ui_width(o), y + h - 34, ui_width(o) + 20, o); if (all && M32(0x48822c) == 1 && began && over) { M32(0x48822c) = 0; ui_end(); pact_do(47, 1); return; } } ui_end(); if (M32(0x48822c) && over) { if (M32(0x48822c) == 1 && on && began) lead_do(0); M32(0x48822c) = 0; }
}
void lead_test(int p) {                               /* test scripts. 0 to 7: what an ordinary shot and an assassin's do to the leader of that army, and then he dies; 10: the player's leader acts at once; 11: enemies beside him, in the pay of a company; 12: a damaged enemy building beside him; 13: what those around him get; 14: he can be replaced at once */
    int i, q; u32 l; if (!getenv("LEDWARS_SCRIPT")) return; if (p > 9) { if (p == 15) { large_test(); return; } if (p == 14) { g_gone[me()] = M32(0x4585cc); lead_do(1); LOG("lead: test, replaced: %d", mine() >= 0); return; } i = mine(); if (i < 0) { LOG("lead: test, the player has no leader"); return; } l = U(i); for (q = 0; q < 4 && (q == me() || !plays(q) || friends(me(), q)); q++);
        if (p == 10) { int n = led(me()), k; g_ready[me()] = 0; k = act(me()); LOG("lead: test, acts: %d, LED %d to %d", k, n, led(me())); } else if (p == 11 && q < 4) { int n = units(), k; for (k = 0; k < 5; k++) spy_place(k & 1 ? 19 : 1, q, cx(l) + 4, cy(l)); for (k = 0, n = 0; k < units(); k++) if (own(U(k)) == q && lives(U(k)) && gap(l, U(k)) <= NEAR) { M32(M32(U(k) + 0x1c) + 0x48) = 0x4352454du; n++; } LOG("lead: test, %d enemies of army %d beside him", n, q); }
        else if (p == 12 && q < 4) { int r, X, Y, b, ok = 0; for (r = 2; r < 8 && !ok; r++) for (Y = cy(l) - r; Y <= cy(l) + r && !ok; Y++) for (X = cx(l) - r; X <= cx(l) + r && !ok; X++) ok = large_house(5, q, X, Y); for (b = 0; b < (int)M32(0x4586bc); b++) { u32 h = M32(0x4586b8) + b * 0x114; if (!(M8(h + 0xc8) & 2) && (s16)M16(h + 0x92) == q && abs((s16)M16(h + 0xc4) / 32 - cx(l)) < 12 && abs((s16)M16(h + 0xc6) / 32 - cy(l)) < 12) { M16(h + 0xf8) = 0; M16(h + 0x64) = M16(h + 0x66) / 4; LOG("lead: test, a building of army %d at %d,%d with %d of %d", q, (s16)M16(h + 0xc4) / 32, (s16)M16(h + 0xc6) / 32, M16(h + 0x64), M16(h + 0x66)); } } }
        else { int k, n = 0, f = 0, s = 0; for (k = 0; k < units(); k++) if (own(U(k)) == me() && near_him(U(k))) { n++; f += lead_force(U(k)); s += lead_shield(U(k)); } LOG("lead: test, %d around the %s, damage %+d%%, harm -%d%%, steady %d", n, title(me(), lead_kind(l)), f / max(n, 1), s / max(n, 1), lead_steady(l)); } return; }
    for (i = 0; i < units(); i++) if (lives(U(i)) && lead_kind(U(i)) && own(U(i)) == p) { LOG("lead: test, a shot of 60 takes %d of %d", lead_blow(0, U(i), 60, 0), (s16)M16(U(i) + 0x1e6)); game(0x43850c, U(i), 0, 32000, 0); LOG("lead: test, he %s", lives(U(i)) ? "lives" : "is dead"); return; } LOG("lead: test, player %d has no leader", p);
}
