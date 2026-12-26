/* The banners of the four kinds of armies in War of Attrition, for the menu where the player chooses whom to lead. They are drawn here from simple shapes, once, in the size
   of the HD art; nothing of the original game is in them. Zealots: an empire worshipped like a god, a winged sword with crown and halo above a kneeling crowd. Mercenaries: a skull
   struck on a coin, crossed rifles, and a profit chart made of cartridges. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "banner.h"
#define S 4                                           /* pixels per unit; a banner has BANNER_W x BANNER_H units */
#define W (BANNER_W * S)
#define H (BANNER_H * S)
#define MOST 64
typedef struct { float x, y; } P;
static float (*g_px)[3]; static int g_clip;        /* 1: nothing below the hem */
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float hem(float x) { x = fabsf(x - 75); return x < 31 ? 209 - x * .413f : 196.2f + (x - 31) * .378f; }
static void mix(int x, int y, unsigned c, float a, float light) { float *d = g_px[y * W + x]; int k; if (g_clip && ((float)y / S > hem((float)x / S) || x < 62 || x > 537)) return; for (k = 0; k < 3; k++) { float v = clampf((float)(c >> (16 - 8 * k) & 255) * light, 0, 255); d[k] += (v - d[k]) * a; } }
static unsigned between(unsigned a, unsigned b, float t) { unsigned r = 0; int k; for (k = 0; k < 24; k += 8) r |= (unsigned)((a >> k & 255) + ((float)(b >> k & 255) - (float)(a >> k & 255)) * t) << k; return r; }
/* A shape with a rim that catches the light from the upper left. bevel: width of the rim, 0 for flat; alpha below 1 lets the cloth shine through */
static void poly(const P *p, int n, unsigned top, unsigned low, float bevel, float alpha) {
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; int i, j, x, y; for (i = 0; i < n; i++) { x0 = min(x0, p[i].x); x1 = max(x1, p[i].x); y0 = min(y0, p[i].y); y1 = max(y1, p[i].y); }
    for (y = max((int)(y0 * S) - 2, 0); y <= min((int)(y1 * S) + 2, H - 1); y++) for (x = max((int)(x0 * S) - 2, 0); x <= min((int)(x1 * S) + 2, W - 1); x++) {
        float X = (x + .5f) / S, Y = (y + .5f) / S, best = 1e9f, nx = 0, ny = 0, light = 1; int in = 0;
        for (i = 0, j = n - 1; i < n; j = i++) { float ex = p[j].x - p[i].x, ey = p[j].y - p[i].y, wx = X - p[i].x, wy = Y - p[i].y, l = ex * ex + ey * ey, t = l > 0 ? clampf((wx * ex + wy * ey) / l, 0, 1) : 0, dx = wx - ex * t, dy = wy - ey * t, d = dx * dx + dy * dy;
            if (d < best) { best = d; nx = dx; ny = dy; } if ((p[i].y > Y) != (p[j].y > Y) && X < ex * wy / ey + p[i].x) in = !in; }
        best = sqrtf(best); { float a = clampf((in ? best : -best) * S + .5f, 0, 1) * alpha; if (a <= 0) continue;
            if (bevel > 0 && in && best < bevel && best > 0) light = 1 + .55f * (1 - best / bevel) * (nx + ny) / best * .7071f; mix(x, y, between(top, low, clampf((Y - y0) / max(y1 - y0, .1f), 0, 1)), a, light); } }
}
static void mirror(const P *p, int n, unsigned top, unsigned low, float bevel, float alpha) { P q[MOST]; int i; poly(p, n, top, low, bevel, alpha); for (i = 0; i < n; i++) { q[i].x = BANNER_W - p[i].x; q[i].y = p[i].y; } poly(q, n, top, low, bevel, alpha); }
static void disc(float x, float y, float rx, float ry, unsigned top, unsigned low, float bevel, float alpha) { P p[40]; int i; for (i = 0; i < 40; i++) { p[i].x = x + rx * cosf(i * .15708f); p[i].y = y + ry * sinf(i * .15708f); } poly(p, 40, top, low, bevel, alpha); }
static void box(float x, float y, float w, float h, unsigned top, unsigned low, float bevel) { P p[4]; p[0].x = p[3].x = x; p[1].x = p[2].x = x + w; p[0].y = p[1].y = y; p[2].y = p[3].y = y + h; poly(p, 4, top, low, bevel, 1); }
static void bar(float x0, float y0, float x1, float y1, float r, unsigned c, float bevel) { float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy), nx = -dy / l * r, ny = dx / l * r; P p[4]; p[0].x = x0 + nx; p[0].y = y0 + ny; p[1].x = x1 + nx; p[1].y = y1 + ny; p[2].x = x1 - nx; p[2].y = y1 - ny; p[3].x = x0 - nx; p[3].y = y0 - ny; poly(p, 4, c, c, bevel, 1); disc(x0, y0, r, r, c, c, 0, 1); disc(x1, y1, r, r, c, c, 0, 1); }
static void ring(float x, float y, float r, float w, unsigned c, float bevel) { int i; for (i = 0; i < 72; i++) { float a = i * .0872665f, b = a + .095f; P p[4]; p[0].x = x + r * cosf(a); p[0].y = y + r * sinf(a); p[1].x = x + r * cosf(b); p[1].y = y + r * sinf(b); p[2].x = x + (r - w) * cosf(b); p[2].y = y + (r - w) * sinf(b); p[3].x = x + (r - w) * cosf(a); p[3].y = y + (r - w) * sinf(a); { unsigned k = between(0, c, clampf(.78f - bevel * .3f * (cosf(a) + sinf(a)), 0, 1)); poly(p, 4, k, k, 0, 1); } } }
static void star(float x, float y, float r, float q, int n, unsigned c, float bevel) { P p[MOST]; int i; for (i = 0; i < 2 * n; i++) { float a = i * 3.14159f / n - 1.5708f, l = i & 1 ? q : r; p[i].x = x + l * cosf(a); p[i].y = y + l * sinf(a); } poly(p, 2 * n, c, c, bevel, 1); }
#define SHAPE(name, ...) static const P name[] = {__VA_ARGS__}
#define N(a) (int)(sizeof(a) / sizeof(*a))

