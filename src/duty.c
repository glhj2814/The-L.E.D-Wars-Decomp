/* Who does what, and for what, in War of Attrition.
   Duties: every type has a job of its own. It decides whom he fires at first (ai.c asks duty_taste), and once a second what he does beside that: transports are ambulances, constructors
   mend vehicles and keep out of battles, long guns step back from whoever comes too close, jeeps hunt harvesters, and everybody near a leader fires at who fires at him.
   Army orders: the leader sends the whole army of the player at once, as long as he lives.
   Bounties: LED on the head of a leader, a constructor or the best fighter of an enemy. An assassin can take a direct contract; anybody else who does it earns a bonus for his army, in LED and
   in what his kind of army values. The bounty stands in a word of UnitExtra that the original does not use, +0x3c: 0x8000 | who offers it << 13 | LED / 50, so saved games keep it.
   Creeds: what an army believes in, by its form of rule or business, and the goal of its war. Both give a few per cent under conditions of their own, and most cost something as well. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#define MAXU 4096
#define R(p) (0x477288 + (p) * 0x8e)
#define MARK(u) (M32((u) + 0x1c) + 0x3c)
static int me(void) { return (int)M32(0x4585b4); } static int units(void) { return min((int)M32(0x4585fc), MAXU); } static int houses(void) { return (int)M32(0x4586bc); }
static u32 U(int i) { return M32(0x4585f8) + i * 0x266; } static u32 B(int i) { return M32(0x4586b8) + i * 0x114; } static int index_(u32 u) { return (int)((u - M32(0x4585f8)) / 0x266); }
static int own(u32 u) { return (s16)M16(u + 0x212); } static int kind(u32 u) { return (s16)M16(u + 0x264); } static u16 id_(u32 u) { return M16(M32(u + 0x1c) + 0x26); }
static int lives(u32 u) { return !(M8(u + 0x21c) & 2) && !M16(M32(u + 0x1c) + 0x10); } static int stands(u32 b) { return !(M8(b + 0xc8) & 2); }
static int ux(u32 u) { return (s16)M16(u + 0x222) / 32; } static int uy(u32 u) { return (s16)M16(u + 0x224) / 32; } static int bx(u32 b) { return (s16)M16(b + 0xc4) / 32; } static int by(u32 b) { return (s16)M16(b + 0xc6) / 32; }
static int far_(int x, int y, int X, int Y) { return max(abs(x - X), abs(y - Y)); } static int gap(u32 a, u32 b) { return far_(ux(a), uy(a), ux(b), uy(b)); }
static int plays(int p) { return p >= 0 && p < 4 && M16(R(p) + 0x8c) && pact_size(p) > 0; } static int foe(int p, int q) { return p >= 0 && p < 4 && q >= 0 && q < 8 && p != q && !(M16(R(p) + 0x8a) >> q & 1) && !dipl_truce(p, q); }
static int thinks(int p) { return war_cpu(p); } static int on_foot(int k) { return k == 2 || k == 11 || k == 12 || k == 16 || k == 19; }
static int idle(u32 u) { return !M16(u + 0x200) && !M16(u + 0x226) && !M16(u + 0x228); } static int fights(u32 u) { return (s16)M16(u + 0x1ea) > 0 && kind(u) != 12 && kind(u) != 22 && kind(u) != 23; }
static int seen(int p, int x, int y) { return war_seen(p, x, y); }     /* the player knows this place */
static int without(int k) { static int m = -1; if (m < 0) { const char *s = getenv("LEDWARS_SCRIPT") ? getenv("LEDWARS_DUTYNO") : NULL; m = s ? atoi(s) : 0; } return m & k; }     /* test wars: 1 duties, 2 bounties, 4 creeds */
static int g_page, g_who = -1; static u32 g_tick; static char g_word[160];
static void say(const char *s) { snprintf(g_word, sizeof g_word, "%s", s); LOG("duty: %s", s); if (!g_page) notice(s); }

