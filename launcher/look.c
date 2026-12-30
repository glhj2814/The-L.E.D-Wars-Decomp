/* The game's own look, read from the player's copy when the launcher starts: the big font, the title logo, the metal buttons, the
   screen frame, the gauges with their blue lights, the - and + plates, the pointer and an icon.
   Nothing of it is in this program. The icon is also kept as userdata\look\ledwars.ico, for shortcuts. Without the game, or if a picture is
   not what is expected (a mod), every function says no and the launcher draws its plain look. */
#include "launcher.h"
#include <math.h>
typedef struct { int w, h; unsigned char *p; } Pic;                 /* blue, green, red, alpha */
static Pic g_tpic, g_opts, g_font, g_small3; static HCURSOR g_cursor; static HICON g_big, g_small;

static Pic pcx(const wchar_t *path, int key) {                      /* key: where a pixel of the background colour is, y * 640 + x, or -1 */
    Pic o = {0}; FILE *f = _wfopen(path, L"rb"); long n; unsigned char *d, *line; int w, h, bpl, x, y, pos = 128, k0 = -1, at;
    if (!f) return o; fseek(f, 0, SEEK_END); n = ftell(f); rewind(f); if (n < 128 + 769 || n > 1 << 22) { fclose(f); return o; }
    d = malloc(n); if (!d || fread(d, 1, n, f) != (size_t)n) n = 0; fclose(f);
    if (n && d[0] == 10 && d[3] == 8 && d[65] == 1 && d[n - 769] == 12) {
        w = (d[8] | d[9] << 8) - (d[4] | d[5] << 8) + 1; h = (d[10] | d[11] << 8) - (d[6] | d[7] << 8) + 1; bpl = d[66] | d[67] << 8;
        if (w > 0 && h > 0 && w <= 2048 && h <= 2048 && bpl >= w) {
            unsigned char *pal = d + n - 768; o.p = calloc((size_t)w * h, 4); line = calloc(1, bpl);
            if (o.p && line) {
                o.w = w; o.h = h;
                for (y = 0; y < h; y++) {
                    for (x = 0; x < bpl && pos < n - 769;) { int c = d[pos++], k = 1; if (c >= 0xc0) { k = c & 63; c = d[pos++]; } while (k-- && x < bpl) line[x++] = (unsigned char)c; }
                    for (x = 0; x < w; x++) { unsigned char *q = o.p + 4 * ((size_t)y * w + x), *c = pal + 3 * line[x]; q[0] = c[2]; q[1] = c[1]; q[2] = c[0]; q[3] = line[x]; }
                }
                if (key >= 0 && key < w * h) k0 = o.p[4 * key + 3]; for (at = 0; at < w * h; at++) o.p[4 * at + 3] = o.p[4 * at + 3] == k0 ? 0 : 255;
            }
            free(line);
        }
    }
    free(d); return o;
}
static void drop(Pic *p) { free(p->p); p->p = NULL; p->w = p->h = 0; }

/* A part of a picture in another size, colours already multiplied by the alpha. Smooth both ways: averaged when smaller, blended when larger. */
static void resize(const Pic *s, double sx, double sy, double sw, double sh, unsigned char *out, int stride, int w, int h) {
    int x, y, i, j, c, kx = (int)ceil(sw / w), ky = (int)ceil(sh / h); kx = min(8, max(1, kx)); ky = min(8, max(1, ky));
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        double t[4] = {0}; unsigned char *q = out + (size_t)y * stride + 4 * x;
        for (j = 0; j < ky; j++) for (i = 0; i < kx; i++) {
            double u = sx + (x + (i + .5) / kx) * sw / w - .5, v = sy + (y + (j + .5) / ky) * sh / h - .5; int a, b, x0 = (int)floor(u), y0 = (int)floor(v);
            for (b = 0; b < 2; b++) for (a = 0; a < 2; a++) {
                int px = min((int)(sx + sw) - 1, max((int)sx, x0 + a)), py = min((int)(sy + sh) - 1, max((int)sy, y0 + b)); const unsigned char *p = s->p + 4 * ((size_t)py * s->w + px);
                double f = (a ? u - x0 : 1 - u + x0) * (b ? v - y0 : 1 - v + y0) * p[3] / 255; for (c = 0; c < 3; c++) t[c] += f * p[c]; t[3] += f * 255;
            }
        }
        for (c = 0; c < 4; c++) q[c] = (unsigned char)(t[c] / (kx * ky) + .5);
    }
}
static void blend(HDC dc, int x, int y, int w, int h, const unsigned char *px) {
    BITMAPINFO bi = {{sizeof bi.bmiHeader, w, -h, 1, 32}}; void *bits; BLENDFUNCTION f = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA}; HDC m = CreateCompatibleDC(dc); HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (b) { HGDIOBJ o = SelectObject(m, b); memcpy(bits, px, (size_t)w * h * 4); AlphaBlend(dc, x, y, w, h, m, 0, 0, w, h, f); SelectObject(m, o); DeleteObject(b); } DeleteDC(m);
}