static void cloth(unsigned top, unsigned low, unsigned trim) {     /* a hanging banner with two tails, folds and a hem */
    SHAPE(out, {12, 16}, {138, 16}, {138, 212}, {106, 200}, {75, 213}, {44, 200}, {12, 212}); SHAPE(in, {15.5f, 19.5f}, {134.5f, 19.5f}, {134.5f, 207}, {106, 196.2f}, {75, 209}, {44, 196.2f}, {15.5f, 207}); int x, y;
    { SHAPE(sh, {15, 20}, {142, 20}, {142, 216}, {109, 204}, {78, 217}, {47, 204}, {15, 216}); poly(sh, N(sh), 0, 0, 0, .55f); }
    poly(out, N(out), trim, between(trim, 0, .35f), 1.4f, 1); poly(in, N(in), top, low, 0, 1);
    for (y = 16 * S; y < 214 * S; y++) for (x = 12 * S; x < 138 * S; x++) { float *d = g_px[y * W + x], f = 1 + .11f * sinf(x * .062f + sinf(y * .006f) * .8f) + .05f * sinf(x * .155f + 1) + .025f * ((x ^ y) & 2 ? 1 : -1); int k; if (d[0] + d[1] + d[2] > 36) for (k = 0; k < 3; k++) d[k] = clampf(d[k] * f, 0, 255); }
}
static void pole(unsigned c) { box(7, 10, 136, 6, c, between(c, 0, .5f), 2); disc(7, 13, 5.5f, 5.5f, c, between(c, 0, .5f), 2.5f, 1); disc(143, 13, 5.5f, 5.5f, c, between(c, 0, .5f), 2.5f, 1); }
static void flame(float x, float y, float s) { P a[7] = {{0, -9}, {3, -4}, {3.6f, 0}, {2, 3}, {-2, 3}, {-3.6f, 0}, {-1.5f, -3.5f}}; int i; for (i = 0; i < 7; i++) { a[i].x = x + a[i].x * s; a[i].y = y + a[i].y * s; } disc(x, y - 2 * s, 9 * s, 10 * s, 0xffa020, 0xffa020, 0, .16f); poly(a, 7, 0xffe060, 0xff6a10, 0, 1); disc(x, y + .5f * s, 1.5f * s, 2 * s, 0xfff6c8, 0xfff6c8, 0, 1); }