/* ---- duties ---- */
enum { ANY, FOOT, WHEELS, ARMOUR, GUNS, AIR, WORKER, TOWER };     /* what a target is */
static int sort_(u32 v) { int k = kind(v); return k == 22 || k == 23 ? TOWER : k == 4 || k == 5 || k == 20 ? WORKER : M8(v + 0x210) & 1 ? AIR : on_foot(k) ? FOOT : k == 3 ? GUNS : k == 1 ? ARMOUR : WHEELS; }
float duty_taste(u32 u, u32 v) {                      /* how much this target is his business */
    static const u8 likes[25][8] = {[0] = {10, 9, 11, 10, 14, 10, 11, 10}, [1] = {10, 9, 11, 13, 11, 10, 9, 13}, [2] = {10, 13, 10, 10, 10, 10, 10, 10}, [3] = {10, 8, 10, 13, 12, 10, 9, 14}, [6] = {10, 11, 10, 8, 12, 10, 16, 8}, [24] = {10, 11, 10, 8, 12, 10, 16, 8},
        [10] = {10, 9, 10, 10, 14, 11, 14, 9}, [11] = {10, 13, 10, 10, 11, 10, 10, 10}, [16] = {10, 13, 10, 9, 11, 9, 11, 9}, [19] = {10, 8, 12, 13, 11, 15, 10, 11}}; int k = kind(u), n; float f; if (without(1)) return 1;
    n = k >= 0 && k < 25 && likes[k][0] ? likes[k][sort_(v)] : 10; f = n / 10.f; if (M16(MARK(v)) & 0x8000 && (M16(MARK(v)) >> 13 & 3) == own(u)) f *= 1.4f; if (assassin(u) && lead_kind(v)) f *= 2; return f;
}
const char *duty_name(int k) { return k == 0 ? "Flanker: hunts long guns" : k == 1 ? "Breaker: armour and turrets first" : k == 3 ? "Artillery: keeps its distance" : k == 6 || k == 24 ? "Raider: hunts harvesters" : k == 7 ? "Ambulance: heals soldiers beside it" : k == 10 ? "Hunter: long guns and harvesters" : k == 11 ? "Guard: protects the leader" : k == 16 || k == 2 ? "Line soldier: fights soldiers" : k == 19 ? "Tank hunter: vehicles and aircraft" : k == 20 ? "Engineer: mends vehicles beside it" : k == 4 || k == 5 ? "Worker: flees from danger" : ""; }
static u32 g_step[MAXU]; static int g_did[6];         /* healed, mended, stepped back, went raiding, guarded, fled */
static int may(int i, u32 t, int wait) { if (g_step[i] && t >= g_step[i] && t - g_step[i] < (u32)wait) return 0; g_step[i] = t ? t : 1; return 1; }
static int base(int p, int x, int y, int *X, int *Y) { int i, top = 1 << 30; for (i = 0; i < houses(); i++) if (stands(B(i)) && (s16)M16(B(i) + 0x92) == p && (s16)M16(B(i) + 0xde) != 16) { int d = far_(bx(B(i)), by(B(i)), x, y); if (d < top) { top = d; *X = bx(B(i)); *Y = by(B(i)); } } return top < 1 << 30 || band_camp(p, X, Y); }
static void walk(int i, int x, int y) { ai_ground(&x, &y); rts_march(own(U(i)), i, (u32)(y * (int)M32(0x4585d4) + x)); }
static void duties(u32 t) {
    static s16 list[MAXU]; static u8 at[MAXU]; int i, j, n = 0, lead[4]; for (i = 0; i < 4; i++) lead[i] = -1; for (i = 0; i < units(); i++) { u32 u = U(i); int p = own(u); if (!lives(u) || p < 0 || p > 3) continue; at[n] = (u8)p; list[n++] = (s16)i; if (lead_kind(u)) lead[p] = i; }
    for (j = 0; j < n; j++) { u32 u = U(list[j]), v, best = 0; int p = at[j], k = kind(u), m, c = 0, d, near_ = 99, mine_ = !thinks(p); i = list[j];
        if (k == 7 || k == 20) for (m = 0; m < n && c < (k == 7 ? 6 : 3); m++) { int hp, top; if (at[m] != p || m == j) continue; v = U(list[m]); if (on_foot(kind(v)) != (k == 7) || M8(v + 0x210) & 1 || gap(u, v) > 4) continue; hp = (s16)M16(v + 0x1e6); top = (s16)M16(v + 0x1e8); if (hp <= 0 || hp >= top) continue; M16(v + 0x1e6) = (u16)min(hp + max(top / 60, 1), top); c++; g_did[k == 20]++; }
        if (mine_ && !ai_helps_of(p)) continue;
        if (k == 3 || (k == 20 && idle(u)) || (k == 5 && mine_ && 0)) { for (m = 0; m < n; m++) { v = U(list[m]); if (!foe(p, at[m]) || !fights(v) || M8(v + 0x210) & 1 || spy_hidden(v, p)) continue; d = gap(u, v); if (d < near_) { near_ = d; best = v; } }
            d = k == 3 ? max((s16)M16(u + 0x1ec) / 2, 2) : 9; if (!best || near_ > d || (k == 3 && mine_ && M16(u + 0x200) == 2 && !M16(M32(u + 0x1c) + 0x12)) || !may(i, t, k == 3 ? 240 : 400)) continue;
            { int x = ux(u), y = uy(u), dx = x - ux(best), dy = y - uy(best), l = max(max(abs(dx), abs(dy)), 1); if (k == 20) { if (!base(p, x, y, &x, &y) || far_(x, y, ux(u), uy(u)) < 5) continue; } else { x += dx * 4 / l; y += dy * 4 / l; } walk(i, x, y); g_did[k == 20 ? 5 : 2]++; } continue; }
        if ((k == 6 || k == 24 || k == 10) && idle(u) && mine_) { for (m = 0; m < n; m++) { v = U(list[m]); if (!foe(p, at[m]) || sort_(v) != WORKER || !seen(p, ux(v), uy(v))) continue; d = gap(u, v); if (d < near_) { near_ = d; best = v; } } if (best && near_ < 18 && may(i, t, 300)) { ai_sortie(i, index_(best)); g_did[3]++; } } }
    for (i = 0; i < 4; i++) { int c = 0; if (lead[i] < 0 || (!thinks(i) && !ai_helps_of(i))) continue; for (j = 0; j < n; j++) { u32 e = U(list[j]); if (!foe(i, at[j]) || (s16)M16(e + 0x248) != lead[i] || M16(e + 0x200) != 2 || spy_hidden(e, i)) continue;
            { int m; for (m = 0; m < n && c < 6; m++) { u32 u = U(list[m]); if (at[m] != i || list[m] == lead[i] || !fights(u) || M8(u + 0x210) & 3 || gap(u, U(lead[i])) > 12 || (!thinks(i) && !idle(u)) || (s16)M16(u + 0x248) == list[j] || !may(list[m], t, 200)) continue; if (thinks(i)) rts_attack(i, list[m], list[j]); else ai_sortie(list[m], list[j]); c++; g_did[4]++; } } break; } }
    if (t % 1200 < 20) { LOG("duty: healed %d, mended %d, guns stepped back %d, raids %d, guarded a leader %d, engineers fled %d", g_did[0], g_did[1], g_did[2], g_did[3], g_did[4], g_did[5]); memset(g_did, 0, sizeof g_did); }
}

