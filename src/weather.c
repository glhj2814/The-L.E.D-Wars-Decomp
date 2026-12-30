/* What a dust storm looks like: sand that the wind drives over the land in banks, veils and streaks, faster near the ground, always from the same side, and it stays with the land when the view moves. With the HD art
   the graphics card draws it (kind 5 of MODERN_FX in modern.h); the original pictures get it in the 256 colours of the game. Pictures only: the rules are in field.c */
#include "settings.h"
#include "tutorial.h"
#include "hdart.h"
#include <math.h>
enum { SAND = 5 };
static float g_storm; static float g_since;
static void fade(float *d, float want, float k) { *d += min(max(want - *d, -k), k); }
/* ---- the original pictures: tables that lead from a colour to the same one in the dust ---- */
#define TILE 256
static u8 g_dust[4][256], g_noise[TILE][TILE], g_grain; static u32 g_sum;
static float wave(int x, int y, int nx, int ny) {     /* soft noise that repeats after a tile: nx by ny fields */
    float a = (float)x * nx / TILE, b = (float)y * ny / TILE, u = a - floorf(a), v = b - floorf(b), z[4]; int i; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v); for (i = 0; i < 4; i++) { u32 h = (u32)(((int)a + (i & 1)) % nx * 374761393 + ((int)b + (i >> 1)) % ny * 668265263 + nx * 97); h = (h ^ h >> 13) * 1274126177; z[i] = ((h ^ h >> 16) & 255) / 255.f; }
    return (z[0] * (1 - u) + z[1] * u) * (1 - v) + (z[2] * (1 - u) + z[3] * u) * v;
}
static void tables(void) {
    u32 p = M32(0x488254), sum = 1; int i, k, x, y; if (!p) return; for (i = 3; i < 768; i++) if (i < 0xb6 * 3 || i >= 0xbb * 3) sum = sum * 31 + M8(p + i); if (sum == g_sum) return; if (!g_sum) for (y = 0; y < TILE; y++) for (x = 0; x < TILE; x++) g_noise[y][x] = (u8)(255 * (.45f * wave(x, y, 3, 6) + .30f * wave(x, y, 8, 32) + .25f * wave(x, y, 16, 128))); g_sum = sum; g_grain = (u8)ui_nearest(236, 200, 142);
    for (i = 0; i < 256; i++) for (k = 0; k < 4; k++) { int r = M8(p + 3 * i) * 4, g = M8(p + 3 * i + 1) * 4, b = M8(p + 3 * i + 2) * 4; float m = .22f + .16f * k; g_dust[k][i] = (u8)ui_nearest((int)(r * (1 - m) + 206 * m), (int)(g * (1 - m) + 162 * m), (int)(b * (1 - m) + 104 * m)); }
}
static void old_sand(u8 *f, int w, int h, int cx, int cy, float t) {
    int x, y, a = (int)(t * 210), b = (int)(t * 460), c = (int)(t * 60), cut = 255 - (int)(g_storm * 175); for (y = 0; y < h; y++) { int Y = y + cy; const u8 *p = g_noise[(Y - c) & 255], *q = g_noise[(Y * 2 - c * 3 + 91) & 255]; u8 *o = f + y * g_w; for (x = 0; x < w; x++) { int X = x + cx, v = (p[(X - a - Y / 3) & 255] * 5 + q[(X - b - Y / 2) & 255] * 3) / 8 + ((x ^ y) & 1) * 10 - cut; if (v > 0) { if (q[(X - b - Y / 2) & 255] > 190 && v > 24) o[x] = g_grain; else o[x] = g_dust[min(v / 24, 3)][o[x]]; } } }
}
void weather_draw(int cx, int cy) {                   /* over the land and the units, below the panels. The view */
    static double at; double t = now_ms(); float k = (float)(min(max(t - at, 0), 100) / 5000); int w = (int)M32(0x45859c), h = (int)M32(0x4585a0), sky = playing() && large_on() && !replay_on() ? field_sky() : 0; u32 fb = M32(0x4585a4); at = t; if (!M32(0x458840)) g_since += (float)(k * 5); if (g_since > 3000) g_since = 0; fade(&g_storm, sky == 2, k); if (g_storm <= .01f) { g_since = 0; return; }
    if (g_set[S_FILTER] == 4) {
        float q[3] = {g_since, 0, 0}, v[3] = {(float)cx, (float)cy, 0}; if (g_storm > .01f) { q[0] = g_since; q[1] = (float)(int)(g_storm * 100); q[2] = 0; hd_fx(0, 0, g_w, GH, 0, SAND, 0, v, q); } return;
    }
    if (!fb) return; tables(); if (!g_sum) return; w = min(w, g_w); h = min(h, GH); if (g_storm > .01f) old_sand(MEM(fb), w, h, cx, cy, g_since);
}
