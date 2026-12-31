/* Agents, traitors and deserters in War of Attrition. The saboteur of the original becomes an agent with more missions: besides blowing up or taking over a building he
   steals supplies, sows distrust between allies, negotiates, bribes soldiers, or hides in an enemy army in its own uniform and hurts it from within. Soldiers who are about to die may
   change sides; how likely that is follows from the battle around them and the state of the war. Uses the original's own routines for orders, damage and the change
   of owner. A disguise is not kept in a saved game: who is loaded wears his own uniform again. */
#include "settings.h"
#include <stdlib.h>
#include "tutorial.h"
#include "people.h"
#define MAXU 4096
#define AGENT 12
#define R(p) (0x477288 + (p) * 0x8e)
enum { BLOW_UP, STEAL, DISTRUST, NEGOTIATE, HIDE, BRIBE, REPORT, CLAIM, CEASE, PRISONERS, EMBARGO, MISSIONS };
static const char *const g_mission[MISSIONS] = {"Sabotage", "Steal", "Sow distrust", "Negotiate", "Hide", "Bribe", "Report", "Claim land", "Cease-fire", "Prisoners", "Embargo"};
static int talks(int m) { return m == NEGOTIATE || m >= CLAIM; }     /* he travels openly */
/* Only countries have spies. A company sends lawyers, a band or zealots a negotiator; only who does not fight for money knows how to blow something up. Mercenaries have assassins instead, see kill.c */
static int gates(int p) { return army_company(p) && band_homeless(p); }     /* nobody who fights for money is a saboteur; a band without a base has a negotiator who gets the gates opened */
static int can(int p, int m) { return m == BLOW_UP ? !army_company(p) || gates(p) : m == NEGOTIATE ? 1 : m >= CEASE ? dipl_can(p) : m == CLAIM ? claim_army(p) : claim_army(p) && (!army_company(p) || army_mix(p)); }     /* a state company has lawyers and spies */
static const char *const g_gate = "Send him to an enemy building. The guards open the gates for him: it is yours, with up to three others beside it.", *const g_about[MISSIONS] = {"Send him to an enemy. He blows up a building or takes it over, and is gone.", "Send him to an enemy. The enemy loses a third of its LED and oil, half of that reaches you.",
    "Send him to an enemy. He turns allies against each other, or sets the enemy on another rival.", "Send him to an enemy. He travels openly: nobody may shoot at him, and whoever does will be hated for it.",
    "He wears the uniform of the nearest enemy. Walk him into its army: he hurts it from within until he is found out.",
    "Walk him among enemy soldiers: he pays them to join you. Mercenaries sell themselves more easily, conscripts cost less.", "Send him to an enemy. He tells you what it has, where it stands and where it is weak, and what its own spies know.", "",
    "Send him to an enemy. If it agrees, nobody shoots for two minutes. Who attacks first breaks his word. Near him your soldiers never change sides.", "Send him to an enemy. Up to four of the soldiers that each side has lost come home.",
    "Send him to an enemy. For three minutes nobody trades with it: every load brings a sixth less, and all else it earns two fifths less."}, *const g_lawyer = "Send him to an enemy. If he wins it over, mercenaries cost a quarter less for three minutes, and its books are open to you.", *const g_diplomat = "To an enemy: he may win an ally. To an ally: a trade treaty, a tenth of all costs back for three minutes.";
typedef struct { u16 serial; s8 dress; u8 mission; u32 since, open; } Agent;     /* open: since when he travels openly as an envoy */     /* dress: whose uniform he wears, plus one */
static Agent g_agent[MAXU]; static int g_scan; static u32 g_told, g_tick; static u32 g_plan[4], g_paid[4]; static s16 g_own[MAXU]; static int g_hid[MAXU], g_nhid, g_quiet, g_unpaid[4], g_first;

static int me(void) { return (int)M32(0x4585b4); } static int units(void) { return min((int)M32(0x4585fc), MAXU); } static u32 U(int i) { return M32(0x4585f8) + i * 0x266; }
static int lives(u32 u) { return !(M8(u + 0x21c) & 2) && !M16(M32(u + 0x1c) + 0x10); } static int own(u32 u) { return (s16)M16(u + 0x212); } static int kind(u32 u) { return (s16)M16(u + 0x264); }
static int friends(int p, int q) { return p == q || (M16(R(p) + 0x8a) >> q & 1); } static int plays(int p) { return p >= 0 && p < 4 && M16(R(p) + 0x8c) && pact_size(p) > 0; }
static int gap(u32 a, u32 b) { return max(abs((s16)M16(a + 0x222) - (s16)M16(b + 0x222)), abs((s16)M16(a + 0x224) - (s16)M16(b + 0x224))) / 32; }
static int g_vet[4];     /* a country could not pay its veterans */
/* What an agent does decides who he is: a saboteur, a spy, or an envoy: a country calls him a diplomat, a company a lawyer, a band of mercenaries a negotiator. An envoy travels openly and nobody may shoot at him,
   but somebody may still do it. Then the conscripts of his country fight harder for a minute, and everybody remembers who did it. Who kills a spy or a saboteur is proud of it: his army fights harder */