/* finished pictures, so that moving the pointer over the window draws nothing twice */
#define KEEP 220
static struct { wchar_t key[200]; int w, h; unsigned char *p; } g_kept[KEEP]; static int g_nkept;
static int kept(HDC dc, const wchar_t *key, int x, int y) { int i; for (i = 0; i < KEEP; i++) if (g_kept[i].p && !wcscmp(g_kept[i].key, key)) { blend(dc, x, y, g_kept[i].w, g_kept[i].h, g_kept[i].p); return 1; } return 0; }
static void keep(HDC dc, const wchar_t *key, int x, int y, int w, int h, unsigned char *px) { int i = g_nkept++ % KEEP; blend(dc, x, y, w, h, px); free(g_kept[i].p); wcscpy(g_kept[i].key, key); g_kept[i].w = w; g_kept[i].h = h; g_kept[i].p = px; }
static void forget(void) { int i; for (i = 0; i < KEEP; i++) { free(g_kept[i].p); g_kept[i].p = NULL; } g_nkept = 0; }

/* ---- the font: FONT1.PCX, cells of 32 x 32, places and widths as in load_font (0x42d7b8). Small letters look like the big ones ---- */
typedef struct { char ch, col, row, w; } Glyph;
static const Glyph g_gl[] = {{'!',5,1,8}, {'"',5,0,10}, {'&',7,10,14}, {'\'',6,0,8}, {'*',5,4,13}, {'+',5,11,12}, {',',5,5,8}, {'-',5,2,10}, {'.',5,9,8}, {'/',5,7,15}, {'0',7,0,13}, {'1',7,1,6}, {'2',7,2,12},
    {'3',7,3,12}, {'4',7,4,13}, {'5',7,5,12}, {'6',7,6,13}, {'7',7,7,12}, {'8',7,8,13}, {'9',7,9,13}, {':',5,10,8}, {';',5,8,9}, {'<',5,12,9}, {'=',5,14,12}, {'>',5,13,9}, {'A',0,0,16}, {'B',0,1,15}, {'C',0,2,12},
    {'D',0,3,13}, {'E',0,4,12}, {'F',0,5,12}, {'G',0,6,13}, {'H',0,7,14}, {'I',0,8,6}, {'J',0,9,8}, {'K',0,10,14}, {'L',0,11,12}, {'M',0,12,18}, {'N',0,13,14}, {'O',0,14,13}, {'P',1,0,13}, {'Q',1,1,13}, {'R',1,2,13},
    {'S',1,3,12}, {'T',1,4,12}, {'U',1,5,14}, {'V',1,6,16}, {'W',1,7,20}, {'X',1,8,16}, {'Y',1,9,16}, {'Z',1,10,13}, {'\\',5,6,15}, {'_',5,3,13}, {'%',-1,0,17}};   /* % is only in the small fonts: taken from FONT3.PCX, enlarged */
#define CELL 18
#define FINE 4                                        /* the masks are kept four times as large, with the steps rounded off */
#define NGL ((int)(sizeof g_gl / sizeof *g_gl))
static unsigned char g_mask[NGL][CELL * FINE][24 * FINE]; static int g_top, g_cap;     /* where the capitals start and how tall they are */
static const Glyph *glyph(wchar_t c) { int i; if (c >= 'a' && c <= 'z') c -= 32; if (c == '%' && !g_small3.p) return NULL; for (i = 0; i < NGL; i++) if (g_gl[i].ch == c) return g_gl + i; return NULL; }
static void twice(unsigned char *a, int w, int h, int st) {         /* double the size and round the steps (Scale2x) */
    unsigned char *t = malloc((size_t)w * h); int x, y;
    for (y = 0; y < h; y++) memcpy(t + y * w, a + y * st, w);
#define T(x, y) ((x) < 0 || (y) < 0 || (x) >= w || (y) >= h ? 0 : t[(y) * w + (x)])
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        int p = T(x, y), u = T(x, y - 1), l = T(x - 1, y), r = T(x + 1, y), d = T(x, y + 1), k = u != d && l != r; unsigned char *q = a + 2 * y * st + 2 * x;
        q[0] = (unsigned char)(k && l == u ? l : p); q[1] = (unsigned char)(k && u == r ? r : p); q[st] = (unsigned char)(k && l == d ? l : p); q[st + 1] = (unsigned char)(k && d == r ? r : p);
    }
