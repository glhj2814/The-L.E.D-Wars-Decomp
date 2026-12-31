/* War of Attrition, the large battles: three great maps (tools/tutorial/make_world.py) and three of 248 x 248 cells, almost four times the largest of the game, with up to four armies that are there from the start.
   The game kept cell numbers in 16 bits, src/cells.c widens them for the great maps; it divides one of them by the height, so the map stays square, and into 8 x 8 parts for the enemy.
   Written and opened like the tutorial (tutorial.c); ground from large_land.h, large_sea.h and large_coast.h, units and buildings from the player's own files. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#include "warsound.h"
#include <time.h>
static int g_dim = 248, g_off;                        /* cells along each side, and how far the bases are from the corners beyond the usual */
#define BIG_W g_dim
#define BIG_H g_dim
#ifndef LEDWARS_NO_ATTRITION
#include "large_land.h"
#include "large_sea.h"
#include "large_coast.h"
#include "world_land.h"
#include "world_sea.h"
#include "world_coast.h"
#else                                                  /* the player left the mode out: no maps, so no battle can begin */
#define WORLD_LAND 1000
static const short g_shore_sea[4][2], g_shore_coast[4][2], g_wood_land[1][2], g_wood_sea[1][2], g_wood_coast[1][2];
#endif
int unpack_raw(const u8 *in, u32 nin, u8 *out, u32 nout);
enum { LAND, SEA, COAST };
static const short *g_big; static int g_map, g_shift, g_great;
#ifdef LEDWARS_NO_ATTRITION
static const short *ground(int great, int k) { (void)great; (void)k; return NULL; }
#else
static const short *ground(int great, int k) {        /* the tiles of a map; the great ones are unpacked when they are first needed */
    static const short *const small_[3] = {g_land, g_sea, g_coast}; static short *w[3]; static const u8 *const z[3] = {g_world_land, g_world_sea, g_world_coast}; static const u32 n[3] = {sizeof g_world_land, sizeof g_world_sea, sizeof g_world_coast}; int i, c = WORLD_LAND * WORLD_LAND; u8 *b;
    if (!great) return small_[k]; if (w[k]) return w[k]; if (!(b = malloc(2 * c))) return NULL; if (unpack_raw(z[k], n[k], b, 2 * c) && (w[k] = malloc(2 * c)) != NULL) for (i = 0; i < c; i++) w[k][i] = (short)(b[i] | b[c + i] << 8); free(b); return w[k];
}
#endif
static void measure(int great, int k) { g_great = great; g_map = k; g_dim = great ? WORLD_LAND : 248; g_off = great ? (WORLD_LAND - 248) * 41 / 100 : 0;     /* as in make_world.py: on the small maps the bases stand as far apart as the land allows, on the great ones about 350 cells */
    g_big = ground(great, k); }
static const short g_port[2][4][2] = {{{74, 74}, {173, 74}, {173, 173}, {74, 173}}, {{0, 0}, {226, 68}, {226, 180}, {0, 0}}};     /* the shore of each corner, on the sea and the coast map */
static int g_on, g_armies, g_size, g_look; static u32 g_budget;

int large_on(void) { return g_on && playing() && !war_away(); }
static int soil(int t) { return (t >= 447 && t <= 449) || (t >= 457 && t <= 459) || (t >= 467 && t <= 469) || (t >= 477 && t <= 479); }
static void turned(int k, int x, int y, int *ox, int *oy) { x += g_off; y += g_off; while (k--) { int t = x; x = BIG_W - 1 - y; y = t; } *ox = x; *oy = y; }     /* the same spot in corner k */
static int corner(int p) { return ((g_armies == 2 ? p * 2 : p) + g_shift) & 3; }
static int port(int k, int *x, int *y) { if (g_great && g_map) { const short *s = g_map == SEA ? g_shore_sea[k] : g_shore_coast[k]; *x = s[0]; *y = s[1]; return s[0] != 0; } if (!g_map || !g_port[g_map - 1][k][0]) return 0; *x = g_port[g_map - 1][k][0]; *y = g_port[g_map - 1][k][1]; return 1; }
int large_port(int p, int *x, int *y) {               /* the harbour of an army: the one on its side of the map */
    int k, h = (int)M32(0x45a150 + p * 0x308), hx, hy; if (!g_map || p < 0 || p > 3 || h <= 0) return 0; hx = h % BIG_W; hy = h / BIG_W; k = hx < BIG_W / 2 ? (hy < BIG_H / 2 ? 0 : 3) : hy < BIG_H / 2 ? 1 : 2; return port(k, x, y);
}
/* Where an army begins inside its quarter of the land follows from who it is and what it wants. A country sits in its corner, behind its border posts. A company builds nearer to the rich fields of the middle.
   Rebels hide at the side of the richest enemy: beside the fields between them if they need LED, further forward if they have some. Mercenaries camp on the way between two who might pay, or be robbed, and
   zealots stand ahead, facing the enemy. The step grows with the map; a better place has its price: up to a tenth of the men and
   one turret of the base stay away. Nobody comes nearer to an enemy than two thirds of the usual way */