enum { SABOTEUR = 1, SPY, DIPLOMAT, LAWYER, NEGOTIATOR }; static Agent *agent(u32 u); static u32 g_alert[4], g_fury[4], g_cheer[4], g_murder[4];
int spy_role(u32 u) { int m = agent(u)->mission; return m == BLOW_UP ? gates(own(u)) ? NEGOTIATOR : SABOTEUR : !talks(m) ? SPY : m >= CEASE ? DIPLOMAT : army_band(own(u)) ? NEGOTIATOR : army_company(own(u)) ? LAWYER : DIPLOMAT; }
static int envoy(u32 u) { Agent *a; return kind(u) == AGENT && talks((a = agent(u))->mission) && !a->dress && a->open && M32(0x4585cc) - a->open >= 100; }     /* known as one for five seconds */
static int g_sent; int spy_sent(void) { return g_sent; }     /* how often he went to report */
static int hired(u32 u);
/* What evens the sides out, found in test wars: a country's regular troops hold together, rebels know every ditch. per cent, by the part of the army that is no company */
static int drill(int p) { return !large_on() || war_even() || war_lesson() || army_band(p) ? 0 : army_rebel(p) ? 3 : 3 * (100 - army_share(p)) / 100; }
static int force(u32 a) { int p = own(a), n = 100 + (hire_zealot(a) ? 2 * faith(p) : 0) + lead_force(a); u32 t = M32(0x4585cc); if (p < 0 || p > 3) return n; if (!hired(a)) n += victory_force(p) + drill(p) / 2; if (combat_paid(p)) n += 20; n += claim_force(p); if (t < g_fury[p] && !hire_firm(a)) n += 25; if (t < g_cheer[p]) n += 15; return n; }     /* per cent: the damage he does */
static int harm(u32 u) { int p = own(u), n = 100 - (hire_zealot(u) ? 3 * faith(p) : 0) - (large_on() && !war_even() && p >= 0 && p < 4 && army_band(p) ? army_zealot(p) ? 11 : 18 : 0) - lead_shield(u) - rank_dodge(u); u32 t = M32(0x4585cc); if (p < 0 || p > 3) return n; if (!hired(u)) n -= victory_force(p) / 2 + drill(p); if (combat_paid(p)) n -= 10; n -= claim_shield(p); if (t < g_fury[p] && !hire_firm(u)) n -= 20; if (t < g_cheer[p]) n -= 10; return max(n, 25); }     /* and takes */
const char *spy_spirit(int p) { static char f[24]; if (p >= 0 && p < 4 && army_zealot(p)) { sprintf(f, ", faith %d", faith(p)); return f; } if (combat_paid(p)) return ", combat pay"; if (victories(p) || claim_force(p)) { sprintf(f, ", %d%% stronger", victory_force(p) + claim_force(p)); return f; } { u32 t = M32(0x4585cc); return p < 0 || p > 3 ? "" : t < g_fury[p] && !army_company(p) ? ", enraged" : t < g_cheer[p] ? ", high morale" : ""; } }
static void tell(int p, int q, const char *f, const char *who); static const char *const g_role[6] = {"Agent", "Saboteur", "Spy", "Diplomat", "Lawyer", "Negotiator"};
static void fallen(int q, int p, int role) {          /* army p has killed an agent of army q */
    int r; if (!plays(p) || q < 0 || q > 3 || p == q) return; LOG("spy: army %d killed a %s of army %d", p, g_role[role], q);
    if (role < DIPLOMAT) { g_cheer[p] = M32(0x4585cc) + 1200; war_hurt(q, p, 30); if (p == me()) tell(p, q, role == SPY ? "You caught a spy of %s. Your soldiers fight harder" : "You caught a saboteur of %s. Your soldiers fight harder", pact_name(q)); else tell(p, q, role == SPY ? "Your spy was killed. The soldiers of %s cheer" : "Your saboteur was killed. The soldiers of %s cheer", pact_name(p)); return; }
    g_fury[q] = M32(0x4585cc) + 1200; war_hurt(q, p, 200); for (r = 0; r < 4; r++) if (r != p && plays(r) && !friends(r, p)) { if (r != q) war_hurt(r, p, friends(r, q) ? 120 : 50); if ((r == q || friends(r, q)) && (war_cpu(r))) ai_turn_on(r, p); }
    if (q == me()) tell(p, q, role == LAWYER ? "%s killed your lawyer. Nobody will forget it" : role == NEGOTIATOR ? "%s killed your negotiator. Nobody will forget it" : "%s killed your diplomat. Your conscripts want revenge", pact_name(p)); else tell(p, q, role == LAWYER ? "You killed the lawyer of %s. It is coming for you" : role == NEGOTIATOR ? "You killed the negotiator of %s. They are coming for you" : "You killed the diplomat of %s. It is coming for you", pact_name(q));
}
static void outrages(void) {                          /* every five seconds: does a rival lose his temper with an envoy near his soldiers */
    int i, k, q; u32 t = M32(0x4585cc); for (i = 0; i < units(); i++) { u32 u = U(i); int near_ = 0; if (!lives(u) || !envoy(u)) continue; for (k = 0; k < units(); k++) { u32 v = U(k); if (lives(v) && own(v) >= 0 && own(v) < 4 && (s16)M16(v + 0x1ea) > 0 && gap(u, v) < 7) near_ |= 1 << own(v); }
        for (q = 0; q < 4; q++) if (near_ >> q & 1 && plays(q) && !friends(q, own(u)) && (war_cpu(q)) && t >= g_murder[q] && war_any(100) < (army_rebel(q) ? 15 : 1 + war_grudge(q, own(u)) / 40 + (war_kind(q) == 0))) { g_murder[q] = t + 200; LOG("spy: army %d does not respect the envoy of army %d", q, own(u)); } }
}
int spy_unpaid(int p) { return g_unpaid[p & 3]; }
static int broke(int p) { return g_unpaid[p] > 1; }     /* twice without pay */
static Agent *agent(u32 u) { int i = (int)((u - M32(0x4585f8)) / 0x266); Agent *a; u16 s = M16(M32(u + 0x1c) + 0x26); if (i < 0 || i >= MAXU || (kind(u) != AGENT && !assassin(u))) return NULL; a = &g_agent[i]; if (a->serial != s) { memset(a, 0, sizeof *a); a->serial = s; if (kind(u) == AGENT && !can(own(u), BLOW_UP)) { a->mission = NEGOTIATE; a->open = M32(0x4585cc) + 1; } } return a; }     /* a company has no saboteurs: he begins as a lawyer */
static int dress(u32 u) { Agent *a = agent(u); return a ? a->dress - 1 : -1; }
static int g_suits; int spy_suits(void) { return g_suits; }     /* how often the player had somebody change */
/* Hired soldiers: a mark in bytes of UnitExtra that the game does not use, so saved games keep it */
#define HIRED 0x4352454du
static int hired(u32 u) { return M32(M32(u + 0x1c) + 0x48) == HIRED || assassin(u); }
int spy_is_hired(u32 u) { return hired(u); } static int g_fame;     /* what hired soldiers have destroyed in this war */
int spy_hired(int p) { int i, n = 0; for (i = 0; i < units(); i++) n += lives(U(i)) && own(U(i)) == p && hired(U(i)); return n; }
void spy_new_map(void) { dipl_new_map(); field_new_map(); faith_new_map(); claim_new_map(); plan_new_map(); goal_new_map(); intel_new_map(); memset(g_fury, 0, sizeof g_fury); memset(g_cheer, 0, sizeof g_cheer); memset(g_murder, 0, sizeof g_murder); memset(g_alert, 0, sizeof g_alert); hire_new_map(); debt_new_map(); memset(g_vet, 0, sizeof g_vet); memset(g_agent, 0, sizeof g_agent); memset(g_plan, 0, sizeof g_plan); memset(g_paid, 0, sizeof g_paid); g_told = g_tick = 0; g_nhid = g_first = g_fame = 0; memset(g_unpaid, 0, sizeof g_unpaid); }
static void put_on(u32 u, int q) {                    /* q -1: his own uniform */
    Agent *a = agent(u); int i, k = (int)((u - M32(0x4585f8)) / 0x266); if (!a || a->dress == q + 1) return; LOG("spy: agent %d of army %d %s %d", k, own(u), q < 0 ? "shows his own uniform, was in that of army" : "wears the uniform of army", q < 0 ? a->dress - 1 : q); a->dress = (s8)(q + 1); a->since = M32(0x4585cc);
    if (q >= 0) for (i = 0; i < units(); i++) { u32 v = U(i); if (!(M8(v + 0x21c) & 2) && friends(own(v), q) && (s16)M16(v + 0x248) == k) { M16(v + 0x248) = 0xffff; game(0x437e14, v, 0, 0, 0); } }     /* who was after him loses him */
}
void spy_draw(int on) {                               /* while the pictures are chosen he belongs to the army whose uniform he wears */
    int i; if (on) { g_nhid = 0; if (!large_on()) return; for (i = 0; i < units(); i++) { u32 u = U(i); int d; if (M8(u + 0x21c) & 2) continue; if (kind(u) == AGENT || (assassin(u) && dress(u) >= 0)) { int r = 0, p = own(u); if (p < 0 || p > 7) continue; if (kind(u) != AGENT) r = p == me() || pact_side(p) == 1 ? 3 : 0; else { r = spy_icon(u); r = r == SPY ? 1 : r >= DIPLOMAT ? 2 : 0; } if ((d = dress(u)) < 0) d = p; if (!r && d == p) continue; d |= r << 10; }     /* 1024: his own model, as far as the player may know */ else { d = own(u); if (d > 7) continue; if (d < 4 && hired(u) && !hire_rebels(d + 4)) d += 4; { int r = rank_of(u), s = rnd_shine(u); if (!s) s = min(r, 2); d |= s << 4 | r << 6 | (hire_zealot(u) ? 256 : 0) | (lead_kind(u) ? lead_kind(u) > 4 ? 5 : 3 + lead_kind(u) : assassin(u) ? 3 : 0) << 10; }     /* 256: the white of a zealot */ if (d == own(u)) continue; }     /* the colours of players 5 to 8 are free: hired soldiers wear them */
        g_hid[g_nhid] = i; g_own[g_nhid++] = (s16)M16(u + 0x212); M16(u + 0x212) = (u16)d; } }
    else { while (g_nhid > 0) { g_nhid--; M16(U(g_hid[g_nhid]) + 0x212) = (u16)g_own[g_nhid]; } }
}
/* Nobody shoots by himself at a man in his own uniform, and he does not give himself away. An order to attack him works */
void orig_00415528(Cpu *c); void hook_00415528(Cpu *c) { if (large_on() && (kind(EAX) == AGENT || assassin(EAX)) && dress(EAX) >= 0) { EAX = 0xffffffff; RET(0); return; } g_scan++; orig_00415528(c); g_scan--; }
void orig_004154B0(Cpu *c); void hook_004154B0(Cpu *c) { int d; if (g_scan && kind(EDX) == AGENT && large_on() && envoy(EDX) && (own(EAX) < 0 || own(EAX) > 3 || M32(0x4585cc) >= g_murder[own(EAX)])) { EAX = 0; RET(0); return; }     /* immunity */
    if (g_scan && large_on() && (kind(EDX) == AGENT || assassin(EDX)) && (d = dress(EDX)) >= 0 && friends(own(EAX), d)) { EAX = 0; RET(0); return; } orig_004154B0(c); }

/* ---- uniforms ----
   Saboteurs, spies and assassins can put on the uniform of an enemy at any time; then nobody of that army shoots at them. What gives them away: changing clothes while an enemy looks on, being seen in their
   own uniform, being seen beside their own soldiers or buildings without anybody shooting at them, and a shot of their own. An army that is alarmed sends soldiers after him and checks papers for a minute */
