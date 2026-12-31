/* Assassins in War of Attrition. Whoever fights for money cannot be a saboteur; his army has assassins instead. A mercenary on foot becomes one after 10 to 30 kills: a vehicle
   counts as much as three men, so ten vehicles are enough, or thirty soldiers. He is then the dearest unit of all. He sabotages nothing: he kills. A weakened enemy often falls at one blow, light vehicles he takes on alone, and every
   further kill makes him more dangerous: a soldier counts 1, a light vehicle 3, a large one 6, and at 20 he is in bloodlust. UnitExtra +0x48 holds these points and above them 'AS'
   where other hired men have 'MERC', so saved games keep him; everything else follows
   from his kills. How many of them were vehicles stands in the upper six bits of +0x40, above his rank. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#define TAG 0x5341u
#define FULL 20
#define GRACE 4     /* the faith of an army must be higher than this for the Blessings of the Faithful */
static int me(void) { return (int)M32(0x4585b4); } static int units(void) { return (int)M32(0x4585fc); } static u32 U(int i) { return M32(0x4585f8) + i * 0x266; } static int own(u32 u) { return (s16)M16(u + 0x212); }
static int kind(u32 u) { return (s16)M16(u + 0x264); } static u32 T(int k) { return M32(0x4585f0) + k * 0x266; } static int lives(u32 u) { return !(M8(u + 0x21c) & 2) && !M16(M32(u + 0x1c) + 0x10); }
static int kills(u32 u) { return (s16)M16(M32(u + 0x1c) + 0x20); } static int g_test = -1, g_foe = -1, g_left; static u32 g_tick, g_told;
int assassin(u32 u) { return M16(M32(u + 0x1c) + 0x4a) == TAG; }
static int points(u32 u) { return assassin(u) ? M16(M32(u + 0x1c) + 0x48) : 0; }
static int full(u32 u) { return own(u) >= 0 && own(u) < 4 && army_guild(own(u)) ? 14 : FULL; }     /* the guild trains them for it */
int in_bloodlust(u32 u) { return points(u) >= full(u); } void assassin_rage(u32 u) { if (assassin(u)) M16(M32(u + 0x1c) + 0x48) = (u16)max(points(u), full(u)); }
static int light(u32 u);
#define NEED 30
static int rolled(u32 u) { u16 r = M16(M32(u + 0x1c) + 0x40); return (r & 0xff00) == 0x5200 ? r >> 2 & 63 : 0; }     /* vehicles among his kills */
static void roll(u32 u, int n) { u32 a = M32(u + 0x1c) + 0x40; u16 r = M16(a); M16(a) = (u16)(0x5200 | ((r & 0xff00) == 0x5200 ? r & 3 : 0) | min(n, 63) << 2); }
static int merit(u32 u) { return kills(u) + 2 * min(rolled(u), kills(u)); }
void assassin_kill(u32 a, u32 victim) { int k = kind(victim), foot = k == 12 || k == 16 || k == 19; if (assassin(a) && !in_bloodlust(a)) { M16(M32(a + 0x1c) + 0x48) = (u16)(points(a) + (foot ? 1 : light(victim) ? 3 : 6)); if (in_bloodlust(a)) { LOG("assassin: one of army %d is in bloodlust", own(a)); if (own(a) == me()) notice("Your assassin is in bloodlust"); } }
    if (own(a) >= 0 && own(a) < 4 && k != 12 && k != 16 && k != 19) roll(a, rolled(a) + 1); }