#undef T
    free(t);
}
#define PX 193                                        /* where % is in FONT3.PCX */
#define PY 35
#define PW 10
#define PH 9
static int make_font(void) {
    int i, x, y, first = CELL, last = -1; if (g_font.w < 256 || g_font.h < 480) return 0; memset(g_mask, 0, sizeof g_mask);
    for (i = 0; i < NGL; i++) {
        int ink = 0; if (g_gl[i].col < 0) continue; for (y = 0; y < CELL; y++) for (x = 0; x < g_gl[i].w; x++) if (g_font.p[4 * ((size_t)(g_gl[i].row * 32 + y) * g_font.w + g_gl[i].col * 32 + x) + 3]) { g_mask[i][y][x] = 1; ink++; if (g_gl[i].ch == 'E') { first = min(first, y); last = max(last, y); } }
        if (!ink) return 0; twice(g_mask[i][0], 24, CELL, 24 * FINE); twice(g_mask[i][0], 48, 2 * CELL, 24 * FINE);
    }
    g_top = first; g_cap = last - first + 1; if (g_cap <= 6) return 0;
    if (g_small3.p) for (i = 0; i < NGL; i++) if (g_gl[i].col < 0) for (y = 0; y < g_cap * FINE; y++) for (x = 0; x < 16 * FINE; x++)
        g_mask[i][first * FINE + y][x] = g_small3.p[4 * ((size_t)(PY + y * PH / (g_cap * FINE)) * g_small3.w + PX + x * PW / (16 * FINE)) + 3] != 0;
    return 1;
}
/* cap: height of the capitals in pixels. The width, or -1 if the font has no such letter */
#define SPACE 7
static double units(const wchar_t *s) { double w = 0; const Glyph *g; for (; *s; s++) if (*s == ' ') w += SPACE; else if ((g = glyph(*s)) != NULL) w += g->w; else return -1; return w; }
int look_width(int cap, const wchar_t *s) { double u = g_font.p ? units(s) : -1; return u < 0 ? -1 : (int)ceil(u * cap / g_cap); }
int look_text(HDC dc, const RECT *r, int cap, COLORREF col, int fire, UINT how, const wchar_t *s) {
    double u, k, pen = 0; wchar_t key[200]; int w, h, x, y, left, top, i, j, c, rw = r->right - r->left; unsigned char *px; float *a;
    if (!g_font.p || !(how & DT_SINGLELINE) || !*s || wcslen(s) > 150 || rw < 4 || (u = units(s)) < 0) return 0; k = (double)cap / g_cap;
    if (u * k > rw) { if (u * k * .78 > rw) return 0; k = rw / u; }      /* a little smaller to fit; much too long goes to the plain font, which can cut it */
    w = (int)ceil(u * k) + 1; h = (int)ceil(CELL * k) + 1;
    left = how & DT_RIGHT ? r->right - w : how & DT_CENTER ? r->left + (rw - w) / 2 : r->left; top = (int)floor((r->top + r->bottom - g_cap * k) / 2 - g_top * k + .5);
    _snwprintf(key, 199, L"t%.4f %x %d %s", k, col, fire, s); key[199] = 0; if (kept(dc, key, left, top)) return 1;
    px = calloc((size_t)w * h, 4); a = calloc((size_t)w * h, sizeof *a); if (!px || !a) { free(px); free(a); return 0; }
    for (; *s; s++) {
        const Glyph *g = *s == ' ' ? NULL : glyph(*s); int x0, x1; if (!g) { pen += SPACE * k; continue; } x0 = (int)pen; x1 = min(w, (int)ceil(pen + g->w * k));
        for (y = 0; y < h; y++) for (x = x0; x < x1; x++) { int n = 0; for (j = 0; j < 6; j++) for (i = 0; i < 6; i++) { double gx = (x + (i + .5) / 6 - pen) / k * FINE, gy = (y + (j + .5) / 6) / k * FINE; if (gx >= 0 && gx < g->w * FINE && gy < CELL * FINE) n += g_mask[g - g_gl][(int)gy][(int)gx]; } a[y * w + x] = min(1.f, a[y * w + x] + n / 36.f); }
        pen += g->w * k;
    }
    for (y = 0; y < h; y++) {
        int f[3] = {GetBValue(col), GetGValue(col), GetRValue(col)};
        if (fire) { static const int ramp[4][3] = {{10, 24, 190}, {0, 80, 235}, {40, 180, 255}, {225, 250, 255}}; double v = ((y + .5) / k - g_top) / g_cap * 3; int n = v < 0 ? 0 : v >= 3 ? 2 : (int)v; v = min(1, max(0, v - n)); for (c = 0; c < 3; c++) f[c] = (int)(ramp[n][c] + v * (ramp[n + 1][c] - ramp[n][c])); }     /* the colours of the Options buttons */
        for (x = 0; x < w; x++) { float t = a[y * w + x]; for (c = 0; c < 3; c++) px[4 * (y * w + x) + c] = (unsigned char)(t * f[c] + .5f); px[4 * (y * w + x) + 3] = (unsigned char)(t * 255 + .5f); }
    }
    keep(dc, key, left, top, w, h, px); free(a); return 1;
}