enum { CLOTHES, OWN, HOME, SHOT, PAPERS };
static int undercover(u32 u) { int r; return assassin(u) || (kind(u) == AGENT && ((r = spy_role(u)) == SABOTEUR || r == SPY)); }
int spy_hidden(u32 u, int p) { int d; return (kind(u) == AGENT || assassin(u)) && (d = dress(u)) >= 0 && friends(p, d); }     /* army p takes him for one of its own */
static int looks(int q, u32 u, int far_) { if (field_sky()) far_ = max(far_ * 2 / 3, 2);            /* does a soldier or a turret of army q, or of a friend of it, see him */
    int i; for (i = 0; i < units(); i++) { u32 v = U(i); if (v != u && lives(v) && own(v) >= 0 && own(v) < 4 && own(v) != own(u) && friends(own(v), q) && !friends(own(v), own(u)) && (s16)M16(v + 0x1ea) > 0 && gap(u, v) <= far_ && !(assassin(v) && dress(v) >= 0)) return 1; }
    for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; int o = (s16)M16(b + 0x92); if (!(M8(b + 0xc8) & 2) && (s16)M16(b + 0xde) == 16 && o >= 0 && o < 4 && friends(o, q) && !friends(o, own(u)) && max(abs((s16)M16(b + 0xc4) - (s16)M16(u + 0x222)), abs((s16)M16(b + 0xc6) - (s16)M16(u + 0x224))) / 32 <= far_) return 1; } return 0;
}
static int at_home(u32 u) {                           /* beside his own soldiers or buildings */
    int i; for (i = 0; i < units(); i++) { u32 v = U(i); if (v != u && lives(v) && own(v) == own(u) && (s16)M16(v + 0x1ea) > 0 && !(assassin(v) && dress(v) >= 0) && gap(u, v) <= 5) return 1; }
    for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if (!(M8(b + 0xc8) & 2) && (s16)M16(b + 0x92) == own(u) && max(abs((s16)M16(b + 0xc4) - (s16)M16(u + 0x222)), abs((s16)M16(b + 0xc6) - (s16)M16(u + 0x224))) / 32 <= 7) return 1; } return 0;
}
static void alarm_(u32 u, int q, int why) {           /* army q knows who he is */
    static const char *const mine[5] = {"%s saw your man change his uniform. It is alarmed", "%s has seen your man in his own uniform. It is alarmed", "%s saw your own men let him pass. It is alarmed", "%s knows your assassin now. It is alarmed", "%s checked his papers. It is alarmed"};
    static const char *const his[5] = {"A man of %s changed his uniform before your eyes", "Your guards have seen an agent of %s", "Somebody in your uniform walks freely among the men of %s", "An assassin of %s wore your uniform", "There is an agent of %s in your army"};
    int i, n = 0, p = own(u), k = (int)((u - M32(0x4585f8)) / 0x266); u32 t = M32(0x4585cc); if (q < 0 || q > 3 || !plays(q) || friends(p, q)) return; put_on(u, -1); if (t >= g_alert[q]) { if (p == me()) tell(p, q, mine[why], pact_name(q)); else tell(p, q, his[why], pact_name(p)); }
    if (war_cpu(q)) for (i = 0; i < units() && n < 5; i++) { u32 v = U(i); if (lives(v) && own(v) == q && (s16)M16(v + 0x1ea) > 0 && !(M8(v + 0x210) & 3) && (s16)M16(v + 0x248) < 0 && gap(u, v) <= 14) { rts_attack(q, i, k); n++; } }
    LOG("spy: army %d is alarmed, cause %d, by unit %d of army %d; %d soldiers go after him", q, why, k, p, n); g_alert[q] = t + 1200;
}
static int change(u32 u, int q) {                     /* somebody picks a uniform; 0: he was seen */
    int r; if (dress(u) == q) return 1; for (r = 0; r < 4; r++) if (plays(r) && !friends(r, own(u)) && looks(r, u, 6)) { alarm_(u, r, CLOTHES); return 0; } put_on(u, q); return 1;
}
static void shows(u32 a) { int q; if ((kind(a) == AGENT || assassin(a)) && (q = dress(a)) >= 0) { if (looks(q, a, 14)) alarm_(a, q, SHOT); else put_on(a, -1); } }     /* he shoots */
static void cover(void) {                             /* once a second */
    int i, q; u32 t = M32(0x4585cc); for (i = 0; i < units(); i++) { u32 u = U(i); int d; if ((kind(u) != AGENT && !assassin(u)) || !lives(u) || own(u) < 0 || own(u) > 3) continue; d = dress(u);
        if (d < 0) { if (kind(u) == AGENT && undercover(u) && !hire_firm(u)) for (q = 0; q < 4; q++) if (plays(q) && !friends(q, own(u)) && t >= g_alert[q] && looks(q, u, 7) && war_any(100) < 35) alarm_(u, q, OWN); continue; }
        if (!plays(d) || friends(d, own(u))) { put_on(u, -1); continue; } if (t < g_alert[d] && looks(d, u, 5) && war_any(100) < 12) { alarm_(u, d, PAPERS); continue; }
        if (looks(d, u, 9) && war_any(100) < 25 && at_home(u)) alarm_(u, d, HOME); }
}

/* ---- soldiers who are about to die may change sides ---- */
static int steady(u32 v) { return kind(v) == AGENT && envoy(v) && spy_role(v) == DIPLOMAT; }     /* soldiers near a diplomat stay with their army */
static int turns(u32 u, u32 a, int q, int p) {        /* per cent */
    int i, with = 0, against = 0, spy = 0, s = max(pact_size(p), 1) * 100 / max(pact_size(q), 1), n = 3, worn = pact_worn(q); (void)a;
    for (i = 0; i < units(); i++) { u32 v = U(i); int o; if (!lives(v) || gap(u, v) > 8) continue; o = own(v); if (o == q && steady(v)) return 0; if (kind(v) == AGENT && o == p && dress(v) == q) spy = 1; if ((s16)M16(v + 0x1ea) <= 0) continue; if (friends(o, q)) with++; else if (friends(o, p)) against++; }
    if (s > 100) n += min((s - 100) / 8, 14); else if (s < 75 && worn > 80) n -= 2;     /* the war */
    if (worn < 60) n += (60 - worn) / 4; if (against > 2 * with) n += 8; else if (with > 2 * against) n -= 2;     /* the army, this battle */
    if (army_rebel(q) || hire_zealot(u) || lead_kind(u) || lead_steady(u) || (army_zealot(p) && hire_firm(u))) return 0; if (hire_firm(u)) { int l = hire_loyal(u); n = broke(q) ? n + 15 : l < 30 ? n + 12 : l < 50 ? n : l < 80 ? min(n, 3) : 0; }     /* mercenaries stay as long as they are paid and content */
    else if (pact_failing(q)) n += 6; else n = min(n, 1) + (g_vet[q & 3] ? 3 * rank_of(u) : 0);     /* a country's soldiers stay with it, unless the leader fails or the end is near */
    if (spy) n += 8; if (army_rebel(p)) n = max(n, 1) + (hire_loyal(u) < 60 ? 14 : 7); if (war_kind(q) == 1) n -= 2;     /* rebels speak to those who still serve */ if (war_man(q)) n /= 2; if (army_zealot(p) && !faith_lost(p)) return min(max(n, 2) + 20 + 6 * faith(p), 80); if (faith(p) && hire_zealots(p)) return min(max(n, 0) + 8 + 4 * faith(p), 55); return min(max(n, 0), 35);     /* faith wins people over */
}
int spy_silent(void) { return g_quiet > 0; }
static int change_side(u32 u, u32 a, int p) {
    int q = own(u), max_ = (s16)M16(u + 0x1e8); u32 x = M32(u + 0x1c), proof = R(q) + 0x86; u16 was = M16(proof); char b[120], name[17];
    M16(proof) = 0; M16(x + 0x2e) = 1; game(0x438694, u, a, 1000, 0); M16(proof) = was; if (own(u) != p) { M16(x + 0x2e) = 100; return 0; }
    M16(x + 0x2e) = 100; M16(x + 0x24) = M16(R(p) + 0x8a); M16(u + 0x236) = 0; M16(u + 0x248) = 0xffff; game(0x437e14, u, 0, 0, 0); if ((s16)M16(u + 0x1e6) * 5 < max_ * 2) M16(u + 0x1e6) = (u16)max(max_ * 2 / 5, 1);
    if (M32(R(p)) == 1 && (s16)M16(u + 0x1ea) > 0) M8(u + 0x210) |= 0x40; else M8(u + 0x210) &= ~0x40;
    if (!assassin(u)) { if (army_company(p)) M32(x + 0x48) = 0; M16(x + 0x20) = 0; M16(x + 0x40) &= 0xff03; } hire_sign(u, 60); goal_join(p); if (g_quiet) return 1;
    memcpy(name, MEM(u), 16); name[16] = 0; LOG("spy: %s of army %d changes sides to army %d", name, q, p); war_hurt(q, p, 3);
    if ((p == me() || q == me()) && (!g_told || M32(0x4585cc) - g_told > 100)) { g_told = M32(0x4585cc); if (p == me()) sprintf(b, "%s of %s changes sides to you", name, pact_name(q)); else sprintf(b, "One of your units changes sides to %s: %s", pact_name(p), name); notice(b); } return 1;
}
void orig_0043850C(Cpu *c); void hook_0043850C(Cpu *c) {     /* damage; EAX: the unit, EDX: who shoots or 0, EBX: how much */
    u32 u = EAX, a = EDX; int hp, top, p, q, k, role = 0; if (large_on() && kind(u) == AGENT && lives(u)) { role = spy_role(u); if (envoy(u) && (!a || M16(a + 0x248) != (u - M32(0x4585f8)) / 0x266)) { EAX = 0; RET(0); return; } }     /* no stray shot hits an envoy: only who aims at him */
    if (large_on() && (s32)EBX > 0) film_hit((s16)M16(u + 0x222), (s16)M16(u + 0x224), (s32)EBX);
    if (!a || !large_on() || (s32)EBX <= 0 || (s32)EBX >= 30000) { orig_0043850C(c); return; }
    if (dipl_truce(own(a), own(u))) { if (dipl_meant(a)) dipl_break(own(a), own(u)); else { EAX = 0; RET(0); return; } }
    shows(a); EBX = band_damage(a, EBX); EBX = EBX * hire_zeal(a) / 100; EBX = EBX * (100 + 6 * blessed(a)) / 100 * (100 - 3 * blessed(u)) / 100; if (hire_devoted(u)) EBX = max(EBX * 4 / 5, 1); EBX = max((s32)EBX * (force(a) + duty_force(a, u)) / 100 * max(harm(u) - duty_shield(u), 20) / 100 * field_force(a) / 100, 1); if (hired(a)) EBX = EBX * 3 / 2; if (assassin(u)) EBX = max((s32)EBX * 2 / 5, 1); if (lead_kind(u) || lead_kind(a)) EBX = lead_blow(a, u, EBX, assassin(a));                  /* they know their trade */ if (zealot_hates(a, u)) EBX = EBX * 6 / 5; EBX = assassin_blow(a, u, EBX, own(u) >= 0 && own(u) < 4 && (broke(own(u)) || g_vet[own(u)] || (!hire_firm(u) && hire_loyal(u) < 45) || (hire_zealot(u) && faith_lost(own(u))) || pact_failing(own(u))));
    hp = (s16)M16(u + 0x1e6); top = (s16)M16(u + 0x1e8); p = own(a); q = own(u); k = kind(u);
    if (hp > 0 && hp * 4 > top && (hp - (int)EBX) * 4 <= top && plays(p) && plays(q) && !friends(p, q) && lives(u) && !(M8(u + 0x210) & 0x11) && k != 4 && k != 5 && k != AGENT && k != 20 && !assassin(a) && war_any(100) < turns(u, a, q, p) && change_side(u, a, p)) { EAX = 0; RET(0); return; }
    { int hero = hired(a), n, worth = 0; for (n = 0; n < 4; n++) worth += max((s16)M16(M32(0x4585f0) + kind(u) * 0x266 + 0x1dc + 2 * n), 0); orig_0043850C(c); if (M8(u + 0x21c) & 2 && q != p) { if (k == 16 || k == 19) dipl_lost(q); ai_loss(p, q, worth); econ_kill(p, q, u, worth); goal_kill(p, q); assassin_kill(a, u); lead_kill(a, u); duty_kill(a, u); if (role) fallen(q, p, role); if (hero) g_fame++; if (plays(p)) band_loot(p, u); } }
}

