/* HD art, the processor's half: opens art.pack, notes what the game draws, and works out which pixels the notes explain.
   Every noted call is also run on a second 8-bit frame ("forecast"). Where the finished frame differs from the forecast, something else
   was drawn there (text, bars, radar, circles, films, our own pages) and the ordinary HD filter shows that pixel. The game's memory is not changed. */
#include "hdart.h"
#include "tutorial.h"
#include <math.h>
#include <emmintrin.h>
#define FORECAST 0xEE000000u                          /* far above the guest heap, so no guest address moves */
#define ROOM (GWMAX * 64)                             /* the blitters may run over the edge a little */
HdOp hd_op[HD_MAXOP]; int hd_n, hd_left; HdFilm hd_film[HD_FILMS + 1]; HdImg *hd_img; HdEnt *hd_ent; const u8 *hd_file; u8 hd_mask[GWMAX * GH], hd_fog[GWMAX * GH]; double hd_cpu; int hd_x = 4;
static int g_ne, *g_by[3], g_tried, g_live, g_dead = 1; static u64 g_size; static const char *g_names; static u32 g_namesz;
static u32 g_bb, g_fc, g_hash, g_conv, g_convtmp;
#define IDS 8192
#define MODS 13

/* ---- the pack ---- */
static DWORD WINAPI warm(void *p) { u64 i; volatile u8 s = 0; (void)p; SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); for (i = 0; i < g_size; i += 4096) s += hd_file[i]; return 0; }     /* read ahead, so that the disk does not stall a frame */
static int pack_bad(const char *why) { LOG("hd art: %s, using the HD filter", why); if (hd_file) UnmapViewOfFile(hd_file); hd_file = NULL; free(hd_ent); hd_ent = NULL; g_ne = 0; return 0; }
static void mod_open(void);
static int pack_open(void) {
    char p[MAX_PATH]; HANDLE f, m; LARGE_INTEGER z; const u32 *h; int i, k; double t = now_ms(); _snprintf(p, sizeof p - 1, "%s\\art.pack", hd_dir()); p[sizeof p - 1] = 0;
    f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL); if (f == INVALID_HANDLE_VALUE) return pack_bad("no art.pack");
    GetFileSizeEx(f, &z); g_size = z.QuadPart; m = g_size > 32 ? CreateFileMappingA(f, NULL, PAGE_READONLY, 0, 0, NULL) : NULL; CloseHandle(f); if (!m) return pack_bad("art.pack is empty"); hd_file = MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0); CloseHandle(m); if (!hd_file) return pack_bad("art.pack cannot be mapped");
    h = (const u32 *)(hd_file + 8); if (memcmp(hd_file, "LEDHDART", 8) || h[0] != 1 || h[1] < 4 || h[1] > 6 || h[2] > 60000 || 32 + 32 * (u64)h[2] > g_size || (u64)h[3] + h[4] > g_size) return pack_bad("art.pack has the wrong format");
    hd_x = (int)h[1]; g_ne = h[2]; g_names = (const char *)hd_file + h[3]; g_namesz = h[4]; hd_ent = malloc(32 * (g_ne + 1)); memcpy(hd_ent, hd_file + 32, 32 * (size_t)g_ne);
    hd_img = calloc(g_ne + 1, sizeof *hd_img); for (k = 0; k < 3; k++) { g_by[k] = malloc(IDS * sizeof(int)); for (i = 0; i < IDS; i++) g_by[k][i] = -1; }
    for (i = 0; i < g_ne; i++) { HdEnt *e = &hd_ent[i]; u64 n = HD_SIZE(e); hd_img[i].page = -1; if (e->kind < 3 && e->id < IDS && e->w && e->h && e->w <= 1024 && e->h <= 1024 && e->col <= g_size && e->col + n <= g_size && e->mask <= g_size && e->mask + n <= g_size) g_by[e->kind][e->id] = i; }
    mod_open(); LOG("hd art: %d pictures, %dx, %u MB, opened in %.1f ms", g_ne, HX, (u32)(g_size >> 20), now_ms() - t); CloseHandle(CreateThread(NULL, 0, warm, NULL, 0, NULL)); return 1;
}
/* modern.pack: the same format and the same numbers as art.pack, for the modern end of the slider. Kinds 16 and up are tiles again, as one side of a war has them: 16 a country, 17 a company, 18 a band, 19 zealots, 20 rebels, 21 fully improved, 22 spy, 23 envoy, 24 assassin */
static int *g_mod[MODS + 1][2];
static void mod_open(void) {
    char p[MAX_PATH]; HANDLE f, m; LARGE_INTEGER z; const u8 *d; const u32 *h; u32 i, n; int k; void *q; _snprintf(p, sizeof p - 1, "%s\\modern.pack", hd_dir()); p[sizeof p - 1] = 0;
    f = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL); if (f == INVALID_HANDLE_VALUE) return; GetFileSizeEx(f, &z); m = z.QuadPart > 32 ? CreateFileMappingA(f, NULL, PAGE_READONLY, 0, 0, NULL) : NULL; CloseHandle(f); if (!m) return; d = MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0); CloseHandle(m); if (!d) return;
    h = (const u32 *)(d + 8); n = h[2]; if (memcmp(d, "LEDHDART", 8) || h[0] != 1 || h[1] != (u32)HX || n > 60000 || 32 + 32 * (u64)n > (u64)z.QuadPart) { LOG("modern art: modern.pack is %ux, art.pack %dx: both must be the same", h[1], HX); UnmapViewOfFile(d); return; }
    if (!(q = realloc(hd_ent, 32 * (size_t)(g_ne + n + 1)))) return; hd_ent = q; if (!(q = realloc(hd_img, (g_ne + n + 1) * sizeof *hd_img))) return; hd_img = q; memset(hd_img + g_ne, 0, (n + 1) * sizeof *hd_img);
    for (i = 0; i < n; i++) { HdEnt e; u64 b, Z = (u64)z.QuadPart; int v; memcpy(&e, d + 32 + 32 * (size_t)i, 32); hd_img[g_ne + i].page = -1; b = HD_SIZE(&e); v = e.kind >= 16 ? e.kind - 15 : 0; k = v ? 0 : e.kind; if (v > MODS || k > 1 || e.id >= IDS || !e.w || !e.h || e.w > 1024 || e.h > 1024 || e.col > Z || e.col + b > Z || e.mask > Z || (e.mask && e.mask + b > Z)) { hd_ent[g_ne + i] = e; continue; }
        if (!g_mod[v][k]) { int j; g_mod[v][k] = malloc(IDS * sizeof(int)); for (j = 0; j < IDS; j++) g_mod[v][k][j] = -1; } g_mod[v][k][e.id] = g_ne + (int)i; e.kind = (u16)k; e.flags |= E_MODERN; e.col += (u64)(d - hd_file); if (e.mask) e.mask += (u64)(d - hd_file); hd_ent[g_ne + i] = e; }     /* places are counted from hd_file for every picture */
    g_ne += (int)n; LOG("modern art: %u pictures, %u MB", n, (u32)(z.QuadPart >> 20));
}
static int modern(int e, int v) { int k = hd_ent[e].kind, id = hd_ent[e].id, i = -1; if (k > 1) return -1; if (v > 0 && !k && g_mod[v][0]) i = g_mod[v][0][id]; if (i < 0 && g_mod[0][k]) i = g_mod[0][k][id]; return i >= 0 && hd_ent[i].w == hd_ent[e].w && hd_ent[i].h == hd_ent[e].h ? i : -1; }
static void fuse(HdOp *o, int v) {                    /* between the HD art and the modern art: first the new picture appears over the old one, then the old one goes, so that nothing is ever see-through */
    float k = HD_LOOK; int i, copy = (o->mode & 15) == O_COPY; HdOp *q; if (k <= 0 || !g_mod[0][0] || o->img < 0 || !playing() || (i = modern(o->img, v)) < 0) return;
    if (k >= 1 && !copy) q = o; else { if (hd_n >= HD_MAXOP) return; q = &hd_op[hd_n++]; *q = *o; if (!copy) o->mode |= M_FADE * max(0, (int)(31 - 62 * (1 - k))); q->mode |= M_FADE * max(0, (int)(31 - 62 * k)); if (copy) q->mode = (q->mode & ~15u) | O_RAW; }
    q->img = i; if (hd_ent[i].kind == 1) { if ((q->mode & 15) == O_BLEND) q->mode = (q->mode & ~15u) | O_RAW; q->mode &= ~(u32)M_HUE; } if (v > 0 && g_mod[v][0] && g_mod[v][0][hd_ent[i].id] == i) q->mode &= ~(u32)(M_ROLE | M_MERC); if (v == 6) q->mode &= ~(u32)(M_METAL * 3);
}
static HdOp *note(int img, int mode, int x, int y, int w, int h); static int live(void);
int hd_wreck(int id, int x, int y, int flip, float k) {     /* a picture that only modern.pack has, its middle at x, y; k 0 to 1: how much of it is seen */
    HdOp *o; int i, w, h; if (HD_LOOK <= 0 || id < 0 || id >= IDS || !g_mod[0][1] || (i = g_mod[0][1][id]) < 0 || !live() || g_dead || hd_n > HD_MAXOP - 600) return 0; w = hd_ent[i].w; h = hd_ent[i].h; x -= w / 2; y -= h / 2; if (x + w <= 0 || y + h <= 0 || x >= g_w || y >= GH) return 1;
    k *= min(1, HD_LOOK * 2); if ((o = note(i, O_RAW | (flip ? M_FLIP : 0), x, y, w, h))) o->mode |= M_FADE * max(0, min(31, (int)(31.5f - 31 * k))); return 1;
}
static int by_name(const char *n) { const char *p = g_names; int i; for (i = 0; p && p < g_names + g_namesz && i < IDS; i++) { size_t k = strnlen(p, g_names + g_namesz - p); if (!_stricmp(p, n)) return g_by[2][i]; p += k + 1; } return -1; }