void duty_strip(void) {                               /* one unit is selected: what it is good at, below the battle */
    int i = (int)M32(0x458608), w; const char *s; if (!large_on() || M32(0x458604) != 0 || i < 0 || i >= units() || !lives(U(i)) || own(U(i)) != me() || lead_kind(U(i)) || assassin(U(i)) || tower(U(i))) return; s = duty_name(kind(U(i))); if (!*s) return; w = ui_width(s) + 40; ui_begin((g_w - w) / 2, GH - 32, w, 28); ui_text((g_w - w) / 2 + 20, GH - 26, 3, s); ui_end();
}

/* ---- the leader's orders to the whole army ---- */
enum { NONE, RAID, FIGHT, STORM, GUARD, DEFEND, BACK, ORDERS };
static const char *const g_order[ORDERS] = {"No order", "Attack their resources", "Attack their army", "Attack their base", "Guard the leader", "Defend our base", "Fall back"}; static int g_cmd, g_next_; static u16 g_given[MAXU]; static u16 g_nr;
int duty_order(void) { return g_cmd; } static int lead_(int p) { int i; for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == p && lead_kind(U(i))) return i; return -1; }
static int prize(u32 b) { int k = (s16)M16(b + 0xde); return k == 4 || k == 2 || k == 15 || k == 10 || k == 1; }     /* refinery, storage, drill, seeds, power */
static int aim_unit(u32 u, int what, int reach) { int i, best = -1, top = reach; for (i = 0; i < units(); i++) { u32 v = U(i); int d; if (!lives(v) || !foe(me(), own(v)) || (g_who >= 0 && own(v) != g_who) || (what == RAID ? sort_(v) != WORKER : !fights(v)) || M8(v + 0x210) & 3 || spy_hidden(v, me()) || !seen(me(), ux(v), uy(v))) continue; d = gap(u, v); if (d < top) { top = d; best = i; } } return best; }
static int aim_house(u32 u, int what) { int i, best = -1, top = 1 << 30; for (i = 0; i < houses(); i++) { u32 b = B(i); int q = (s16)M16(b + 0x92), d; if (!stands(b) || !foe(me(), q) || (g_who >= 0 && q != g_who) || (what == RAID && !prize(b)) || !seen(me(), bx(b), by(b))) continue; d = far_(ux(u), uy(u), bx(b), by(b)); if (d < top) { top = d; best = i; } } return best; }
static void storm(int i, int b) { if (war_ruling()) { rts_storm(own(U(i)), i, b); return; } Cpu *c = cur_cpu(); Reg sv[8]; memcpy(sv, c->r, sizeof sv); EAX = 0xd3; EDX = (u32)i; EBX = 0xffff; ECX = (u32)own(U(i)); guest_call(0x425cac, 2, 1, (u32)b); memcpy(c->r, sv, sizeof sv); }
void duty_command(int what) {
    char b[160]; int i, n = 0; if (what <= NONE || what >= ORDERS) { if (g_cmd) say("The order is withdrawn. Everybody decides for himself again"); g_cmd = NONE; return; } if (lead_(me()) < 0) { say("Without a leader nobody can command the whole army"); return; }
    for (i = 0; i < units(); i++) n += lives(U(i)) && own(U(i)) == me() && fights(U(i)); g_cmd = what; g_nr++; if (!g_nr) g_nr = 1; sprintf(b, "%s%s%s: %d units", g_order[what], what <= STORM && g_who >= 0 ? ", " : "", what <= STORM && g_who >= 0 ? pact_name(g_who) : "", n); say(b);
}
static void orders(u32 t) {
    int i, sent = 0, l, X, Y, none = 0, tried = 0, left = 0; if (!g_cmd || !plays(me())) return; l = lead_(me()); if (l < 0) { g_cmd = NONE; say("Your leader has fallen, and with him the order to the whole army"); return; } if (g_cmd <= STORM && g_who >= 0 && !foe(me(), g_who)) g_who = -1;
    for (i = 0; i < units() && sent < 30; i++) { int j = (g_next_ + i) % units(), k; u32 u = U(j); if (!lives(u) || own(u) != me() || !fights(u) || M8(u + 0x210) & 0x13 || (j == l && g_cmd != BACK && g_cmd != DEFEND)) continue;
        if (g_given[j] == g_nr && !idle(u)) continue; if (g_given[j] == g_nr && g_cmd == BACK) continue; left++;
        if (g_cmd <= STORM) { tried++; k = g_cmd == STORM ? -1 : aim_unit(u, g_cmd, g_cmd == RAID ? 45 : 400); if (k >= 0) { rts_attack(me(), j, k); } else if (g_cmd != FIGHT && (k = aim_house(u, g_cmd)) >= 0) storm(j, k); else { none++; g_given[j] = g_nr; continue; } }
        else { X = ux(U(l)); Y = uy(U(l)); if (g_cmd != GUARD && !base(me(), ux(u), uy(u), &X, &Y)) continue; if (far_(ux(u), uy(u), X, Y) <= (g_cmd == GUARD ? 7 : 9)) { g_given[j] = g_nr; continue; } walk(j, X + j % 7 - 3, Y + j / 7 % 7 - 3); }
        g_given[j] = g_nr; sent++; if (sent == 30) g_next_ = j + 1; }
    if (sent) LOG("duty: order %d, %d units set out", g_cmd, sent); if (g_cmd <= STORM && tried && none == tried && !sent) { g_cmd = NONE; say("No enemy of that kind has been found. Send scouts first"); } if (g_cmd == BACK && !left) { g_cmd = NONE; say("The army is on its way home"); } (void)t;
}