void orig_00406F94(Cpu *c); void hook_00406F94(Cpu *c) { if (EDX && large_on() && (s32)EBX > 0 && dipl_truce(own(EDX), (s16)M16(EAX + 0x92))) { if (dipl_meant(EDX)) dipl_break(own(EDX), (s16)M16(EAX + 0x92)); else { EAX = 0; RET(0); return; } } if (EDX && large_on() && (s32)EBX > 0 && (s32)EBX < 10000) { shows(EDX); EBX = band_damage(EDX, EBX); EBX = max((s32)EBX * hire_zeal(EDX) / 100 * (100 + 6 * blessed(EDX)) / 100, 1); EBX = max((s32)EBX * force(EDX) / 100 * field_force(EDX) / 100 * field_shield(EAX) / 100, 1); if (hired(EDX)) EBX = EBX * 3 / 2; } { u32 h = EAX, a = EDX; if (a && large_on()) film_hit((s16)M16(h + 0xc4), (s16)M16(h + 0xc6), (s32)EBX); int q = (s16)M16(h + 0x92), was = !(M8(h + 0xc8) & 2); orig_00406F94(c); if (a && large_on() && was && M8(h + 0xc8) & 2 && q != own(a)) { ai_loss(own(a), q, max((s16)M16(h + 0x6c), 500)); econ_raze(own(a), q, max((s16)M16(h + 0x6c), 500)); } if (a && large_on() && was && M8(h + 0xc8) & 2 && h >= M32(0x4586b8) && own(a) >= 0 && own(a) < 4 && q >= 0 && q < 4) faith_house(own(a), q); } }     /* damage to a building; EDX: the unit that shoots */