/* ---- the metal button of the Options screen (SAVE), without its word: ends as they are, the middle stretched ---- */
#define BX 54
#define BY 358
#define BW 170
#define BH 38
#define INL 22
#define INR 23
#define INT 10
#define INB 12
static void run(const Pic *s, int sx, int sy, int sw, int sh, unsigned char *out, int stride, int w, int h, int down);
int look_button(HDC dc, const RECT *r, int state) {                 /* 0 normal, 1 lit, 2 off */
    int w = r->right - r->left, h = r->bottom - r->top, l = h * INL / BH, e = h * INR / BH, st = w * 4, x, y, c; unsigned char *px; wchar_t key[60];
    if (!g_opts.p || w < l + e + 8 || h < 12) return 0; _snwprintf(key, 59, L"b%d %d %d", w, h, state); if (kept(dc, key, r->left, r->top)) return 1; if ( (px = calloc((size_t)w * h, 4)) == NULL) return 0;
    resize(&g_opts, BX, BY, INL, BH, px, st, l, h); run(&g_opts, BX + INL, BY, BW - INL - INR, BH, px + 4 * l, st, w - l - e, h, 0); resize(&g_opts, BX + BW - INR, BY, INR, BH, px + 4 * (w - e), st, e, h);
    for (y = h * INT / BH; y < h - h * INB / BH; y++) for (x = l; x < w - e; x++) { unsigned char *q = px + 4 * (y * w + x); q[0] = 0; q[1] = state == 1 ? 14 : 0; q[2] = state == 1 ? 44 : 0; q[3] = 255; }
    if (state) for (x = 0; x < w * h; x++) { unsigned char *q = px + 4 * x; if (state == 1) for (c = 0; c < 3; c++) q[c] = (unsigned char)min(q[3], q[c] * 5 / 4); else q[0] = q[1] = q[2] = (unsigned char)((q[0] + q[1] + q[2]) / 6); }
    keep(dc, key, r->left, r->top, w, h, px); return 1;
}
void look_face(const RECT *r, RECT *in) { int h = r->bottom - r->top; in->left = r->left + h * INL / BH + 2; in->right = r->right - h * INR / BH - 2; in->top = r->top + h * INT / BH; in->bottom = r->bottom - h * INB / BH; }     /* the black part, for the word */