/* ---- bounties ---- */
enum { LEADER, ENGINEER, CHAMPION, HEADS }; static const char *const g_head[HEADS] = {"Leader", "Constructor", "Best fighter"}; static const int g_price[HEADS] = {3000, 1000, 1500};
static struct { s16 unit; u16 id; s8 by, of; int led; } g_list[16]; static int g_n; static struct { u16 who, whom; s16 at; } g_deal[4]; static u32 g_next[4];
static int bounty(u32 v, int p) {     /* LED that army p has offered */
     u16 k = M16(MARK(v)); return k & 0x8000 && (k >> 13 & 3) == p ? (k & 0x1fff) * 50 : 0; }
static int target(int q, int what) {                  /* the unit, -1 none */
    int i, best = -1, top = 0; for (i = 0; i < units(); i++) { u32 v = U(i); int s; if (!lives(v) || own(v) != q || (what == LEADER) != (lead_kind(v) != 0) || (what == ENGINEER) != (kind(v) == 20)) continue; s = what == CHAMPION ? fights(v) && !(M8(v + 0x210) & 3) ? (s16)M16(M32(v + 0x1c) + 0x20) * 4 + rank_of(v) * 6 : 0 : 1; if (s > top) { top = s; best = i; } } return best;
}
static int hit_man(int p, u32 v, int *n) { int i, best = -1, top = 1 << 30; *n = 0; for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == p && assassin(U(i))) { int d = gap(U(i), v); (*n)++; if (d < top) { top = d; best = i; } } return best; }
static void contract(int p, int v) {
    int n, i = hit_man(p, U(v), &n); char b[160]; if (i < 0) { if (!thinks(p)) say("You have no assassin. Anybody else can still earn the bounty"); return; } g_deal[p].who = id_(U(i)); g_deal[p].whom = id_(U(v)); g_deal[p].at = (s16)v; rts_attack(p, i, v); LOG("duty: an assassin of army %d takes the contract on unit %d of army %d", p, v, own(U(v)));
    if (!thinks(p)) { sprintf(b, "Your assassin takes the contract. He is after the %s of %s", lead_kind(U(v)) ? "leader" : kind(U(v)) == 20 ? "constructor" : "best fighter", pact_name(own(U(v)))); say(b); }
}
int duty_contract(u32 a, u32 v) { int p = own(a); return p >= 0 && p < 4 && assassin(a) && g_deal[p].who && g_deal[p].who == id_(a) && g_deal[p].whom == id_(v); }     /* he has studied his victim */
static int place(int p, int q, int what) {            /* 1: done */
    int v = target(q, what), c = g_price[what], i, n = 0; char b[160]; if (v < 0) { if (!thinks(p)) say("Nobody of that kind is left there"); return 0; } if (M16(MARK(U(v))) & 0x8000) { if (!thinks(p)) say("There is a bounty on this head already"); return 0; }
    for (i = 0; i < units(); i++) n += lives(U(i)) && bounty(U(i), p) > 0; if (n >= 3) { if (!thinks(p)) say("Three bounties at a time are enough"); return 0; } if (!pact_pay(p, c)) { if (!thinks(p)) { sprintf(b, "This bounty costs %d LED", c); say(b); } return 0; }
    M16(MARK(U(v))) = (u16)(0x8000 | p << 13 | c / 50); LOG("duty: army %d puts %d LED on the %s of army %d", p, c, g_head[what], q); if (q == me()) { sprintf(b, "%s has put a bounty of %d LED on your %s. Watch out for assassins", pact_name(p), c, what == LEADER ? "leader" : what == ENGINEER ? "constructor" : "best fighter"); notice(b); }
    if (!thinks(p)) { sprintf(b, "%d LED on the %s of %s", c, what == LEADER ? "leader" : what == ENGINEER ? "constructor" : "best fighter", pact_name(q)); say(b); } else contract(p, v); return 1;
}
static const char *honour(int p, u32 a) {             /* what else this kind of army gives */
    int i, n = 0; if (army_zealot(p)) { faith_house(p, -1); return "Their faith grows"; } if (army_guild(p)) { for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == p && assassin(U(i)) && gap(a, U(i)) < 12) { assassin_rage(U(i)); n++; } return "The assassins nearby are in bloodlust"; }
    if (army_rebel(p)) { for (i = 0; i < 3; i++) n += spy_place(16, p, ux(a), uy(a)); return "Volunteers join them"; } if (army_band(p)) { combat_gift(p, 600); return "Half a minute of combat pay for all"; }
    if (army_company(p)) { M32(R(p) + 0x40) += 1000; return "The shareholders add 1000 LED"; } if (lives(a) && fights(a) && !lead_kind(a) && rank_of(a) < 3) rank_set(a, rank_of(a) + 1); return "The hero is promoted";
}
void duty_kill(u32 a, u32 v) {                        /* v has fallen by the hand of a */
    int p = own(a), c, by, deal; char b[200]; u16 k = M16(MARK(v)); if (!(k & 0x8000)) return; by = k >> 13 & 3; c = (k & 0x1fff) * 50; M16(MARK(v)) = 0; { int i; for (i = 0; i < g_n; i++) if (g_list[i].id == id_(v)) g_list[i].led = 0; } if (p < 0 || p > 3) return; if (p != by && foe(by, p)) { M32(R(by) + 0x40) += c; return; }
    deal = duty_contract(a, v); c = deal ? 2 * c : c * 3 / 2; M32(R(p) + 0x40) += c; sprintf(b, "%s %s the bounty: %d LED. %s", p == me() ? "You" : pact_name(p), p == me() ? deal ? "fulfil the contract and earn" : "earn" : deal ? "fulfils a contract and earns" : "earns", c, honour(p, a)); LOG("duty: army %d, %s", p, b); if (p == me() || own(v) == me()) notice(b); if (deal) memset(&g_deal[p], 0, sizeof g_deal[p]);
}
static void heads(u32 t) {
    int i, j, p; for (i = 0; i < g_n; i++) { u32 u = U(g_list[i].unit); if (g_list[i].led && (g_list[i].unit >= units() || id_(u) != g_list[i].id || M8(u + 0x21c) & 2 || !foe(g_list[i].by, own(u)))) { if (g_list[i].unit < units() && id_(u) == g_list[i].id) M16(MARK(u)) = 0; M32(R(g_list[i].by) + 0x40) += g_list[i].led; LOG("duty: army %d gets its bounty of %d back", g_list[i].by, g_list[i].led); if (g_list[i].by == me()) notice("A head with your bounty on it is out of reach. You get your LED back"); } }     /* he died of something else, or changed sides */
    for (g_n = i = 0; i < units() && g_n < 16; i++) if (lives(U(i)) && M16(MARK(U(i))) & 0x8000) { g_list[g_n].unit = (s16)i; g_list[g_n].id = id_(U(i)); g_list[g_n].of = (s8)own(U(i)); g_list[g_n].by = (s8)(M16(MARK(U(i))) >> 13 & 3); g_list[g_n++].led = (M16(MARK(U(i))) & 0x1fff) * 50; }
    for (p = 0; p < 4; p++) if (g_deal[p].who) { for (j = -1, i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == p && id_(U(i)) == g_deal[p].who) j = i; i = g_deal[p].at; if (j < 0 || i >= units() || !lives(U(i)) || id_(U(i)) != g_deal[p].whom) { if (j < 0 && p == me()) notice("Your assassin did not come back. The contract is open again"); memset(&g_deal[p], 0, sizeof g_deal[p]); } else if (idle(U(j)) && t % 60 < 20) rts_attack(p, j, i); }
    if (without(2)) return; for (p = 0; p < 4; p++) { int q; if (!plays(p) || !thinks(p) || t < 3600) continue; if (!g_next[p]) g_next[p] = t + 400 * p; if (t < g_next[p]) continue; g_next[p] = t + 2400; for (j = i = 0; i < g_n; i++) if (g_list[i].by == p) { j = 1; if (!g_deal[p].who) contract(p, g_list[i].unit); } if (j || pact_stock(p, 0) < 9000 || war_any(100) > 60) continue; q = (int)M32(0x45a35c + p * 0x308); if (plays(q) && foe(p, q)) { j = war_any(100); place(p, q, j < 45 ? LEADER : j < 70 ? ENGINEER : CHAMPION); } }
}