static int g_sx[4], g_sy[4]; static void seat(int k, int x, int y, int *ox, int *oy) { turned(k, x + g_sx[k & 3], y + g_sy[k & 3], ox, oy); }
static int price_of(int k) { return min(10 * max(g_sx[k & 3], g_sy[k & 3]) / (g_great ? 90 : 32), 10); }     /* per cent of the men */
static int apart(int k, int q) { int a, b, c, d; seat(k, 20, 18, &a, &b); seat(q, 20, 18, &c, &d); return max(abs(a - c), abs(b - d)); }
static int firm(int k) {                              /* is that solid ground, without water, cliffs or roads in the way */
    int x, y, X, Y, n = 0, all = 0; for (y = 6; y < 48; y += 3) for (x = 6; x < 48; x += 3) { seat(k, x, y, &X, &Y); all++; if (X > 4 && Y > 4 && X < BIG_W - 5 && Y < BIG_H - 5) { u8 a = M8(M32(0x4585e8) + (Y * BIG_W + X) * 0x1a); n += !(a & 0x31); } } return n * 100 / all;
}
static void seats(void) {
    int p, q, k, at, d, step = g_great ? 90 : 32; memset(g_sx, 0, sizeof g_sx); memset(g_sy, 0, sizeof g_sy); if (war_even() || war_lesson() || g_map == SEA || getenv("LEDWARS_NOSEATS")) return;
    for (p = 0; p < g_armies; p++) { const char *why = "in its corner"; int rich = -1, side = 0, was; k = corner(p); for (q = 0; q < g_armies; q++) if (q != p && !(war_pals(p) >> q & 1) && (corner(q) - k & 1 || g_armies == 2) && (rich < 0 || war_led(q) > war_led(rich))) rich = q;
        if (rich >= 0) side = (corner(rich) - k & 3) == 3;     /* the neighbour on the other side */
        if (war_rebel(p)) { if (war_led(p) < 15000) { g_sx[k] = side ? 0 : step; g_sy[k] = side ? step : 0; why = "hidden beside the fields of its richest enemy"; } else { g_sx[k] = side ? step / 3 : step * 2 / 3; g_sy[k] = side ? step * 2 / 3 : step / 3; why = "forward, near its enemy"; } }
        else if (war_band(p) == 4) { g_sx[k] = g_sy[k] = step / 3; why = "ahead, facing the enemy"; } else if (war_band(p)) { g_sx[k] = side ? 0 : step * 2 / 3; g_sy[k] = side ? step * 2 / 3 : 0; why = "on the way between two clients"; }
        else if (war_company(p)) { g_sx[k] = g_sy[k] = step * (war_mix(p) ? 1 : 2) / 6; why = "near the rich fields"; } was = firm(k);
        for (d = 0; d < 3 && firm(k) < 82 && (g_sx[k] || g_sy[k]); d++) { g_sx[k] /= 2; g_sy[k] /= 2; } if (firm(k) < 82) { g_sx[k] = g_sy[k] = 0; } at = firm(k); LOG("large battle: army %d begins %s, moved by %d,%d, ground %d, asked for %d", p, why, g_sx[k], g_sy[k], at, was); }
    for (d = 0; d < 6; d++) { int least = (BIG_W - 2 * (g_off + 20)) * 2 / 3, near_ = 0; for (p = 0; p < g_armies; p++) for (q = p + 1; q < g_armies; q++) if (!(war_pals(p) >> q & 1) && apart(corner(p), corner(q)) < least) { near_ = 1; g_sx[corner(p)] = g_sx[corner(p)] * 3 / 4; g_sy[corner(p)] = g_sy[corner(p)] * 3 / 4; g_sx[corner(q)] = g_sx[corner(q)] * 3 / 4; g_sy[corner(q)] = g_sy[corner(q)] * 3 / 4; } if (!near_) break; }
    for (p = 0; p < g_armies; p++) for (q = p + 1; q < g_armies; q++) LOG("large battle: bases of army %d and %d are %d cells apart", p, q, apart(corner(p), corner(q))); for (p = 0; p < g_armies; p++) LOG("large battle: army %d gives %d per cent of its men for its place", p, price_of(corner(p)));
}
static int g_net; static unsigned g_netseed;     /* the war of a network game, written from its name */
static int g_corner, g_army_, g_men; static void spot(int x, int y, int *ox, int *oy) { seat(g_corner, x, y, ox, oy); }     /* cells of the corner of an army */
static int camp(int i, int *x, int *y) { int f, s; form_spot(g_army_, i, g_men, &f, &s); spot((g_great ? 44 : 40) + f + s, (g_great ? 44 : 40) + f - s, x, y); form_free(x, y); return 1; }     /* where a band stands */
static char g_netname[40];
/* Over the network the name of the map says everything about the war: WOA-armies-size-map-sides-seed.map. It travels in the message of the original, and every PC writes the same two files from it */
int large_net(const char *name) {
    int a, s, m, w, ok, n = 0; unsigned r; if (strncmp(name, "WOA-", 4)) return 0; if (!_stricmp(name, g_netname)) return 1;
    if (sscanf(name, "WOA-%1d-%3d-%1d-%2d-%8x.map%n", &a, &s, &m, &w, &r, &n) != 5 || !n || name[n] || a < 2 || a > 4 || s < 10 || s > 150 || m < 1 || m > 6 || w < 0 || w > 12) return 0;
    g_net = 1; g_netseed = r; war_fix(1, r, w); ok = large_begin(a, s, m); war_fix(0, 0, 0); g_net = 0; *g_netname = 0; if (ok) { strncpy(g_netname, name, sizeof g_netname - 1); LOG("large battle: a war for the network, %s", name); } return ok;
}
const char *large_net_file(int map) { static char p[2][MAX_PATH]; _snprintf(p[!!map], MAX_PATH - 1, "%s\\large\\LARGE.%s", user_dir(), map ? "MAP" : "DAT"); return p[!!map]; }
int large_begin(int armies, int size, int map) {        /* map: 0 by chance */
#ifdef LEDWARS_NO_ATTRITION
    LOG("War of Attrition is not installed"); (void)armies; (void)size; (void)map; return 0;
#else
    static const u8 oil[][2] = {{10, 34}, {34, 10}, {58, 44}, {74, 52}}; static const short more[][2] = {{-30, 20}, {20, -30}, {-40, -40}, {112, 40}, {40, 112}, {120, 96}, {150, 150}, {200, 60}, {60, 200}}; char p[MAX_PATH], q[MAX_PATH]; FILE *f; int i, k, x, y; u8 *spring;
    _snprintf(p, MAX_PATH - 1, "%s\\large", user_dir()); p[MAX_PATH - 1] = 0; CreateDirectoryA(p, NULL); _snprintf(q, MAX_PATH - 1, "%s\\LARGE.DAT", p); q[MAX_PATH - 1] = 0; if (!(f = fopen(q, "wb"))) goto bad;
    if (getenv("LEDWARS_WAR") && !strncmp(getenv("LEDWARS_WAR"), "18,", 3)) { size = 150; armies = 4; }
    { const char *e = getenv("LEDWARS_WAR"); int w = 0, m = -1, coast = 0, X, Y; unsigned seed = GetTickCount(); if (e) sscanf(e, "%d,%u,%d", &w, &seed, &m); if (g_net) seed = g_netseed; srand(seed ^ (unsigned)time(NULL) * (!e && !g_net)); k = m >= 0 && m < 6 ? m : map ? (map + 2) % 6 : e ? LAND : 3 + rand() / 7 % 3; measure(k > 2, k % 3); if (!g_big) goto bad; g_shift = e && getenv("LEDWARS_FACTIONS") ? seed / 7 % 4 : e && w < 0 ? 0 : rand() / 7 % 4; g_armies = armies;
      for (i = 0; i < armies; i++) if (port(corner(i), &X, &Y)) coast |= 1 << i; war_begin(armies, g_map, coast); LOG("large battle: map %d, turned by %d, harbours %x", g_map, g_shift, coast); }
    for (i = 0; i < armies; i++) fprintf(f, "player%d plays\r\n", i); for (i = 0; i < armies; i++) fprintf(f, "player%d.led=%d\r\nplayer%d.oil=%d\r\nplayer%d.seeds=%d\r\n", i, war_led(i), i, war_oil(i), i, war_seeds(i));
    for (i = 0; i < armies; i++) fprintf(f, "player%d.name=%s\r\n", i, war_rebel(i) ? war_company(i) ? "RebelC" : "Rebels" : war_mix(i) ? war_state(i) : war_band(i) == 1 ? "Band1" : war_band(i) == 2 ? "Band2" : war_band(i) == 4 ? "Zeal0" : war_band(i) == 5 ? "Band4" : war_band(i) ? "Band3" : war_company(i) ? "Company" : "Country");
    if (!g_net) fputs("(description)\r\nWar of Attrition: #\r\nDestroy every enemy army and base. #\r\n", f); else { static const char *const land[] = {"small land", "small sea", "small coast", "landlocked", "open sea", "coast"}; fprintf(f, "(description)\r\nWar of Attrition: destroy every enemy army and base. %d armies, %d units each, %s.\r\n", armies, size, land[(g_great ? 3 : 0) + g_map]); } i = ferror(f); if (fclose(f) || i) goto bad;
    _snprintf(q, MAX_PATH - 1, "%s\\LARGE.MAP", p); q[MAX_PATH - 1] = 0; if (!(spring = calloc(BIG_W, BIG_H))) goto bad; if (!(f = fopen(q, "wb"))) { free(spring); goto bad; }
    for (i = 0; i < 4; i++) for (k = 0; k < 4; k++) { turned(k, oil[i][0], oil[i][1], &x, &y); spring[y * BIG_W + x] = 1; }
    if (g_great) for (i = 0; i < 9; i++) for (k = 0; k < 4; k++) { int r, a, b; turned(k, more[i][0], more[i][1], &x, &y); for (r = 0; r < 12; r++) for (b = y - r; b <= y + r; b++) for (a = x - r; a <= x + r; a++) if (r < 12 && a > 4 && b > 4 && a < BIG_W - 5 && b < BIG_H - 5 && g_big[b * BIG_W + a] < 447) { spring[b * BIG_W + a] = 1; r = 99; } }     /* on the nearest grass */
    if (g_map) for (k = 0; k < 4; k++) { turned(k, 96, 104, &x, &y); if (g_map == COAST) { x = g_great ? BIG_W * (83 + k % 2 * 7) / 100 : 206 + k % 2 * 20; y = g_great ? BIG_H * (40 + k / 2 * 20) / 100 : 100 + k / 2 * 46; } spring[y * BIG_W + x] = 1; }     /* and under the sea */
    { s32 h[2] = {BIG_W, BIG_H}, z[4] = {0, 0, 0, (s32)0xabcdef00}; fwrite(h, 4, 2, f);
      for (i = 0; i < BIG_W * BIG_H; i++) { s32 t = g_big[i]; u8 r[4] = {0}; x = i % BIG_W; y = i / BIG_W; if (soil(t)) { int d = max(abs(x - BIG_W / 2) * 100 / (BIG_W / 2), abs(y - BIG_H / 2) * 100 / (BIG_H / 2)); r[0] = (u8)(50 + (x * 37 + y * 61) % 60 + max(80 - d, 0) * 3 / 2); }     /* the nearer the middle the richer: that is what they fight for */ if (r[0] && !war_even()) for (k = 0; k < armies; k++) if (!war_band(k)) { int cx, cy; turned(corner(k), 34, 34, &cx, &cy); if (max(abs(x - cx), abs(y - cy)) < 62) { r[0] = (u8)(war_company(k) ? r[0] * 2 / 3 : min(r[0] * 3 / 2, 250)); break; } }     /* the fields of a country are rich, those of a company worn out */ if (spring[i]) r[3] = 255; fwrite(&t, 4, 1, f); fwrite(r, 1, 4, f); }
      fwrite(z, 4, 4, f); }                           /* no buildings, units or trees */
    free(spring); i = ferror(f); if (fclose(f) || i) goto bad; g_armies = armies; g_size = size; if (!g_net) { *g_netname = 0; tutorial_open(q); } return 1;
bad: LOG("large battle: cannot write %s", q); notice("The large map cannot be written to the user folder"); return 0;
#endif
}
#define HIRED 2                                       /* groups of mercenaries, twice as many in the largest wars */
#define KILLERS 4                                     /* so many that countries and companies win equally often, found in test wars */
static int near_place(int type, int p, int cx, int cy, int from) {     /* the building as close to there as it can stand */
    int r, x, y; u32 t = M32(0x4586b0) + type * 0x114; for (r = from; r < 16; r++) for (y = cy - r; y <= cy + r; y++) for (x = cx - r; x <= cx + r; x += y == cy - r || y == cy + r ? 1 : 2 * max(r, 1)) if (x > 2 && y > 2 && x < BIG_W - 6 && y < BIG_H - 6 && game(0x40a79c, x, y, t, 0xffffffff)) { place_house(type, p, x, y); return 1; } return 0;
}
int large_house(int type, int p, int x, int y) {      /* for the computer, ai.c. In the middle of a war the game must be told what a finished building brings: what it unlocks and its storage room, which is taken away again when it falls */
    int i; u32 b; if (!near_place(type, p, x, y, 3)) return 0;
    for (i = (int)M32(0x4586bc); i-- > 0;) { b = M32(0x4586b8) + i * 0x114; if (M8(b + 0xc8) & 2 || (s16)M16(b + 0x92) != p || (s16)M16(b + 0xde) != type || abs((s16)M16(b + 0xc4) / 32 - x) > 17 || abs((s16)M16(b + 0xc6) / 32 - y) > 17) continue; break; }
    if (i >= 0) { game(0x42cb40, (u32)p, b, 0, 0); game(0x408248, b, 0, 0, 0); game(0x42d4cc, b, 0, 0, 0); } return 1;
}
static int water(int x, int y) { u32 a = M32(0x4585e8) + (y * BIG_W + x) * 0x1a; return x > 1 && y > 1 && x < BIG_W - 2 && y < BIG_H - 2 && (M8(a) & 3) == 1 && !(M8(a) & 0x30); }
static void harbour(int p, int px, int py, int ships) {     /* a ship yard with a turret, and the fleet before it */
    static const u8 kind[5] = {17, 18, 17, 14, 17}; int r, x, y, n = 0, was, sx = px, sy = py; if (!near_place(11, p, px, py, 0)) LOG("large battle: no room for the ship yard at %d,%d", px, py); near_place(16, p, px + (px < BIG_W / 2 ? -5 : 5), py + (py < BIG_H / 2 ? -5 : 5), 0);
    if (g_map == SEA) { sx += (BIG_W / 2 - px) / 5; sy += (BIG_H / 2 - py) / 5; } else sy += py < BIG_H / 2 ? 10 : -10;
    for (r = 0; r < 24 && n < ships; r += 2) for (y = sy - r; y <= sy + r && n < ships; y += 2) for (x = sx - r; x <= sx + r && n < ships; x += y == sy - r || y == sy + r ? 2 : 2 * max(r, 1)) if (water(x, y) && water(x + 1, y) && water(x, y + 1) && water(x - 1, y) && water(x, y - 1)) { was = (int)M32(0x4585fc); place_unit(kind[n % 5], p, x, y); (void)was; n++; }
    LOG("large battle: army %d has %d ships", p, n);
}
static void outposts(int p, int k) {                  /* a country holds more of the land: two places at the LED fields half way to the middle, one of them claimed by law */
    static const u8 at[2][2] = {{84, 54}, {54, 84}}; int i, j, n = 0, x, y; for (i = 0; i < 2; i++) {
        turned(k, at[i][0], at[i][1], &x, &y); if (!near_place(4, p, x, y, 0)) { LOG("large battle: no room for outpost %d of army %d", i, p); continue; } n++; near_place(1, p, x - 5, y - 5, 0); near_place(16, p, x + (x < BIG_W / 2 ? 6 : -6), y + (y < BIG_H / 2 ? 6 : -6), 0);
        spy_place(5, p, x + 3, y + 5); for (j = 0; j < (g_size > 100 ? 8 : 4); j++) spy_place(j & 1 ? 16 : 0, p, x + (x < BIG_W / 2 ? 5 : -5), y + (y < BIG_H / 2 ? 5 : -5)); if (n == 1) claim_start(p, x, y); }
    LOG("large battle: country %d has %d outposts", p, n);
}
static void killers(int p, int k) {                   /* and a company has assassins from the first day */
    const char *e = getenv("LEDWARS_SCRIPT") ? getenv("LEDWARS_ASSASSINS") : NULL; int i, n = e ? atoi(e) : g_size > 100 ? 2 * KILLERS : KILLERS, x, y, had = 0; for (i = 0; i < n; i++) { int was = (int)M32(0x4585fc); seat(k, 28 + i % 6, 31 + i / 6, &x, &y); spy_place(16, p, x, y); if ((int)M32(0x4585fc) > was) had += assassin_make(M32(0x4585f8) + was * 0x266, 0); }
    LOG("large battle: company %d has %d assassins", p, had);
}
/* The game drops the way of a unit when it loads, and who has none has arrived: on these maps a march of several minutes ended there.
   The goals are still in the file, so everybody gets the same order again, a few per tick (the list of orders is short). */