/* ---- the game's colours ---- */
static u32 pal_hash(void) { u32 h = 2166136261u; int i; for (i = 0; i < 256; i++) if (i < 0xb6 || i > 0xba) h = (h ^ (g_pal[i] & 0xffffff)) * 16777619u; return h; }     /* without the five animated colours */
static int measured(int i) { return (i < 0xb6 || i > 0xba) && (i < 92 || i > 95); }     /* not the animated colours, nor those that src/uniform.c puts in place of the filler */
float hd_gain[3] = {1, 1, 1}; static u8 g_ref[768]; static int g_haveref;
static float g_gain[3] = {1, 1, 1};
static void measure(void) {                           /* the pack holds the colours of GAMEPAL.PAL; the game shows them brighter, how much is set on its Options screen */
    static u32 seen; int i, k; double e = 0, m[3]; FILE *f; if (!g_haveref) { g_haveref = -1; if ((f = file_open("static\\gamepal.pal"))) { if (fread(g_ref, 1, 768, f) == 768) g_haveref = 1; fclose(f); } }
    if (seen == g_hash) return; seen = g_hash; g_gain[0] = g_gain[1] = g_gain[2] = 1; if (g_haveref < 0) return;
    for (k = 0; k < 3; k++) { double a = 0, b = 0; for (i = 11; i < 246; i++) { double l = g_pal[i] >> 8 * k & 255, r = g_ref[3 * i + k] * 255 / 63; if (l < 250 && measured(i)) { a += l * r; b += r * r; } } m[k] = b ? a / b : 1; }
    for (i = 11; i < 246; i++) if (measured(i)) for (k = 0; k < 3; k++) { double d = min(g_ref[3 * i + k] * 255 / 63 * m[k], 255) - (g_pal[i] >> 8 * k & 255); e += d * d; }
    e = sqrt(e / 690); if (e < 10) for (k = 0; k < 3; k++) g_gain[k] = (float)m[k];     /* else a screen with a palette of its own, and pictures made for that */
    if (g_test) LOG("hd art: colours x %.2f %.2f %.2f, error %.1f", m[0], m[1], m[2], e);
}
static void gain(void) { float l = max(HD_LOOK, 0); int k; measure(); for (k = 0; k < 3; k++) hd_gain[k] = g_gain[k] + (1 - g_gain[k]) * l; }     /* the modern look has a light of its own, made for the colours of the file */
static float gp(int i, int k) { return M8(M32(0x488254) + 3 * i + k) / 63.f; }     /* the palette missions use */
typedef struct { u32 t; int ok; float dark, light; } Fit;
static Fit fit(u32 t) {                               /* a colour table of the game as "times a, then lighten by b" */
    static Fit seen[32]; static int n; Fit f = {t}; int i, k, c = 0; double m = 0, s = 0, e1 = 0, e2 = 0; for (i = 0; i < n; i++) if (seen[i].t == t) return seen[i];
    if (!t || !M32(0x488254)) return f;
#define GROUND for (i = 11; i < 246; i++) { double x = gp(i, 0) + gp(i, 1) + gp(i, 2), y = gp(M8(t + i), 0) + gp(M8(t + i), 1) + gp(M8(t + i), 2); if (x < .3 || x > 1.3) continue;
    GROUND c++; m += y / x; s += 1 - (3 - y) / (3 - x); }     /* measured on colours as dark as the ground: there the shadows are much deeper than on bright ones */
    if (!c) return f; m = min(m / c, 1); s = max(s / c, 0);
    GROUND for (k = 0; k < 3; k++) { double p = gp(i, k), q = gp(M8(t + i), k); e1 += (p * m - q) * (p * m - q); e2 += (1 - (1 - p) * (1 - s) - q) * (1 - (1 - p) * (1 - s) - q); } }
    if (e1 <= e2) f.dark = (float)(1 - m); else f.light = (float)s; f.ok = min(e1, e2) / (3 * c) < .12 * .12; if (n < 32) seen[n++] = f;
    if (g_test) LOG("hd art: colour table %06x: darker %.2f, lighter %.2f, error %.3f", t, f.dark, f.light, sqrt(min(e1, e2) / (3 * c))); return f;
}
static Fit lut(int n) { u32 t = M32(0x48825c); return fit(t && n >= 0 && n < 256 ? M32(t + 4 * n) : 0); }

/* ---- which picture is at a guest address ---- */
typedef struct { u32 p, w, h, sum; int e; char name[32]; } Pcx; static Pcx g_pcx[16];     /* e: -2 until it is looked up */
typedef struct { u32 p; int type, i; } Memo; static Memo g_memo[65536];
static u32 sample(u32 p, u32 n) { u32 h = 0, i, s = n / 61 | 1; for (i = 0; i < n; i += s) h = h * 31 + M8(p + i); return h; }
static u32 rec(int i) { u32 a = M32(0x458534); return a && i < (int)M32(0x458538) ? M32(a + 4 * i) : 0; }
static int held(const Memo *m, u32 p) { u32 r; if (m->type == 1) return M32(0x480208 + 4 * m->i) == p; if (m->type == 2) return (r = rec(m->i)) && M32(r + 16) == p; return 0; }
static int find(u32 p, int *u, int *v) {              /* entry in the pack, or -1 */
    Memo *m = &g_memo[(p >> 4) * 2654435761u >> 16]; int i, e = -1; u32 r; *u = *v = 0; if (!p || !hd_file) return -1;
    for (i = 0; i < 16; i++) { Pcx *q = &g_pcx[i]; if (!q->p || p < q->p || p >= q->p + q->w * q->h) continue; if (sample(q->p, q->w * q->h) != q->sum) { q->p = 0; continue; }     /* the memory holds something else by now */
        if (q->e == -2) { q->e = by_name(q->name); if (q->e >= 0 && (hd_ent[q->e].w != q->w || hd_ent[q->e].h > q->h)) q->e = -1; } *u = (p - q->p) % q->w; *v = (p - q->p) / q->w; return q->e; }
    if (m->p != p || !held(m, p)) { Memo q = {p, 1, 0}; for (; q.i < IDS && !held(&q, p); q.i++) if (q.i >= 7000) { q.i = IDS; break; }
        if (q.i >= IDS) { q.type = 2; for (q.i = 0; q.i < (int)M32(0x458538) && !held(&q, p); q.i++); if (q.i >= (int)M32(0x458538)) return -1; } *m = q; }
    if (m->type == 1) return m->i < IDS ? g_by[0][m->i] : -1;
    r = rec(m->i); i = M16(r + 22); if (i < IDS && M16(r + 20) != 1) e = g_by[M16(r + 20) == 2 ? 0 : 1][i]; return e >= 0 && hd_ent[e].w == M32(r) && hd_ent[e].h == M32(r + 4) ? e : -1;
}
static void original(const HdEnt *e, u32 p, u8 *o) {  /* the 8-bit picture, 0 = see-through */
    int x, y, w = e->w, h = e->h, t = e->kind == 1 && !M32(p); u32 q = p; if (e->kind != 1) { memcpy(o, MEM(p), w * h); return; } memset(o, 0, w * h);
    for (y = 0; y < h; y++) { u32 s; int l, r; if (t) { s = p + 4 + (M32(p + 4 + 6 * y) & 0x7fffffff); l = M8(p + 8 + 6 * y); r = M8(p + 9 + 6 * y); } else { l = M8(q); r = M8(q + 1); s = q + 2; } x = w - l - r; if (x < 0) x = 0; memcpy(o + y * w + l, MEM(s), x); q = s + x; }
}
static int code(const HdEnt *e, int v) { if (e->kind == 0) return v >= 5 && v <= 10 ? v - 4 : 0; return v >= 1 && v <= 10 ? v : v >= 246 ? v - 235 : 0; }     /* colour table a pixel value stands for in tile groups and effects */
static void average(const u8 *b, int *o) {            /* mean colour of one BC1 block: it covers exactly one original pixel */
    u32 c0 = b[0] | b[1] << 8, c1 = b[2] | b[3] << 8, s; int k, w = 0; static const u8 q[4] = {3, 0, 2, 1}; memcpy(&s, b + 4, 4); for (k = 0; k < 16; k++) w += q[s >> 2 * k & 3];
    o[0] = ((c0 >> 11) * w + (c1 >> 11) * (48 - w)) * 255 / (48 * 31); o[1] = ((c0 >> 5 & 63) * w + (c1 >> 5 & 63) * (48 - w)) * 255 / (48 * 63); o[2] = ((c0 & 31) * w + (c1 & 31) * (48 - w)) * 255 / (48 * 31);
}
static int cover(const u8 *b) {                       /* mean alpha of one BC3 block */
    int a0 = b[0], a1 = b[1], k, s = 0; u64 q = 0; memcpy(&q, b + 2, 6); for (k = 0; k < 16; k++, q >>= 3) { int c = (int)(q & 7); s += c < 2 ? (c ? a1 : a0) : a0 > a1 ? ((8 - c) * a0 + (c - 1) * a1) / 7 : c < 6 ? ((6 - c) * a0 + (c - 1) * a1) / 5 : c == 6 ? 0 : 255; } return s / 16;
}
static void tone(const HdEnt *e, int i, int *c) {     /* the same for one original pixel in art of any size: the mean of the HD pixels that belong to it; c[3]: its cover */
    static const float share[4] = {1, 0, 2 / 3.f, 1 / 3.f}; int x0 = i % e->w * HX, y0 = i / e->w * HX, x1 = x0 + HX, y1 = y0 + HX, bx, by, x, y, k, n = HX * HX, al = 0; float s[3] = {0};
    for (by = y0 >> 2; by << 2 < y1; by++) for (bx = x0 >> 2; bx << 2 < x1; bx++) {
        const u8 *b = hd_file + e->col + 16 * ((u64)by * (HD_BC(e->w) >> 2) + bx); u32 c0 = b[8] | b[9] << 8, c1 = b[10] | b[11] << 8, q; int a0 = b[0], a1 = b[1], m = 0; u64 z = 0; float w = 0; memcpy(&q, b + 12, 4); memcpy(&z, b + 2, 6);
        for (y = max(y0, by << 2); y < min(y1, (by << 2) + 4); y++) for (x = max(x0, bx << 2); x < min(x1, (bx << 2) + 4); x++) { int t = (y & 3) * 4 + (x & 3), v = (int)(z >> 3 * t & 7); m++; w += share[q >> 2 * t & 3]; al += v < 2 ? (v ? a1 : a0) : a0 > a1 ? ((8 - v) * a0 + (v - 1) * a1) / 7 : v < 6 ? ((6 - v) * a0 + (v - 1) * a1) / 5 : v == 6 ? 0 : 255; }
        s[0] += ((c0 >> 11) * w + (c1 >> 11) * (m - w)) * 255 / 31; s[1] += ((c0 >> 5 & 63) * w + (c1 >> 5 & 63) * (m - w)) * 255 / 63; s[2] += ((c0 & 31) * w + (c1 & 31) * (m - w)) * 255 / 31; }
    for (k = 0; k < 3; k++) c[k] = (int)(s[k] / n); c[3] = al / n;
}
int hd_trust;                                         /* the title menu mixes pictures with other palettes: they are right although their colours differ */
static int check(int n, u32 p) {                      /* is this the picture the game shows, in the colours of now? Also makes the 1x layer for shadows and blinking lights */
    HdImg *g = &hd_img[n]; HdEnt *e = &hd_ent[n]; int i, j, k, w = e->w, h = e->h, cnt = 0, fx = 0, cyc = 0, step = w * h > 60000 ? 7 : 1; s64 err = 0; u8 *o; if (hd_trust && (e->kind == 2 || g->aux || g->ok == 1)) return 1; if (g->hash == g_hash && g->ok) return g->ok == 1;
    o = malloc(w * h); original(e, p, o); g->bad = 0; if (HX != 4 && e->kind < 2 && !g->tone && (g->tone = malloc(4 * w * h))) for (i = 0; i < w * h; i++) { int c[4]; tone(e, i, c); for (k = 0; k < 4; k++) g->tone[4 * i + k] = (u8)c[k]; }
    for (i = 0; i < w * h; i++) if (e->kind < 2) { if (code(e, o[i])) fx++; if (o[i] >= 0xb6 && o[i] <= 0xba) cyc++; }
    for (g->holes = i = 0; (e->flags & 1) && i < w * h; i++) if (!o[i]) { g->holes = 1; break; }
    for (i = 0; i < w * h; i += step) { int v = o[i], c[4]; u32 q = g_pal[v]; if (e->kind == 2 && !v && !(e->flags & 1)) continue; if (e->kind < 2 && (v < 11 || v > 245 || (v >= 60 && v < 64) || (v >= 0xb6 && v <= 0xba))) continue; if (g->tone) for (k = 0; k < 3; k++) c[k] = g->tone[4 * i + k]; else if (HX == 4) average(hd_file + e->col + 16 * (u64)i + 8, c); else tone(e, i, c); for (k = 0; k < 3; k++) err += abs((int)min(c[k] * hd_gain[k], 255) - (int)(q >> 8 * k & 255)); cnt++; }
    g->hash = g_hash; g->ok = !cnt || err < (s64)cnt * 3 * 34 ? 1 : 2; if (g->ok == 2) LOG("hd art: picture %d/%d does not match the game's (off by %d), left to the filter", e->kind, e->id, (int)(err / (cnt * 3)));
    if ((fx || cyc) && !g->aux) {
        u8 *a = g->aux = calloc(w * h, 4), *t = malloc(w * h * 4); int nl = 0, al = 0, nd = 0, ad = 0; g->has = cyc ? 2 : 1;
        for (i = 0; i < w * h; i++) { int c = code(e, o[i]); if (c) { Fit f = lut(c); if (!f.ok) g->bad = 1; if (e->kind == 1) { int q = g->tone ? g->tone[4 * i + 3] : HX == 4 ? cover(hd_file + e->col + 16 * (u64)i) : 0; if (f.light > 0) nl++, al += q; else nd++, ad += q; } a[4 * i] = (u8)(f.dark * 255); a[4 * i + 1] = (u8)(f.light * 255); a[4 * i + 2] = 255; } if (o[i] >= 0xb6 && o[i] <= 0xba) a[4 * i + 3] = (u8)(o[i] - 0xb5); }
        if (al > nl * 160 || ad > nd * 160) g->bad = 1;     /* stored as solid colours: not what blending shows */
        else if (al > nl * 12) for (i = 0; i < w * h; i++) a[4 * i + 1] = 0;     /* the see-through white is in the picture already */
        for (k = 0; k < 4; k++) { memcpy(t, a, w * h * 4);     /* spread the strength under the solid pixels beside it, so that no light seam shows */
            for (j = 0; j < h; j++) for (i = 0; i < w; i++) { int x, y; u8 *d = a + 4 * (j * w + i); if (t[4 * (j * w + i)] | t[4 * (j * w + i) + 1]) continue;
                for (y = max(j - 1, 0); y <= min(j + 1, h - 1); y++) for (x = max(i - 1, 0); x <= min(i + 1, w - 1); x++) { u8 *s = t + 4 * (y * w + x); if (s[0] | s[1]) { d[0] = max(d[0], s[0]); d[1] = max(d[1], s[1]); if (!k && o[j * w + i]) d[2] = 255; } } } }
        free(t);
    }
    free(o); return g->ok == 1;
}