/* ---- creeds ---- */
enum { ALWAYS, HOME, AWAY, HURT, RICH, POOR, AHEAD, BEHIND, ALONE }; enum { FORCE, SHIELD, INCOME };
enum { ASSEMBLY, UNION, CROWN, COUNCIL, COMMAND, GROWTH, MONOPOLY, DIVIDEND, CONTRACT, GUILD, DEVOTION, EMPIRE, NATION, FREEDOM, WAGES, OWNWAR, PURITY, BALANCE };
typedef struct { const char *name, *goal, *text; s8 e[3][3]; } Creed;
static const Creed g_creed[] = {
    {"Democracy", "They fight for the right to decide for themselves", "Near home 9% less damage taken, 5% more harvest, away from home 3% less damage dealt", {{HOME, SHIELD, 9}, {ALWAYS, INCOME, 5}, {AWAY, FORCE, -3}}},
    {"Federation", "Small lands that are only strong together", "While smaller than the largest army 8% less damage taken, near home 4% more dealt, while the largest 5% less harvest", {{BEHIND, SHIELD, 8}, {HOME, FORCE, 4}, {AHEAD, INCOME, -5}}},
    {"Monarchy", "They fight for the honour of the crown", "While the largest army 6% more damage, always 3% more harvest, without a leader 8% less damage", {{AHEAD, FORCE, 6}, {ALWAYS, INCOME, 3}, {ALONE, FORCE, -8}}},
    {"Council state", "The plan must be fulfilled", "8% more harvest, near home 4% less damage taken, above 25000 LED 12% less harvest", {{ALWAYS, INCOME, 8}, {HOME, SHIELD, 4}, {RICH, INCOME, -12}}},
    {"Military rule", "Order first, everything else later", "Away from home 6% more damage, always 3% less taken, 8% less harvest", {{AWAY, FORCE, 6}, {ALWAYS, SHIELD, 3}, {ALWAYS, INCOME, -8}}},
    {"Growth", "Whoever stops growing is bought", "Away from home 6% more damage, 4% more harvest, near home 4% more damage taken", {{AWAY, FORCE, 6}, {ALWAYS, INCOME, 4}, {HOME, SHIELD, -4}}},
    {"Monopoly", "There is room for exactly one", "Above 25000 LED 6% more damage, always 3% more harvest, below 2500 LED 5% less damage", {{RICH, FORCE, 6}, {ALWAYS, INCOME, 3}, {POOR, FORCE, -5}}},
    {"Dividend", "The shareholders want their share, every minute", "9% more harvest, near home 4% less damage taken, away from home 3% less dealt", {{ALWAYS, INCOME, 9}, {HOME, SHIELD, 4}, {AWAY, FORCE, -3}}},
    {"Contract", "Payment first, questions never", "Below 2500 LED 8% more damage, away from home 3% more, above 25000 LED 5% less", {{POOR, FORCE, 8}, {AWAY, FORCE, 3}, {RICH, FORCE, -5}}},
    {"Assassins Guild", "Every name has its price", "12% more damage, 6% more damage taken, 20% less harvest, and wages and recruits cost far more", {{ALWAYS, FORCE, 12}, {ALWAYS, SHIELD, -6}, {ALWAYS, INCOME, -20}}},
    {"Devotion", "The land is holy, and so is its LED", "Below half strength 10% more damage, above 25000 LED 4% less", {{HURT, FORCE, 10}, {RICH, FORCE, -4}}},
    {"Empire", "What was theirs once shall be theirs again", "Away from home 5% more damage, near home 3% more damage taken", {{AWAY, FORCE, 5}, {HOME, SHIELD, -3}}},
    {"Nation", "One people, one soil, one harvest", "Near home 9% less damage taken, away from home 2% less dealt", {{HOME, SHIELD, 9}, {AWAY, FORCE, -2}}},
    {"Freedom", "A country that belongs to those who live in it", "While smaller than the largest army 6% more damage, near home 4% less taken, 4% less harvest", {{BEHIND, FORCE, 6}, {HOME, SHIELD, 4}, {ALWAYS, INCOME, -4}}},
    {"Fair wages", "They built the wealth and want their part of it", "6% more harvest, below 2500 LED 6% more damage, above 25000 LED 4% less", {{ALWAYS, INCOME, 6}, {POOR, FORCE, 6}, {RICH, FORCE, -4}}},
    {"A war of their own", "Nobody hires them any more, so they work for themselves", "Away from home 6% more damage, near home 5% more damage taken", {{AWAY, FORCE, 6}, {HOME, SHIELD, -5}}},
    {"The purer faith", "The others have forgotten what they swore", "Below half strength 9% more damage, 4% less harvest", {{HURT, FORCE, 9}, {ALWAYS, INCOME, -4}}},
    {"Balance", "The nation is the company, and both must pay", "5% more harvest, above 25000 LED 4% less damage taken, below 2500 LED 4% less dealt", {{ALWAYS, INCOME, 5}, {RICH, SHIELD, 4}, {POOR, FORCE, -4}}}};
