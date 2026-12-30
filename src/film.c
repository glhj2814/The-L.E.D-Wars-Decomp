/* A war to watch: four computer armies fight and the view goes where the fighting is. Only for test scripts (LEDWARS_FILM): every hit warms the part of the map where it lands, the view stays with a fight
   while it lasts, glides to one that is near and jumps to one that is far. Quiet times pass quickly, fights at a pace that can be followed. */
#include "settings.h"
#include <stdlib.h>
#include <math.h>
#include "tutorial.h"
#define CELL 384                                      /* a part of the map, in pixels */
#define N 96
static float g_heat[N][N]; static float g_sx[N][N], g_sy[N][N]; static double g_t, g_cut, g_fight; static double g_x, g_y; static int g_have, g_tx, g_ty;
int film_on(void) { static int v = -1; if (v < 0) v = getenv("LEDWARS_SCRIPT") && getenv("LEDWARS_FILM"); return v || replay_on(); }
void film_hit(int x, int y, int n) {                  /* map pixels; n: the damage */
    int i = x / CELL, j = y / CELL; float w; replay_hit(x, y, n); if (!film_on() || i < 0 || j < 0 || i >= N || j >= N || n <= 0) return; w = 1 + min(n, 400) / 80.0f; g_heat[j][i] += w; w = w / max(g_heat[j][i], 1); g_sx[j][i] += (x - g_sx[j][i]) * min(w, 1); g_sy[j][i] += (y - g_sy[j][i]) * min(w, 1);
}
int film_speed(void) { if (!film_on()) return 1; return M32(0x4585cc) < 40 ? 1 : now_ms() - g_fight < 4000 ? 2 : 10; }
int film_camera(int *px, int *py) {                   /* once per drawn frame; 1: here the view stands now */
    double t = now_ms(), dt = min(max(t - g_t, 0), 100), k; int i, j, bi = -1, bj = 0, w = (int)M32(0x45859c), h = (int)M32(0x4585a0); float best = 6, here; if (!film_on() || !large_on()) return 0;
    if (!g_have) { g_have = 1; g_x = *px; g_y = *py; g_tx = g_ty = -1; } g_t = t; k = pow(0.5, dt / 3000);
    for (j = 0; j < N; j++) for (i = 0; i < N; i++) if (g_heat[j][i] > 0) { g_heat[j][i] *= (float)k; if (g_heat[j][i] > best) { best = g_heat[j][i]; bi = i; bj = j; } }
    here = g_tx >= 0 ? g_heat[g_ty][g_tx] : 0; if (bi >= 0) g_fight = t;
    if (bi >= 0 && (bi != g_tx || bj != g_ty) && (g_tx < 0 || here < 4 || (t - g_cut > 7000 && best > 1.8f * here) || (abs(bi - g_tx) < 2 && abs(bj - g_ty) < 2 && best > 1.3f * here))) { g_tx = bi; g_ty = bj; g_cut = t; }
    if (g_tx >= 0) { double x = g_sx[g_ty][g_tx] - w / 2, y = g_sy[g_ty][g_tx] - h / 2, a = 1 - pow(0.5, dt / 350); if (fabs(x - g_x) > 1.6 * w || fabs(y - g_y) > 1.6 * h) a = 1; g_x += (x - g_x) * a; g_y += (y - g_y) * a; }
    *px = (int)g_x; *py = (int)g_y; return 1;
}
void film_frame(void) {                               /* who fights, and how it stands */
    int p, y = 6, n = 0, x = g_w - 440; char b[80]; if (!film_on() || replay_on() || !large_on() || M32(0x4587d4) || M32(0x458840)) return; for (p = 0; p < 4; p++) n += pact_size(p) > 0; ui_begin(x, y, 420, 30 + 18 * n);
    ui_text(x + 24, y + 10, 2, "Army"); ui_text(x + 230, y + 10, 2, "Units"); ui_text(x + 300, y + 10, 2, "LED"); y += 26;
    for (p = 0; p < 4; p++) if (pact_size(p) > 0) { ui_text(x + 24, y, 1, pact_name(p)); sprintf(b, "%d", pact_units(p)); ui_text(x + 230, y, 1, b); sprintf(b, "%d", pact_stock(p, 0)); ui_text(x + 300, y, 1, b); y += 18; } ui_end();
}