/* ---- notes ---- */
static void unknown(void) { const u8 *b = MEM(g_bb); u8 *f = MEM(g_fc); int i, n = g_w * GH; const __m128i one = _mm_set1_epi8(-1); for (i = 0; i < n; i += 16) _mm_storeu_si128((__m128i *)(f + i), _mm_xor_si128(_mm_loadu_si128((const __m128i *)(b + i)), one)); }
static struct { int x, y, w, h; } g_cover[32]; static int g_ncover, g_shown;
void hd_cover(int x, int y, int w, int h) { if (g_shown) g_ncover = g_shown = 0; if (g_ncover < 32) { g_cover[g_ncover].x = x; g_cover[g_ncover].y = y; g_cover[g_ncover].w = w; g_cover[g_ncover++].h = h; } }     /* a box of the settings pages: nothing of the picture under it may show */
static void restart(int keep) { g_ncover = 0; hd_n = 0; g_dead = 0; g_hash = pal_hash(); gain(); if (!keep) unknown(); }
static int live(void) {
    u32 b = M32(0x4585a4); if (g_set[S_FILTER] != 4) { g_live = 0; g_dead = 1; return 0; }
    if (!g_tried) { g_tried = 1; pack_open(); if (VirtualAlloc(MEM(FORECAST), (GWMAX * GH + 2 * ROOM + 0xffff) & ~0xffff, MEM_COMMIT, PAGE_READWRITE)) g_fc = FORECAST + ROOM; else LOG("hd art: no memory"); }
    if (!b || !g_fc || (!hd_file && !hd_films_only())) return 0; if (!g_live) { g_live = 1; g_bb = 0; }
    if (b < g_bb || b >= g_bb + g_w * GH || !g_bb) { g_bb = b; g_dead = 1; } return 1;
}
int hd_films_only(void) { int i; for (i = 0; i < HD_FILMS - 1; i++) if (hd_film[i].used) return 1; return 0; }
void hd_frame(void) { g_ncover = 0; g_dead = 1; hd_n = 0; }
void hd_forget(void) { int i; for (i = 0; i < g_ne; i++) hd_img[i].page = -1; }
static int g_infog; int hd_hue; float hd_hue_rgb[3];
static HdOp *note(int img, int mode, int x, int y, int w, int h) {
    u32 d = M32(0x4585a4) - g_bb; HdOp *o; if (hd_n >= HD_MAXOP) { LOG("hd art: too many drawing calls"); g_dead = 1; hd_n = 0; } if (g_dead) return NULL;
    o = &hd_op[hd_n++]; o->x = (s16)(x + d % g_w); o->y = (s16)(y + d / g_w); o->w = (s16)w; o->h = (s16)h; o->u = o->v = 0; o->img = img; o->mode = mode; memset(o->p, 0, sizeof o->p + sizeof o->q); if (hd_hue && img >= 0 && ((mode & 15) == O_RAW || (mode & 15) == O_BLEND) && hd_ent[img].kind == 1) { o->mode |= M_HUE; memcpy(o->q, hd_hue_rgb, 12); } return o;
}
void hd_fx(int x, int y, int w, int h, int flip, int kind, int margin, const float *rgb, const float *how) { HdOp *o; if (!live() || g_dead || hd_n > HD_MAXOP - 600 || !(o = note(-1, O_FX | flip, x, y, w, h))) return; o->u = (s16)kind; o->v = (s16)(margin * 4); memcpy(o->p, rgb, 12); memcpy(o->q, how, 12); }
static void both(Cpu *c, Fn f) {                      /* on the forecast first: afterwards registers, scratch and the dead part of the stack are exactly as without us */
    Cpu s = *c; u32 b = M32(0x4585a4); M32(0x4585a4) = g_fc + (b - g_bb); f(c); M32(0x4585a4) = b; *c = s; f(c);
}
static void hide(int x, int y, int w, int h, u32 src, int clear) {     /* drawn by the game but not known to us: make sure that these pixels differ from the forecast */
    u32 d = M32(0x4585a4) - g_bb; int i, j; u8 *b = MEM(M32(0x4585a4)), *f = MEM(g_fc + d); (void)i; if (g_dead) return;
    for (j = 0; j < h; j++) if (y + j >= 0 && y + j < GH) for (i = 0; i < w; i++) if (x + i >= 0 && x + i < g_w && (!clear || M8(src + j * w + i))) f[(y + j) * g_w + x + i] = (u8)~b[(y + j) * g_w + x + i];
}
static int solid(int x, int y, int w, int h) { return x <= 0 && y <= 0 && x + w >= g_w && y + h >= GH && M32(0x4585a4) == g_bb; }