/* ---- other parts of the Options screen ---- */
/* A length of metal: the piece again and again, every second time mirrored, so that no joint shows. down: along y */
static void run(const Pic *s, int sx, int sy, int sw, int sh, unsigned char *out, int stride, int w, int h, int down) {
    int at, i, j, c, n = 0, full = max(4, down ? sh * w / max(1, sw) : sw * h / max(1, sh)), len = down ? h : w; if (w < 1 || h < 1) return;
    for (at = 0; at < len; at += full, n++) {
        int k = min(full, len - at); unsigned char *q = malloc((size_t)(down ? w : full) * (down ? full : h) * 4); int qw = down ? w : full; if (!q) return;
        resize(s, sx, sy, sw, sh, q, qw * 4, qw, down ? full : h);
        for (j = 0; j < (down ? k : h); j++) for (i = 0; i < (down ? w : k); i++) { int u = down || !(n & 1) ? i : full - 1 - i, v = !down || !(n & 1) ? j : full - 1 - j; for (c = 0; c < 4; c++) out[(size_t)(j + (down ? at : 0)) * stride + 4 * (i + (down ? 0 : at)) + c] = q[4 * ((size_t)v * qw + u) + c]; }
        free(q);
    }
}
/* the frame of the small screen in the middle; what is inside stays as it is */
int look_frame(HDC dc, const RECT *r, int thick) {                  /* thick: the left side in pixels */
    enum { X = 243, Y = 359, W = 153, H = 92, L = 20, R = 22, T = 10, B = 12 };
    int w = r->right - r->left, h = r->bottom - r->top, l = thick, e = thick * R / L, t = max(2, thick * T / L), b = max(2, thick * B / L), st = w * 4, i; wchar_t key[60]; unsigned char *px;
    struct { int y, h, sy, sh; } part[2];
    if (!g_opts.p || w < 3 * thick || h < 3 * thick) return 0; _snwprintf(key, 59, L"f%d %d %d", w, h, thick); if (kept(dc, key, r->left, r->top)) return 1; if ((px = calloc((size_t)w * h, 4)) == NULL) return 0;
    run(&g_opts, X, Y + 20, L, H - 40, px, st, l, h, 1); run(&g_opts, X + W - R, Y + 20, R, H - 40, px + 4 * (w - e), st, e, h, 1);
    part[0].y = 0; part[0].h = t; part[0].sy = Y; part[0].sh = T; part[1].y = h - b; part[1].h = b; part[1].sy = Y + H - B; part[1].sh = B;
    for (i = 0; i < 2; i++) {
        unsigned char *q = px + (size_t)part[i].y * st;
        run(&g_opts, X + L, part[i].sy, W - L - R, part[i].sh, q + 4 * l, st, w - l - e, part[i].h, 0);
        resize(&g_opts, X, part[i].sy, L, part[i].sh, q, st, l, part[i].h); resize(&g_opts, X + W - R, part[i].sy, R, part[i].sh, q + 4 * (w - e), st, e, part[i].h);
    }
    keep(dc, key, r->left, r->top, w, h, px); return 1;
}
/* a gauge: metal around a row of lights, blue to white. at: how far it is lit, 0 to 1000 */
#define GAH 38
#define GAE 22
#define GAT 10
#define GAB 12
void look_gauge_in(const RECT *r, int *x, int *w) { int h = r->bottom - r->top, e = g_opts.p ? h * GAE / GAH : 0; *x = r->left + e; *w = r->right - r->left - 2 * e; }
int look_gauge(HDC dc, const RECT *r, int at, int off) {
    enum { X = 423, Y = 46, MX = 245, MW = 155, LIGHTS = 49, LX0 = 227, LY0 = 58, LHI = 12 };
    int w = r->right - r->left, h = r->bottom - r->top, e = h * GAE / GAH, st = w * 4, in = w - 2 * e, x, y, c, i, y0 = h * GAT / GAH, y1 = h - h * GAB / GAH, n, lit; double k = (double)h / GAH; unsigned char *px, *q, t; wchar_t key[60];
    if (!g_opts.p || in < 30 || h < 12) return 0; n = max(4, (int)(in / (4 * k * 1.0))); lit = (at * n + 500) / 1000; if (at > 0 && !lit) lit = 1;
    _snwprintf(key, 59, L"g%d %d %d %d", w, h, lit, off); if (kept(dc, key, r->left, r->top)) return 1; if ((px = calloc((size_t)w * h, 4)) == NULL) return 0;
    run(&g_opts, MX, Y, MW, GAH, px + 4 * e, st, in, h, 0); resize(&g_opts, X, Y, GAE, GAH, px + 4 * (w - e), st, e, h); resize(&g_opts, X, Y, GAE, GAH, px, st, e, h);
    for (y = 0; y < h; y++) for (x = 0; x < e / 2; x++) for (c = 0; c < 4; c++) { q = px + y * st + 4 * x + c; t = *q; *q = px[y * st + 4 * (e - 1 - x) + c]; px[y * st + 4 * (e - 1 - x) + c] = t; }     /* the left end is the right one, mirrored: in the picture the name covers it */
    for (y = y0; y < y1; y++) for (x = e; x < w - e; x++) { q = px + y * st + 4 * x; q[0] = q[1] = q[2] = 0; q[3] = 255; }
    { int m = max(1, (y1 - y0) / 8), lh = y1 - y0 - 2 * m; double step = (double)in / n;
      for (i = 0; i < n; i++) {
          int a = e + (int)(i * step + step * .25), b = max(a + 1, e + (int)(i * step + step * .25 + step * .55)), from = LX0 + i * LIGHTS / n * 4;
          for (y = 0; y < lh; y++) { const unsigned char *p = g_opts.p + 4 * ((size_t)(LY0 + y * LHI / max(1, lh)) * g_opts.w + from); for (x = a; x < b && x < w - e; x++) { q = px + (y0 + m + y) * st + 4 * x; for (c = 0; c < 3; c++) q[c] = (unsigned char)(i < lit && !off ? p[c] : i < lit ? (p[0] + p[1] + p[2]) / 8 : p[c] / 6); } }
      } }
    if (off) for (x = 0; x < w * h; x++) { q = px + 4 * x; for (c = 0; c < 3; c++) q[c] = (unsigned char)(q[c] * 5 / 8); }
    keep(dc, key, r->left, r->top, w, h, px); return 1;
}
/* the small plates with - and + */
int look_plate(HDC dc, const RECT *r, int plus, int state) {        /* 0 normal, 1 lit */
    int w = r->right - r->left, h = r->bottom - r->top, x, y, c; unsigned char *px; wchar_t key[60]; double rad = h * .25;
    if (!g_opts.p || w < 8 || h < 8) return 0; _snwprintf(key, 59, L"p%d %d %d %d", w, h, plus, state); if (kept(dc, key, r->left, r->top)) return 1; if ((px = calloc((size_t)w * h, 4)) == NULL) return 0;
    resize(&g_opts, plus ? 405 : 209, plus ? 15 : 16, 34, 22, px, w * 4, w, h);
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {               /* the large plate behind it is cut off at the corners */
        double dx = max(0, max(rad - x - .5, x + .5 - w + rad)), dy = max(0, max(rad - y - .5, y + .5 - h + rad)), d = rad - sqrt(dx * dx + dy * dy) + .5; unsigned char *q = px + 4 * (y * w + x); d = min(1, max(0, d));
        for (c = 0; c < 4; c++) q[c] = (unsigned char)(q[c] * d); if (state) for (c = 0; c < 3; c++) q[c] = (unsigned char)min(q[3], q[c] * 5 / 4);
    }
    keep(dc, key, r->left, r->top, w, h, px); return 1;
}

