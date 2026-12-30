/* The turning sign of the original, "Ledus", in War of Attrition: over the same foot turns the emblem of the army that owns it, with its name on the plate below. The emblems are our own,
   drawn by tools/emblems/make_emblems.py into emblems.h: ten sheets (country, company, band, zealots, the rebels who left each of them, state companies, and the guild) of ten colours, and a post. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "settings.h"
#include "tutorial.h"
#include "hdart.h"
#ifndef LEDWARS_NO_ATTRITION
#include "emblems.h"
enum { Z = 128, SHEETS = 10, COLOURS = 10, POST = SHEETS * COLOURS, WAVES = 12, OWNERS = 8, FLAGS = 5, CELLS = FLAGS + OWNERS * WAVES };     /* CELLS: on the graphics card, four armies, the post and the flags of the leaders */
int unpack_raw(const u8 *in, u32 nin, u8 *out, u32 nout); double smooth_now(void);
static u8 *g_all, *g_card; static int g_is[4] = {-1, -1, -1, -1}, g_bad; static u8 g_small[CELLS][32 * 32 * 4];
static void shrink(int to) {                          /* small, for the 8-bit picture */
    int x, y, k, i, j; for (y = 0; y < 32; y++) for (x = 0; x < 32; x++) { int s[4] = {0}; for (j = 0; j < 4; j++) for (i = 0; i < 4; i++) { const u8 *c = g_card + 4 * ((4 * y + j) * Z * CELLS + to * Z + 4 * x + i); for (k = 0; k < 4; k++) s[k] += c[k]; } for (k = 0; k < 3; k++) g_small[to][4 * (y * 32 + x) + k] = (u8)(s[3] ? min(s[k] * 255 / s[3], 255) : 0); g_small[to][4 * (y * 32 + x) + 3] = (u8)(s[3] / 16); }
}
/* The emblem with the seal of its form of rule or business, which the player can choose anew before every war: duty_badge */
static const u8 *look(int from, int seal) {
    static u8 b[Z * Z * 4]; const u8 *q = g_all + from * (Z * Z + 1024), *s = g_all + (POST + seal) * (Z * Z + 1024); int x, y, k, X = seal > 5 ? 86 : 12, Y = seal > 5 ? 3 : 14; for (x = 0; x < Z * Z; x++) memcpy(b + 4 * x, q + 4 * q[1024 + x], 4);
    if (seal) for (y = 0; y < 28; y++) for (x = 0; x < 28; x++) { const u8 *c = s + 4 * s[1024 + y * Z + x]; u8 *d = b + 4 * ((Y + y) * Z + X + x); for (k = 0; k < 4; k++) d[k] = (u8)(c[k] + d[k] * (255 - c[3]) / 255); } return b;
}
static void cell(int to, int from, int seal) {                  /* an emblem into its place for the graphics card */
    const u8 *q = look(from, seal); int y; for (y = 0; y < Z; y++) memcpy(g_card + 4 * (y * Z * CELLS + to * Z), q + 4 * y * Z, 4 * Z); shrink(to);
}
static int g_flies[OWNERS];                           /* the emblem on the flag of each leader */
static int emblem(int p, int kind) { int s = kind ? 0 : duty_sheet(p); return uniform_cloth(p) + COLOURS * kind + (s ? POST + 9 + (s - 1) * COLOURS : 0); }     /* countries have a flag for each form of rule */
static int ready(int p) {
    int want = emblem(p, army_kind(p)), seal = duty_badge(p), n = (POST + 9 + 4 * COLOURS) * (Z * Z + 1024); HdFilm *f = &hd_film[HD_SIGNS]; if (g_bad) return 0;
    if (!g_all) { g_all = malloc(n); g_card = calloc(Z * Z * CELLS, 4); if (!g_all || !g_card || !unpack_raw(g_emblems, sizeof g_emblems, g_all, n)) { LOG("sign: the emblems are not there"); g_bad = 1; return 0; } memset(g_flies, 0xff, sizeof g_flies); cell(4, POST, 0); f->rgba = g_card; f->fw = Z * CELLS; f->fh = Z; f->x = f->y = -9999; f->w = f->h = 0; f->direct = 2; f->fresh = 0; f->used = 1; }
    if (g_is[p] != want + 1000 * seal) { g_is[p] = want + 1000 * seal; cell(p, want, seal); f->upload = 1; LOG("sign: army %d shows emblem %d, %s", p, want, army_name(p)); } return 1;
}
static u8 nearest(int r, int g, int b) { static u8 memo[32768]; static u32 of; u32 h = g_pal[60] ^ g_pal[120] * 31 ^ g_pal[200] * 977 ^ g_pal[30]; int k = r >> 3 << 10 | g >> 3 << 5 | b >> 3, i, best = 1 << 30; if (of != h) { of = h; memset(memo, 0, sizeof memo); } if (memo[k]) return memo[k];
    for (i = 11; i < 246; i++) { u32 t = g_pal[i]; int R = (int)(t & 255) - r, G = (int)(t >> 8 & 255) - g, B = (int)(t >> 16 & 255) - b, d = R * R * 3 + G * G * 6 + B * B; if ((i >= 60 && i < 64) || (i >= 0xb6 && i <= 0xba)) continue; if (d < best) { best = d; memo[k] = (u8)i; } } return memo[k]; }