#define ORIG(a) void orig_##a(Cpu *c)
#define HOOK(a) ORIG(a); void hook_##a(Cpu *c)
void page(Cpu *c, Fn f, int kind, u32 pic);           /* src/settings_ui.c */
/* sprites: EAX x, EBX y, ECX width, EDX height, ESI picture */
static int away(Cpu *c) {                             /* wholly out of view: nothing to draw, and these routines would count their lines below zero and read on without end */
    s32 x = (s32)EAX, y = (s32)EBX; if (x + (s32)ECX > 0 && y + (s32)EDX > 0 && x < (s32)M32(0x45859c) && y < (s32)M32(0x4585a0)) return 0; RET(0); return 1;
}
static void sprite(Cpu *c, Fn f, int mode, int x, int y, int w, int h, u32 p, int table) {
    int u, v, e; HdOp *o; Fit t = {0}; if (!live()) { f(c); return; } if (g_dead) { f(c); return; } if (p == g_convtmp && g_conv) p = g_conv;
    e = find(p, &u, &v); if (table >= 0) t = lut(table); if (e < 0 || hd_ent[e].w != w || hd_ent[e].h != h || !check(e, p) || hd_img[e].holes || ((mode & 15) == O_BLEND && hd_img[e].bad) || (table >= 0 && !t.ok)) { f(c); return; }
    if (g_infog) { static u8 t[1024 * 64]; int i, j; u32 d = M32(0x4585a4) - g_bb; if (w * h > (int)sizeof t || d) { f(c); return; } original(&hd_ent[e], p, t); for (j = 0; j < h; j++) for (i = 0; i < w; i++) if (t[j * w + i] && x + i >= 0 && x + i < g_w && y + j >= 0 && y + j < GH) hd_fog[(y + j) * g_w + x + i] = 255; both(c, f); return; }
    o = note(e, mode, x, y, w, h); if (o && table >= 0) { o->p[0] = t.dark; o->p[1] = t.light; } if (o && hd_ent[e].kind == 1 && playing() && fx_replaces(hd_ent[e].id, w)) o->w = o->h = 0; if (o) { fuse(o, 0); both(c, f); } else f(c);
}
HOOK(004452BF) { if (away(c)) return; sprite(c, orig_004452BF, O_RAW, EAX, EBX, ECX, EDX, ESI, -1); }
HOOK(004452E9) { if (away(c)) return; sprite(c, orig_004452E9, O_RAW, EAX, EBX, ECX, EDX, ESI, -1); }
HOOK(004452CD) { if (away(c)) return; sprite(c, orig_004452CD, O_RAW | M_FLIP, EAX, EBX, ECX, EDX, ESI, -1); }
HOOK(004452C6) { if (away(c)) return; sprite(c, orig_004452C6, O_BLEND, EAX, EBX, ECX, EDX, ESI, -1); }
HOOK(004452D4) { if (away(c)) return; sprite(c, orig_004452D4, O_BLEND | M_FLIP, EAX, EBX, ECX, EDX, ESI, -1); }
HOOK(00445328) { if (away(c)) return; sprite(c, orig_00445328, O_TINT, EAX, EBX, ECX, EDX, ESI, EDI); }
HOOK(00445321) { if (away(c)) return; sprite(c, orig_00445321, O_TINT | M_FLIP, EAX, EBX, ECX, EDX, ESI, EDI); }
HOOK(00448DD0) { sprite(c, orig_00448DD0, O_RAW, EBX, EAX, EDX, ECX, ESI - 4, -1); }
HOOK(00415078) { u32 p = EBX - 4; orig_00415078(c); if (g_live) { g_conv = p; g_convtmp = M32(0x4583fc); } }     /* row table pictures are unpacked before most blitters */
/* tiles and rectangles: EAX y, EBX x, ECX height, EDX width, ESI pixels */
extern u8 g_two[8];                                   /* the second tone of an alliance, src/uniform.c */
static int g_model; int hd_role_now;                   /* which side's model a unit gets, as in modern.pack; what an agent does, set by spy_draw */
static int side_of(int owner, int mercs, int zeal, int made) { int k; if (!large_on()) return 0; if (hd_role_now) return 6 + hd_role_now; if (made == 3) return 6; if (mercs) return 3; if (zeal) return 4; k = army_kind(owner); return k == 9 ? 3 : k == 8 ? army_share(owner) >= 50 ? 2 : 1 : k >= 4 ? 5 : k + 1; }
static const u32 g_paints[16] = {0, 0, 0x1fa89a, 0x2a5fd6, 0xc42a22, 0x3a9a30, 0x9a9ea6, 0x8038b8, 0xd9a52a, 0xe8701a, 0x2a2b30, 0xe6e8ea, 0xc9a870, 0x5e6a34, 0x24356e, 0xe06aa0};
static int paint_of(int id, int owner) {               /* the colour of a whole vehicle, building or soldier of the player, -1 for none */
    int k = hd_made(id), v; if (!k || owner != (int)M32(0x4585b4) || !playing()) return -1;
    v = g_set[k == 1 ? S_PAINTS : k == 2 ? S_PAINTV : S_PAINTB]; return v < 1 ? -1 : v == 1 ? -2 : (int)g_paints[v];
}
void unit_paint(int p, int what, float *rgb) {         /* the colour that a vehicle (0), building (1) or soldier (2) of army p wears, bright enough for a shot */
    int v = p == (int)M32(0x4585b4) ? g_set[what == 2 ? S_PAINTS : what ? S_PAINTB : S_PAINTV] : 0, i; u32 c = v > 1 ? g_paints[v] : g_pal[M32(0x49303c + 16 * p + 12) & 255]; float most = 0; for (i = 0; i < 3; i++) { rgb[i] = (c >> (v > 1 ? 16 - 8 * i : 8 * i) & 255) / 255.f; most = max(most, rgb[i]); }
    for (i = 0; i < 3; i++) rgb[i] = most < .3f ? .45f + rgb[i] : max(rgb[i] / most, .03f);     /* black shows as grey smoke and light */
}
static void unit(Cpu *c, Fn f, int mode) {
    int u, v, e, i, best = -1, k = 0; HdOp *o; u32 t = 0x49303c + 16 * EDI, q, two = 0; if (!live() || g_dead) { f(c); return; } e = find(ESI, &u, &v);
    if (e < 0 || hd_ent[e].kind || EDX != 32 || ECX != 32 || !check(e, ESI) || hd_img[e].bad) { hide(EBX, EAX, EDX, ECX, ESI, 1); f(c); return; }
    if (EDI < 8 && g_two[EDI]) two = g_pal[g_two[EDI]]; for (i = two ? 2 : 0; i < 4; i++) { int n; q = g_pal[M32(t + 4 * i) & 255]; n = (q & 255) * 3 + (q >> 8 & 255) * 6 + (q >> 16 & 255); if (n > best) { best = n; k = q; } }
    o = note(e, mode, EBX, EAX, 32, 32); if (!o) { f(c); return; } for (i = 0; i < 3; i++) { o->p[i] = (k >> 8 * i & 255) / 255.f; o->q[i] = two ? (two >> 8 * i & 255) / 255.f : o->p[i]; } { int P = paint_of(hd_ent[e].id, (int)EDI); if (P == -2) P = (k & 255) << 16 | (k & 0xff00) | (k >> 16 & 255); if (P >= 0) { o->mode |= M_PAINT; o->paint = (u32)P; } } fuse(o, g_model); both(c, f);
}
static void armour(int x, int y, int L, u32 src);
static void trim(int x, int y, u32 p, int r, int merc, int flip, u32 EDI_) {     /* the original art: the edge of a promoted unit in bronze, silver or gold */
    static u8 tone[4], dark[256], pale[256]; static u32 was; int i, j, k; u32 key = pal_hash() ^ 1; static const u8 rgb[4][3] = {{0, 0, 0}, {214, 130, 62}, {222, 230, 240}, {255, 204, 46}};
    if (key != was) { was = key; for (k = 1; k < 4 + 512; k++) { int q, z = 1 << 30, v = k - 4, w = v < 256 ? 0 : 45 + ((int)(g_pal[v - 256] & 255) * 3 + (int)(g_pal[v - 256] >> 8 & 255) * 6 + (int)(g_pal[v - 256] >> 16 & 255)) / 8, R = v > 255 ? min(w, 255) : v < 0 ? rgb[k][0] : (int)(g_pal[v] & 255) / 2, G = v > 255 ? min(w * 97 / 100, 248) : v < 0 ? rgb[k][1] : (int)(g_pal[v] >> 8 & 255) / 2, B = v > 255 ? min(w * 9 / 10, 232) : v < 0 ? rgb[k][2] : (int)(g_pal[v] >> 16 & 255) * 5 / 9, best = 0;
        for (q = 11; q < 246; q++) { u32 t = g_pal[q]; int a = (int)(t & 255) - R, b = (int)(t >> 8 & 255) - G, d = (int)(t >> 16 & 255) - B, n = a * a * 3 + b * b * 6 + d * d; if ((q >= 60 && q < 64) || (q >= 0xb6 && q <= 0xba)) continue; if (n < z) { z = n; best = q; } } if (v < 0) tone[k] = (u8)best; else if (v < 256) dark[v] = (u8)best; else pale[v - 256] = (u8)best; } }
    #define BODY(I, J) (M8(p + (J) * 32 + (I)) > 10 && M8(p + (J) * 32 + (I)) < 246)
    for (j = 0; j < 32; j++) for (i = 0; i < 32; i++) { int s = flip ? 31 - i : i, X = x + i, Y = y + j; u8 *o; if (X < 0 || Y < 0 || X >= g_w || Y >= GH || !BODY(s, j)) continue; o = MEM(M32(0x4585a4) + Y * g_w + X);
        if ((s > 0 && !M8(p + j * 32 + s - 1)) || (s < 31 && !M8(p + j * 32 + s + 1)) || (j > 0 && !M8(p + j * 32 - 32 + s)) || (j < 31 && !M8(p + j * 32 + 32 + s))) { if (r) { *o = tone[r]; continue; } } if (merc == 2) { u32 t = 0x49303c + 16 * (EDI_ & 7); if (*o != M8(t) && *o != M8(t + 4) && *o != M8(t + 8) && *o != M8(t + 12)) *o = pale[*o]; } else if (merc) *o = dark[*o]; }
}
static void army_(Cpu *c, Fn f, int mode) {           /* EDI: whose colours, and in War of Attrition from spy_draw how far a unit is improved, x 16, and its rank, x 64: steel takes the place of the darkest colours */
    static const u8 steel[3] = {193, 195, 197}; int i, n = (int)(EDI >> 4 & 3), r = (int)(EDI >> 6 & 3), at[3], L, x0 = (int)EBX, y0 = (int)EAX, was_n = hd_n, zeal = EDI < 512 && EDI & 256 && large_on(), merc = !zeal && r && (EDI & 15) > 3; u32 p0 = ESI; u32 di = EDI, t, was[3]; if (fort_houses && EDX == 32 && ECX == 32 && !(mode & M_FLIP) && (L = fort_tile((int)EBX, (int)EAX, at, 1)) != 0) { int x = (int)EBX, y = (int)EAX, m = hd_n; u32 p = ESI; g_model = 0; unit(c, f, mode | M_METAL * L | M_PLATE); if (!g_live || g_dead || hd_n == m) armour(x, y, L, p); return; } g_model = EDI < 512 && (EDI & 15) < 8 ? side_of((int)(EDI & 3), (EDI & 15) > 3, zeal, n) : 0; if (EDI > 511 || !(n | r | zeal) || (EDI & 15) > 7 || !large_on()) { unit(c, f, mode); return; }
    EDI &= 15; t = 0x49303c + 16 * EDI; for (i = 0; i < n; i++) { was[i] = M32(t + 4 * i); M32(t + 4 * i) = steel[i]; } unit(c, f, mode | M_METAL * n | M_RANK * r | (merc ? M_MERC : 0) | (zeal ? M_ROLE : 0)); for (i = 0; i < n; i++) M32(t + 4 * i) = was[i]; EDI = di; if ((r || zeal) && (!g_live || g_dead || hd_n == was_n)) trim(x0, y0, p0, r, zeal ? 2 : merc, mode & M_FLIP, di);
}
static void army(Cpu *c, Fn f, int mode) { u32 di = EDI; if (di < 1024 || di > 8191 || !large_on()) { army_(c, f, mode); return; } hd_role_now = (int)(di >> 10); EDI = di & 1023; army_(c, f, mode); hd_role_now = 0; if (EDI == (di & 1023)) EDI = di; }     /* x 1024: 1 a spy, 2 an envoy, 3 an assassin, 4 to 7 a leader (lead.c), who have models of their own */
ORIG(004487B7); void sign_draw(int player, int x, int y, int harmed);     /* src/sign.c */
void hd_sign(int x, int y, int h, int cell, int cells, float turn) { HdOp *o; if (!live() || g_dead || !hd_film[HD_SIGNS].used || !(o = note(HD_SIGNS, O_FILM, x, y, 32, h))) return; o->p[0] = (float)cell / cells; o->p[1] = 1.f / cells; o->p[2] = h / 32.f; o->q[0] = cosf(turn); o->q[1] = sinf(turn); }
void hd_dots(int x, int y, const u8 *px, int w, int h) {     /* the same in 8 bits, on the picture and on the forecast; 0: see-through */
    int i, j; u32 b = M32(0x4585a4); for (j = 0; j < h; j++) for (i = 0; i < w; i++) { int X = x + i + (int)((b - g_bb) % g_w), Y = y + j + (int)((b - g_bb) / g_w); if (!px[j * w + i] || X < 0 || Y < 0 || X >= g_w || Y >= GH) continue; M8(g_bb + Y * g_w + X) = px[j * w + i]; if (g_live && !g_dead) M8(g_fc + Y * g_w + X) = px[j * w + i]; }
}
static int sign(Cpu *c) {                             /* the head of the sign of an army: its own emblem in place of the picture */
    static u8 was[2][32 * 32]; int k, j, i, x = (int)EBX, y = (int)EAX, p = (int)(EDI & 15); u32 b = M32(0x4585a4), at, s; if (EDX != 32 || ECX != 32 || p > 3 || !large_on() || !(k = sign_tile(ESI))) return 0;
    if (k == 3) { ESI = M32(0x480208 + 4 * 5764); return 0; }     /* the foot of a damaged one, with pieces of the old emblem */
    at = b + y * g_w + x; s = g_live && !g_dead ? g_fc - g_bb : 0;
    #define IN_(I, J) (x + (I) >= 0 && y + (J) >= 0 && x + (I) < g_w && y + (J) < GH)
    for (j = 0; j < 32; j++) for (i = 0; i < 32; i++) if (IN_(i, j)) { was[0][j * 32 + i] = M8(at + j * g_w + i); if (s) was[1][j * 32 + i] = M8(at + s + j * g_w + i); }
    orig_004487B7(c); for (j = 0; j < 32; j++) for (i = 0; i < 32; i++) if (IN_(i, j)) { M8(at + j * g_w + i) = was[0][j * 32 + i]; if (s) M8(at + s + j * g_w + i) = was[1][j * 32 + i]; } sign_draw(p, x, y, k == 2); return 1;
}
HOOK(004487B7) { if (sign(c)) return; army(c, orig_004487B7, O_UNIT); }
HOOK(00448908) { army(c, orig_00448908, O_UNIT | M_FLIP); }
/* letters: which place of which font sheet a glyph of the game was cut from */
static struct { s16 x, y; } g_cut[6 * 256]; static int g_font; typedef struct { u32 p; int i; } Letter; static Letter g_letter[4096];
static const struct { u8 sheet, ink, rim; } g_fonts[6] = {{1, 224, 25}, {1, 224, 25}, {2, 212, 9}, {3, 223, 119}, {4, 242, 226}, {5, 19, 24}};
HOOK(0042D7B8) { g_font = EAX < 6 ? (int)EAX : 0; orig_0042D7B8(c); }
HOOK(0042D6B8) { int i = g_font * 256 + (EAX & 255); g_cut[i].x = (s16)EDX; g_cut[i].y = (s16)EBX; orig_0042D6B8(c); }
static u32 cell(int i) { u32 t = M32(0x4589fc + 4 * (i >> 8)); return t ? M32(t + 4 * (i & 255)) : 0; }
static int letter(u32 p, int *font) {                 /* entry in the pack, or -1; *font: font * 256 + letter */
    Letter *m = &g_letter[(p >> 2) * 2654435761u >> 20]; u32 r; int i, e; char n[12]; if (!p || !hd_file) return -1;
    if (m->p != p || !(r = cell(m->i)) || M32(r + 4) != p) { for (i = 0; i < 6 * 256; i++) if ((r = cell(i)) && M32(r + 4) == p) break; if (i == 6 * 256) return -1; m->p = p; m->i = i; }
    *font = m->i; sprintf(n, "FONT%d.PCX", g_fonts[m->i >> 8].sheet); e = by_name(n); return e >= 0 && hd_ent[e].w == 288 ? e : -1;     /* a wider one is from an older art.pack */
}
static void rgb3(u32 c, float *o) { int i; for (i = 0; i < 3; i++) o[i] = (c >> 8 * i & 255) / 255.f; }
static HdOp *ink(u32 p, int mode, int x, int y, int w, int h, u32 a, u32 b) {
    int i, e; HdOp *o; if (g_dead || (e = letter(p, &i)) < 0 || g_cut[i].x + w > hd_ent[e].w || g_cut[i].y + h > hd_ent[e].h || !(o = note(e, mode, x, y, w, h))) return NULL;
    if (mode == O_GLYPH) { a = g_pal[g_fonts[i >> 8].ink]; b = g_pal[g_fonts[i >> 8].rim]; } o->u = g_cut[i].x; o->v = g_cut[i].y; rgb3(a, o->p); rgb3(b, o->q); return o;
}
/* the minimap: drawn again from the map itself, four times as fine as the game's own */
static u32 *g_land; static int g_radar, g_rw, g_rh; static u32 g_rhash;
static u8 shade(int t) {                              /* the colour of a ground tile seen from far away: War of Attrition shows the land itself */
    static u8 mean[8192]; u32 p; int i, k, best = 1 << 30, s[3] = {0}; if (t == -2) { static u32 was; u32 h = pal_hash(); if (h != was) { was = h; memset(mean, 0, sizeof mean); } return 0; } if (t < 0 || t >= 8192 || !(p = M32(0x480208 + 4 * t))) return 0; if (mean[t]) return mean[t];
    for (i = 0; i < 1024; i++) for (k = 0; k < 3; k++) s[k] += g_pal[M8(p + i)] >> 8 * k & 255; for (i = 1; i < 256; i++) if (i < 0xb6 || i > 0xba) { int d = 0; for (k = 0; k < 3; k++) { int e = (int)(g_pal[i] >> 8 * k & 255) - s[k] / 1024; d += e * e; } if (d < best) { best = d; mean[t] = (u8)i; } } return mean[t];
}
static int g_row = -1, g_anew;                        /* the next row to draw; land has changed meanwhile */
static u8 spot(int x, int y) {                        /* the colour of a cell: the rules of 0x430810 */
    int mw = (int)M32(0x4585d4), i = y * mw + x, n = (int)M32(0x4586bc), k, q; u32 a = M32(0x4585e8) + 26 * i, bld = M32(0x4586b8), o; u8 b = M8(a), c = 0, seen = M8(M32(0x4585ec) + i); k = (s16)M16(a + 2);
    if ((b & 0x31) == 0x10 && k >= 0 && k < n && (o = intel_house(bld + 276 * k)) != 1) return o ? M8(0x4588b0 + 4 * (s16)M16(bld + 276 * k + 0x92)) : 0;     /* an enemy building: only when a spy has reported it */
    if (!seen) return 0; if (M8(M32(0x4585dc) + 8 * i + 7)) c = 0x0d; else if (b & 1) c = b & 2 ? 0xde : 0; else if (!(b & 0x10)) c = b & 0x80 ? 0x54 : 0; else if (!(b & 0x20) && k >= 0 && k < n) c = M8(0x4588b0 + 4 * (s16)M16(bld + 276 * k + 0x92));
    if (large_on() && !(b & 0x10)) { if (!c || c == 0xde) c = shade((int)M32(M32(0x4585dc) + 8 * i)); if ((q = claim_edge(x, y)) >= 0) c = M8(0x4588b0 + 4 * q); } return c;
}
static void land(int rows) {                          /* so many rows more, a few in every picture: the largest maps have a million cells */
    static u8 line[2][1024]; static int have[2]; int mw = (int)M32(0x4585d4), mh = (int)M32(0x4585d8), x, y, k;
    if (g_rw != (int)M32(0x4588f0) * HX || g_rh != (int)M32(0x4588f4) * HX || !g_land) { g_rw = (int)M32(0x4588f0) * HX; g_rh = (int)M32(0x4588f4) * HX; free(g_land); g_land = calloc(g_rw * g_rh + 1, 4); g_row = 0; rows = g_rh; }
    if (mw < 1 || mh < 1 || mw > 1024 || mh > 1024) return; if (g_row < 0) { if (!g_anew) return; g_row = g_anew = 0; } if (!g_row) shade(-2); have[0] = have[1] = -1;
    for (y = g_row; y < g_rh && y < g_row + rows; y++) { float fy = (y + .5f) * mh / g_rh - .5f; int cy = (int)floorf(fy), at[2]; fy -= cy;
        if (mw > g_rw) { for (x = 0; x < g_rw; x++) g_land[y * g_rw + x] = spot(min(x * mw / g_rw, mw - 1), min(y * mh / g_rh, mh - 1)) | 256 << 16; continue; }     /* more cells than points */
        for (k = 0; k < 2; k++) { int r = min(max(cy + k, 0), mh - 1); at[k] = r & 1; if (have[r & 1] != r) { have[r & 1] = r; for (x = 0; x < mw; x++) line[r & 1][x] = spot(x, r); } }
        for (x = 0; x < g_rw; x++) {                  /* each point takes the colour that is strongest among the four nearest fields: slanted edges instead of steps. Kept: that colour, the second one, and the share of the first */
            float fx = (x + .5f) * mw / g_rw - .5f, w[4], s1 = 0, s2 = 0; int cx = (int)floorf(fx); u8 c[4], a = 0, b = 0; fx -= cx;
            for (k = 0; k < 4; k++) { c[k] = line[at[k >> 1]][min(max(cx + (k & 1), 0), mw - 1)]; w[k] = (k & 1 ? fx : 1 - fx) * (k & 2 ? fy : 1 - fy); }
            for (k = 0; k < 4; k++) { float s = 0; int q; for (q = 0; q < k && c[q] != c[k]; q++); if (q < k) continue; for (; q < 4; q++) if (c[q] == c[k]) s += w[q]; if (s > s1) { s2 = s1; b = a; s1 = s; a = c[k]; } else if (s > s2) { s2 = s; b = c[k]; } }
            g_land[y * g_rw + x] = a | b << 8 | (u32)(min(.5f + (s1 - s2) * 1.5f, 1) * 256) << 16; } }
    g_row = y < g_rh ? y : -1; g_radar = 1;
}
static int radar(int x, int y, int w, int h) {        /* 1: hd_film[4] shows the minimap of now */
    HdFilm *f = &hd_film[HD_FILMS - 1]; int mw = (int)M32(0x4585d4), mh = (int)M32(0x4585d8), n = (int)M32(0x4585fc), i, j, k; u32 un = M32(0x4585f8), *o; const float R = 2.9f;
    if (!hd_file || w < 1 || h < 1 || mw < 1 || mh < 1) return 0; if (g_row >= 0 || g_anew || !g_land || g_rw != w * HX || g_rh != h * HX) land(24);
    if (f->fw != g_rw || f->fh != g_rh || !f->rgba) { free(f->rgba); f->rgba = malloc(4 * g_rw * g_rh); f->fw = g_rw; f->fh = g_rh; g_radar = 1; }
    f->x = x; f->y = y; f->w = w; f->h = h; f->used = 1; f->fresh = 0; if (!g_radar && g_rhash == g_hash) return 1; g_radar = 0; g_rhash = g_hash; f->upload = 1; o = (u32 *)f->rgba;
    for (i = 0; i < g_rw * g_rh; i++) { u32 l = g_land[i], p = g_pal[l & 255], q = g_pal[l >> 8 & 255], t = l >> 16; o[i] = t >= 256 ? p : 0xff000000u | (((p & 0xff00ff) * t + (q & 0xff00ff) * (256 - t)) >> 8 & 0xff00ff) | (((p & 0xff00) * t + (q & 0xff00) * (256 - t)) >> 8 & 0xff00); }
    for (k = 0; k < n; k++) { u32 u = un + 0x266 * k, c; int cx, cy, s; float px, py; if (M16(M32(u + 0x1c) + 0x10) || M8(u + 0x21c) & 2) continue; cx = (s16)M16(u + 0x222) / 32; cy = (s16)M16(u + 0x224) / 32; if (cx < 0 || cy < 0 || cx >= mw || cy >= mh || !(s = intel_sees((s16)M16(u + 0x212))) || (s == 1 && !M8(M32(0x4585ec) + mw * cy + cx))) continue;
        c = g_pal[M8(0x4588b0 + 4 * (s16)M16(u + 0x212))]; px = ((s16)M16(u + 0x222) / 32.f + .5f) * g_rw / mw; py = ((s16)M16(u + 0x224) / 32.f + .5f) * g_rh / mh;
        for (j = max((int)(py - R) - 1, 0); j <= py + R + 1 && j < g_rh; j++) for (i = max((int)(px - R) - 1, 0); i <= px + R + 1 && i < g_rw; i++) { float d = R - sqrtf((i + .5f - px) * (i + .5f - px) + (j + .5f - py) * (j + .5f - py)) + .5f; int s, a; u32 q = o[j * g_rw + i], z = 0xff000000u; if (d <= 0) continue; a = d >= 1 ? 256 : (int)(d * 256);
            for (s = 0; s < 24; s += 8) z |= (((q >> s & 255) * (256 - a) + (c >> s & 255) * a) >> 8) << s; o[j * g_rw + i] = z; } }
    return 1;
}
static void houses(void) {                            /* the same for the buildings in the game's own minimap */
    int x, y, rw = (int)M32(0x4588f0), rh = (int)M32(0x4588f4), mw = (int)M32(0x4585d4), mh = (int)M32(0x4585d8), k, s; shade(-2); for (y = 0; y < rh; y++) for (x = 0; x < rw; x++) { u32 a = M32(0x4585e8) + 26 * (mw * x / rw + y * mh / rh * mw), b; { u32 i = mw * x / rw + y * mh / rh * mw; u8 *o = MEM(M32(0x458860) + y * rw + x); if (M8(M32(0x4585ec) + i) && !(M8(a) & 0x10) && (!*o || *o == 0xde)) *o = shade((int)M32(M32(0x4585dc) + 8 * i)); } if ((M8(a) & 0x31) != 0x10 || (k = (s16)M16(a + 2)) < 0 || k >= (int)M32(0x4586bc)) continue; b = M32(0x4586b8) + 276 * k; if ((s = intel_house(b)) != 1) M8(M32(0x458860) + y * rw + x) = s ? M8(0x4588b0 + 4 * (s16)M16(b + 0x92)) : 0; }
}
HOOK(00430810) { double t = now_ms(), a; orig_00430810(c); a = now_ms(); if (large_on()) houses(); if (g_set[S_FILTER] == 4) g_anew = 1; else { free(g_land); g_land = NULL; } g_radar = 1; if (getenv("LEDWARS_SCRIPT") && now_ms() - t > 4) LOG("minimap: %.1f ms, the original %.1f", now_ms() - t, a - t); }
HOOK(00430984) {                                      /* the units on it; unlike the original in War of Attrition: an enemy only when a spy has reported on him */
    int i, x, y, s, rw = (int)M32(0x4588f0), rh = (int)M32(0x4588f4), mw = (int)M32(0x4585d4), mh = (int)M32(0x4585d8); g_radar = 1; if (!large_on() || rw < 1 || rh < 1) { orig_00430984(c); return; }
    for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; if (M16(M32(u + 0x1c) + 0x10) || M8(u + 0x21c) & 2 || !(s = intel_sees((s16)M16(u + 0x212)))) continue; x = (s16)M16(u + 0x222) / 32; y = (s16)M16(u + 0x224) / 32; if (x < 0 || y < 0 || x >= mw || y >= mh || (s == 1 && !M8(M32(0x4585ec) + mw * y + x))) continue; M8(M32(0x458864) + rh * y / mh * rw + rw * x / mw) = M8(0x4588b0 + 4 * (s16)M16(u + 0x212)); }
    RET(0);
}
static void rect(Cpu *c, Fn f, int mode, int x, int y, int w, int h, u32 p) {
    int u, v, e, i; HdOp *o; if (!live()) { f(c); return; }
    if (mode == O_RAW && !g_dead && w <= 32 && h <= 32 && ink(p, O_GLYPH, x, y, w, h, 0, 0)) { both(c, f); return; }
    if (mode == O_COPY && !g_dead && p == M32(0x458864) && w == (int)M32(0x4588f0) && radar(x, y, w, h) && note(HD_FILMS - 1, O_FILM, x, y, w, h)) { both(c, f); return; }
    e = find(p, &u, &v);
    if (e >= 0 && u + w <= hd_ent[e].w && v + h <= hd_ent[e].h) { if (mode == O_COPY && solid(x, y, w, h)) restart(1); if (!g_dead && check(e, hd_ent[e].kind == 2 ? p - v * hd_ent[e].w - u : p) && (mode == O_COPY || !hd_img[e].holes) && (o = note(e, mode, x, y, w, h))) { o->u = (s16)u; o->v = (s16)v; both(c, f); return; } }
    if (g_dead) { f(c); return; }
    for (i = 0; mode == O_COPY && i < HD_FILMS - 1; i++) if (hd_film[i].used && hd_film[i].w == w && hd_film[i].h == h && hd_film[i].x == x + (int)((M32(0x4585a4) - g_bb) % g_w) && hd_film[i].y == y && (o = note(i, O_FILM, x, y, w, h))) { hd_film[i].fresh = 0; both(c, f); return; }
    f(c); hide(x, y, w, h, p, mode != O_COPY);
}
/* fortified buildings, fort.c: the shader shows more steel on them; without HD art the same is done with the 256 colours */
static void armour(int x, int y, int L, u32 src) {     /* src: the picture of the building */
    static u8 map[4][256]; static u32 was; int i, j, k, v; u32 key = pal_hash() ^ 1;
    if (key != was) { was = key; for (k = 1; k < 4; k++) for (v = 0; v < 256; v++) { u32 t = g_pal[v]; int r = t & 255, g = t >> 8 & 255, b = t >> 16 & 255, l = min((r * 3 + g * 6 + b) * 13 / 100 + 12, 255), m = (40 + 9 * k) * (r - b > 105 ? 1 : 4) / 4, lr = l * (k == 3 ? 62 : 84) / 100, lg = l * (k == 3 ? 68 : 92) / 100, lb = l * (k == 3 ? 78 : 100) / 100, R = (r * (100 - m) + lr * m) / 100, G = (g * (100 - m) + lg * m) / 100, B = (b * (100 - m) + lb * m) / 100, q, z = 1 << 30;
        map[k][v] = (u8)v; if (g > max(r, b) + 12 || (v >= 0xb6 && v <= 0xba)) continue; for (q = 11; q < 246; q++) { int c0 = (int)(g_pal[q] & 255) - R, c1 = (int)(g_pal[q] >> 8 & 255) - G, c2 = (int)(g_pal[q] >> 16 & 255) - B, n = c0 * c0 * 3 + c1 * c1 * 6 + c2 * c2; if ((q >= 60 && q < 64) || (q >= 0xb6 && q <= 0xba)) continue; if (n < z) { z = n; map[k][v] = (u8)q; } } } }
    for (j = 0; j < 32; j++) for (i = 0; i < 32; i++) { int X = x + i, Y = y + j, q = M8(src + j * 32 + i); u8 *p; if (X < 0 || Y < 0 || X >= g_w || Y >= GH || q < 11 || q > 245) continue; p = MEM(M32(0x4585a4) + Y * g_w + X); *p = map[L][*p]; }
}
static void tile(Cpu *c, Fn f, int x, int y, int w, int h, u32 p) { rect(c, f, O_COPY, x, y, w, h, p); }
HOOK(004485B0) { tile(c, orig_004485B0, EBX, EAX, EDX, ECX, ESI); }
HOOK(00448A4D) { tile(c, orig_00448A4D, EBX, EAX, 32, 32, ESI); }
HOOK(0044869F) { rect(c, orig_0044869F, O_RAW, EBX, EAX, EDX, ECX, ESI); }
HOOK(00448726) { int x = EBX, y = EAX, w = EDX, h = ECX; u32 p = ESI, k = g_pal[EDI & 255]; if (live() && ink(p, O_INK, x, y, w, h, k, k)) { both(c, orig_00448726); return; } orig_00448726(c); if (live()) hide(x, y, w, h, p, 1); }     /* a letter in one colour */
static void black(Cpu *c, Fn f, int w, int h) {
    if (g_infog) { int x = EBX, y = EAX, x1 = min(x + w, g_w), j; x = max(x, 0); if (x1 > x) for (j = max(y, 0); j < y + h && j < GH; j++) memset(hd_fog + j * g_w + x, 255, x1 - x); both(c, f); return; }
    if (live() && note(-1, O_FILL, EBX, EAX, w, h)) both(c, f); else f(c); }