/* ---- the game's pointer: the first picture of STATIC\IMAGE_D.000, 36 x 36, in the colours of GAMEPAL.PAL. Every line: where it starts, then how much is empty left and right ---- */
static void make_cursor(int dpi) {
    unsigned char ix[16], *d = NULL, pal[768]; int off, len, w, h, x, y, s; wchar_t p[PATHN]; FILE *f; Pic c = {0}; HCURSOR old = g_cursor; g_cursor = NULL;
    join(p, g_gamedir, L"STATIC\\IMAGE_I.000"); f = g_gameok ? _wfopen(p, L"rb") : NULL; x = f && fread(ix, 1, 16, f) == 16; if (f) fclose(f);
    join(p, g_gamedir, L"STATIC\\GAMEPAL.PAL"); f = x ? _wfopen(p, L"rb") : NULL; x = f && fread(pal, 1, 768, f) == 768; if (f) fclose(f);
    if (x) {
        memcpy(&off, ix, 4); memcpy(&len, ix + 4, 4); memcpy(&w, ix + 8, 4); memcpy(&h, ix + 12, 4); len = -len; join(p, g_gamedir, L"STATIC\\IMAGE_D.000");
        if (off >= 0 && w > 0 && w <= 64 && h > 0 && h <= 64 && len >= 6 * h && len < 65536 && (f = _wfopen(p, L"rb")) != NULL) {
            d = malloc(len); c.p = calloc((size_t)w * h, 4); c.w = w; c.h = h; x = d && c.p && !fseek(f, off, SEEK_SET) && fread(d, 1, len, f) == (size_t)len; fclose(f);
            for (y = 0; x && y < h; y++) { int at, l = d[6 * y + 4], e = w - d[6 * y + 5], i; memcpy(&at, d + 6 * y, 4); for (i = l; i < e; i++) { int k = at + i - l; unsigned char *q = c.p + 4 * (y * w + i); if (k < 0 || k >= len) { x = 0; break; } k = d[k]; if (!k) continue; q[0] = pal[3 * k + 2] * 4; q[1] = pal[3 * k + 1] * 4; q[2] = pal[3 * k] * 4; q[3] = 255; } }
            s = MulDiv(w, dpi, 96); s = min(s, 144);
            if (x) {
                BITMAPINFO bi = {{sizeof bi.bmiHeader, s, -s, 1, 32}}; void *bits; ICONINFO ii = {FALSE, MulDiv(16, dpi, 96), MulDiv(16, dpi, 96)}; HBITMAP b = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0), m = CreateBitmap(s, s, 1, 1, NULL);
                if (b && m) { resize(&c, 0, 0, w, h, bits, s * 4, s, s); ii.hbmColor = b; ii.hbmMask = m; g_cursor = CreateIconIndirect(&ii); }
                if (b) DeleteObject(b); if (m) DeleteObject(m);
            }
            free(d); free(c.p);
        }
    }
    if (old) { SetCursor(LoadCursorW(NULL, IDC_ARROW)); DestroyCursor(old); }
}
HCURSOR look_cursor(void) { return g_cursor; }