static void zealots(void) {
    int i, k; cloth(0x5a1c78, 0x260a38, 0xd8a83a);
    for (i = 0; i < 32; i++) { float a = i * .19635f, r = i & 1 ? 45.f : 56.f, w = .06f; P p[3]; p[0].x = 75 + 20 * cosf(a - w * 1.6f); p[0].y = 92 + 20 * sinf(a - w * 1.6f); p[1].x = 75 + r * cosf(a); p[1].y = 92 + r * sinf(a); p[2].x = 75 + 20 * cosf(a + w * 1.6f); p[2].y = 92 + 20 * sinf(a + w * 1.6f); poly(p, 3, 0xffd75a, 0xe09a28, .8f, .92f); }
    disc(75, 92, 29, 29, 0x7a2a96, 0x3a1050, 0, 1); ring(75, 92, 31, 4, 0xffd866, 1);
    for (i = 6; i >= 0; i--) { static const float len[7] = {56, 55, 52, 47, 41, 34, 26}; float l = len[i], a = -.12f - i * .2f, c = cosf(a), s = sinf(a); P p[8] = {{0, -3}, {l * .5f, -4.6f}, {l * .85f, -4.4f}, {l * .97f, -2.6f}, {l, .4f}, {l * .9f, 2.4f}, {l * .5f, 3.2f}, {0, 3}}; for (k = 0; k < 8; k++) { float X = p[k].x, Y = p[k].y - X * X * .0022f; p[k].x = 78 + X * c - Y * s; p[k].y = 119 - i * 1.4f + X * s + Y * c; } mirror(p, 8, i & 1 ? 0xf2e6cc : 0xfffaf0, i & 1 ? 0xc09a50 : 0xd8c498, 1.5f, 1); }     /* wings, white and gold */
    { SHAPE(blade, {70.6f, 118}, {71.4f, 56}, {75, 47}, {78.6f, 56}, {79.4f, 118}); SHAPE(half, {75, 47}, {78.6f, 56}, {79.4f, 118}, {75, 118}); poly(blade, 5, 0xffffff, 0xb8c0cc, .7f, 1); poly(half, 4, 0xc4ccd8, 0x7c8694, 0, 1); }
    { SHAPE(guard, {62, 117}, {75, 114.5f}, {88, 117}, {91, 121}, {87, 122.5f}, {75, 121}, {63, 122.5f}, {59, 121}); poly(guard, N(guard), 0xffe27a, 0xb87a1c, 1.4f, 1); } box(72.6f, 121, 4.8f, 17, 0x7a1430, 0x46081a, 1); for (i = 0; i < 4; i++) box(72.2f, 123.5f + i * 4, 5.6f, 1.1f, 0xffd866, 0xc08a28, 0); disc(75, 141, 4.6f, 4.6f, 0xffe27a, 0xb87a1c, 1.6f, 1); disc(75, 141, 2, 2, 0xe02040, 0x900820, 0, 1);
    { SHAPE(crown, {58, 41}, {55, 27}, {63.5f, 33}, {67, 23.5f}, {72, 32}, {75, 21.5f}, {78, 32}, {83, 23.5f}, {86.5f, 33}, {95, 27}, {92, 41}); poly(crown, N(crown), 0xffe88a, 0xc88a24, 1.3f, 1); box(57, 40, 36, 5, 0xffdc6a, 0xa86c18, 1.2f); disc(55, 26, 2, 2, 0xffffff, 0xd0c0a0, .8f, 1); disc(67, 22.7f, 2, 2, 0xffffff, 0xd0c0a0, .8f, 1); disc(83, 22.7f, 2, 2, 0xffffff, 0xd0c0a0, .8f, 1); disc(95, 26, 2, 2, 0xffffff, 0xd0c0a0, .8f, 1); disc(75, 42.5f, 2, 2, 0xff3050, 0x900820, 0, 1); disc(65, 42.5f, 1.4f, 1.4f, 0x60c0ff, 0x2060a0, 0, 1); disc(85, 42.5f, 1.4f, 1.4f, 0x60c0ff, 0x2060a0, 0, 1); }
    g_clip = 1; disc(75, 192, 58, 34, 0xffb040, 0xffb040, 0, .16f); disc(75, 192, 40, 26, 0xffc860, 0xffc860, 0, .16f);     /* the crowd kneels before the light */
    for (i = 0; i < 9; i++) { float x = 23 + i * 13.f, y = 180 + (i & 1) * 4.f, l = x < 75 ? 1.f : -1.f; unsigned c = i & 1 ? 0x14041c : 0x1e082a; P b[6] = {{-5, 24}, {-4.6f, 6}, {-2, 1}, {2.4f, 1}, {4.8f, 7}, {6, 24}}; int j; if (i == 4) continue; for (j = 0; j < 6; j++) { b[j].x = x + b[j].x * l; b[j].y += y; } poly(b, 6, c, c, 0, 1); disc(x + 1.5f * l, y - 2, 3.2f, 3.6f, c, c, 0, 1); bar(x + 2 * l, y + 6, x + 6 * l, y - 6, 1.2f, c, 0); if (i % 3 == 1) flame(x + 6.4f * l, y - 10, .75f); else bar(x + 6 * l, y - 6, x + 7 * l, y - 9, .9f, c, 0); }
    flame(75, 176, 1.5f); box(72, 181, 6, 3, 0xffe27a, 0xb87a1c, 1); { SHAPE(altar, {68, 184}, {82, 184}, {85, 206}, {75, 209}, {65, 206}); poly(altar, 5, 0xe8d8b0, 0x806840, 1.2f, 1); } g_clip = 0;
    pole(0xf0c050);
}
static void rifle(float a) {                          /* turned around the middle of the coin */
    static const P stock[] = {{-52, -3}, {-34, -4.5f}, {-30, -4}, {-30, 3}, {-36, 4}, {-50, 9}, {-53, 8}}, body[] = {{-31, -5}, {6, -5}, {8, -3.5f}, {28, -3.5f}, {28, 2}, {6, 2.5f}, {-31, 3.5f}}, mag[] = {{-10, 2}, {-2, 2}, {2, 15}, {-5, 17}}, grip[] = {{-26, 3}, {-20, 3}, {-23, 13}, {-29, 12}}, tube[] = {{28, -2.4f}, {56, -2.4f}, {56, .4f}, {28, .4f}}, tip[] = {{55, -3.6f}, {62, -3.6f}, {62, 1.6f}, {55, 1.6f}}, sight[] = {{-22, -9}, {-2, -9}, {-2, -5.5f}, {-22, -5.5f}};
    static const struct { const P *p; int n; unsigned a, b; } part[] = {{stock, N(stock), 0x4c545c, 0x20262c}, {mag, N(mag), 0x59626c, 0x23292f}, {grip, N(grip), 0x3c444c, 0x1c2126}, {tube, N(tube), 0xa0aab4, 0x5c666f}, {tip, N(tip), 0x808a94, 0x3c444c}, {body, N(body), 0x78838e, 0x333b44}, {sight, N(sight), 0x909ba6, 0x3c444c}};
    int i, k; float c = cosf(a), s = sinf(a), l = c < 0 ? -1.f : 1.f; for (i = 0; i < N(part); i++) { P q[16]; for (k = 0; k < part[i].n; k++) { float X = part[i].p[k].x, Y = part[i].p[k].y * l; X *= 1.24f; Y *= 1.24f; q[k].x = 75 + X * c - Y * s; q[k].y = 80 + X * s + Y * c; } poly(q, part[i].n, part[i].a, part[i].b, 1.1f, 1); }
}
static void hazard(float y, float h) { int i; for (i = -1; i < 11; i++) { float x = 15.5f + i * 12.f, a = max(x, 15.5f), b = min(x + 6, 134.5f), c = max(x - h, 15.5f), d = min(x + 6 - h, 134.5f); P p[4]; if (b <= a && d <= c) continue; p[0].x = a; p[1].x = max(b, a); p[2].x = max(d, c); p[3].x = c; p[0].y = p[1].y = y; p[2].y = p[3].y = y + h; poly(p, 4, 0xf0b418, 0xc08a10, 0, .95f); } }
static void mercenaries(void) {
    static const float tall[5] = {15, 22, 30, 39, 50}; int i; cloth(0x2c3036, 0x0e1013, 0x8a939c); box(15.5f, 19.5f, 119, 8, 0x14161a, 0x0c0e10, 0); hazard(19.5f, 8);
    rifle(-.72f); rifle(3.14159f + .72f);
    for (i = 0; i < 48; i++) { float a = i * .1309f; bar(75 + 33 * cosf(a), 78 + 33 * sinf(a), 75 + 35 * cosf(a), 78 + 35 * sinf(a), .9f, 0xc48a1e, 0); }     /* the milled edge */
    disc(75, 78, 34.5f, 34.5f, 0xffe080, 0xb07414, 2.6f, 1); ring(75, 78, 30, 1.6f, 0xffe48c, 1); disc(75, 78, 28.4f, 28.4f, 0xd89c2c, 0xf0bc48, 0, 1);
    for (i = 0; i < 20; i++) { float a = i * .31416f; disc(75 + 25.8f * cosf(a), 78 + 25.8f * sinf(a), .9f, .9f, 0xffeeb0, 0xffd870, 0, 1); }
    { SHAPE(skull, {58, 73}, {59, 64}, {65, 57.5f}, {75, 55.5f}, {85, 57.5f}, {91, 64}, {92, 73}, {90, 81}, {84.5f, 85}, {84, 95}, {80, 98}, {70, 98}, {66, 95}, {65.5f, 85}, {60, 81}); SHAPE(eye, {61.5f, 72}, {72.5f, 75.5f}, {71.5f, 80.5f}, {65.5f, 81.5f}, {62, 78}); SHAPE(nose, {75, 80}, {77.6f, 86.5f}, {75, 85.4f}, {72.4f, 86.5f}); SHAPE(helm, {56.5f, 70}, {58, 60}, {65, 53}, {75, 51}, {85, 53}, {92, 60}, {93.5f, 70}, {75, 66.5f});
      { P z[15]; for (i = 0; i < 15; i++) { z[i].x = skull[i].x + 1.6f; z[i].y = skull[i].y + 1.8f; } poly(z, 15, 0x6a4208, 0x6a4208, 0, .7f); } poly(skull, 15, 0xfff4d0, 0xd0a860, 2.2f, 1); mirror(eye, 5, 0x1c1004, 0x3a2006, 0, 1); poly(nose, 4, 0x2a1804, 0x2a1804, 0, 1); for (i = 0; i < 5; i++) box(69 + i * 2.75f, 90, .8f, 7, 0x3a2206, 0x3a2206, 0); poly(helm, 8, 0x5c6852, 0x343c2e, 1.8f, 1); disc(67.3f, 78, 1.2f, 1.2f, 0xff4020, 0xff4020, 0, 1); disc(82.7f, 78, 1.2f, 1.2f, 0xff4020, 0xff4020, 0, 1); star(75, 60, 4.4f, 1.8f, 5, 0xffd860, .6f); }
    box(26, 194, 98, 2.4f, 0xb0bac4, 0x606a74, .8f);
    for (i = 0; i < 5; i++) { float x = 30 + i * 18.5f, t = tall[i], y = 194 - t; P tip[7]; tip[0].x = x + 1; tip[0].y = y + 8; tip[1].x = x + 2; tip[1].y = y + 3.5f; tip[2].x = x + 4.4f; tip[2].y = y - 1; tip[3].x = x + 6; tip[3].y = y - 2.4f; tip[4].x = x + 7.6f; tip[4].y = y - 1; tip[5].x = x + 10; tip[5].y = y + 3.5f; tip[6].x = x + 11; tip[6].y = y + 8; poly(tip, 7, 0xe89058, 0xa4501c, 1.8f, 1); box(x, y + 8, 12, t - 11, 0xf0c450, 0x9a6a14, 2.4f); box(x + 1, 190.4f, 10, 1.4f, 0x5a3c08, 0x5a3c08, 0); box(x - .6f, 191.6f, 13.2f, 2.6f, 0xf0c450, 0x8a5c10, .8f); }     /* profit, in cartridges */
    { static const P l[4] = {{24, 170}, {56, 151}, {76, 157}, {112, 128}}; SHAPE(head, {119.5f, 121.5f}, {116.5f, 134}, {106.5f, 123}); for (i = 0; i < 3; i++) bar(l[i].x + 1, l[i].y + 1.4f, l[i + 1].x + 1, l[i + 1].y + 1.4f, 2, 0x081008, 0); for (i = 0; i < 3; i++) bar(l[i].x, l[i].y, l[i + 1].x, l[i + 1].y, 1.7f, 0x58e060, .6f); poly(head, 3, 0x90ff90, 0x38b040, 1, 1); }
    pole(0x98a2ac);
}
static void country(void) {
    int i; cloth(0x14786e, 0x083a40, 0xe0e4e0); for (i = 0; i < 22; i++) { float a = .25f + (i / 2) * .2f, R = i & 1 ? 46.f : 52.f, x = 75 - R * sinf(a), y = 98 + R * cosf(a), d = a + (i & 1 ? .95f : .25f); P p[6] = {{0, -8}, {2.6f, -3}, {2.4f, 2}, {0, 5}, {-2.4f, 2}, {-2.6f, -3}}; int k; for (k = 0; k < 6; k++) { float X = p[k].x, Y = p[k].y, c = cosf(d), t = sinf(d); p[k].x = x + X * c - Y * t; p[k].y = y + X * t + Y * c; } mirror(p, 6, 0xffe894, 0xc08a28, 1.1f, 1); }     /* a wreath of grain */
    { SHAPE(tower, {55, 128}, {58, 90}, {53, 86}, {53, 72}, {61, 72}, {61, 78}, {67, 78}, {67, 72}, {83, 72}, {83, 78}, {89, 78}, {89, 72}, {97, 72}, {97, 86}, {92, 90}, {95, 128}); SHAPE(gate, {68, 128}, {68, 112}, {71, 106}, {75, 104}, {79, 106}, {82, 112}, {82, 128}); poly(tower, N(tower), 0xf4f6f2, 0x9aa8a6, 1.8f, 1); for (i = 0; i < 4; i++) box(60 + (i & 1) * 3.f, 94 + i * 5.f, 26, .8f, 0x8c9a98, 0x8c9a98, 0); poly(gate, 7, 0x0a3034, 0x061c20, 0, 1); }
    star(75, 50, 16, 6.6f, 5, 0xffe27a, 1.6f); for (i = 0; i < 3; i++) box(34, 160 + i * 9.f, 82, 4, i == 1 ? 0xffe27a : 0xf0f4f0, i == 1 ? 0xc08a28 : 0xa8b4b2, .8f); pole(0xd8dcd8);
}
static void company(void) {
    int i; cloth(0xe4e8ec, 0x98a4b0, 0x2458a0); for (i = 0; i < 12; i++) { float a = i * .5236f, c = cosf(a), s = sinf(a); P p[4] = {{30, -5.5f}, {42, -4}, {42, 4}, {30, 5.5f}}; int k; for (k = 0; k < 4; k++) { float X = p[k].x, Y = p[k].y; p[k].x = 75 + X * c - Y * s; p[k].y = 80 + X * s + Y * c; } poly(p, 4, 0x2f66b4, 0x17386c, 1.4f, 1); }
    disc(75, 80, 34, 34, 0x3a74c4, 0x163668, 2, 1); disc(75, 80, 25, 25, 0x081830, 0x102c58, 0, 1);
    { SHAPE(drop, {75, 57}, {80, 68}, {86.5f, 78}, {88, 86}, {85, 94}, {79, 98.5f}, {71, 98.5f}, {65, 94}, {62, 86}, {63.5f, 78}, {70, 68}); poly(drop, N(drop), 0x9cf4ff, 0x1c9cd0, 2.6f, 1); disc(69.5f, 87, 2.6f, 5, 0xffffff, 0xd8ffff, 0, .75f); }     /* LED, by the drop */
    { static const float t[8] = {14, 24, 19, 36, 45, 28, 34, 17}; for (i = 0; i < 8; i++) { int j; box(27 + i * 12.2f, 190 - t[i], 10.6f, t[i], 0x2f5890, 0x142c50, .9f); for (j = 0; j < (int)(t[i] / 6); j++) { box(29.4f + i * 12.2f, 192.5f - t[i] + j * 6, 2, 2.4f, 0xffe48c, 0xffe48c, 0); box(33.4f + i * 12.2f, 192.5f - t[i] + j * 6, 2, 2.4f, (i + j) % 3 ? 0xffe48c : 0x20406c, 0xffe48c, 0); } } } box(24, 190, 102, 2.4f, 0x2458a0, 0x143460, .8f); pole(0x4878b8);
}
static void rebels(void) {                            /* the flag they left, burnt at the edge, and their own sign painted over it */
    int i, x, y; country(); for (y = 0; y < H; y++) for (x = 0; x < W; x++) { float *d = g_px[y * W + x], X = x / (float)S, Y = y / (float)S, e = 188 + 7 * sinf(X * .19f) + 5 * sinf(X * .53f + 1) + 3 * sinf(X * 1.3f), g = d[0] * .3f + d[1] * .59f + d[2] * .11f; if (Y < 17 || X < 12 || X > 138) continue; if (Y > e) { d[0] = 14; d[1] = 9; d[2] = 7; } else { float b = clampf((Y - e + 9) / 9, 0, 1); d[0] = (d[0] * .45f + g * .2f + 26) * (1 - b) + 255 * b * (1 - b) + 20 * b; d[1] = (d[1] * .4f + g * .2f + 12) * (1 - b) + 110 * b * (1 - b) + 10 * b; d[2] = (d[2] * .36f + g * .2f + 6) * (1 - b) + 8 * b; } }
    ring(75, 98, 43, 5, 0xf2ede0, 0); { unsigned c = 0xf4efe2, k = 0xd8cfba; SHAPE(wrist, {63, 112}, {88, 112}, {91, 141}, {61, 141}); poly(wrist, 4, c, k, 0, 1); box(56, 84, 37, 30, c, k, 0); for (i = 0; i < 4; i++) { disc(60.5f + i * 9.3f, 84, 4.6f, 7, c, c, 0, 1); if (i) box(55.4f + i * 9.3f, 78, 1.1f, 20, 0x4a2214, 0x4a2214, 0); } bar(54, 104, 80, 103, 5, c, 0); bar(55, 98.4f, 81, 97.4f, .7f, 0x4a2214, 0); disc(81, 103, 5, 5.4f, c, c, 0, 1); }
    for (i = 0; i < 4; i++) { static const float l[4] = {24, 38, 16, 30}; box(44 + i * 20.f, 136 + (i & 1) * 5, 2.2f, l[i], 0xf4efe2, 0xc8bfa8, 0); }     /* the paint runs */
}
static void mixed(void) {                             /* half a flag, half a company, sewn together with gold */
    float (*a)[3] = malloc(W * H * sizeof *g_px), (*wall)[3] = malloc(W * H * sizeof *g_px); int x, y, i; if (!a || !wall) { free(a); free(wall); country(); return; } memcpy(wall, g_px, W * H * sizeof *g_px); company(); memcpy(a, g_px, W * H * sizeof *g_px); memcpy(g_px, wall, W * H * sizeof *g_px); country();
    for (y = 0; y < H; y++) for (x = 0; x < W; x++) if (x / (float)S > 92 - y / (float)S * .16f) memcpy(g_px[y * W + x], a[y * W + x], sizeof *g_px); free(a); free(wall); bar(88.8f, 20, 59.4f, 203, 1.6f, 0xffd45a, .8f); for (i = 0; i < 9; i++) { float t = i * 21.f + 28; disc(92 - t * .16f, t, 2.6f, 2.6f, 0x4a3410, 0x201404, .5f, 1); }
}
void banner_draw(int kind, unsigned char *rgba) {     /* BANNER_W * 4 by BANNER_H * 4 pixels */
    static void (*const draw[6])(void) = {country, company, mercenaries, zealots, mixed, rebels}; int i, k, x, y; g_px = calloc(W * H, sizeof *g_px); if (!g_px) { memset(rgba, 0, W * H * 4); return; }
    for (y = 0; y < H; y++) for (x = 0; x < W; x++) { float *d = g_px[y * W + x], r = hypotf(x / (float)W - .5f, y / (float)H - .45f), b = 26 * max(1 - 1.25f * r, 0) + 5; d[0] = b * 1.15f; d[1] = b * .75f; d[2] = b * .6f; }     /* a dark wall */
    draw[kind % 6](); for (i = 0; i < W * H; i++) { for (k = 0; k < 3; k++) rgba[4 * i + k] = (unsigned char)clampf(g_px[i][k] + .5f, 0, 255); rgba[4 * i + 3] = 255; } free(g_px); g_px = NULL;
}