HOOK(00448633) { black(c, orig_00448633, EDX, ECX); }
HOOK(00448BA1) { black(c, orig_00448BA1, 32, 32); }
HOOK(004452F0) { Fit t; HdOp *o; if (!live() || g_dead || !(t = fit(M32(0x488258))).ok || !(o = note(-1, O_DIM, EAX, EBX, ECX, EDX))) { orig_004452F0(c); return; } o->p[0] = t.dark; o->p[1] = t.light; both(c, orig_004452F0); }     /* the dark box behind a hint */
/* ---- the outermost map cells ----
   They are blocked, never seen by a unit, and often hold leftovers of the map editor (green grass round a desert). The ground and the fog are drawn from a
   copy of the map in which each of them holds a tile that fits its neighbours, and is as visible as the cell inside of it. The copy is one cell larger on every side, so that
   the fog finds neighbours at the very edge too. The game's own map is only read; the four variables that lead to it are put back after each call. */
#define VIEW (FORECAST + 0x1000000u)                  /* w + 2 by h + 2 records of 8 bytes (tile to show, tile of the map), then as many bytes of fog */
#define CAND 36
#define MEMO 1024
typedef struct { int x, y, n, t[CAND], c[CAND]; u8 b[CAND]; } Spot; static u8 *g_side;
static const u8 *side(int t, int d) {                 /* the colours along one side of a tile (0 top, 1 bottom, 2 left, 3 right), a little blurred */
    u8 *o; u32 p, pal = M32(0x488254); int i, k, j, s; if (t < 0 || t >= IDS || !M32(0x480208 + 4 * t)) t = IDS; o = g_side + t * 385; if (o[384]) return o + 96 * d; o[384] = 1; if (t == IDS || !pal) return o + 96 * d;
    for (p = M32(0x480208 + 4 * t), s = 0; s < 4; s++) for (i = 0; i < 32; i++) for (k = 0; k < 3; k++) { int v = 0; for (j = -2; j <= 2; j++) { int q = min(max(i + j, 0), 31); v += M8(pal + 3 * M8(p + (s == 0 ? q : s == 1 ? 992 + q : s == 2 ? 32 * q : 32 * q + 31)) + k) & 63; } o[96 * s + 3 * i + k] = (u8)(v * 4 / 5); }
    return o + 96 * d;
}
static int seam(int a, int d, int b) {                /* how badly tile b fits on side d of tile a */
    const u8 *p = side(a, d), *q = side(b, d ^ 1); __m128i s = _mm_setzero_si128(); int i; for (i = 0; i < 96; i += 16) s = _mm_add_epi32(s, _mm_sad_epu8(_mm_loadu_si128((const __m128i *)(p + i)), _mm_loadu_si128((const __m128i *)(q + i)))); return _mm_cvtsi128_si32(s) + _mm_extract_epi16(s, 4);
}
static int way(int dx, int dy) { return dy < 0 ? 0 : dy > 0 ? 1 : dx < 0 ? 2 : 3; }
static void choose(int w, int h, u32 cells) {         /* once per map: go round the edge and take the row of tiles with the best seams. Choices: the map's own tile, the tile inside, what lies beside that tile elsewhere on this map, and the ten tiles of this map with the best seam */
    int n = 2 * (w + h) - 4, i, j, k, a, x, y, na = 0, nk = 0; Spot o, *p = calloc(n, sizeof *p); u16 *cnt = calloc(IDS, 2); int *seen = malloc(IDS * 2 * sizeof(int)), *all = seen + IDS; g_side = calloc(IDS + 1, 385); Spot *kept = malloc(MEMO * sizeof *kept); u16 *memo = calloc(IDS * 4, 2);     /* the choices beside a tile are the same all along the edge */
#define TILE(x, y) (int)M32(cells + 8 * ((y) * w + (x)))
    if (p && cnt && seen && g_side) for (y = 1; y < h - 1; y++) for (x = 1; x < w - 1; x++) if ((k = TILE(x, y)) >= 0 && k < IDS && !cnt[k]) { cnt[k] = 1; all[na++] = k; }
    for (i = 0; p && cnt && seen && g_side && i < n; i++) { Spot *s = &p[i], *l = s - 1; int dx, dy, m;
        x = s->x = i < w ? i : i < w + h - 1 ? w - 1 : i < 2 * w + h - 2 ? 2 * w + h - 3 - i : 0; y = s->y = i < w ? 0 : i < w + h - 1 ? i - w + 1 : i < 2 * w + h - 2 ? h - 1 : n - i;
        dx = (x == w - 1) - !x; dy = (y == h - 1) - !y; m = TILE(x - dx, y - dy); if (!i) { s->t[0] = m; s->n = 1; continue; }
        if (dx && dy) { s->t[1] = m; s->n = 2; } else { int b, ns = 0, sum = 1, d = way(dx, dy); if (kept && memo && m >= 0 && m < IDS && memo[m * 4 + d]) { o = kept[memo[m * 4 + d] - 1]; goto same; } memset(cnt, 0, IDS * 2); o.t[1] = m; o.n = 2;
            for (b = max(1, 1 - dy); b < h - 1 - max(dy, 0); b++) for (a = max(1, 1 - dx); a < w - 1 - max(dx, 0); a++) if (TILE(a, b) == m && (k = TILE(a + dx, b + dy)) >= 0 && k < IDS) { sum++; if (!cnt[k]++) seen[ns++] = k; }
            o.c[1] = (int)(192 * logf(sum / (m >= 0 && m < IDS && cnt[m] ? cnt[m] : .15f)));     /* the rarer, the worse: no rows of stones and bushes */
            while (o.n < CAND - 10) { for (j = k = 0; k < ns; k++) if (cnt[seen[k]] > (j ? cnt[j] : 0) && seen[k] != m) j = seen[k]; if (!j) break; o.t[o.n] = j; o.c[o.n++] = (int)(192 * logf((float)sum / cnt[j])); cnt[j] = 0; }
            for (a = o.n, k = 0; k < na; k++) { int q = seam(m, d, all[k]); if (o.n < a + 10) j = o.n++; else { for (j = b = a; b < a + 10; b++) if (o.c[b] > o.c[j]) j = b; if (o.c[j] <= q) continue; } o.t[j] = all[k]; o.c[j] = q; }
            for (k = a; k < o.n; k++) o.c[k] = (int)(192 * logf(sum / .15f));
            for (k = 1; k < o.n; k++) o.c[k] += seam(m, d, o.t[k]);
            if (kept && memo && m >= 0 && m < IDS && nk < MEMO) { kept[nk++] = o; memo[m * 4 + d] = (u16)nk; }
        same: memcpy(s->t + 1, o.t + 1, sizeof o.t - 4); memcpy(s->c + 1, o.c + 1, sizeof o.c - 4); s->n = o.n; }
        s->t[0] = TILE(x, y); if (!dx || !dy) s->c[0] = seam(m, way(dx, dy), s->t[0]);
        s->c[0] -= 384;                               /* many edges are fine as they are */
        for (j = 1, k = 0; j < l->n; j++) if (l->c[j] < l->c[k]) k = j;
        for (a = k, k = 0; k < s->n; k++) { int d = way(x - l->x, y - l->y), best = l->c[a] + seam(l->t[a], d, s->t[k]), q; s->b[k] = (u8)a; for (j = 0; j < l->n; j++) if (l->c[j] < best && (q = l->c[j] + seam(l->t[j], d, s->t[k])) < best) { best = q; s->b[k] = (u8)j; } s->c[k] += best; } }
    if (i == n) { for (k = j = 0; j < p[n - 1].n; j++) if (p[n - 1].c[j] + seam(p[n - 1].t[j], 0, p[0].t[0]) < p[n - 1].c[k] + seam(p[n - 1].t[k], 0, p[0].t[0])) k = j;
        for (i = n - 1; i >= 0; k = p[i--].b[k]) M32(VIEW + 8 * ((p[i].y + 1) * (w + 2) + p[i].x + 1)) = p[i].t[k]; }
    free(p); free(cnt); free(seen); free(kept); free(memo); free(g_side); g_side = NULL;
}
static void edged(Cpu *c, Fn f) {                     /* EAX, EDX: the camera */
    static int vw, vh; static u32 vc, vt; int w = (int)M32(0x4585d4), h = (int)M32(0x4585d8), x = (int)EAX / 32, y = (int)EDX / 32, fresh = 0, known; u32 cells = M32(0x4585dc), fog = M32(0x4585ec), v = VIEW, z, t = M32(0x4585cc);
    known = vc == cells && vw == w && vh == h && t >= vt; vt = t;     /* a new mission: make the copy at once, in the pause of its start */
    if (w < 4 || h < 4 || w > 1024 || h > 1024 || !cells || !fog || (known && x > 1 && y > 1 && (int)(EAX + M32(0x45859c) - 1) / 32 < w - 2 && (int)(EDX + M32(0x4585a0) - 1) / 32 < h - 2)) { f(c); return; }
    z = (w + 2) * (h + 2); if (vw != w || vh != h) { vw = vh = 0; if (!VirtualAlloc(MEM(VIEW), z * 9, MEM_COMMIT, PAGE_READWRITE)) { f(c); return; } vw = w; vh = h; } if (!known) fresh = 1;
    for (y = 0; y < h; y++) for (v = VIEW + 8 * ((y + 1) * (w + 2) + 1), x = 0; x < w; x++, v += 8) { t = M32(cells + 8 * (y * w + x)); if (M32(v + 4) != t || fresh) { M32(v) = M32(v + 4) = t; } }
    if (fresh) choose(w, h, cells); vc = cells;
    for (y = 0; y < h + 2; y++) { u8 *o = MEM(VIEW + z * 8 + y * (w + 2)); memcpy(o + 2, MEM(fog + min(max(y - 1, 1), h - 2) * w + 1), w - 2); o[0] = o[1] = o[2]; o[w + 1] = o[w] = o[w - 1]; }
    M32(0x4585d4) = w + 2; M32(0x4585d8) = h + 2; M32(0x4585dc) = VIEW; M32(0x4585ec) = VIEW + z * 8; EAX += 32; EDX += 32; f(c); M32(0x4585d4) = w; M32(0x4585d8) = h; M32(0x4585dc) = cells; M32(0x4585ec) = fog;
}
/* whole frames */
HOOK(004164D0) { if (live()) restart(0); fort_ground((int)EAX, (int)EDX); edged(c, orig_004164D0); }     /* the ground is the first thing of a mission frame */
HOOK(004334F8) { HdOp *o; if (!live() || M32(0x4585a4) != g_bb || !(o = note(-1, O_FOG, 0, 0, g_w, GH))) { edged(c, orig_004334F8); return; } memset(hd_fog, 0, g_w * GH); g_infog = 1; edged(c, orig_004334F8); g_infog = 0; }     /* collected into one mask: its edge is smooth across the tiles */
static void backdrop(u32 p) {                         /* briefing and credits copy their picture without a blitter */
    int u, v, e, o = (g_w - GW) / 2, j; if (!p || !live() || M32(0x4585a4) != g_bb) return; e = find(p, &u, &v); if (e < 0 || u || v || hd_ent[e].w != GW || hd_ent[e].h != GH) { g_dead = 1; return; }
    restart(0); if (o) { memset(MEM(g_bb), 0, g_w * GH); memset(MEM(g_fc), 0, g_w * GH); note(-1, O_FILL, 0, 0, g_w, GH); } for (j = 0; j < GH; j++) memcpy(MEM(g_fc + j * g_w + o), MEM(p + j * GW), GW); if (!check(e, p) || !note(e, O_COPY, o, 0, GW, GH)) g_dead = 1;
}
HOOK(00433F54) { int on = M32(0x458adc) && !M32(0x458920); wide_update(); if (on) backdrop(M32(0x4884a0)); else hd_frame(); page(c, orig_00433F54, on ? 1 : 0, M32(0x4884a0)); }
HOOK(0040C354) { int on = M32(0x457e84) != 0; wide_update(); if (on) backdrop(M32(0x45c0d0)); else hd_frame(); page(c, orig_0040C354, on ? 3 : 0, M32(0x45c0d0)); }
HOOK(004144C8) { int on = M32(0x4583e8) != 0; wide_update(); if (on && g_w > GW && live()) { restart(0); memset(MEM(g_bb), 0, g_w * GH); memset(MEM(g_fc), 0, g_w * GH); note(-1, O_FILL, 0, 0, g_w, GH); } page(c, orig_004144C8, on ? 2 : 0, M32(0x4583e0)); }
HOOK(00418D14) {                                      /* load a .PCX: EAX name, EDX and EBX get the size */
    char n[32], *p, *s = (char *)MEM(EAX); int i; u32 ew = EDX, eh = EBX; for (p = s; *p; p++) if (*p == '\\' || *p == '/') s = p + 1; strncpy(n, s, 31); n[31] = 0; orig_00418D14(c); if (!EAX || M32(ew) < 1 || M32(ew) > 1024 || M32(eh) < 1 || M32(eh) > 1024) return;
    for (i = 0; i < 16; i++) if (g_pcx[i].p == EAX) g_pcx[i].p = 0; for (i = 0; i < 15 && g_pcx[i].p; i++); if (i == 15) memmove(g_pcx, g_pcx + 1, 15 * sizeof *g_pcx);
    g_pcx[i].p = EAX; g_pcx[i].w = M32(ew); g_pcx[i].h = M32(eh); g_pcx[i].e = -2; strcpy(g_pcx[i].name, n); g_pcx[i].sum = sample(EAX, g_pcx[i].w * g_pcx[i].h);
}