static struct { int unit; u32 cell; } g_march[1024]; static int g_marches, g_march_at; static u32 g_march_tick;
static void march_note(void) {
    int i; g_marches = g_march_at = 0; g_march_tick = M32(0x4585cc);
    for (i = 0; i < (int)M32(0x4585fc) && g_marches < 1024; i++) { u32 u = M32(0x4585f8) + i * 0x266, c = cell_get(u, 0x252); if (M8(u + 0x21c) & 2 || M16(u + 0x200) || (s16)M16(u + 0x246) != -1 || M16(M32(u + 0x1c) + 0x10)) continue; if (c && c < M32(0x4585d4) * M32(0x4585d8) && c == cell_get(u, 0x1a)) { g_march[g_marches].unit = i; g_march[g_marches++].cell = c; } }
    if (g_marches) LOG("large battle: %d units were on their way", g_marches);
}
static void march_on(void) {
    int n = 0; if (g_march_at >= g_marches || M32(0x4585cc) == g_march_tick) return; g_march_tick = M32(0x4585cc);
    for (; g_march_at < g_marches && n < 30; g_march_at++) { int i = g_march[g_march_at].unit; u32 u = M32(0x4585f8) + i * 0x266, c = cell_get(u, 0x252); if (i >= (int)M32(0x4585fc) || M8(u + 0x21c) & 2 || (s16)M16(u + 0x246) != -1 || (c && c < M32(0x4585d4) * M32(0x4585d8) && c != g_march[g_march_at].cell)) continue; rts_march((s16)M16(u + 0x212), i, g_march[g_march_at].cell); n++; }     /* who has a new order keeps that */
}

