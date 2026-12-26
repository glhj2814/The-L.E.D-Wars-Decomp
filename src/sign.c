/* The turning sign of the original, "Ledus", in War of Attrition: over the same foot turns the emblem of the army that owns it, with its name on the plate below. The emblems are our own,
   drawn by tools/emblems/make_emblems.py into emblems.h: nine sheets (country, company, band, zealots, the rebels who left each of them, and state companies) of ten colours, and a post. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "settings.h"
#include "tutorial.h"
#include "hdart.h"
#ifndef LEDWARS_NO_ATTRITION
#include "emblems.h"
enum { Z = 128, SHEETS = 9, COLOURS = 10, POST = SHEETS * COLOURS, CELLS = 5 };     /* CELLS: on the graphics card, four armies and the post */
int unpack_raw(const u8 *in, u32 nin, u8 *out, u32 nout); double smooth_now(void);
static u8 *g_all, *g_card; static int g_is[4] = {-1, -1, -1, -1}, g_bad; static u8 g_small[CELLS][32 * 32 * 4];
static void cell(int to, int from) {                  /* an emblem into its place for the graphics card, and small for the 8-bit picture */
    const u8 *q = g_all + from * (Z * Z + 1024), *px = q + 1024; int x, y, k, i, j; for (y = 0; y < Z; y++) for (x = 0; x < Z; x++) memcpy(g_card + 4 * (y * Z * CELLS + to * Z + x), q + 4 * px[y * Z + x], 4);
    for (y = 0; y < 32; y++) for (x = 0; x < 32; x++) { int s[4] = {0}; for (j = 0; j < 4; j++) for (i = 0; i < 4; i++) { const u8 *c = q + 4 * px[(4 * y + j) * Z + 4 * x + i]; for (k = 0; k < 3; k++) s[k] += c[k]; s[3] += c[3]; } for (k = 0; k < 3; k++) g_small[to][4 * (y * 32 + x) + k] = (u8)(s[3] ? min(s[k] * 255 / s[3], 255) : 0); g_small[to][4 * (y * 32 + x) + 3] = (u8)(s[3] / 16); }
}
static int ready(int p) {
    int want = army_kind(p) * COLOURS + uniform_cloth(p), n = (POST + 1) * (Z * Z + 1024); HdFilm *f = &hd_film[HD_SIGNS]; if (g_bad) return 0;
    if (!g_all) { g_all = malloc(n); g_card = calloc(Z * Z * CELLS, 4); if (!g_all || !g_card || !unpack_raw(g_emblems, sizeof g_emblems, g_all, n)) { LOG("sign: the emblems are not there"); g_bad = 1; return 0; } cell(4, POST); f->rgba = g_card; f->fw = Z * CELLS; f->fh = Z; f->x = f->y = -9999; f->w = f->h = 0; f->direct = 2; f->fresh = 0; f->used = 1; }
    if (g_is[p] != want) { g_is[p] = want; cell(p, want); f->upload = 1; LOG("sign: army %d shows emblem %d, %s", p, want, army_name(p)); } return 1;
}
static u8 nearest(int r, int g, int b) { static u8 memo[32768]; static u32 of; u32 h = g_pal[60] ^ g_pal[120] * 31 ^ g_pal[200] * 977 ^ g_pal[30]; int k = r >> 3 << 10 | g >> 3 << 5 | b >> 3, i, best = 1 << 30; if (of != h) { of = h; memset(memo, 0, sizeof memo); } if (memo[k]) return memo[k];
    for (i = 11; i < 246; i++) { u32 t = g_pal[i]; int R = (int)(t & 255) - r, G = (int)(t >> 8 & 255) - g, B = (int)(t >> 16 & 255) - b, d = R * R * 3 + G * G * 6 + B * B; if ((i >= 60 && i < 64) || (i >= 0xb6 && i <= 0xba)) continue; if (d < best) { best = d; memo[k] = (u8)i; } } return memo[k]; }
static void small(int to, int x, int y, float turn) { static u8 o[32 * 32]; float C = max(fabsf(cosf(turn)), .06f), sh = .62f + .38f * C; int i, j; for (j = 0; j < 32; j++) for (i = 0; i < 32; i++) { int X = (int)floorf((i + .5f - 16) / C + 16); const u8 *c = &g_small[to][4 * (j * 32 + X)]; o[j * 32 + i] = X < 0 || X > 31 || c[3] < 110 ? 0 : nearest((int)(c[0] * sh), (int)(c[1] * sh), (int)(c[2] * sh)); } hd_dots(x, y, o, 32, 32); }
void sign_draw(int p, int x, int y, int harmed) {     /* one full turn in 60 steps of the rules; a damaged one is stuck */
    float turn = harmed ? .7f : (float)fmod(smooth_now() / 60, 1) * 6.2831853f; if (!ready(p)) return;
    x -= 1; hd_sign(x, y, 4, CELLS, 0); small(4, x, y, 0); hd_sign(x, y + (harmed ? 3 : 0), p, CELLS, turn); small(p, x, y + (harmed ? 3 : 0), turn);
}
int sign_tile(u32 t) { int i; for (i = 5755; i < 5763; i++) if (M32(0x480208 + 4 * i) == t) return 1; return M32(0x480208 + 4 * 5763) == t ? 2 : M32(0x480208 + 4 * 5765) == t ? 3 : 0; }     /* 1: the head, 2: damaged, 3: the foot with the pieces of it */
#else
void sign_draw(int p, int x, int y, int harmed) { (void)p; (void)x; (void)y; (void)harmed; }
int sign_tile(u32 t) { (void)t; return 0; }
#endif