/* ---- films ---- */
void video_film(int x, int y, int w, int h, const u32 *rgba, int fw, int fh) {     /* show this picture for the film that covers x, y, w, h. Call it after each film frame, before it is presented; rgba NULL: the film is over */
    int i, k = -1; HdFilm *f; for (i = 0; i < HD_FILMS - 1; i++) { if (hd_film[i].used && hd_film[i].x == x && hd_film[i].y == y) { k = i; break; } if (!hd_film[i].used && k < 0) k = i; } if (k < 0) return; f = &hd_film[k];
    if (!rgba || w < 1 || h < 1 || fw < 1 || fh < 1) { if (f->used && f->x == x && f->y == y) { f->used = 0; free(f->want); free(f->rgba); f->want = f->rgba = NULL; } return; }
    if (!f->used || f->fw != fw || f->fh != fh || f->w != w || f->h != h) { free(f->rgba); free(f->want); f->rgba = malloc((size_t)fw * fh * 4); f->want = malloc(w * h); f->used = 1; f->direct = 0; }
    f->x = x; f->y = y; f->w = w; f->h = h; f->fw = fw; f->fh = fh; memcpy(f->rgba, rgba, (size_t)fw * fh * 4); f->fresh = f->upload = 1;
}

/* ---- our own settings pages ---- */
u8 *hd_shadow(int x, int y) { return g_live && !g_dead ? (u8 *)MEM(g_fc) + y * g_w + x : NULL; }
static HdOp *put(int img, int mode, int x, int y, int w, int h) { u32 b = M32(0x4585a4); HdOp *o; if (!live() || g_dead) return NULL; M32(0x4585a4) = g_bb; o = note(img, mode, x, y, w, h); M32(0x4585a4) = b; return o; }
u8 *hd_role(int x, int y, int role) { return put(-1, O_SOLID | M_PLATE | M_ROLE | (role > 5 ? M_METAL * 3 | M_RANK * (role - 6) : role > 4 ? M_MERC : M_RANK * (role - 1)), x, y, 12, 13) ? hd_shadow(0, 0) : NULL; }
u8 *hd_tech(int x, int y, int level) { return put(-1, O_SOLID | M_PLATE | M_ROLE | M_MERC | M_RANK * level, x, y, 12, 13) ? hd_shadow(0, 0) : NULL; }     /* an upgraded vehicle: a cogwheel and one to three lamps */
u8 *hd_wall(int x, int y, int level) { return put(-1, O_SOLID | M_PLATE | M_ROLE | M_MERC | M_METAL | M_RANK * level, x, y, 12, 13) ? hd_shadow(0, 0) : NULL; }     /* a fortified building or turret: a battlement and one to three lamps */
u8 *hd_flame(int x, int y, int lit) { return put(-1, O_SOLID | M_PLATE | M_ROLE | M_METAL * (lit ? 1 : 2), x, y, 12, 13) ? hd_shadow(0, 0) : NULL; }     /* a zealot: a flame, or its ashes when he has lost his faith */
u8 *hd_badge(int x, int y, int rank, int merc) { return put(-1, O_SOLID | M_PLATE | M_RANK * rank | (merc & 1 ? M_MERC : 0) | (merc & 2 ? M_METAL : 0), x, y, 12, 13) ? hd_shadow(0, 0) : NULL; }
u8 *hd_solid(int x, int y, int w, int h, u32 rgb) { HdOp *o = put(-1, O_SOLID, x, y, w, h); if (!o) return NULL; rgb3(rgb, o->p); return hd_shadow(0, 0); }
u8 *hd_letter(u32 g, int x, int y, const u32 *rgb, int n) {     /* rgb: one colour, or n for the rows from the top */
    int w = M16(g), h = M16(g + 2), j, e, i; HdOp *o; if (!live() || g_dead || (e = letter(M32(g + 4), &i)) < 0) return NULL;
    for (j = 0; j < (n > 1 ? h : 1); j++) { u32 a = rgb[min(j, n - 1)]; int k; if (!(o = put(e, O_INK, x, y + j, w, n > 1 ? 1 : h))) return NULL; o->u = g_cut[i].x; o->v = (s16)(g_cut[i].y + j); rgb3(a, o->p); rgb3(a, o->q);
        if (n > 1) { float t[3]; rgb3(rgb[min(max(j - 1, 0), n - 1)], t); for (k = 0; k < 3; k++) o->p[k] = (o->p[k] + t[k]) / 2; rgb3(rgb[min(j + 1, n - 1)], t); for (k = 0; k < 3; k++) o->q[k] = (o->q[k] + t[k]) / 2; } }
    return hd_shadow(0, 0);
}
u8 *hd_piece(u32 p, int x, int y, int w, int h, int flip) {
    int u, v, e; HdOp *o; if (!live() || g_dead || (e = find(p, &u, &v)) < 0 || hd_ent[e].kind != 2 || u + w > hd_ent[e].w || v + h > hd_ent[e].h || !check(e, p - v * hd_ent[e].w - u) || !(o = put(e, O_RAW | flip, x, y, w, h))) return NULL; o->u = (s16)u; o->v = (s16)v; return hd_shadow(0, 0);
}
u8 *hd_picture(int slot, int x, int y, int w, int h, const u8 *rgba, int fw, int fh) {     /* shown the way films are, from the last places, which films hardly ever need */
    static const u8 *was[2]; int i = HD_FILMS - 2 - slot; HdFilm *f = &hd_film[i]; if (f->used && f->direct != 2) return NULL;
    if (!rgba) { if (f->used) { f->used = 0; free(f->rgba); f->rgba = NULL; } return NULL; } if (!hd_file) return NULL;
    if (!f->used || was[slot] != rgba || f->fw != fw || f->fh != fh) { free(f->rgba); if ((f->rgba = malloc((size_t)fw * fh * 4)) == NULL) { f->used = 0; return NULL; } memcpy(f->rgba, rgba, (size_t)fw * fh * 4); was[slot] = rgba; f->fw = fw; f->fh = fh; f->used = f->upload = 1; f->direct = 2; f->fresh = 0; }
    f->x = x; f->y = y; f->w = w; f->h = h; return put(i, O_FILM, x, y, w, h) ? hd_shadow(0, 0) : NULL;
}
void hd_begin(void) { if (live()) restart(0); }       /* a new frame of our own */
static HdOp *g_kop; static int g_kn; static u8 *g_kf; static float g_kg[3];
void hd_drop(void) { free(g_kop); free(g_kf); g_kop = NULL; g_kf = NULL; g_kn = 0; }
void hd_keep(void) {                                  /* remember the picture on the screen: the settings pages of the title show it dimmed */
    int i; hd_drop(); if (g_set[S_FILTER] != 4 || !g_live || g_dead || !hd_n) return; for (i = 0; i < hd_n; i++) if ((hd_op[i].mode & 15) == O_FILM && hd_op[i].img != HD_SIGNS) return;     /* films go on */
    g_kn = hd_n; g_kop = malloc(hd_n * sizeof *g_kop); memcpy(g_kop, hd_op, hd_n * sizeof *g_kop); g_kf = malloc(g_w * GH); for (i = 0; i < g_w * GH; i++) g_kf[i] = !hd_mask[i]; memcpy(g_kg, hd_gain, sizeof g_kg);
}
void hd_back(const u8 *back) {                        /* a new frame that starts with it */
    int i; u8 *f; HdOp *o; if (!live()) return; restart(0); if (!g_kn) return; f = MEM(g_fc); memcpy(hd_op, g_kop, g_kn * sizeof *g_kop); hd_n = g_kn; for (i = 0; i < g_w * GH; i++) f[i] = g_kf[i] ? back[i] : (u8)~back[i];
    if ((o = put(-1, O_DIM, 0, 0, g_w, GH))) o->p[0] = 1 - .5f * g_kg[1] / max(hd_gain[1], .1f);
}
static u8 g_top[GWMAX * 64];
int hd_mark(void) { if (!g_live || g_dead || !hd_n) return -1; memcpy(g_top, MEM(g_fc), g_w * 64); return hd_n; }     /* what is drawn from here on is for one showing only; it stays in the top 64 rows */
void hd_unmark(int m) { if (m < 0 || g_dead) return; hd_n = m; memcpy(MEM(g_fc), g_top, g_w * 64); }