static const u8 g_rule[10] = {ASSEMBLY, CROWN, COUNCIL, UNION, UNION, CROWN, CROWN, ASSEMBLY, COMMAND, UNION}, g_vow[10] = {ASSEMBLY, CROWN, UNION, UNION, COMMAND, COUNCIL, CROWN, ASSEMBLY, COUNCIL, COMMAND};     /* the forms of rule by uniform, as the names in uniform.c; for zealots of the country they left. make_emblems.py has the same list */
static const u8 g_faiths[5][2] = {{NATION, NATION}, {NATION, DEVOTION}, {DEVOTION, EMPIRE}, {EMPIRE, NATION}, {EMPIRE, EMPIRE}};     /* what they worship most, and beside that */
static const Creed g_aim[6] = {{"Conquest", "", "Away from home 5% more damage", {{AWAY, FORCE, 5}}}, {"Revenge", "", "8% more damage to the enemy they hate most", {{0}}}, {"Trade", "", "6% more harvest", {{ALWAYS, INCOME, 6}}}, {"The moment", "", "8% more damage to whoever is below half strength", {{0}}}, {"Survival", "", "Near home 6% less damage taken", {{HOME, SHIELD, 6}}}, {"Hunger", "", "15% more damage to harvesters, seeders and constructors", {{0}}}};
/* Computer countries are ruled as their uniform says. The player chooses before the war; the choice stands behind the name in his record, "Country0" to "Country4", so saved games keep it */
static int rule(int p) { const char *s = (const char *)MEM(0x4772e0 + (p & 3) * 0x8e); return !strncmp(s, "Country", 7) && s[7] >= '0' && s[7] <= '4' ? s[7] - '0' : g_rule[uniform_cloth(p) % 10]; }
static u8 g_home[MAXU]; static int g_is[4], g_hates[4];     /* bits of the conditions that hold for the whole army */
static int creed(int p, int second) { int w = uniform_cloth(p) % 10, k = army_kind(p); if (k == 3) return g_faiths[g_vow[w]][second]; if (second) return -1; return k == 9 ? GUILD : k == 8 ? BALANCE : k >= 4 ? FREEDOM + k - 4 : k == 2 ? CONTRACT : k == 1 ? GROWTH + w % 3 : rule(p); }
static int sum(const Creed *c, int stat, int is, int part) { int i, n = 0; for (i = 0; i < 3; i++) if (c->e[i][2] && c->e[i][1] == stat && is >> c->e[i][0] & 1) n += c->e[i][2]; return n * part / 100; }
static int all(int p, int stat, int is) { int a = creed(p, 0), b = creed(p, 1); return sum(&g_creed[a], stat, is, b >= 0 ? 60 : 100) + (b >= 0 ? sum(&g_creed[b], stat, is, 40) : 0) + sum(&g_aim[war_kind(p) % 6], stat, is, 100); }
static int off(void) { return !large_on() || war_even() || war_lesson() || without(4); }
static int state(u32 u) { int i = index_(u), h = i >= 0 && i < MAXU && g_home[i]; return g_is[own(u)] | (h ? 1 << HOME : 1 << AWAY) | ((s16)M16(u + 0x1e6) * 2 < (s16)M16(u + 0x1e8) ? 1 << HURT : 0); }
int duty_force(u32 a, u32 v) { int p = own(a), k, n; if (p < 0 || p > 3 || off()) return 0; n = all(p, FORCE, state(a)); k = war_kind(p) % 6; if (k == 1 && own(v) == g_hates[p]) n += 8; if (k == 3 && (s16)M16(v + 0x1e6) * 2 < (s16)M16(v + 0x1e8)) n += 8; if (k == 5 && sort_(v) == WORKER) n += 15; return n; }
int duty_shield(u32 u) { int p = own(u); return p < 0 || p > 3 || off() ? 0 : all(p, SHIELD, state(u)); }
int duty_income(int p) { return p < 0 || p > 3 || off() ? 0 : all(p, INCOME, g_is[p]); }
const char *duty_choice(void) { static char b[60]; if (army_kind(me()) != 0 || war_lesson()) return NULL; sprintf(b, "Rule: %s", g_creed[rule(me())].name); return b; }     /* a button of the briefing */
void duty_choose(void) { if (army_kind(me()) == 0) sprintf((char *)MEM(0x4772e0 + (me() & 3) * 0x8e), "Country%d", (rule(me()) + 1) % 5); LOG("duty: the player rules a %s", g_creed[rule(me())].name); }
int duty_badge(int p) { int k = p < 0 || p > 3 ? -1 : army_kind(p); return k == 8 ? 1 + rule(p) : k == 1 ? 6 + uniform_cloth(p) % 3 : 0; }     /* the seal on its flag, sign.c */
int duty_sheet(int p) { int w = uniform_cloth(p) % 10; return p < 0 || p > 3 || army_kind(p) ? 0 : (rule(p) - g_rule[w] + 5) % 5; }     /* the flag of a country shows its form of rule: 0 its own, 1 to 4 the sheets after the seals, sign.c */
int duty_leader(int p) { static const u8 who[5] = {2, 6, 5, 7, 8}; int k = p < 0 || p > 3 ? -1 : army_kind(p); return k == 0 || k == 8 ? who[rule(p)] : 0; }     /* lead.c: president, chancellor, emperor, chairman, marshal */
const char *duty_rule(int p) { return p < 0 || p > 3 ? "" : army_kind(p) == 3 ? g_creed[g_vow[uniform_cloth(p) % 10]].name : g_creed[creed(p, 0)].name; }
static void weigh(void) {
    int p, q, i, j, most = 0; for (p = 0; p < 4; p++) if (plays(p)) most = max(most, pact_size(p)); for (p = 0; p < 4; p++) { int led = pact_stock(p, 0), top = 0; g_is[p] = 1; if (!plays(p)) continue; if (led > 25000) g_is[p] |= 1 << RICH; if (led < 2500) g_is[p] |= 1 << POOR; g_is[p] |= pact_size(p) >= most ? 1 << AHEAD : pact_size(p) * 10 < most * 9 ? 1 << BEHIND : 0; if (lead_(p) < 0) g_is[p] |= 1 << ALONE; g_hates[p] = -1; for (q = 0; q < 4; q++) if (q != p && war_grudge(p, q) > top) { top = war_grudge(p, q); g_hates[p] = q; } }
    for (i = 0; i < units(); i++) { u32 u = U(i); p = own(u); g_home[i] = 0; if (p < 0 || p > 3 || !lives(u)) continue; for (j = 0; j < houses(); j++) if (stands(B(j)) && (s16)M16(B(j) + 0x92) == p && far_(bx(B(j)), by(B(j)), ux(u), uy(u)) < 16) { g_home[i] = 1; break; } }
}