static void small(int to, int x, int y, int h, float turn) { static u8 o[32 * 32]; float C = max(fabsf(cosf(turn)), .06f), sh = .62f + .38f * C; int i, j; for (j = 0; j < 32; j++) for (i = 0; i < 32; i++) { int X = (int)floorf((i + .5f - 16) / C + 16); const u8 *c = &g_small[to][4 * (j * 32 + X)]; o[j * 32 + i] = X < 0 || X > 31 || c[3] < 110 ? 0 : nearest((int)(c[0] * sh), (int)(c[1] * sh), (int)(c[2] * sh)); } hd_dots(x, y, o, 32, h); }
void sign_draw(int p, int x, int y, int harmed) {     /* one full turn in 60 steps of the rules; a damaged one is stuck */
    float turn = harmed ? .7f : (float)fmod(smooth_now() / 60, 1) * 6.2831853f; if (!ready(p)) return;
    x -= 1; hd_sign(x, y, 32, 4, CELLS, 0); small(4, x, y, 32, 0); hd_sign(x, y + (harmed ? 3 : 0), 32, p, CELLS, turn); small(p, x, y + (harmed ? 3 : 0), 32, turn);
}
/* The flag on the back of a leader: a pole, and a cloth of the army's colour that waves, with the emblem of the army. 4 points of the drawing are one of the game's */
static void sew(int p, int kind, int cloth, int from, int seal) {
    static const u8 dye[COLOURS][3] = {{24, 170, 164}, {38, 92, 225}, {205, 34, 30}, {52, 152, 54}, {134, 140, 148}, {140, 52, 192}, {226, 172, 40}, {236, 112, 26}, {44, 44, 52}, {226, 230, 232}}; enum { FW_ = 90, FH_ = 60, FX = 12, FY = 10 };
    const u8 *q = look(from, seal); int full = kind == 0 || kind == 4, t, x, y, k;
    for (t = 0; t < WAVES; t++) { int to = FLAGS + p * WAVES + t; for (y = 0; y < Z; y++) for (x = 0; x < Z; x++) {
            float sum[4] = {0}; int n; for (n = 0; n < 4; n++) {     /* four samples for smooth edges; the colours are multiplied by their cover, as in the emblems */
                float X0 = x + .25f + .5f * (n & 1), Y0 = y + .25f + .5f * (n >> 1), u = X0 - FX, a = u / 56 - t / (float)WAVES, far_ = min(max(u / FW_, 0), 1), v = Y0 - FY - far_ * (5 * sinf(a * 6.2831853f) + 4 * far_), light = 1 + .34f * min(far_ * 3, 1) * cosf(a * 6.2831853f), c[3];
                if (X0 >= 6 && X0 < FX + 1 && Y0 >= 3 && Y0 < 120) { static const u8 rod[7] = {20, 120, 215, 235, 170, 100, 20}; int m = rod[(int)X0 - 6]; sum[0] += Y0 < 9 ? m : m * .9f; sum[1] += m * .8f; sum[2] += Y0 < 9 ? m * .25f : m * .6f; sum[3] += 255; continue; }     /* the pole, with a gilded tip */
                if (u < 0 || u >= FW_ || v < 0 || v >= FH_) { if (u >= 0 && u < FW_ + 2 && v >= -2.5f && v < FH_ + 2.5f) { for (k = 0; k < 3; k++) sum[k] += 10; sum[3] += 235; } continue; }     /* a dark rim, to be seen on any ground */
                { float X = (full ? 8 + u * 112 / FW_ : 64 + (u - FW_ / 2) * 1.62f) - .5f, Y = (full ? 11 + v * 75 / FH_ : 47 + (v - FH_ / 2) * 1.62f) - .5f, e[4] = {0}; int i, j, A = (int)floorf(X), B = (int)floorf(Y);
                    for (j = 0; j < 2; j++) for (i = 0; i < 2; i++) if (A + i >= 0 && A + i < Z && B + j >= 0 && B + j < 95) { const u8 *q4 = q + 4 * ((B + j) * Z + A + i); float w = (i ? X - A : 1 - X + A) * (j ? Y - B : 1 - Y + B); for (k = 0; k < 4; k++) e[k] += w * q4[k]; }
                    for (k = 0; k < 3; k++) c[k] = dye[cloth][k] * (1 - e[3] / 255) + e[k]; }
                if (u >= FW_ - 3 || v < 3 || v >= FH_ - 3) { c[0] = 232; c[1] = 186; c[2] = 78; }     /* a golden hem */
                for (k = 0; k < 3; k++) sum[k] += min(c[k] * light, 255); sum[3] += 255; }
            for (k = 0; k < 4; k++) g_card[4 * (y * Z * CELLS + to * Z + x) + k] = (u8)(sum[k] / 4); }
        shrink(to); }
}
void sign_flag(int p, int x, int y, int front) {      /* the foot of the pole stands at x, y, points of the picture; front: he looks at us, and his head hides the lower part */
    int h = front ? 22 : 32, q = p & 3, kind, want, at, seal; if (p < 0 || p >= OWNERS || !ready(q)) return; kind = army_kind(q); if (p > 3) kind = kind < 4 ? 4 + kind : kind == 8 ? 5 : kind == 9 ? 6 : kind;     /* rebels who fight beside the armies */
    want = emblem(q, kind); seal = p < 4 ? duty_badge(p) : 0; if (g_flies[p] != want + 1000 * seal) { g_flies[p] = want + 1000 * seal; sew(p, kind, uniform_cloth(q), want, seal); hd_film[HD_SIGNS].upload = 1; LOG("sign: the leader of army %d carries flag %d", p, want); }
    at = FLAGS + p * WAVES + (int)(smooth_now() / 1.6) % WAVES; x -= 2; y -= 30; hd_sign(x, y, h, at, CELLS, 0); small(at, x, y, h, 0);
}
int sign_tile(u32 t) { int i; for (i = 5755; i < 5763; i++) if (M32(0x480208 + 4 * i) == t) return 1; return M32(0x480208 + 4 * 5763) == t ? 2 : M32(0x480208 + 4 * 5765) == t ? 3 : 0; }     /* 1: the head, 2: damaged, 3: the foot with the pieces of it */
#else
void sign_flag(int p, int x, int y, int front) { (void)front; (void)p; (void)x; (void)y; }
void sign_draw(int p, int x, int y, int harmed) { (void)p; (void)x; (void)y; (void)harmed; }
int sign_tile(u32 t) { (void)t; return 0; }
#endif