/* ---- the finished frame ---- */
static int alone(void) {                              /* single matching pixels among others are chance: leave them to the filter too. Returns the number of filter pixels */
    static u8 t[GWMAX * GH]; int x, y, n = 0, k_ = -1; const __m128i one = _mm_set1_epi8(1), six = _mm_set1_epi8(5), z = _mm_setzero_si128(); static u8 any[GH + 2];
    for (y = 0; y < GH; y++) { __m128i s = z; for (x = 0; x < g_w; x += 16) s = _mm_or_si128(s, _mm_loadu_si128((const __m128i *)(hd_mask + y * g_w + x))); if ((any[y + 1] = _mm_movemask_epi8(_mm_cmpeq_epi8(s, z)) != 0xffff)) k_ = y; }
    if (k_ < 0) return 0; memcpy(t, hd_mask, g_w * GH);     /* most rows are all ours */
    for (y = 1; y < GH - 1; y++) if (any[y] | any[y + 1] | any[y + 2]) for (x = 0; x < g_w; x += 16) { u8 *o = hd_mask + y * g_w + x; const u8 *m = t + y * g_w + x; __m128i s = z; int k;
        if (_mm_movemask_epi8(_mm_cmpeq_epi8(_mm_loadu_si128((const __m128i *)m), z)) == 0) continue;
        for (k = -1; k <= 1; k++) { const u8 *r = m + k * g_w; s = _mm_add_epi8(s, _mm_and_si128(_mm_loadu_si128((const __m128i *)(r - 1)), one)); s = _mm_add_epi8(s, _mm_and_si128(_mm_loadu_si128((const __m128i *)r), one)); s = _mm_add_epi8(s, _mm_and_si128(_mm_loadu_si128((const __m128i *)(r + 1)), one)); }
        _mm_storeu_si128((__m128i *)o, _mm_or_si128(_mm_loadu_si128((const __m128i *)m), _mm_cmpgt_epi8(s, six))); }
    for (x = 0; x < g_w * GH; x += 16) n += (int)_mm_cvtsi128_si32(_mm_sad_epu8(_mm_and_si128(_mm_loadu_si128((const __m128i *)(hd_mask + x)), one), z)) + _mm_extract_epi16(_mm_sad_epu8(_mm_and_si128(_mm_loadu_si128((const __m128i *)(hd_mask + x)), one), z), 4); return n;
}
int hd_compose(const u8 *px, const u32 *pal) {
    int i, j, n = g_w * GH, d; double t = now_ms(); u8 *f; const __m128i one = _mm_set1_epi8(-1); (void)pal; if (!live()) return 0; f = MEM(g_fc);
    for (d = i = 0; i < HD_FILMS; i++) if (hd_film[i].used && hd_film[i].fresh) d = 1;
    if (d) { if (!g_dead && hd_n && (hd_op[0].mode & 15) == O_COPY) d = 0; else { hd_n = 0; g_dead = 0; g_hash = pal_hash(); for (i = 0; i < n; i++) f[i] = (u8)~px[i];     /* a film written straight to the screen */
        for (i = 0; i < HD_FILMS; i++) { HdFilm *q = &hd_film[i]; if (!q->used || !q->fresh || q->x < 0 || q->y < 0 || q->x + q->w > g_w || q->y + q->h > GH) continue; q->fresh = 0; for (j = 0; j < q->h; j++) memcpy(f + (q->y + j) * g_w + q->x, px + (q->y + j) * g_w + q->x, q->w); { u32 b = M32(0x4585a4); M32(0x4585a4) = g_bb; note(i, O_FILM, q->x, q->y, q->w, q->h); M32(0x4585a4) = b; } } } }
    if (g_dead || !hd_n) return 0; for (i = 0; i < hd_n && (hd_op[i].mode & 15) == O_FILM; i++); if (i < hd_n && g_hash != pal_hash()) return 0;     /* colours changed since: only the filter is right until the next frame */
    for (i = 0; i < n; i += 16) _mm_storeu_si128((__m128i *)(hd_mask + i), _mm_xor_si128(_mm_cmpeq_epi8(_mm_loadu_si128((const __m128i *)(px + i)), _mm_loadu_si128((const __m128i *)(f + i))), one));
    for (i = 0; i < g_ncover; i++) for (j = max(g_cover[i].y, 0); j < g_cover[i].y + g_cover[i].h && j < GH; j++) { int a = max(g_cover[i].x, 0), b = min(g_cover[i].x + g_cover[i].w, g_w); if (b > a) memset(hd_mask + j * g_w + a, 255, b - a); }
    g_shown = 1; hd_left = alone(); hd_cpu = now_ms() - t; return 1;
}