/* ---- missions ---- */
static void tell(int p, int q, const char *f, const char *who) { char b[200]; if (p != me() && q != me()) return; _snprintf(b, sizeof b - 1, f, who); b[sizeof b - 1] = 0; pact_news(b); }
static int away(u32 u, int p, int q, int danger) {     /* 1: he was caught */
    if (war_any(100) >= danger) return 0; LOG("spy: agent of army %d caught by army %d", p, q); fallen(p, q, spy_role(u)); war_hurt(q, p, 30); game(0x43822c, u, 0, 0, 0); return 1;
}
static int act(u32 u, int q) {                        /* he stands at a building of army q; 1: he is dead */
    int p = own(u), a = 0, b = 0; char t[160]; Agent *g = agent(u); LOG("spy: agent of army %d at army %d: %s", p, q, g_mission[g->mission]);
    switch (g->mission) {
    case REPORT: intel_report(p, q); put_on(u, q); return 0;     /* he stays, and keeps it up to date */
    case STEAL: intel_steal(p, q); pact_rob(q, p, &a, &b); econ_ruthless(p, 2); if (p == me()) { sprintf(t, "Your agent has robbed %%s: %d LED and %d oil for you", a, b); tell(p, q, t, pact_name(q)); } else { sprintf(t, "An agent of %%s has robbed you of %d LED and %d oil", 2 * a, 2 * b); tell(p, q, t, pact_name(p)); } return away(u, p, q, 35);
    case DISTRUST: pact_poison(q, p); return away(u, p, q, 30);
    case NEGOTIATE: pact_envoy(p, q); claim_talks(p, q); if (friends(p, q)) put_on(u, -1); return war_grudge(q, p) > 200 ? away(u, p, q, 30) : 0;
    case HIDE: case BRIBE: put_on(u, q); return 0;
    case CEASE: case PRISONERS: case EMBARGO: dipl_act(p, q, g->mission - CEASE); return 0;
    }
    return 0;
}
void orig_00431864(Cpu *c); void hook_00431864(Cpu *c) {     /* a saboteur has arrived; EAX: the unit. The mission he was sent on, or the original's */
    u32 u = EAX, b; Agent *a; int k, q; if (replay_on() || (large_on() && !g_netwar && M32(0x45847c))) { EAX = 0; RET(0); return; }     /* the war is over, and its replay changes nothing */ if (!large_on() || !(a = agent(u)) || (a->mission == BLOW_UP && !band_homeless(own(u))) || (k = (s16)M16(u + 0x202)) < 0 || k >= (int)M32(0x4586bc)) { orig_00431864(c); return; }
    b = M32(0x4586b8) + k * 0x114; q = (s16)M16(b + 0x92); if (M8(b + 0xc8) & 2 || q == own(u) || !plays(q)) { orig_00431864(c); return; }
    if (a->mission == BLOW_UP) { if (!friends(own(u), q)) band_gates(own(u), b); game(0x43822c, u, 0, 0, 0); EAX = 1; RET(0); return; }     /* a band wants the building, not its ruins */
    if (act(u, q)) { EAX = 1; RET(0); return; } M16(u + 0x200) = 0; if (M16(u + 0x1d2) != 3) { game(0x437d18, u, 3, 0, 0); game(0x437d18, u, 3, 1, 0); } EAX = 0; RET(0);
}
static int near_foe(u32 u) { int i, best = -1, d = 1 << 30, k; for (i = 0; i < units(); i++) { u32 v = U(i); if (lives(v) && plays(own(v)) && !friends(own(u), own(v)) && (k = gap(u, v)) < d) { d = k; best = own(v); } } return best; }
static void papers(u32 u) {                           /* every second: an envoy who lays a claim has to stand still for ten seconds */
    Agent *a = agent(u); u32 t = M32(0x4585cc); if (a->mission != CLAIM) return; if (M16(u + 0x200) || (s16)M16(u + 0x18) != -1) { a->since = t; return; } if (t - a->since >= 200 && claim_lay(u)) { a->mission = NEGOTIATE; a->since = t; }
}
static void hidden_(u32 u);
static void hidden(u32 u) { if (!can(own(u), agent(u)->mission)) { agent(u)->mission = can(own(u), NEGOTIATE) ? NEGOTIATE : BLOW_UP; put_on(u, -1); return; } if (agent(u)->mission == REPORT && dress(u) >= 0) intel_stay(u, dress(u)); hidden_(u); }
static void hidden_(u32 u) {                           /* every five seconds: he hurts who stands next to him, and may be found out */
    int i, p = own(u), q = dress(u), n = 0, pick = -1; u32 v; if (!plays(q) || friends(p, q)) { put_on(u, -1); return; }
    for (i = 0; i < units(); i++) { v = U(i); if (lives(v) && own(v) == q && gap(u, v) <= 3 && !(M8(v + 0x210) & 1) && kind(v) != AGENT && war_any(++n) == 0) pick = i; } if (pick < 0) return;
    if (agent(u)->mission == HIDE && war_any(2)) { char name[17]; v = U(pick); memcpy(name, MEM(v), 16); name[16] = 0; LOG("spy: agent of army %d strikes %s of army %d", p, name, q); game(0x43850c, v, 0, max((s16)M16(v + 0x1e8) / 2, 20), p); }
    if (war_any(100) < (agent(u)->mission == HIDE ? 9 : 3)) { LOG("spy: agent of army %d found out by army %d", p, q); if (p == me()) tell(p, q, "Your agent is found out by %s", pact_name(q)); else tell(p, q, "There is an agent of %s in your army", pact_name(p)); put_on(u, -1); g_alert[q] = max(g_alert[q], M32(0x4585cc) + 1200); }
}
static void bribe(u32 u) {                            /* every three seconds: money for the nearest soldier */
    int i, k, d = 7, p = own(u), pick = -1, q, price, luck, firm; u32 v; char name[17], b[120]; for (i = 0; i < units(); i++) { v = U(i); if (lives(v) && plays(own(v)) && !friends(p, own(v)) && !(M8(v + 0x210) & 0x11) && kind(v) != AGENT && !lead_kind(v) && (k = gap(u, v)) < d) { d = k; pick = i; } } if (pick < 0) return;
    v = U(pick); q = own(v); for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == q && gap(v, U(i)) <= 8 && steady(U(i))) return; firm = hire_firm(v); for (price = i = 0; i < 4; i++) price += max((s16)M16(v + 0x1dc + 2 * i), 0); price = max(price * (firm ? 50 : 25) / 100, firm ? 150 : 75); if (firm) price = price * (50 + hire_loyal(v)) / 120; luck = army_rebel(q) ? 0 : firm ? min(130 - hire_loyal(v) + 25 * broke(q), 95) : pact_failing(q) ? 50 : 12;
    memcpy(name, MEM(v), 16); name[16] = 0; if (pact_stock(p, 0) < price) { if (p == me()) { sprintf(b, "Your agent needs %d LED to bribe: %s", price, name); notice(b); } return; }
    if (war_any(100) < luck) { if (!change_side(v, u, p)) return; pact_pay(p, price); LOG("spy: agent of army %d bribes %s of army %d for %d LED", p, name, q, price); if (p == me()) { sprintf(b, "%s of %s joins you for %d LED", name, pact_name(q), price); notice(b); } }
    else { LOG("spy: %s of army %d refuses the bribe of army %d", name, q, p); if (war_any(100) < 25) { if (p == me()) tell(p, q, "Your agent is found out by %s", pact_name(q)); else tell(p, q, "There is an agent of %s in your army", pact_name(p)); put_on(u, -1); agent(u)->mission = can(p, BLOW_UP) ? BLOW_UP : NEGOTIATE; } }
}
static int men(int p, int type) { int i, n = 0; for (i = 0; i < units(); i++) n += !(M8(U(i) + 0x21c) & 2) && own(U(i)) == p && kind(U(i)) == type; return n; }
static int empty_(int x, int y) { u8 f = (u8)M8(M32(0x4585e8) + (y * M32(0x488248) + x) * 0x1a); return !(f & 0x31); }     /* land, and nobody there */
int spy_place(int type, int p, int x, int y) {        /* a man on the next free cell */
    int r, X, Y, n = men(p, type); for (r = 1; r < 8; r++) for (Y = y - r; Y <= y + r; Y++) for (X = x - r; X <= x + r; X += Y == y - r || Y == y + r ? 1 : 2 * r)
        if (X > 1 && Y > 1 && X < (int)M32(0x4585d4) - 2 && Y < (int)M32(0x4585d8) - 2 && empty_(X, Y)) { place_unit(type, p, X, Y); if (men(p, type) > n) { rnd_free(); return 1; } } return 0;
}
static u32 barracks(int p) { int i; for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; int t = (s16)M16(b + 0xde); if (!(M8(b + 0xc8) & 2) && (s16)M16(b + 0x92) == p && (t == 5 || t == 9) && (s16)M16(b + 0xf8) < 1) return b; } return 0; }
int spy_hire(int p) {                                 /* 0: he stands at the barracks; 1: no money, 2: no barracks, 3: enough of them */
    u32 b; if (men(p, AGENT) >= 3) return 3; if (pact_stock(p, 0) < 1200) return 1; { int x, y; if (band_camp(p, &x, &y)) { if (!spy_place(AGENT, p, x, y)) return 2; pact_pay(p, 1200); LOG("spy: army %d hires an agent in the field", p); return 0; } } if (!(b = barracks(p)) || !spy_place(AGENT, p, (s16)M16(b + 0xc4) / 32 + 2, (s16)M16(b + 0xc6) / 32 + 4)) return 2; pact_pay(p, 1200); LOG("spy: army %d hires an agent", p); return 0;
}
/* A country can hire mercenaries: dear, better shots, in black uniforms with the colour of their employer. Who has more money can hire them away */
int spy_price(void) { return min(3000 + 100 * g_fame, 9000); }     /* success has its price */
int spy_fame_rank(void) { return g_fame >= 60 ? 3 : g_fame >= 30 ? 2 : g_fame >= 10 ? 1 : 0; }
static int outbid(u32 u) { return (assassin(u) ? assassin_price() : 0) + (400 + 200 * rank_of(u)) * (50 + hire_loyal(u)) / 120; }     /* the higher the rank and the more loyal, the dearer */
int spy_mercs(int p, int led, int loyal) {                                /* 0: five of them stand at the barracks; 1: no money, 2: no barracks, 3: enough, 4: a company has nobody else */
    static const u8 troop[5] = {19, 1, 19, 1, 3}; int i, k, n = 0; u32 b; if (army_band(p) || army_rebel(p)) return 4;     /* a band is made of them, and zealots despise them */ if (spy_hired(p) > 25) return 3; if (pact_stock(p, 0) < led) return 1; if (!(b = barracks(p))) return 2;
    for (k = 0; k < 5; k++) { u8 *seen = calloc(MAXU, 1); if (!seen) break; for (i = 0; i < units(); i++) seen[i] = !(M8(U(i) + 0x21c) & 2); if (spy_place(troop[k], p, (s16)M16(b + 0xc4) / 32 + 2, (s16)M16(b + 0xc6) / 32 + 4)) for (i = 0; i < units(); i++) if (!seen[i] && lives(U(i)) && own(U(i)) == p && kind(U(i)) == troop[k]) { M32(M32(U(i) + 0x1c) + 0x48) = HIRED; rank_set(U(i), spy_fame_rank()); hire_sign(U(i), loyal); if (M32(R(p)) == 1) M8(U(i) + 0x210) |= 0x40; n++; } free(seen); }
    if (!n) return 2; LOG("spy: army %d hires %d mercenaries for %d LED", p, n, led); pact_pay(p, led); return 0;
}
int spy_outbid(int p, int q) {                        /* up to half of the mercenaries of army q go over to army p, who has more money; how many */
    int i, l, k, n = 0, most = (spy_hired(q) + 1) / 2; u32 a = 0; if (friends(p, q) || pact_stock(p, 0) <= pact_stock(q, 0) || army_rebel(p)) return 0; for (i = 0; i < units() && !a; i++) if (lives(U(i)) && own(U(i)) == p) a = U(i); if (!a) return 0;
    g_quiet++; for (l = 30; l < 121; l += 30) for (i = 0; i < units() && n < most; i++) { u32 u = U(i); if (lives(u) && own(u) == q && hired(u) && hire_loyal(u) < (broke(q) ? l : min(l, 85)) && pact_stock(p, 0) >= outbid(u) && (k = outbid(u)) != 0 && change_side(u, a, p)) { pact_pay(p, k); n++; } } g_quiet--;
    if (n) { war_hurt(q, p, 40); LOG("spy: army %d hires %d mercenaries away from army %d", p, n, q); } return n;
}
int spy_turn(int q, int p, int most) {                /* units of army q that go along with army p */
    int i, n = 0; u32 a = 0; for (i = 0; i < units() && !a; i++) if (lives(U(i)) && own(U(i)) == p) a = U(i); if (!a) return 0; g_quiet++; for (i = units() - 1; i >= 0 && (n < most || most < 0); i--) { u32 u = U(i); int k = kind(u); if (most < 0) { if (lives(u) && own(u) == q && change_side(u, a, p)) n++; continue; } if (lives(u) && own(u) == q && (s16)M16(u + 0x1ea) > 0 && !(M8(u + 0x210) & 0x11) && k != AGENT && change_side(u, a, p)) n++; } g_quiet--; return n;
}
int spy_enemy(int p, int q) { return plays(q) && !friends(p, q); }
int spy_over(u32 u, int p) { int i, r = 0; u32 a = 0; for (i = 0; i < units() && !a; i++) if (lives(U(i)) && own(U(i)) == p) a = U(i); if (!a) return 0; g_quiet++; r = change_side(u, a, p); g_quiet--; return r; }     /* he goes over to army p */
int spy_join(u32 u, int r) {                          /* to the rebels, who may have nobody yet: another unit speaks for them */
    int i, k = 0, was; u32 a = 0; for (i = 0; i < units() && !a; i++) if (lives(U(i)) && U(i) != u) a = U(i); if (!a) return 0; was = own(a); M16(a + 0x212) = (u16)r; g_quiet++; k = change_side(u, a, r); g_quiet--; M16(a + 0x212) = (u16)was; return k;
}
static void market(int p) {                           /* once a minute, for a country with hired soldiers: does somebody pay them more */
    int q, best = -1, n = spy_hired(p), pay = 0; char t[140]; if (!n) return; for (q = 0; q < units(); q++) if (lives(U(q)) && own(U(q)) == p && hired(U(q))) pay += hire_wage(U(q)); g_unpaid[p] = pact_pay(p, pay) ? 0 : g_unpaid[p] + 1; LOG("spy: army %d %s its %d hired mercenaries", p, g_unpaid[p] ? "cannot pay" : "pays", n); if (p == me() && g_unpaid[p]) { sprintf(t, "You cannot pay your hired mercenaries %d LED. They look for another employer", pay); notice(t); } hire_minute(p, !g_unpaid[p]); debt_payday(p, g_unpaid[p] ? pay : 0);
    for (q = 0; q < 4; q++) if (q != p && !war_man(q) && plays(q) && !friends(p, q) && !army_rebel(q) && pact_stock(q, 0) > 4000 && pact_stock(q, 0) * 10 > pact_stock(p, 0) * 13 && (best < 0 || pact_stock(q, 0) > pact_stock(best, 0))) best = q;
    if (best >= 0 && war_any(100) < (broke(p) ? 90 : 35) && (n = spy_outbid(best, p)) != 0 && p == me()) { sprintf(t, "%s pays better: %d of your mercenaries change employers", army_name(best), n); notice(t); }
}
/* Companies fight with mercenaries, who want their pay every minute; countries call up conscripts, who fill the gaps of a shrunken army but lose heart when it goes badly */
#define INVEST 1000                                   /* found in test wars, see large.c */
static void soldiers(int p, u32 tick) {
    char t[120]; int n = pact_units(p), i, k; u32 b; if (war_lesson()) return;
    if (army_rebel(p)) { if (n < 60 && (b = barracks(p)) != 0) { for (i = k = 0; i < 4; i++) k += spy_place(i & 1 ? 19 : 16, p, (s16)M16(b + 0xc4) / 32 + 2, (s16)M16(b + 0xc6) / 32 + 4); LOG("spy: %d fighters join the rebels of army %d", k, p); } return; }     /* volunteers */
    if (army_company(p) && !army_band(p) && war_land(0)) { const char *e = getenv("LEDWARS_SCRIPT") ? getenv("LEDWARS_INVEST") : NULL; int in = e ? atoi(e) : INVEST; if (!pact_failing(p) && in > 0) { M32(R(p) + 0x40) += in; LOG("spy: investors give army %d %d LED", p, in); if (p == me() && tick < 2400) { sprintf(t, "Your investors send %d LED every minute", in); notice(t); } } }     /* a country calls up conscripts for nothing */
    hire_hearts(p); ai_purse(p);
    if (army_mix(p)) { int pay = 0; for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == p) pay += hire_firm(U(i)) ? hire_wage(U(i)) : 3 * rank_of(U(i)); g_unpaid[p] = pact_pay(p, pay) ? 0 : g_unpaid[p] + 1; g_vet[p] = g_unpaid[p] > 0; LOG("spy: army %d, %d%% a company, %s %d LED", p, army_mix(p), g_unpaid[p] ? "cannot pay" : "pays", pay);
        if (p == me() && (g_unpaid[p] || !g_first)) { sprintf(t, g_unpaid[p] ? "You cannot pay your soldiers %d LED. They will not wait for long" : "You pay your mercenaries and veterans %d LED every minute", pay); notice(t); g_first = 1; } hire_minute(p, !g_unpaid[p]); debt_payday(p, g_unpaid[p] ? pay : 0); }
    else if (army_company(p)) { int pay = 0; for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == p) pay += hire_wage(U(i)); g_unpaid[p] = pact_pay(p, pay) ? 0 : g_unpaid[p] + 1; LOG("spy: army %d %s %d LED to its mercenaries", p, g_unpaid[p] ? "cannot pay" : "pays", pay);
        if (p == me() && (g_unpaid[p] || !g_first)) { sprintf(t, g_unpaid[p] ? "You cannot pay your mercenaries %d LED. They will not wait for long" : "You pay your mercenaries %d LED every minute", pay); notice(t); g_first = 1; } hire_minute(p, !g_unpaid[p]); debt_payday(p, g_unpaid[p] ? pay : 0); }
    else { int pay = 0; if (!spy_hired(p)) g_unpaid[p] = 0; for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == p && !hired(U(i))) pay += 3 * rank_of(U(i)); if (pay) { g_vet[p & 3] = !pact_pay(p, pay); LOG("spy: army %d %s its veterans %d LED", p, g_vet[p & 3] ? "cannot pay" : "pays", pay); if (p == me() && g_vet[p]) { sprintf(t, "You cannot pay your veterans %d LED. They may lose heart", pay); notice(t); } } else g_vet[p & 3] = 0;
        market(p); if (!war_man(p) && pact_stock(p, 0) > 5000 + hire_ask(p) && spy_hired(p) < 15 && war_any(100) < 50) spy_mercs(p, hire_ask(p), 40 + war_any(45)); }
    if (army_share(p) < 100 && tick % 2400 < 1200 && pact_worn(p) < 85 && (b = barracks(p)) != 0) { for (i = k = 0; i < (army_share(p) > 60 ? 1 : army_share(p) ? 2 : 3); i++) k += spy_place(16, p, (s16)M16(b + 0xc4) / 32 + 2, (s16)M16(b + 0xc6) / 32 + 4); if (k) { LOG("spy: army %d calls up %d conscripts", p, k); if (p == me()) { sprintf(t, "%d conscripts report for duty", k); notice(t); } } }
}
static void enemy(int p, u32 tick) {                  /* the agents of the computer's armies */
    static const u8 likes[6] = {BLOW_UP, BLOW_UP, STEAL, DISTRUST, HIDE, STEAL}; int i, k, q = (int)M32(0x45a35c + p * 0x308), best = -1, d = 1 << 30; if (!plays(q) || friends(p, q) || war_lesson()) return;
    if (!men(p, AGENT) && tick - g_paid[p] > (band_homeless(p) ? 1200u : 3600u) && pact_stock(p, 0) > 4000) { g_paid[p] = tick; spy_hire(p); return; }
    for (i = 0; i < units(); i++) { u32 u = U(i); Agent *a; int m; if (!lives(u) || own(u) != p || kind(u) != AGENT || M16(u + 0x200) || (s16)M16(u + 0x18) != -1) continue; a = agent(u); if (a->dress && tick - a->since < 1200 && a->mission >= HIDE) continue;
        m = war_any(3) ? likes[war_kind(p) % 6] : war_any(MISSIONS); if (band_homeless(p)) m = BLOW_UP; if (!band_homeless(p) && pact_size(p) * 10 < pact_size(q) * 9 && !war_any(4)) m = NEGOTIATE; if (m == NEGOTIATE && (army_rebel(p) || war_grudge(p, q) > 180)) m = pact_side(q) ? DISTRUST : STEAL;     /* the weaker side sends diplomats */ if (m == NEGOTIATE && dipl_can(p) && !ai_prev(p) && !ai_old(p)) { int r = war_any(4); if (r && r < 4) m = r == 1 && dipl_truce(p, q) ? EMBARGO : CEASE + r - 1; } if (pact_stock(p, 0) < 3000 && war_any(2) && !band_homeless(p)) m = STEAL;
        if (claim_army(p) && (claim_count(p) < 1 ? war_any(3) : !war_any(4)) && pact_stock(p, 0) > (ai_old(p) ? 6000 : 3000) && a->mission != CLAIM) { put_on(u, -1); a->open = tick + 1; a->since = tick; if (claim_go(u)) { a->mission = CLAIM; continue; } } if (a->mission == CLAIM) continue; if (!can(p, m)) m = !can(p, BLOW_UP) || (claim_army(p) && war_any(3)) ? NEGOTIATE : BLOW_UP; if (m == NEGOTIATE && army_rebel(p)) m = BLOW_UP;     /* what his army has no men for */
        for (k = 0; k < (int)M32(0x4586bc); k++) { u32 b = M32(0x4586b8) + k * 0x114; int e = max(abs((s16)M16(b + 0xc4) - (s16)M16(u + 0x222)), abs((s16)M16(b + 0xc6) - (s16)M16(u + 0x224))) / 32 + war_any(30); if (!(M8(b + 0xc8) & 2) && (s16)M16(b + 0x92) == q && (s16)M16(b + 0xde) != 11 && (s16)M16(b + 0xde) != 13 && e < d) { d = e; best = k; } }
        if (best < 0) return; if (talks(m) && !talks(a->mission)) a->open = tick + 1; a->mission = (u8)m; if (game(0x4317a0, u, M32(0x4586b8) + best * 0x114, 0, 0)) { put_on(u, talks(m) ? -1 : q); LOG("spy: army %d sends an agent to army %d: %s", p, q, g_mission[m]); } return; }
}
void spy_frame(void) {                                /* once per tick of the game */
    u32 tick = M32(0x4585cc); int i, p; if (tick == g_tick) return; g_tick = tick;
    if (tick % 20 == 7) cover(); if (tick % 100 == 40) outrages(); if (tick % 20 == 11) for (i = 0; i < units(); i++) if (kind(U(i)) == AGENT && lives(U(i))) { papers(U(i)); { char n[16] = {0}; strncpy(n, own(U(i)) == me() || dress(U(i)) < 0 ? g_role[spy_role(U(i))] : "Infantry", 15); memcpy(MEM(U(i)), n, 16); } }     /* he is called what he is */
    if (tick % 100 == 60) for (i = 0; i < units(); i++) { u32 u = U(i); if (kind(u) == AGENT && lives(u) && dress(u) >= 0) hidden(u); }
    if (tick % 60 == 30) for (i = 0; i < units(); i++) { u32 u = U(i); if (kind(u) == AGENT && lives(u) && agent(u)->mission == BRIBE) bribe(u); }
    if (tick % 300 == 150 && tick > 900 && plays(p = (int)(tick / 300 % 4))) soldiers(p, tick);     /* each army once a minute */
    if (tick > 1200 && tick % 100 == 80) { p = (int)(tick / 100 % 4); if (war_cpu(p)) if (plays(p)) enemy(p, tick); }
}
static int chosen(void) { int i = (int)M32(0x458608); return i >= 0 && i < units() && lives(U(i)) && own(U(i)) == me() && kind(U(i)) == AGENT ? i : -1; }
static int picked(void) { int i = (int)M32(0x458608); return M32(0x458604) != 2 && i >= 0 && i < units() && lives(U(i)) && own(U(i)) == me() && undercover(U(i)) ? i : -1; }
void spy_uniform(int q) {                             /* a button: -1 his own */
    int i = picked(); char b[120]; Agent *a; if (war_send(TO_SUIT, 0, q)) return; if (i < 0 || (q >= 0 && (!plays(q) || friends(me(), q)))) return; if (dress(U(i)) == q || !change(U(i), q)) return; a = agent(U(i)); if (q < 0 && kind(U(i)) == AGENT && (a->mission == HIDE || a->mission == BRIBE)) a->mission = REPORT;
    g_suits++; if (q < 0) strcpy(b, "He wears his own uniform again"); else sprintf(b, "He wears the uniform of %s now", pact_name(q)); notice(b);
}
int spy_wardrobe(int x, int y, int w) {               /* the row of buttons; -2: none under the mouse */
    int i = picked(), m, d, at = x, hit = -2; char b[80]; if (i < 0) return -2; d = dress(U(i)); ui_text(at, y + 4, 1, "Uniform:"); at += ui_width("Uniform:") + 10;
    for (m = -1; m < 4; m++) if (m < 0 || (m != me() && plays(m) && !friends(me(), m))) { int l; sprintf(b, m == d ? "* %s" : "%s", m < 0 ? "Own" : pact_name(m)); l = ui_width(b) + 12; if (at + l > x + w) break; if (ui_button(at, y, l, b) && m != d) hit = m; at += l + 6; } return hit;
}
static void uniform_test(int m) {                     /* 300: his own, 301 on: that of army 0 on, 310: four enemies beside him, 311: four of his own, 312 the same enemies further off, 314 he attacks one, 313: what is known */
    int i = picked(), k, q; u32 u; if (i < 0) { LOG("spy: uniform test has nobody"); return; } u = U(i); if (m < 305) { spy_uniform(m - 301); return; } for (q = 0; q < 4; q++) if (plays(q) && !friends(q, me())) break;
    if (m == 314) { int best = -1, d = 1 << 30; spy_place(1, q, (s16)M16(u + 0x222) / 32 + 3, (s16)M16(u + 0x224) / 32); for (k = 0; k < units(); k++) if (lives(U(k)) && own(U(k)) == q && gap(u, U(k)) < d) { d = gap(u, U(k)); best = k; } LOG("spy: uniform test, ordered to attack unit %d, %d cells away", best, d); if (best >= 0) rts_attack(me(), i, best); }     /* he is told to shoot at one */
    if (m < 313) for (k = 0; k < 4; k++) spy_place(16, m == 311 ? me() : q, (s16)M16(u + 0x222) / 32 + (m == 312 ? 8 : 4), (s16)M16(u + 0x224) / 32);
    LOG("spy: uniform test %d: enemy %d, he %s, dress %d, strength %d, alarm %d", m, q, lives(u) ? "lives" : "is dead", dress(u), (s16)M16(u + 0x1e6), M32(0x4585cc) < g_alert[q & 3]);
}
void spy_mission(int m) {                             /* a button, or a test script */
    if (war_send(TO_SPY, m, 0)) return;
    if (m >= 300 && m < 320 && getenv("LEDWARS_SCRIPT")) { uniform_test(m); return; }
    int i = chosen(), q; Agent *a; if (m >= 200 && m < 204) { if (i >= 0 && agent(U(i))->mission == 6) g_sent++; spy_send(m - 200); return; } if (m > 100 && m < 130 && getenv("LEDWARS_SCRIPT")) {     /* test scripts: 101 a stray shot at the player's agent, 102 an enemy aims at him, 110 + role: the player shoots an enemy agent in that role */
        int k, n = -1, s = -1; for (k = 0; k < units(); k++) { u32 v = U(k); if (!lives(v) || own(v) < 0 || own(v) > 3) continue; if (kind(v) == AGENT) { if (n < 0 && (own(v) == me()) == (m < 110)) n = k; } else if (s < 0 && (s16)M16(v + 0x1ea) > 0 && (own(v) == me()) == (m > 109)) s = k; }
        if (n < 0 || s < 0) { LOG("spy: test %d has nobody", m); return; } if (m > 109) { agent(U(n))->mission = (u8)(m == 111 ? BLOW_UP : m == 112 ? STEAL : NEGOTIATE); put_on(U(n), -1); agent(U(n))->open = 1; } LOG("spy: test %d, role %d, envoy %d", m, spy_role(U(n)), envoy(U(n))); if (m != 101) M16(U(s) + 0x248) = (u16)n; game(0x43850c, U(n), U(s), 900, 0); LOG("spy: test %d, he %s", m, lives(U(n)) ? "lives" : "is dead"); return; }
    if (i >= 0 && m == 100) { int k, d = 1 << 30, best = -1; for (k = 0; k < (int)M32(0x4586bc); k++) { u32 b = M32(0x4586b8) + k * 0x114; int e = max(abs((s16)M16(b + 0xc4) - (s16)M16(U(i) + 0x222)), abs((s16)M16(b + 0xc6) - (s16)M16(U(i) + 0x224))); if (!(M8(b + 0xc8) & 2) && (s16)M16(b + 0x92) != me() && e < d) { d = e; best = k; } } if (best >= 0) LOG("spy: sent to building %d, %d", best, game(0x4317a0, U(i), M32(0x4586b8) + best * 0x114, 0, 0)); return; }     /* for test scripts: to the nearest building */
    if (i < 0 || m < 0 || m >= MISSIONS) return; a = agent(U(i)); if (!can(me(), m)) { notice(m == CLAIM ? "Only countries and companies can claim land" : m == BLOW_UP ? "Mercenaries have no saboteurs, but assassins" : "Only countries have spies"); return; } if (m == CLAIM) { a->since = M32(0x4585cc); q = claim_go(U(i)); if (!q) { notice("You know no free LED or oil. Explore, or walk him there"); } else if (q == 2) notice("He is on his way to the nearest field"); }
    if (m == HIDE || m == BRIBE) { if (a->dress && a->mission == m) { a->mission = REPORT; change(U(i), -1); return; } if ((q = near_foe(U(i))) < 0) return; if (a->dress != q + 1 && !change(U(i), q)) return; }
    if (talks(m) && !talks(a->mission)) { a->open = M32(0x4585cc) + 1; put_on(U(i), -1); } a->mission = (u8)m; LOG("spy: mission %s", g_mission[m]);
}
int spy_icon(u32 u) {                                 /* 0, or the role that his icon shows: enemies only when they travel openly or are found out, and are seen */
    int p = own(u), c = (s16)M16(u + 0x224) / 32 * (int)M32(0x4585d4) + (s16)M16(u + 0x222) / 32; if (kind(u) != AGENT || !lives(u) || p < 0 || p > 3) return 0; if (p != me() && pact_side(p) != 1 && (dress(u) >= 0 || !M8(M32(0x4585ec) + c))) return 0; return spy_role(u);
}
int spy_send(int q) {                                 /* the selected agent goes to army q on his own, to the building that is nearest */
    int i = chosen(), k, d = 1 << 30, best = -1, m; u32 u; char b[120]; if (i < 0 || !plays(q) || q == me()) return 0; u = U(i); if (agent(u)->mission == CLAIM) agent(u)->mission = NEGOTIATE; m = agent(u)->mission;
    for (k = 0; k < (int)M32(0x4586bc); k++) { u32 h = M32(0x4586b8) + k * 0x114; int t = (s16)M16(h + 0xde), e = max(abs((s16)M16(h + 0xc4) - (s16)M16(u + 0x222)), abs((s16)M16(h + 0xc6) - (s16)M16(u + 0x224))); if (!(M8(h + 0xc8) & 2) && (s16)M16(h + 0x92) == q && t != 11 && t != 13 && e < d) { d = e; best = k; } }
    if (best < 0) { sprintf(b, "%s has no base to send him to", pact_name(q)); notice(b); return 0; } if (!game(0x4317a0, u, M32(0x4586b8) + best * 0x114, 0, 0)) { notice("He finds no way there"); return 0; }
    if (talks(m) || friends(me(), q)) put_on(u, -1); else if (m != BLOW_UP && !(M32(0x4585cc) < g_alert[q])) change(u, q);     /* a saboteur wears what you choose */
    LOG("spy: army %d sends a %s to army %d", me(), g_role[spy_role(u)], q); sprintf(b, "Your %s is on his way to %s", g_role[spy_role(u)], pact_name(q)); { char *c = b + 5; *c = (char)(*c | 32); } notice(b); return 1;
}
int spy_find(void) {                                  /* select the next agent, and show him */
    int i, n = units(), from = chosen(); for (i = 1; i <= n; i++) { int k = (max(from, 0) + i) % n; u32 u = U(k); if (!lives(u) || own(u) != me() || kind(u) != AGENT) continue; M32(0x458604) = 0; M32(0x458608) = (u32)k; M32(0x45872c) = max((s16)M16(u + 0x222) - (int)M32(0x45859c) / 2, 0); M32(0x458730) = max((s16)M16(u + 0x224) - (int)M32(0x4585a0) / 2, 0); M32(0x45873c) = 1; ui_look((int)M32(0x45872c), (int)M32(0x458730)); return 1; }
    notice("You have no agent. Hire one at a barracks"); return 0;
}
static const char *named(int m) { return m == BLOW_UP && gates(me()) ? "Open the gates" : g_mission[m]; }
static int job(int m) { return m == BLOW_UP ? gates(me()) ? 2 : 0 : talks(m) ? 2 : 1; }     /* only a saboteur sabotages, only a spy spies, only a diplomat talks and claims */
static int housed(int p) { int k; for (k = 0; k < (int)M32(0x4586bc); k++) { u32 h = M32(0x4586b8) + k * 0x114; int t = (s16)M16(h + 0xde); if (!(M8(h + 0xc8) & 2) && (s16)M16(h + 0x92) == p && t != 11 && t != 13) return 1; } return 0; }
void spy_panel(void) {                                /* while an agent is selected */
    static int was, began; int held = M32(0x48823c) & 1, i = chosen(), m, over, on, w = 0, x, y = 30, h = 104, at, hit = -1, to = -1, suit = -2, row = 0; Agent *a; char b[120], t[240]; if (i < 0) { was = held; return; } a = agent(U(i));
    static const u8 first[3] = {BLOW_UP, REPORT, NEGOTIATE}; w = 520; h += undercover(U(i)) ? 108 : 82; x = (g_w - w) / 2; y = ui_mid(h); over = ui_begin(x, y, w, h); if (!was) began = held ? over : 1; was = held; at = x + 28;
    if (a->dress) sprintf(b, "%s, in the uniform of %s", g_role[spy_role(U(i))], pact_name(a->dress - 1)); else strcpy(b, g_role[spy_role(U(i))]); ui_text(x + 28, y + 12, 1, b); sprintf(b, "Mission: %s", named(a->mission)); ui_text(x + w - 28 - ui_width(b), y + 12, 2, b);
    ui_text(at, y + 38, 1, "Role:"); at += ui_width("Role:") + 10;     /* he can change it at any time */
    for (m = gates(me()); m < 3; m++) if (can(me(), first[m])) { const char *s = m == 0 ? "Saboteur" : m == 1 ? "Spy" : army_band(me()) ? "Negotiator" : army_company(me()) ? "Lawyer" : "Diplomat"; int now = job(a->mission) == m; sprintf(b, now ? "* %s" : "%s", s); if (ui_button(at, y + 34, ui_width(b) + 20, b) && !now) hit = first[m]; at += ui_width(b) + 28; }
    row = 24; at = x + 28; for (m = 0; m < MISSIONS; m++) if (can(me(), m) && job(m) == job(a->mission)) { const char *s = named(m); if (at + ui_width(s) + 20 > x + w - 24) { at = x + 28; row += 24; } on = ui_button(at, y + 34 + row, ui_width(s) + 20, s); if (on) hit = m; at += ui_width(s) + 28; }
    row += 26; at = x + 28; ui_text(at, y + 38 + row, 1, "Send to:"); at += ui_width("Send to:") + 10; for (m = 0; m < 4; m++) if (m != me() && plays(m)) { const char *s = pact_name(m); int l = ui_width(s) + 12; if (!housed(m)) { sprintf(b, "%s: no base", s); if (at + ui_width(b) > x + w - 24) continue; ui_text(at + 4, y + 38 + row, 2, b); at += ui_width(b) + 14; continue; } if (at + l > x + w - 24) break; if (ui_button(at, y + 34 + row, l, s)) to = m; at += l + 6; }
    if (undercover(U(i))) { row += 26; suit = spy_wardrobe(x + 28, y + 34 + row, w - 52); }
    m = hit >= 0 ? hit : a->mission; ui_flow(x + 28, y + 58 + row, w - 56, m == CLAIM ? claim_here(U(i), t) : m == NEGOTIATE && claim_army(me()) ? army_company(me()) ? g_lawyer : g_diplomat : m == BLOW_UP && band_homeless(me()) ? g_gate : g_about[hit >= 0 ? hit : a->mission]); intel_motive(U(i), b); ui_text(x + 28, y + h - 32, 4, b); ui_end(); if (M32(0x48822c) && over) { if (M32(0x48822c) == 1 && began && hit >= 0) spy_mission(hit); if (M32(0x48822c) == 1 && began && to >= 0) spy_mission(200 + to); if (M32(0x48822c) == 1 && began && suit > -2) spy_uniform(suit); M32(0x48822c) = 0; }
}