/* So that nobody has to search for the war: small places of the enemies near the player's base, and on the great maps more of them along the way to each enemy. Two of three are fortified and guarded */
static int g_found; static void home_of(int p, int *x, int *y) { seat(corner(p), 20, 18, x, y); }
static int post(int q, int x, int y, int walls) {
    static const u8 house[4] = {4, 2, 1, 1}; int i, n = 0, w = x < BIG_W / 2 ? 1 : -1, h = y < BIG_H / 2 ? 1 : -1; for (i = 0; i < 3; i++) n += near_place(house[i], q, x + (i == 1 ? 5 * w : i == 2 ? -4 * w : 0), y + (i == 2 ? 5 * h : 0), 0); if (!n) return 0;
    if (walls) near_place(16, q, x - 6 * w, y - 6 * h, 0); for (i = 0; i < (walls ? 6 : 2); i++) spy_place(i & 1 ? 19 : 16, q, x - 3 * w, y - 4 * h);
    for (i = 0; walls && i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; int t = (s16)M16(b + 0xde); if (!(M8(b + 0xc8) & 2) && (s16)M16(b + 0x92) == q && (t == 1 || t == 2 || t == 4) && abs((s16)M16(b + 0xc4) / 32 - x) < 14 && abs((s16)M16(b + 0xc6) / 32 - y) < 14) fort_set(b, walls); } return 1;
}
static void posts(int m) {
    static const u8 at[3][2] = {{76, 40}, {40, 76}, {72, 72}}; int foe[4], n = 0, i, k, x, y, hx, hy, ex, ey, made = 0; for (i = 1; i < g_armies; i++) { k = (m + i) % g_armies; if (!(war_pals(m) >> k & 1) && !war_band(k)) foe[n++] = k; } for (i = 1; !n && i < g_armies; i++) { k = (m + i) % g_armies; if (!(war_pals(m) >> k & 1)) foe[n++] = k; } if (!n || war_lesson()) return;
    for (i = 0; i < 3; i++) { seat(corner(m), at[i][0], at[i][1], &x, &y); made += post(foe[i % n], x, y, i == 0 ? 1 : i == 1 ? 0 : 2); }
    if (g_great) for (home_of(m, &hx, &hy), i = 0; i < n; i++) for (home_of(foe[i], &ex, &ey), k = 0; k < 3; k++) { int t = 28 + 18 * k; made += post(foe[i], hx + (ex - hx) * t / 100, hy + (ey - hy) * t / 100, k); }
    g_found |= made > 0; LOG("large battle: %d places of the enemies along the way", made);
}
static void scouts(int m) {                            /* the nearest places are known from the first day */
    int i, x, y, hx, hy; u32 f = M32(0x4585ec); if (!f) return; home_of(m, &hx, &hy); for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; int X = (s16)M16(b + 0xc4) / 32, Y = (s16)M16(b + 0xc6) / 32, q = (s16)M16(b + 0x92); if (M8(b + 0xc8) & 2 || q < 0 || q > 3 || q == m || max(abs(X - hx), abs(Y - hy)) > 66) continue;
        intel_show(b, m); if (m == (int)M32(0x4585b4)) for (y = Y - 5; y < Y + 8; y++) for (x = X - 5; x < X + 8; x++) if (x > 0 && y > 0 && x < BIG_W - 1 && y < BIG_H - 1) M8(f + y * BIG_W + x) = 1; }
}
/* Buildings far from the base of their owner can be taken: soldiers on foot beside them, and nobody armed left to defend them. Eight seconds, and four more for each level of the walls */
static void seize(void) {
    static u8 held[1024]; static s8 who[1024]; static u32 was; u32 t = M32(0x4585cc); int i, j; if (t / 20 == was / 20) return; if (t < was) memset(held, 0, sizeof held); was = t;
    for (i = 0; i < min((int)M32(0x4586bc), 1024); i++) { u32 b = M32(0x4586b8) + i * 0x114; int q = (s16)M16(b + 0x92), k = (s16)M16(b + 0xde), n = max((s16)M16(b + 0x20), 1) * 16, x = (s16)M16(b + 0xc4) + n, y = (s16)M16(b + 0xc6) + n, hx, hy, p = -1, held_by = 0, lv; char s[140];
        if (M8(b + 0xc8) & 2 || q < 0 || q > 3 || k == 12 || k == 16 || k == 11 || k == 23 || (s16)M16(b + 0xf8) > 0) { held[i] = 0; continue; } home_of(q, &hx, &hy); if (!war_band(q) && max(abs(x / 32 - hx), abs(y / 32 - hy)) < 52) { held[i] = 0; continue; }
        for (j = 0; j < (int)M32(0x4585fc) && !held_by; j++) { u32 u = M32(0x4585f8) + j * 0x266; int o = (s16)M16(u + 0x212), d, g = (s16)M16(u + 0x264); if (M8(u + 0x21c) & 2 || M16(M32(u + 0x1c) + 0x10) || o < 0 || o > 3 || (s16)M16(u + 0x1ea) <= 0) continue; d = max(abs((s16)M16(u + 0x222) - x), abs((s16)M16(u + 0x224) - y)); if (d > n + 7 * 32) continue;
            if (o == q || M16(0x477288 + q * 0x8e + 0x8a) >> o & 1) held_by = 1; else if (d <= n + 3 * 32 && (g == 2 || g == 11 || g == 16 || g == 19)) p = o; }
        if (held_by || p < 0) { held[i] = 0; continue; } if (!held[i] || who[i] != p) { held[i] = 0; who[i] = (s8)p; if (p == (int)M32(0x4585b4)) { sprintf(s, "Your soldiers are taking a building of %s", pact_name(q)); notice(s); } } lv = (M16(b + 0x50) & 0xff00) == 0x4600 ? M8(b + 0x50) & 3 : 0;
        if (++held[i] < 8 + 4 * lv) continue; held[i] = 0; LOG("large battle: army %d takes building type %d of army %d", p, k, q); band_take(b, p); war_hurt(q, p, 20); if (p == (int)M32(0x4585b4)) sprintf(s, "The building is yours"); else if (q == (int)M32(0x4585b4)) sprintf(s, "%s has taken one of your buildings", pact_name(p)); else continue; notice(s); }
}
int large_map(void) { return g_on; }
void large_test(void) {                               /* test scripts: the guards of the nearest enemy place are gone, and four of the player's soldiers stand there */
    int i, d = 1 << 30, best = -1, hx, hy, m = (int)M32(0x4585b4); u32 b; home_of(m, &hx, &hy); for (i = 0; i < (int)M32(0x4586bc); i++) { int e, k; b = M32(0x4586b8) + i * 0x114; k = (s16)M16(b + 0xde); if (M8(b + 0xc8) & 2 || (s16)M16(b + 0x92) == m || (k != 4 && k != 2)) continue; e = max(abs((s16)M16(b + 0xc4) / 32 - hx), abs((s16)M16(b + 0xc6) / 32 - hy)); if (e < d) { d = e; best = i; } } if (best < 0) return;
    b = M32(0x4586b8) + best * 0x114; for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; if (!(M8(u + 0x21c) & 2) && (s16)M16(u + 0x212) != m && abs((s16)M16(u + 0x222) - (s16)M16(b + 0xc4)) < 1600 && abs((s16)M16(u + 0x224) - (s16)M16(b + 0xc6)) < 1600) game(0x43822c, u, 0, 0, 0); }
    for (i = 0; i < 4; i++) spy_place(16, m, (s16)M16(b + 0xc4) / 32 + 1, (s16)M16(b + 0xc6) / 32 + 1); ui_look(max((s16)M16(b + 0xc4) - (int)M32(0x45859c) / 2, 0), max((s16)M16(b + 0xc6) - (int)M32(0x4585a0) / 2, 0)); LOG("large battle: test, building type %d, %d cells away", (s16)M16(b + 0xde), d);
}
void orig_00416E0C(Cpu *c); void hook_00416E0C(Cpu *c) {     /* Space after the end: the campaign goes on. A war does not belong to it: back to the title screen */
    if (g_on && !M32(0x4587d4)) { LOG("large battle: back to the title screen"); g_on = 0; PostMessageA(g_hwnd, WM_CHAR, 'Q', 1); RET(0); return; } orig_00416E0C(c);
}
int same_tile(int now, int ours) {                    /* our maps are known by their tiles. v0.3.1 laid open water where these stood: a game saved before it still counts, any other difference does not */
    static const short old[] = {2572, 2581, 2602, 2611, 2621, 2630, 2640, 2643, 2651, 2672, 2673, 2681, 2682, 2712, 2713, 2724, 2734, 2735, 2745, 2756,
        2757, 2766, 2767, 2775, 2784, 2785, 2794, 2802, 2803, 3988, 3989, 3998, 3999, 4028, 4045, 4055, 4065, 4078, 4085, 4087,
        4088, 4095, 4107, 4117, 4151, 4184, 4185, 4189, 4216, 4234, 4245, 4247, 4251, 4255, 4286, 4295, 4299, 4309, 4316, 4321,
        4336, 4344, 4354, 4356, 4364, 4368, 4384, 4423, 4424, 4428, 4439, 4454, 4465, 4487, 4488, 4517, 4542}; int i;
    if (now == ours) return 1; if (!((u32)(ours - 2614) < 34 && (ours - 2614) % 10 < 4) && ours != 4055 && ours != 4321) return 0;     /* the tiles that were laid: OPEN and PLAIN in tools/tutorial/tidy.py */
    for (i = 0; i < (int)(sizeof old / sizeof *old); i++) if (old[i] == now) return 1; return 0;
}
void large_loaded(void) {                             /* every map and saved game comes through here */
    static const u8 army[10] = {0, 16, 0, 19, 1, 16, 0, 6, 3, 19}, base[][3] = {{1, 12, 11}, {1, 18, 11}, {4, 25, 16}, {5, 11, 17}, {6, 17, 17}, {2, 24, 11}, {3, 24, 8}, {16, 28, 29}, {16, 20, 28}},
        more[][3] = {{16, 33, 14}, {18, 38, 20}, {16, 13, 29}, {1, 6, 12}, {12, 34, 24}, {6, 6, 19}, {2, 12, 5}, {1, 19, 5}, {16, 26, 4}, {12, 33, 9}};     /* a small base lacks the last of the first list, a large one has some of the second */
    int i, k, p, x, y, n = 0; u32 m; g_on = g_marches = 0; if (g_netwar) for (p = 0; p < g_armies; p++) if (!war_seat(p)) M32(0x477288 + p * 0x8e) = 1; if (g_budget) { M32(0x458910) = g_budget; g_budget = 0; }
    if (M32(0x4587d4) || (M32(0x4585d4) != 248 && M32(0x4585d4) != WORLD_LAND) || M32(0x4585d8) != M32(0x4585d4) || !(m = M32(0x4585dc))) return;
#ifdef LEDWARS_NO_ATTRITION
    if ((int)M32(0x4585fc) > 0) notice("This battle needs War of Attrition. You can add it in the launcher"); return;
#endif
    { int great = M32(0x4585d4) == WORLD_LAND, n_ = (int)(M32(0x4585d4) * M32(0x4585d8)); for (k = 0; k < 3; k++) { const short *q = ground(great, k); for (i = 0; q && i < n_ && same_tile((int)M32(m + 8 * i), q[i]); i++); if (i == n_) break; } if (k == 3) return; measure(great, k); }
    g_on = 1; g_look = 0; ai_new_map(); econ_new_map(); spy_new_map(); g_budget = M32(0x458910); M32(0x458910) = 0x4000;     /* way finding per tick: eight times the units need it */
    if ((int)M32(0x4585fc) > 0 || (int)M32(0x4586bc) > 0) { LOG("large battle: a saved game"); march_note(); if (tower_wake()) game(0x408be4, 0, 0, 0, 0); pact_new_map(1); lead_new_map(1); war_lesson_map(1); war_loaded(); rnd_new_map(1); return; }
    pact_new_map(0); lead_new_map(0); rnd_new_map(0); seats();
    for (p = 0; p < g_armies; p++) {
        k = corner(p); if (war_band(p)) { army_type(p, 2 + war_band(p)); g_corner = k; g_army_ = p; g_men = war_units(p, g_size) * (100 - price_of(k)) / 100; band_place(p, war_band(p) == 4 ? 1 : min(war_band(p), 3), g_men, camp); form_face(p, 5 - 2 * k & 7); continue; }
        for (i = 0; i < (int)(sizeof base / sizeof *base) + min(war_base(p), 0); i++) { if (price_of(k) > 4 && i == 8) continue; seat(k, base[i][1] + 2, base[i][2] + 2, &x, &y); if (!g_sx[k & 3] && !g_sy[k & 3]) place_house(base[i][0], p, x - 2, y - 2); else if (!near_place(base[i][0], p, x - 2, y - 2, 0)) LOG("large battle: no room for building %d of army %d", base[i][0], p); }
        { int want = (int)M32(0x4586bc) + max(war_base(p), 0); for (i = 0; i < (int)(sizeof more / sizeof *more) && (int)M32(0x4586bc) < want; i++) { seat(k, more[i][1] + 2, more[i][2] + 2, &x, &y); if (!near_place(more[i][0], p, x - 2, y - 2, 0)) LOG("large battle: no room for building %d of army %d", more[i][0], p); } }
        seat(k, 17, 25, &x, &y); place_unit(20, p, x, y); seat(k, 29, 20, &x, &y); place_unit(5, p, x, y); seat(k, 31, 24, &x, &y); place_unit(5, p, x, y);
        { int men = war_units(p, g_size) * (100 - price_of(k)) / 100; const u8 *mix = form_mix(p, army, &men); g_corner = k; form_army(p, mix, men, spot, 5 - 2 * k & 7); }
        seat(k, 6, 26, &x, &y); if (!near_place(8, p, x - 2, y - 2, 0)) LOG("large battle: no room for the Research centre");
        seat(k, 8, 14, &x, &y); near_place(1, p, x - 2, y - 2, 0);     /* and its power */
        seat(k, 26, 26, &x, &y); near_place(23, p, x - 2, y - 2, 0);     /* the sign with its emblem, sign.c */
        seat(k, 15, 22, &x, &y); spy_place(12, p, x, y); army_type(p, war_company(p)); if (war_mix(p)) army_type(p, war_mix(p)); if (war_rebel(p)) { army_type(p, 2); continue; } if (army_share(p) && !war_even()) { const char *e = getenv("LEDWARS_SCRIPT") ? getenv("LEDWARS_MERCS") : NULL; int c = (e ? atoi(e) : HIRED) * army_share(p) / 100; for (i = 0; i < (g_size > 100 ? 2 * c : c); i++) spy_mercs(p, 0, 70); }     /* a company has hired some already */
        if (port(k, &x, &y)) { int X, Y; seat(k, 8, 14, &X, &Y); near_place(1, p, X - 2, Y - 2, 0); }     /* the ship yard needs power */
        if (port(k, &x, &y)) harbour(p, x, y, war_units(p, g_size) / 10 + (g_map == SEA ? 2 : 0));
    }
    if (war_land(g_armies)) for (p = 0; p < g_armies; p++) if (war_company(p)) killers(p, corner(p)); else outposts(p, corner(p));
    if (g_great) { const short (*w)[2] = g_map == SEA ? g_wood_sea : g_map == COAST ? g_wood_coast : g_wood_land; int c = (int)(g_map == SEA ? sizeof g_wood_sea : g_map == COAST ? sizeof g_wood_coast : sizeof g_wood_land) / 4; for (i = 0; i < c; i++) game(0x4373d0, w[i][0] * 32 + 16, w[i][1] * 32 + 16, 0, 0); LOG("large battle: %d trees", M32(0x458b6c)); }
    g_found = 0; if (!getenv("LEDWARS_NOPOSTS")) for (p = 0; p < g_armies; p++) if (war_seat(p)) posts(p); tower_wake(); for (i = 0; i < (int)M32(0x4585fc); i++) if (!(M8(M32(0x4585f8) + i * 0x266 + 0x21c) & 2)) n++;
    game(0x408be4, 0, 0, 0, 0);                       /* the enemy counts units and finds its home while loading: once more, now that they are here */
    game(0x40a0e0, 0, 0, 0, 0); if (g_found) for (p = 0; p < g_armies; p++) if (war_seat(p)) scouts(p); goal_new_war(); if (g_test && getenv("LEDWARS_ALLAI")) M32(0x477288 + 0x8e * M32(0x4585b4)) = 1; g_look = 1; war_lesson_map(0); LOG("large battle: %d armies, %d units and %d buildings placed", g_armies, n, M32(0x4586bc));
}
void large_ai(void) { if (large_on() && (s32)M32(0x458918) < 40) M32(0x458918) = 40; }     /* the most the enemies build of one type */
void orig_00425CAC(Cpu *c); void hook_00425CAC(Cpu *c) {     /* the list of orders holds 128 and the game never looks: with hundreds of units one too many would be written over the players */
    static int said; if (M32(M32(0x4585d0) ? 0x4585c4 : 0x4585c0) >= 120) { if (!said++) LOG("too many orders in one tick, the rest is left out"); RET(4); } else { EAX = order_code(EAX, EDX, EBX, M32(ESP + 4)); orig_00425CAC(c); }
}
static const char *goal_end(void) { static char b[160]; sprintf(b, "%s Press Space to go back to the title screen.", goal_text()); return b; }
/* The rules of the mode. They run right after each step of the game (smooth.c), before anything is drawn, so that they see the same world on every PC.
   They are called again with the picture: every part knows the step it did last, so that only does something before the first step and after loading. */
