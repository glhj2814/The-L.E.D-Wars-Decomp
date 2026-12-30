/* How the armies stand when a war begins: in formation, facing the middle of the map. Tanks lead, soldiers follow, rocket launchers stand behind them, every third of them at the base, and jeeps cover the flanks or stand at the fields.
   Every kind of army has its own order: a country holds a line of platoons, a company attacks in a wedge, a state company marches in columns, zealots stand in a crescent, rebels in loose squads */
#include "settings.h"
#include "tutorial.h"
#include <math.h>
enum { LINE_, WEDGE, COLUMNS, CRESCENT, SQUADS };
typedef struct { const char *name; int platoons, men, gap, slope, rest; } Form;     /* per row; empty cells between platoons; how far a row bends back towards its ends, in halves; empty rows between the arms */
static const Form g_form[] = {{"a line", 3, 5, 1, 0, 1}, {"a wedge", 1, 13, 0, 1, 0}, {"columns", 5, 2, 2, 0, 0}, {"a crescent", 3, 5, 1, -1, 0}, {"loose squads", 4, 3, 2, 0, 1}};
static int order_of(int p) { return war_rebel(p) ? SQUADS : war_band(p) == 4 ? CRESCENT : war_band(p) ? WEDGE : war_mix(p) ? COLUMNS : war_company(p) ? WEDGE : LINE_; }
static int empty(int x, int y) { return x > 2 && y > 2 && x < (int)M32(0x4585d4) - 3 && y < (int)M32(0x4585d8) - 3 && !(M8(M32(0x4585e8) + (y * M32(0x4585d4) + x) * 0x1a) & 0x31); }
int form_free(int *x, int *y) {                       /* the nearest cell where somebody can stand */
    int r, X, Y; for (r = 0; r < 9; r++) for (Y = *y - r; Y <= *y + r; Y++) for (X = *x - r; X <= *x + r; X += Y == *y - r || Y == *y + r ? 1 : 2 * max(r, 1)) if (empty(X, Y)) { *x = X; *y = Y; return 1; } return 0;
}
/* Place i of n in the rows that begin at row *top: f to the front, s to the side */
static void slot(const Form *o, int i, int n, int top, int *f, int *s) {
    int cap = o->platoons * o->men, row = i / cap, j = i % cap, in = min(n - row * cap, cap), wide = in + (in - 1) / o->men * o->gap; *s = j + j / o->men * o->gap - wide / 2; *f = -(top + row) - (o->slope * abs(*s)) / 2;
}
static int rows(const Form *o, int n) { int cap = o->platoons * o->men; return n ? (n + cap - 1) / cap + o->rest : 0; }
void form_army(int p, const u8 *type, int n, void (*spot)(int x, int y, int *ox, int *oy), int face) {     /* type: ten kinds in turn; spot: from the corner of the army to the map */
    static const u8 arm[8] = {0, 0, 1, 2, 1, 1, 3, 1}; Form o = g_form[order_of(p)]; int i, a, count[4] = {0}, at[4] = {0}, top[4] = {0}, x, y, f, s, half, done = 0, guards = 0, scouts = 0, raids = war_kind(p) == 5 || war_kind(p) == 0 || army_rebel(p) || war_company(p); if (n > 90) { if (o.platoons == 1) o.men += 6; else o.platoons++; }
    for (i = 0; i < n; i++) { a = type[i % 10]; count[a < 8 ? arm[a] : 1]++; } top[1] = rows(&o, count[0]); top[2] = top[1] + rows(&o, count[1]); half = (o.platoons * o.men + (o.platoons - 1) * o.gap) / 2;
    for (i = 0; i < n; i++) { int t = type[i % 10], k; a = t < 8 ? arm[t] : 1; k = at[a]++; if (a == 3) { s = (k & 1 ? 1 : -1) * (half + 2 + k / 2 % 2); f = 1 - k / 4 * 2; } else slot(&o, k, count[a], top[a], &f, &s);
        { int e = k & 1, z = k / 2; x = y = 0;     /* duties: the same shares and the same distances for every army, so nobody gains by them */
          if (a == 2 && k % 3 == 2) { z = k / 3; x = 36 + z % 4 * 2; y = 36 - z % 4 * 2 + z / 4 * 2; guards++; }     /* every third long gun covers the base, where its reach counts */
          else if (a == 3 && raids) { x = 50 + z % 3 * 2; y = 30 + z / 3 * 2; if (e) { int q = x; x = y; y = q; } scouts++; }     /* who lives from the fields has his fast cars beside them, ready to raid */
          if (x) spot(x, y, &x, &y); else spot(47 + f + s, 47 + f - s, &x, &y); } if (!form_free(&x, &y)) continue; place_unit(t, p, x, y); done++; }
    form_face(p, face); LOG("form: army %d, %d units in %s, %d long guns at the base, %d cars at the fields", p, done, o.name, guards, scouts);
}
/* Which units an army with a base begins with follows from how it fights: a country brings heavy tanks, long guns and foot soldiers for its line; a company tanks for the wedge; a state company some of
   everything; rebels jeeps and soldiers who strike and vanish. (Mercenaries and zealots have theirs in band.c.) The numbers make up for it: many cheap soldiers are worth as much as a few heavy tanks */
static const u8 g_mixes[4][10] = {{1, 16, 0, 19, 1, 16, 0, 3, 3, 16}, {0, 1, 0, 6, 1, 19, 0, 16, 3, 19}, {0, 16, 1, 19, 0, 16, 3, 6, 1, 19}, {16, 6, 19, 16, 6, 0, 16, 19, 6, 16}};
static double value(const u8 *type) { double v = 0; int i; for (i = 0; i < 10; i++) { u32 t = M32(0x4585f0) + type[i] * 0x266; v += sqrt((double)max((s16)M16(t + 0x1e8), 1) * max((s16)M16(t + 0x1ea), 1)) * (1 + (s16)M16(t + 0x1ec) / 32.) + max((s16)M16(t + 0x1dc), 0) / 100.; } return v; }
const u8 *form_mix(int p, const u8 *plain, int *n) {  /* the units, ten kinds in turn, and how many of them are worth n plain ones */
    const u8 *m; int was = *n; double a, b; if (war_even() || war_lesson() || getenv("LEDWARS_NOMIX")) return plain; m = g_mixes[war_rebel(p) ? 3 : war_mix(p) ? 2 : war_company(p) ? 1 : 0]; a = value(plain); b = value(m); if (a <= 0 || b <= 0) return plain;
    *n = min(max((int)(was * a / b + .5), was * 2 / 3), was * 3 / 2); LOG("form: army %d, %d units worth %d plain ones, value %d for %d", p, *n, was, (int)(*n * b / 10), (int)(was * a / 10)); return m;
}
void form_spot(int p, int i, int n, int *f, int *s) { slot(&g_form[order_of(p)], i, max(n, i + 1), 0, f, s); }     /* a band, whose men come one by one */
void form_face(int p, int d) { int i; for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; int k = (s16)M16(u + 0x264); if (M8(u + 0x21c) & 2 || (s16)M16(u + 0x212) != p || k == 22 || k == 23) continue; M16(u + 0x22e) = M16(u + 0x230) = (u16)d; for (k = 0; k < 16; k++) game(0x438e60, u, 0, 0, 0); }     /* wanted, body and gun; the game turns by one step at a time and picks the pictures on the way */ }