int assassin_ready(u32 u) { return lives(u) && own(u) >= 0 && own(u) < 4 && (kind(u) == 16 || kind(u) == 19) && hire_firm(u) && !assassin(u) && merit(u) >= NEED; }
int assassin_price(void) { int i, m = 0; for (i = 0; i < (int)M32(0x4585f4); i++) m = max(m, (s16)M16(T(i) + 0x1dc)); return min(m * 2, 30000); }     /* a captain of the dearest type costs seven quarters of it */
int bloodlust(u32 u) { int g = own(u) >= 0 && own(u) < 4 && army_guild(own(u)); return min(points(u) * 100 / full(u), 100) * (g ? 3 : 2) / 2; }     /* per cent more damage */
static int light(u32 u) { return kind(u) != 12 && (s16)M16(T(kind(u)) + 0x1e8) <= (s16)M16(T(0) + 0x1e8); }     /* on foot, or no tougher than a light tank */
int assassin_make(u32 u, int pay) {
    int p = own(u), c = assassin_price(); char b[120]; if (pay && !pact_pay(p, c)) { if (p == me()) notice("You cannot pay that many LED"); return 0; }
    rank_set(u, 3); M32(M32(u + 0x1c) + 0x48) = TAG << 16; M16(u + 0x1dc) = (u16)c; LOG("assassin: army %d has one after %d kills, %d of them vehicles, %d LED", p, kills(u), rolled(u), c); if (!pay) return 1;     /* there from the start */
    if (p == me()) notice("He is an assassin now. Every kill feeds his bloodlust"); else if (intel_knows(p)) { sprintf(b, "%s has an assassin", pact_name(p)); notice(b); } return c;
}
int assassin_blow(u32 a, u32 u, int hit, int weak) {  /* what his blow does; weak: the victim has lost heart, pay or faith */
    int hp = (s16)M16(u + 0x1e6); if (!assassin(a)) return hit; hit = hit * (light(u) ? 6 : 3) / 2 * (100 + bloodlust(a)) / 100;
    if (hp > hit && light(u) && (weak || hp * 5 < (s16)M16(u + 0x1e8) * 3) && war_any(100) < (in_bloodlust(a) ? 90 : 65)) { LOG("assassin: one blow, unit type %d with %d of %d", kind(u), hp, (s16)M16(u + 0x1e8)); hit = hp; } return hit;
}
void assassin_test(int n) {                           /* test scripts: 0 one of the player's men has earned it with 30 soldiers, 3 with 10 vehicles, 1 he becomes one, 2 he kills a man, 4 a light tank, 5 the toughest unit, 100 + type: he against a fresh unit of that type */
    int i, q; u32 u; if (n == 0 || n == 3) { for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == me() && (kind(U(i)) == 16 || kind(U(i)) == 19) && hire_firm(U(i))) { M16(M32(U(i) + 0x1c) + 0x20) = n ? 9 : 29; roll(U(i), n ? 9 : 0); LOG("assassin: test, one kill short: ready %d", assassin_ready(U(i))); M16(M32(U(i) + 0x1c) + 0x20)++; roll(U(i), n ? 10 : 0); g_test = i; M32(0x458604) = 0; M32(0x458608) = i; LOG("assassin: test, unit %d with merit %d, ready %d", i, merit(U(i)), assassin_ready(U(i))); return; } LOG("assassin: test has nobody"); return; }
    if (g_test < 0) return; u = U(g_test); if (n == 1) { assassin_make(u, 1); return; } if (n == 2 || n == 4 || n == 5) { int j, b = -1; for (j = 0; j < units(); j++) if (n == 5 ? b < 0 || (s16)M16(T(kind(U(j))) + 0x1e8) > (s16)M16(T(kind(U(b))) + 0x1e8) : kind(U(j)) == (n == 2 ? 16 : 0)) b = j; if (b >= 0) assassin_kill(u, U(b)); LOG("assassin: test, bloodlust %d", bloodlust(u)); return; }
    if (n < 100) return; for (q = 0; q < 4 && !spy_enemy(me(), q); q++); if (q > 3) return; M16(u + 0x1e6) = M16(u + 0x1e8); for (i = 0; i < units(); i++) if (own(U(i)) == q && kind(U(i)) == n - 100) M8(U(i) + 0x21c) |= 128;
    if (!spy_place(n - 100, q, (s16)M16(u + 0x222) / 32 + 2, (s16)M16(u + 0x224) / 32)) { LOG("assassin: test, no place"); return; }
    for (g_foe = -1, i = 0; i < units(); i++) if (own(U(i)) == q && kind(U(i)) == n - 100) { if (M8(U(i) + 0x21c) & 128) M8(U(i) + 0x21c) &= ~128; else if (lives(U(i))) g_foe = i; } if (g_foe < 0) return;
    for (i = 0; i < units(); i++) if (i != g_test && own(U(i)) == me()) M16(U(i) + 0x1ea) = 0;     /* nobody helps him */
    M16(u + 0x248) = (u16)g_foe; M16(U(g_foe) + 0x248) = (u16)g_test; g_left = 600; LOG("assassin: test, against type %d with %d, fire %d; he has %d, fire %d", n - 100, (s16)M16(U(g_foe) + 0x1e6), (s16)M16(U(g_foe) + 0x1ea), (s16)M16(u + 0x1e6), (s16)M16(u + 0x1ea));
}
/* The Blessings of the Faithful: when the faith of an army is above four, its zealots hit harder and take less harm with every step, and their wounds close by themselves */
int blessed(u32 u) { int p = own(u); return p >= 0 && p < 8 && hire_zealot(u) && !faith_lost(p) ? max(faith(p) - GRACE, 0) : 0; }
static void bless(u32 t) {
    static int had; int i, now = !faith_lost(me()) && faith(me()) > GRACE && hire_zealots(me()) > 0; if (t % 100 == 60) for (i = 0; i < units(); i++) if (lives(U(i)) && blessed(U(i)) && (s16)M16(U(i) + 0x1e6) > 0) M16(U(i) + 0x1e6) = (u16)min((s16)M16(U(i) + 0x1e6) + max((s16)M16(U(i) + 0x1e8) / 100, 1), (s16)M16(U(i) + 0x1e8));
    if (t % 20 == 9 && now != had) { had = now; LOG("faith: the blessings of the faithful %s", now ? "begin" : "end"); notice(now ? "The Blessings of the Faithful are upon your zealots" : "The Blessings of the Faithful have left your zealots"); }
}
void assassin_frame(void) {
    u32 t = M32(0x4585cc); int i, n; if (t == g_tick) return; if (t < g_tick) g_told = 0; g_tick = t; bless(t);
    if (g_left > 0 && g_foe >= 0) { int a = lives(U(g_test)), b = lives(U(g_foe)); if (!a || !b || !--g_left) { LOG("assassin: test over after %d ticks: he %s with %d, the other %s with %d", 600 - g_left, a ? "lives" : "is dead", (s16)M16(U(g_test) + 0x1e6), b ? "lives" : "is dead", (s16)M16(U(g_foe) + 0x1e6)); g_left = 0; g_foe = -1; } }
    if (t % 200 != 130) return; for (n = i = 0; i < units(); i++) if (assassin_ready(U(i))) { int p = own(U(i)); if (war_cpu(p)) { if (pact_stock(p, 0) > assassin_price() + 3000) assassin_make(U(i), 1); } else n++; }
    if (n && (!g_told || t - g_told > 2400)) { g_told = t; notice(n == 1 ? "One of your mercenaries has earned the rank of assassin. Select him" : "Some of your mercenaries have earned the rank of assassin. Select one of them"); }
}
void assassin_do(void) {                              /* the button: the soldier who is selected becomes one */
    int i = (int)M32(0x458608); u32 u; if (war_send(TO_KILL, 0, 0)) return; if (i < 0 || i >= units() || !lives(u = U(i)) || own(u) != me() || lead_kind(u) || !assassin_ready(u)) return; assassin_make(u, 1);
}
void assassin_panel(void) {                           /* while one is selected alone, or a man who can become one */
    static int was, began; int held = M32(0x48823c) & 1, i = (int)M32(0x458608), w = 440, x, y = 30, over, on = 0, r, suit = -2; u32 u; char b[160]; if (M32(0x458604) == 2 || i < 0 || i >= units() || !lives(u = U(i)) || own(u) != me() || lead_kind(u) || (!(r = assassin_ready(u)) && !assassin(u) && (!hire_zealot(u) || rank_ready(u) || (s16)M16(u + 0x264) == 12))) { was = held; return; }     /* an agent has a panel of his own in the same place */
    if (assassin(u)) w = 520; x = (g_w - w) / 2; y = ui_mid(assassin(u) ? 92 : 64); over = ui_begin(x, y, w, assassin(u) ? 92 : 64); if (!was) began = held ? over : 1; was = held;
    if (r) { sprintf(b, "%d kills, %d vehicles: he can become an assassin", kills(u), rolled(u)); ui_text(x + 28, y + 12, 1, b); sprintf(b, "Make him an assassin: %d LED", assassin_price()); on = ui_button(x + 28, y + 36, ui_width(b) + 20, b); }
    else if (!assassin(u)) { int p = own(u), g = blessed(u); if (faith_lost(p)) strcpy(b, "A zealot who has lost his faith"); else sprintf(b, "Zealot, faith %d of 9", faith(p)); ui_text(x + 28, y + 12, 1, b); if (g) sprintf(b, "Blessings of the Faithful: damage +%d, harm -%d", 6 * g, 3 * g); else sprintf(b, "Blessings of the Faithful from faith %d on", GRACE + 1); ui_text(x + 28, y + 36, g ? 4 : 2, b); }
    else { sprintf(b, "Assassin with %d kills", kills(u)); ui_text(x + 28, y + 12, 1, b); sprintf(b, in_bloodlust(u) ? "In bloodlust: twice the damage" : "Bloodlust %d of 100: %d per cent more damage", bloodlust(u), bloodlust(u)); ui_text(x + 28, y + 36, bloodlust(u) ? 4 : 2, b); suit = spy_wardrobe(x + 28, y + 58, w - 52); }
    ui_end(); if (M32(0x48822c) && over) { if (M32(0x48822c) == 1 && on && began) assassin_do(); if (M32(0x48822c) == 1 && suit > -2 && began) spy_uniform(suit); M32(0x48822c) = 0; }
}