/* ---- the logo of the title picture; its edges fade out ---- */
#define LX 203
#define LY 247
#define LW 412
#define LH 180
int look_logo(HDC dc, int x, int y, int h, int *w) {
    int i, j, c, e = max(1, h / 12); unsigned char *px; wchar_t key[30]; *w = h * LW / LH; if (!g_tpic.p || g_tpic.w != 640 || g_tpic.h != 480) return 0; _snwprintf(key, 29, L"l%d", h); if (kept(dc, key, x, y)) return 1; if ( (px = malloc((size_t)*w * h * 4)) == NULL) return 0;
    resize(&g_tpic, LX, LY, LW, LH, px, *w * 4, *w, h);
    for (j = 0; j < h; j++) for (i = 0; i < *w; i++) { int d = min(min(i, *w - 1 - i), min(j, h - 1 - j)) + 1; if (d <= e) for (c = 0; c < 4; c++) px[4 * (j * *w + i) + c] = (unsigned char)(px[4 * (j * *w + i) + c] * d / (e + 1)); }
    keep(dc, key, x, y, *w, h, px); return 1;
}

/* ---- the icon: the soldier of the title picture, and in the smallest sizes the L of the logo ---- */
static const int g_isize[] = {16, 24, 32, 48, 64, 128, 256};
#define NIC ((int)(sizeof g_isize / sizeof *g_isize))
static void make_icon(void) {
    unsigned char *d, *p, *old = NULL; int i, y, n = 6 + 16 * NIC, at = n; wchar_t f[PATHN]; FILE *o; long len = 0;
    if (!g_tpic.p || g_tpic.w != 640 || g_tpic.h != 480) return; for (i = 0; i < NIC; i++) n += 40 + g_isize[i] * g_isize[i] * 4 + (g_isize[i] + 31) / 32 * 4 * g_isize[i]; d = calloc(1, n); if (!d) return;
    d[2] = 1; d[4] = NIC;
    for (i = 0; i < NIC; i++) {
        int s = g_isize[i], m = 40 + s * s * 4 + (s + 31) / 32 * 4 * s; BITMAPINFOHEADER b = {sizeof b, s, 2 * s, 1, 32}; unsigned char *t = malloc(s * s * 4); if (!t) { free(d); return; }
        if (s < 32) resize(&g_tpic, 212, 274, 78, 78, t, s * 4, s, s); else resize(&g_tpic, 160, 35, 90, 90, t, s * 4, s, s);
        p = d + 6 + 16 * i; p[0] = p[1] = (unsigned char)s; p[4] = 1; p[6] = 32; memcpy(p + 8, &m, 4); memcpy(p + 12, &at, 4); memcpy(d + at, &b, 40); for (y = 0; y < s; y++) memcpy(d + at + 40 + y * s * 4, t + (s - 1 - y) * s * 4, s * 4); free(t);
        if (s == GetSystemMetrics(SM_CXSMICON) || (!g_small && i == NIC - 1)) g_small = CreateIconFromResourceEx(d + at, m, TRUE, 0x30000, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
        if (s == 64) g_big = CreateIconFromResourceEx(d + at, m, TRUE, 0x30000, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
        at += m;
    }
    join(f, g_userdir, L"look"); CreateDirectoryW(g_userdir, NULL); CreateDirectoryW(f, NULL); wcscat(f, L"\\ledwars.ico");
    if ((o = _wfopen(f, L"rb")) != NULL) { old = malloc(n + 1); len = old ? (long)fread(old, 1, n + 1, o) : 0; fclose(o); }
    if ((len != n || memcmp(old, d, n)) && (o = _wfopen(f, L"wb")) != NULL) { fwrite(d, 1, n, o); fclose(o); }
    free(old); free(d);
}
/* Called whenever the game folder may have changed. The title picture darkened for the background is handed out, the caller frees it. */
unsigned char *look_load(HWND wnd, int dpi, int *w, int *h) {
    wchar_t p[PATHN]; unsigned char *b = NULL; int i; HICON old[2]; old[0] = g_big; old[1] = g_small; g_big = g_small = NULL; forget(); drop(&g_tpic); drop(&g_opts); drop(&g_font); drop(&g_small3); make_cursor(dpi);
    if (g_gameok) {
        join(p, g_gamedir, L"GFX\\TITLE.PCX"); g_tpic = pcx(p, -1); join(p, g_gamedir, L"GFX\\OPTIONS.PCX"); g_opts = pcx(p, 639); join(p, g_gamedir, L"GFX\\FONT1.PCX"); g_font = pcx(p, 63); join(p, g_gamedir, L"GFX\\FONT3.PCX"); g_small3 = pcx(p, 63); if (g_small3.w < 256 || g_small3.h < 64) drop(&g_small3);
        if (g_opts.w != 640 || g_opts.h != 480) drop(&g_opts); if (g_font.p && !make_font()) drop(&g_font); make_icon();
        if (g_tpic.p && (b = malloc((size_t)g_tpic.w * g_tpic.h * 4)) != NULL) { *w = g_tpic.w; *h = g_tpic.h; for (i = 0; i < *w * *h * 4; i++) b[i] = (unsigned char)(i % 4 == 3 ? 0 : g_tpic.p[i] * 150 / 256); }
    }
    SendMessageW(wnd, WM_SETICON, ICON_BIG, (LPARAM)g_big); SendMessageW(wnd, WM_SETICON, ICON_SMALL, (LPARAM)g_small); for (i = 0; i < 2; i++) if (old[i]) DestroyIcon(old[i]);
    return b;
}

/* ---- pictures for the setup program, painted while it runs: "head" the logo for the top, "side" the tall picture of the first and the last page,
   "button" (or "off") a button with its word. Without the game they are plain, in the same colours. Written as a .bmp of w x h pixels ---- */
int look_paint(const wchar_t *path, int w, int h, const wchar_t *kind, const wchar_t *word) {
    BITMAPINFO bi = {{sizeof bi.bmiHeader, w, h, 1, 24}}; BITMAPFILEHEADER fh = {0x4d42}; void *bits; HBITMAP b; HDC dc; HBRUSH br; HFONT f = NULL; RECT r = {0, 0, w, h}, in; FILE *o; int ok = 0, lw, size, side = !wcscmp(kind, L"side"), off = !wcscmp(kind, L"off");
    if (w < 8 || h < 8 || w > 4000 || h > 4000) return 0; dc = CreateCompatibleDC(NULL); b = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0); if (!dc || !b) return 0; SelectObject(dc, b);
    br = CreateSolidBrush(RGB(14, 12, 10)); FillRect(dc, &r, br); DeleteObject(br); SetBkMode(dc, TRANSPARENT); in = r;
    if (side || !wcscmp(kind, L"head")) {
        if (side && g_tpic.p && g_tpic.w == 640 && g_tpic.h == 480) {
            unsigned char *px = calloc((size_t)w * h, 4); double sh = 330, sw = sh * w / h, sx; if (sw > 640) { sw = 640; sh = sw * h / w; } sx = min(640 - sw, max(0, 212 - sw / 2));     /* the soldier; the logo below him is covered by the whole one */
            if (px) { resize(&g_tpic, sx, min(12, 480 - sh), sw, sh, px, w * 4, w, h); blend(dc, 0, 0, w, h, px); free(px); }
        }
        lw = h * LW / LH; if (side) { int lh = w * 9 / 10 * LH / LW; ok = look_logo(dc, w / 20, h - lh - w / 20, lh, &lw); } else { int lh = h; if (lw > w) lh = w * LH / LW; ok = look_logo(dc, (w - lh * LW / LH) / 2, (h - lh) / 2, lh, &lw); }
        if (!ok) { f = CreateFontW(side ? -w / 8 : -h / 3, 0, 0, 0, FW_HEAVY, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI"); SelectObject(dc, f); SetTextColor(dc, RGB(255, 198, 70)); DrawTextW(dc, L"L.E.D. WARS", -1, &r, DT_SINGLELINE | DT_CENTER | DT_VCENTER); }
    } else {
        int metal = look_button(dc, &r, off ? 2 : 0); if (metal) look_face(&r, &in); else { br = CreateSolidBrush(RGB(84, 62, 34)); FrameRect(dc, &r, br); DeleteObject(br); }
        if (!metal || !look_text(dc, &in, max(7, (in.bottom - in.top) * 3 / 4), RGB(136, 128, 116), !off, DT_SINGLELINE | DT_CENTER, word)) {
            f = CreateFontW(-h * 2 / 5, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI"); SelectObject(dc, f); SetTextColor(dc, off ? RGB(136, 128, 116) : RGB(255, 140, 40)); DrawTextW(dc, word, -1, &r, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX); }
    }
    GdiFlush(); size = (w * 3 + 3) / 4 * 4 * h; fh.bfOffBits = sizeof fh + sizeof bi.bmiHeader; fh.bfSize = fh.bfOffBits + size; ok = 0;
    if ((o = _wfopen(path, L"wb")) != NULL) { ok = fwrite(&fh, sizeof fh, 1, o) == 1 && fwrite(&bi.bmiHeader, sizeof bi.bmiHeader, 1, o) == 1 && fwrite(bits, 1, size, o) == (size_t)size; fclose(o); }
    DeleteDC(dc); if (f) DeleteObject(f); DeleteObject(b); return ok;
}
