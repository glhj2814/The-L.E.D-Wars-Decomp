/* Five things around the battles of War of Attrition, all worked out from the state of the game:
     supply lines     an attack force far from every building of its army lives from the line to the nearest one. Enemy soldiers on that line cut it, and until they are gone the force hits a fifth less hard
     garrisons        soldiers on foot go into a building: it takes less damage and they shoot from the windows. When it falls they come out hurt
     a dust storm now and then: everybody sees less far, agents are found less easily, and the long guns and aircraft hit worse
     black market     oil for LED and back, and a tank without papers, at prices that change every minute
     veterans         the best soldiers of a war that was won march with the player in the next one
   The weather follows from the clock of the game, so all computers of a network game have it at the same time. Garrisons and prices are not kept in a saved game: who was inside comes out. */
#include "settings.h"
#include "tutorial.h"
#include <stdlib.h>
#include <math.h>
#define FAR_ 45
static u32 U(int i) { return M32(0x4585f8) + i * 0x266; } static u32 B(int i) { return M32(0x4586b8) + i * 0x114; } static int units(void) { return (int)M32(0x4585fc); } static int houses(void) { return (int)M32(0x4586bc); }
static u32 X(u32 u) { return M32(u + 0x1c); } static int own(u32 u) { return (s16)M16(u + 0x212); } static int kind(u32 u) { return (s16)M16(u + 0x264); } static int lives(u32 u) { return !(M8(u + 0x21c) & 2) && !M16(X(u) + 0x10); }
static int ux(u32 u) { return (s16)M16(u + 0x222) / 32; } static int uy(u32 u) { return (s16)M16(u + 0x224) / 32; } static int bx(u32 b) { return (s16)M16(b + 0xc4) / 32; } static int by(u32 b) { return (s16)M16(b + 0xc6) / 32; }
static int stands(u32 b) { return !(M8(b + 0xc8) & 2); } static int holder(u32 b) { return (s16)M16(b + 0x92); } static int me(void) { return (int)M32(0x4585b4); } static int brain(int p) { return M32(0x477288 + p * 0x8e) == 1; }
static int gap(int x, int y, int a, int b) { return max(abs(x - a), abs(y - b)); }
static int without(int k) { static int m = -1; if (m < 0) { const char *s = getenv("LEDWARS_SCRIPT") ? getenv("LEDWARS_NOFIELD") : NULL; m = s ? atoi(s) : 0; } return m & k; }     /* test wars without: 1 supply, 2 garrisons, 4 storms, 8 market */
/* ---- dust storms ---- */
int field_sky(void) { u32 t = M32(0x4585cc), r = t % 21600; static int f = -1; if (f < 0) f = getenv("LEDWARS_SCRIPT") && getenv("LEDWARS_SKY") ? atoi(getenv("LEDWARS_SKY")) : 0; if (f) return f; return large_on() && !war_lesson() && !war_even() && !without(4) && r >= 12200 && r < 13700 ? 2 : 0; }     /* 0 clear, 2 a dust storm: 75 seconds, every 18 minutes */
void orig_004379A0(Cpu *c); void hook_004379A0(Cpu *c) { u32 u = EAX; u16 was = M16(u + 0x10); if (field_sky()) M16(u + 0x10) = (u16)max((s16)was * 2 / 3, 2); orig_004379A0(c); M16(u + 0x10) = was; }     /* a unit uncovers the land around it */
/* ---- supply lines ---- */
static struct { u32 cut; int x, y; } g_line[4]; static u32 g_said;
static void supply(int p, u32 t) {
    int i, n = 0, x = 0, y = 0, d = 1 << 30, hx = 0, hy = 0, k, steps, foes; static u8 out[4096]; if (without(1) || !pact_size(p) || army_band(p)) return;
    for (i = 0; i < min(units(), 4096); i++) { u32 u = U(i); int q; out[i] = 0; if (!lives(u) || own(u) != p || (s16)M16(u + 0x1ea) <= 0 || M8(u + 0x210) & 3) continue; for (q = 0; q < houses(); q++) if (stands(B(q)) && holder(B(q)) == p && gap(ux(u), uy(u), bx(B(q)), by(B(q))) < FAR_) break; if (q == houses()) { n++; x += ux(u); y += uy(u); } }
    if (n < 6) return; x /= n; y /= n; for (i = 0; i < houses(); i++) if (stands(B(i)) && holder(B(i)) == p && (k = gap(x, y, bx(B(i)), by(B(i)))) < d) { d = k; hx = bx(B(i)); hy = by(B(i)); } if (d > 9999 || d < 30) return; steps = d / 6; g_line[p].x = x; g_line[p].y = y;
    for (k = 2; k < steps - 2; k++) { int a = hx + (x - hx) * k / steps, b = hy + (y - hy) * k / steps, mine = 0; for (i = foes = 0; i < units(); i++) { u32 u = U(i); if (!lives(u) || (s16)M16(u + 0x1ea) <= 0 || M8(u + 0x210) & 1 || gap(ux(u), uy(u), a, b) > 5) continue; if (spy_enemy(p, own(u))) foes++; else if (own(u) == p) mine++; } if (foes >= 3 && foes > mine) break; }
    if (k >= steps - 2) return; if (t > g_line[p].cut + 200) { char s[120]; LOG("field: the supply line of army %d is cut, %d soldiers outside", p, n); if (p == me() && t - g_said > 600) { g_said = t; notice("Your supply line is cut: your attack force hits a fifth less hard until it is free"); } else if (spy_enemy(p, me()) && t - g_said > 1200) { g_said = t; sprintf(s, "The supply line of %s is cut", pact_name(p)); notice(s); } } g_line[p].cut = t;
}
int field_force(u32 u) {                              /* per cent of the damage he does */
    int p = own(u), n = 100, s = field_sky(); u32 t = M32(0x4585cc); if (p < 0 || p > 3) return n; if (g_line[p].cut && t - g_line[p].cut < 150 && gap(ux(u), uy(u), g_line[p].x, g_line[p].y) < 25) n -= 20;
    if (s == 2 && ((s16)M16(u + 0x1ec) > 6 || M8(u + 0x210) & 1)) n -= 30; if (s == 1 && assassin(u)) n += 25; return n;
}
/* ---- garrisons ---- */
#define INSIDE 256
#define ROOM 4
static struct { u16 unit, id; s16 house; } g_in[INSIDE]; static int g_nin; static u32 g_rest[4];
static int inside(int b) { int i, n = 0; for (i = 0; i < g_nin; i++) n += g_in[i].house == b; return n; }
static int valid(int i) { u32 u; if (g_in[i].unit >= units()) return 0; u = U(g_in[i].unit); return !(M8(u + 0x21c) & 2) && M16(X(u) + 0x26) == g_in[i].id && M16(X(u) + 0x10) == 0xffff; }
static void put_out(u32 u, int x, int y, int hurt) { ai_ground(&x, &y); M16(X(u) + 0x10) = 0; M16(u + 0x222) = M16(u + 0x238) = (u16)(x * 32); M16(u + 0x224) = M16(u + 0x23a) = (u16)(y * 32); if (hurt) M16(u + 0x1e6) = (u16)max((s16)M16(u + 0x1e6) / 2, 1); game(0x437e14, u, 0, 0, 0); }
static int takes(u32 b) { int t = (s16)M16(b + 0xde); return stands(b) && (s16)M16(b + 0xf8) < 1 && t != 16 && t != 11 && t != 13 && holder(b) >= 0 && holder(b) < 4; }
static int fits(u32 u, u32 b) { return lives(u) && own(u) == holder(b) && on_foot(u) && !lead_kind(u) && !assassin(u) && kind(u) != 12 && (s16)M16(u + 0x1ea) > 0 && gap(ux(u), uy(u), bx(b) + 1, by(b) + 1) < 9; }
int field_garrison(int h, int go) {                   /* soldiers who could go in now; go: they do */
    int i, k, n = 0, room; u32 b = B(h); if (without(2) || !large_on() || war_lesson() || !takes(b) || M32(0x4587d4)) return 0; room = min(ROOM - inside(h), INSIDE - g_nin);
    for (i = 0; i < units() && n < room; i++) { u32 u = U(i); if (!fits(u, b)) continue; n++; if (!go) continue; game(0x437e14, u, 0, 0, 0); game(0x40acdc, ux(u), uy(u), u, 0); M16(X(u) + 0x10) = 0xffff; for (k = 0; k < units(); k++) if ((s16)M16(U(k) + 0x248) == i) M16(U(k) + 0x248) = 0xffff; g_in[g_nin].unit = (u16)i; g_in[g_nin].id = M16(X(u) + 0x26); g_in[g_nin++].house = (s16)h; } return n;
}
int field_inside(int h) { return inside(h); }
void field_out(int h, int hurt) { int i, n = 0; for (i = 0; i < g_nin; ) if (g_in[i].house == h) { if (valid(i)) { put_out(U(g_in[i].unit), bx(B(h)) + n % 3, by(B(h)) + 3, hurt); n++; } g_in[i] = g_in[--g_nin]; } else i++; if (n) LOG("field: %d soldiers leave a building of army %d%s", n, holder(B(h)), hurt ? ", it has fallen" : ""); }
int field_shield(u32 b) { int h = (int)((b - M32(0x4586b8)) / 0x114); return g_nin && h >= 0 && h < houses() ? 100 - 10 * inside(h) : 100; }     /* per cent of the damage the building takes */
static void windows(u32 t) {                          /* every second */
    int i, k; for (i = 0; i < g_nin; ) { int h = g_in[i].house; u32 b = B(h), u, best = 0; int d = 8; if (!valid(i)) { g_in[i] = g_in[--g_nin]; continue; } u = U(g_in[i].unit); if (h >= houses() || !stands(b) || holder(b) != own(u)) { field_out(h, 1); i = 0; continue; }
        for (k = 0; k < units(); k++) { u32 v = U(k); int e; if (lives(v) && spy_enemy(own(u), own(v)) && !(M8(v + 0x210) & 1) && !spy_hidden(v, own(u)) && kind(v) != 12 && (e = gap(ux(v), uy(v), bx(b) + 1, by(b) + 1)) < d) { d = e; best = v; } } if (best) game(0x43850c, best, u, max((s16)M16(u + 0x1ea), 1), own(u)); i++; }
    if (t % 100 == 15) for (i = 0; i < 4; i++) if (brain(i) && pact_size(i) > 0) { if (ai_alarmed(i)) { g_rest[i] = t; for (k = 0; k < houses(); k++) if (takes(B(k)) && holder(B(k)) == i && inside(k) < ROOM) { int e, n = 0; for (e = 0; e < units() && !n; e++) n = lives(U(e)) && spy_enemy(i, own(U(e))) && (s16)M16(U(e) + 0x1ea) > 0 && gap(ux(U(e)), uy(U(e)), bx(B(k)), by(B(k))) < 14; if (n && (n = field_garrison(k, 1)) != 0) LOG("field: army %d puts %d soldiers into a building", i, n); } }
        else if (t - g_rest[i] > 400) for (k = 0; k < g_nin; k++) if (own(U(g_in[k].unit)) == i) { field_out(g_in[k].house, 0); k = -1; } }
}
static void orphans(void) {                           /* after loading: who was in a building comes out. Passengers of transports stay where they are */
    int i, j, k; for (i = 0; i < units(); i++) { u32 u = U(i); int held = 0; if (M8(u + 0x21c) & 2 || M16(X(u) + 0x10) != 0xffff || !on_foot(u)) continue; for (j = 0; j < units() && !held; j++) { u32 x = X(U(j)), l = M32(x + 0xc); for (k = 0; l && k < (s16)M16(x + 0xa); k++) held |= M16(l + 2 * k) == i; } if (!held) { LOG("field: unit %d comes out of a building after loading", i); put_out(u, ux(u), uy(u), 0); } }
}
/* ---- the black market ---- */
static int g_mark = 100; static u32 g_sold[4];
static int rate(int p) { return g_mark * (army_company(p) || army_rebel(p) || army_zealot(p) ? 100 : 115) / 100; }     /* a state pays more for looking away */
static u32 oil(int p) { return 0x477288 + p * 0x8e + 0x44; }
int field_price(int what) { int r = rate(me()); return what == 0 ? 80000 / max(r, 1) : what == 1 ? 12 * r : 38 * r; }     /* 0 LED for 1000 oil, 1 LED that 1000 oil cost, 2 the tank */
int field_open(void) { return large_on() && !war_lesson() && !war_even() && !without(8) && !M32(0x4587d4); }
int field_trade(int p, int what) {
    int r = rate(p), led = what == 0 ? 80000 / max(r, 1) : what == 1 ? 12 * r : 38 * r, i; if (!field_open()) return 0;
    if (what == 0) { if ((int)M32(oil(p)) < 1000) return 0; M32(oil(p)) -= 1000; pact_pay(p, -led); g_mark = min(g_mark + 6, 170); } else if (what == 1) { if (!pact_pay(p, led)) return 0; M32(oil(p)) += 1000; g_mark = min(g_mark + 6, 170); }
    else { if (pact_stock(p, 0) < led) return 0; for (i = 0; i < houses(); i++) if (stands(B(i)) && holder(B(i)) == p) break; if (i < houses()) { if (!spy_place(1, p, bx(B(i)) + 2, by(B(i)) + 4)) return 0; } else { int x, y; if (!band_camp(p, &x, &y) || !spy_place(1, p, x, y)) return 0; }     /* to the camp of a band */ pact_pay(p, led); g_mark = min(g_mark + 12, 170); } LOG("field: army %d on the black market: %d for %d LED, price %d", p, what, led, g_mark); return 1;
}
static void market(u32 t) {
    int p; g_mark += (100 - g_mark) / 5 + war_any(41) - 20; g_mark = min(max(g_mark, 60), 170); if (!field_open()) return;
    for (p = 0; p < 4; p++) if (brain(p) && pact_size(p) > 0 && !ai_prev(p)) { if (pact_stock(p, 0) < 1200 && (int)M32(oil(p)) > 4000) { field_trade(p, 0); field_trade(p, 0); } else if (pact_stock(p, 0) > 9000 && (int)M32(oil(p)) < 800) field_trade(p, 1); else if (pact_stock(p, 0) > 14000 && g_mark < 90) field_trade(p, 2); } (void)t;
}
/* ---- veterans ---- */
#define KEPT 8
static FILE *book(const char *how) { char b[MAX_PATH]; _snprintf(b, sizeof b - 1, "%s\\large\\VETERANS.TXT", user_dir()); b[sizeof b - 1] = 0; return fopen(b, how); }
static int g_fresh, g_kept;
void field_end(int won) {                             /* once at the end of a war */
    int i, r, n = 0; FILE *f; if (g_kept++ || war_even() || !(f = book("w"))) return; if (won) for (r = 3; r > 0; r--) for (i = 0; i < units() && n < KEPT; i++) if (lives(U(i)) && own(U(i)) == me() && rank_of(U(i)) == r && (s16)M16(U(i) + 0x1ea) > 0 && !lead_kind(U(i)) && !assassin(U(i))) { fprintf(f, "%d %d\n", kind(U(i)), r); n++; } fclose(f); LOG("field: %d veterans go home", n);
}
static void welcome(void) {
    int k, r, i, n = 0; char s[80]; FILE *f; if (war_even() || M32(0x4587d4) || !(f = book("r"))) return;
    while (n < KEPT && fscanf(f, "%d %d", &k, &r) == 2) { r = min(max(r, 1), 3); for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == me() && kind(U(i)) == k && !rank_of(U(i)) && !lead_kind(U(i))) { rank_set(U(i), r); n++; break; } } fclose(f);
    if (n) { LOG("field: %d veterans join", n); sprintf(s, n == 1 ? "A veteran of your last war marches with you" : "%d veterans of your last war march with you", n); notice(s); }
}
/* ---- once a tick ---- */
void field_new_map(void) { memset(g_line, 0, sizeof g_line); memset(g_rest, 0, sizeof g_rest); g_nin = g_kept = 0; g_said = 0; g_mark = 100; g_fresh = 1; }
void field_frame(void) {
    static u32 was; static int sky; u32 t = M32(0x4585cc); int s; if (t == was || !large_on()) return; replay_note(); if (t < was) g_nin = 0; was = t; if (g_fresh) { g_fresh = 0; orphans(); if (t < 100) welcome(); }
    if (t % 40 == 9) supply(t / 40 % 4, t); if (t % 20 == 15) windows(t); if (t % 1200 == 700) market(t);
    if ((s = field_sky()) != sky) { sky = s; LOG("field: the sky is %d", s); notice(s ? "A dust storm: long guns and aircraft hit worse, and nobody sees far" : "The sky is clear again"); }
}
