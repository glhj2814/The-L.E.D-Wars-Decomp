/* How the armies stand when a war begins: in formation, facing the middle of the map. Tanks lead, soldiers follow, rocket launchers stand behind them and jeeps cover the flanks.
   Every kind of army has its own order: a country holds a line of platoons, a company attacks in a wedge, a state company marches in columns, zealots stand in a crescent, rebels in loose squads */
#include "settings.h"
#include "tutorial.h"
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
    static const u8 arm[8] = {0, 0, 1, 2, 1, 1, 3, 1}; Form o = g_form[order_of(p)]; int i, a, count[4] = {0}, at[4] = {0}, top[4] = {0}, x, y, f, s, half, done = 0; if (n > 90) { if (o.platoons == 1) o.men += 6; else o.platoons++; }
    for (i = 0; i < n; i++) { a = type[i % 10]; count[a < 8 ? arm[a] : 1]++; } top[1] = rows(&o, count[0]); top[2] = top[1] + rows(&o, count[1]); half = (o.platoons * o.men + (o.platoons - 1) * o.gap) / 2;
    for (i = 0; i < n; i++) { int t = type[i % 10], k; a = t < 8 ? arm[t] : 1; k = at[a]++; if (a == 3) { s = (k & 1 ? 1 : -1) * (half + 2 + k / 2 % 2); f = 1 - k / 4 * 2; } else slot(&o, k, count[a], top[a], &f, &s);
        spot(47 + f + s, 47 + f - s, &x, &y); if (!form_free(&x, &y)) continue; place_unit(t, p, x, y); done++; }
    form_face(p, face); LOG("form: army %d, %d units in %s", p, done, o.name);
}
void form_spot(int p, int i, int n, int *f, int *s) { slot(&g_form[order_of(p)], i, max(n, i + 1), 0, f, s); }     /* a band, whose men come one by one */
void form_face(int p, int d) { int i; for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; int k = (s16)M16(u + 0x264); if (M8(u + 0x21c) & 2 || (s16)M16(u + 0x212) != p || k == 22 || k == 23) continue; M16(u + 0x22e) = M16(u + 0x230) = (u16)d; for (k = 0; k < 16; k++) game(0x438e60, u, 0, 0, 0); }     /* wanted, body and gun; the game turns by one step at a time and picks the pictures on the way */ }