/* ---- once a second, and the page ---- */
void duty_new_map(void) { g_page = g_cmd = g_n = 0; g_who = -1; g_word[0] = 0; g_tick = 0; memset(g_given, 0, sizeof g_given); memset(g_step, 0, sizeof g_step); memset(g_deal, 0, sizeof g_deal); memset(g_next, 0, sizeof g_next); memset(g_is, 0, sizeof g_is); memset(g_did, 0, sizeof g_did); }
static void orders_(void) { orders(M32(0x4585cc)); }
void duty_mine(void) { duty_new_map(); g_next_ = 0; g_nr = 0; MINE(g_who); MINE(g_cmd); MINE(g_next_); MINE(g_given); MINE(g_nr); VIEW(g_page); VIEW(g_word); }
void duty_frame(void) { u32 t = M32(0x4585cc); if (t < g_tick) duty_new_map(); if (!large_on() || t / 20 == g_tick / 20) return; if (g_tick == 0) { int p; for (p = 0; p < 4; p++) if (plays(p)) LOG("duty: army %d, %s, creed %s, goal %s", p, army_name(p), duty_rule(p), g_aim[war_kind(p) % 6].name); } g_tick = t; if (t < 40) return; weigh(); if (!without(1) && !war_lesson()) duties(t); war_each(orders_); heads(t); }
int duty_page(void) { return g_page; } int duty_height(void) { int p, n = 0; for (p = 0; p < 4; p++) n += p != me() && plays(p); return g_page == 2 ? 236 + 40 * n : 342; }
void duty_do(int what, int q) {                       /* 1 orders, 2 creeds, 3 close; 10 + an order; 20 whom, 30 + a head: bounty, 40 + a head: contract; 50: which enemies have been found (tests) */
    if (what < 3) { g_page = g_page == what ? 0 : what; g_word[0] = 0; return; } if (what == 3) { g_page = 0; return; } if (g_netwar && !war_acting()) { if (what < 30) war_send(TO_DUTY, what, q); return; } if (what >= 10 && what < 20) { duty_command(what - 10); return; } if (what == 20) { g_who = q == me() || !foe(me(), q) ? -1 : q; g_nr++; return; }
    if (what >= 30 && what < 33 + 10) { int v, e = g_who; if (e < 0) for (e = 0; e < 4 && !(plays(e) && foe(me(), e)); e++); if (e > 3) { say("You have no enemy"); return; } if (what < 33) { place(me(), e, what - 30); return; } if (what >= 40) { v = target(e, what - 40); if (v < 0 || !bounty(U(v), me())) { say("Put a bounty on this head first"); return; } contract(me(), v); } return; }
    if (what == 50 && getenv("LEDWARS_SCRIPT")) memset(MEM(M32(0x4585ec)), 1, M32(0x4585d4) * M32(0x4585d8)); if (what == 51 && getenv("LEDWARS_SCRIPT")) { int i; for (i = 0; i < g_n; i++) if (g_list[i].by == me() && lives(U(g_list[i].unit))) { int k, a = -1; for (k = 0; k < units(); k++) if (lives(U(k)) && own(U(k)) == me() && fights(U(k)) && (q ? assassin(U(k)) : !assassin(U(k)) && !lead_kind(U(k)))) a = k; if (a < 0) return; { Cpu *c = cur_cpu(); Reg sv[8]; memcpy(sv, c->r, sizeof sv); EAX = U(g_list[i].unit); EDX = U(a); EBX = 29999; guest_call(0x43850c, 0); memcpy(c->r, sv, sizeof sv); } return; } }
}
void duty_draw(int x, int y, int w, int click) {
    int at = x + 28, Y = y + 42, p, i, l = lead_(me()); char b[260]; const char *s;
    #define BUTTON(T, WHAT, Q) do { if (ui_button(at, Y, ui_width(T) + 20, T) && click) duty_do(WHAT, Q); at += ui_width(T) + 28; } while (0)
    if (g_page == 2) { ui_text(x + 28, y + 16, 1, "What they fight for"); for (i = -1; i < 4; i++) { int c, d; p = i < 0 ? me() : i; if ((i == me()) || !plays(p)) continue; c = creed(p, 0); d = creed(p, 1); ui_text(x + 28, Y, 3, army_name(p)); if (army_kind(p) == 3) sprintf(b, d != c ? "%s: %s and %s" : "%s: %s", duty_rule(p), g_creed[c].name, g_creed[d].name); else if (army_kind(p) == 0) sprintf(b, "%s: %s", g_creed[c].name, lead_title(duty_leader(p))); else strcpy(b, g_creed[c].name); ui_text(x + w - 28 - ui_width(b), Y, i < 0 ? 2 : 4, b); Y += 18;
            if (i < 0) { sprintf(b, "%s. %s.", g_creed[c].goal, g_creed[c].text); ui_flow(x + 28, Y, w - 56, b); Y += 54; sprintf(b, "Goal of this war, %s: %s.", g_aim[war_kind(p) % 6].name, g_aim[war_kind(p) % 6].text); ui_flow(x + 28, Y, w - 56, b); Y += 36; { int k = g_is[p] | 1 << HOME, m = g_is[p] | 1 << AWAY; sprintf(b, "Now: damage %+d%% away and %+d%% near home, harvest %+d%%", all(p, FORCE, m), all(p, FORCE, k), duty_income(p)); ui_text(x + 28, Y, 1, b); } Y += 26; } else { ui_text(x + 28, Y, 4, g_creed[c].goal); Y += 22; } }
        Y = y + duty_height() - 38; at = x + 28; BUTTON("Back", 3, 0); return; }
    ui_text(x + 28, y + 16, 1, "Orders to the whole army"); s = l < 0 ? "No leader" : g_order[g_cmd]; ui_text(x + w - 28 - ui_width(s), y + 16, g_cmd ? 2 : 4, s);
    ui_text(at, Y + 1, 3, "Enemy:"); at += ui_width("Enemy:") + 10; BUTTON(g_who < 0 ? "* All" : "All", 20, me()); for (p = 0; p < 4; p++) if (plays(p) && foe(me(), p)) { sprintf(b, p == g_who ? "* %s" : "%s", pact_name(p)); if (at + ui_width(b) + 20 > x + w - 20) { at = x + 38 + ui_width("Enemy:"); Y += 22; } BUTTON(b, 20, p); } Y = y + 90;
    at = x + 28; for (i = 1; i < ORDERS; i++) { if (at + ui_width(g_order[i]) + 20 > x + w - 20) { at = x + 28; Y += 24; } BUTTON(g_order[i], 10 + i, 0); } if (g_cmd) { if (at + ui_width("Stand down") + 20 > x + w - 20) { at = x + 28; Y += 24; } BUTTON("Stand down", 10, 0); } Y = y + 170;
    if (!g_netwar) { int e = g_who; if (e < 0) for (e = 0; e < 4 && !(plays(e) && foe(me(), e)); e++); sprintf(b, "Bounties on %s", e < 4 ? pact_name(e) : "nobody"); ui_text(x + 28, Y, 1, b); Y += 20; for (i = 0; i < HEADS && e < 4; i++) { int v = target(e, i), c = v < 0 ? 0 : bounty(U(v), me()); ui_text(x + 28, Y + 1, 3, g_head[i]); at = x + 150; if (v < 0) ui_text(at, Y + 1, 4, "None"); else if (c) { sprintf(b, "%d LED offered", c); ui_text(at, Y + 1, 2, b); at = x + 290; if (duty_page() && g_deal[me()].who && g_deal[me()].whom == id_(U(v))) ui_text(at, Y + 1, 2, "An assassin is on his way"); else BUTTON("Send an assassin", 40 + i, 0); } else { sprintf(b, "Offer %d LED", g_price[i]); BUTTON(b, 30 + i, 0); } Y += 24; } }
    Y = y + 266; ui_flow(x + 28, Y, w - 56, g_word[0] ? g_word : g_netwar ? "Your leader can command the whole army as long as he lives." : "Whoever earns a bounty brings back half as much again. An assassin with a contract brings double."); Y = y + 342 - 38; at = x + 28; BUTTON("What they fight for", 2, 0); BUTTON("Back", 3, 0);
}