void war_step(void) {
    if (!g_netwar) { if (g_on) march_on(); if (M32(0x458840) || M32(0x45847c)) return; } if (!large_on()) return; war_rules(1); war_people(); sub_frame();     /* over the network nobody stops the war with a menu, or because it is over for him */
    if (g_found && M32(0x4585cc) > 160) { g_found = 0; notice("Scouts have found enemy outposts near your base. Soldiers on foot can take them"); } seize(); band_frame(); pact_rules(); goal_frame(); fort_frame(); war_rules(0); if (g_test) war_hash();
}
void large_frame(void) {
    if (!g_netwar) war_step();
    if (!large_on() || M32(0x458840)) return;
    warsound_frame();
    if (M32(0x45847c)) { story_end(M32(0x45847c) == 2, war_title()); field_end(M32(0x45847c) == 2); faith_end(M32(0x45847c) == 2); if (replay_frame()) return; if (replay_has()) { int X = (g_w - 200) / 2; ui_begin(X, 424, 200, 40); if (ui_button(X + 28, 434, 144, "Watch the war again") && M32(0x48822c) == 1) { M32(0x48822c) = 0; replay_start(); } ui_end(); } if (M32(0x458568) == 0x20) M32(0x458568) = 0x51; if (M32(0x45847c) == 2) lesson_panel("War of Attrition", goal_won() ? goal_end() : pact_won() ? "Victory. Your alliance has won the war. Press Space to go back to the title screen." : "Victory. Every enemy army is destroyed. Press Space to go back to the title screen.", "", 1); return; }
    if (g_look) { int x, y; if (!band_camp((int)M32(0x4585b4), &x, &y)) seat(corner((int)M32(0x4585b4)), 20, 18, &x, &y); M32(0x45872c) = min(max(x * 32 - (int)M32(0x45859c) / 2, 0), BIG_W * 32 - (int)M32(0x45859c) - 16) & ~3; M32(0x458730) = min(max(y * 32 - (int)M32(0x4585a0) / 2, 0), BIG_H * 32 - (int)M32(0x4585a0) - 4) & ~3; M32(0x45873c) = 1; if (band_homeless((int)M32(0x4585b4))) { M32(0x46234c) = 1; ui_look((int)M32(0x45872c), (int)M32(0x458730)); } if (g_look == 1) { LOG("large battle: camera on %d,%d", x, y); notice("Press A for alliances"); g_look = 2 + (int)M32(0x4585cc); } if (!band_homeless((int)M32(0x4585b4)) || (int)M32(0x4585cc) > g_look + 8) g_look = 0; }
    pact_frame();
}
