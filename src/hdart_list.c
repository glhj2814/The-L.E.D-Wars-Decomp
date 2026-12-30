/* HD art: what every renderer needs to draw the notes of hdart.c: places for the pictures in the texture pages, and the lists for the graphics card. */
#include "hdart.h"
#include <math.h>
static int g_shelfx, g_shelfy, g_shelfh, g_shelfp;
int hd_place(HdImg *g, int w, int h, int pages, int (*grow)(int n)) {            /* rows of pictures, first fit */
    if (HX & 3) { w = (w + 3) & ~3; h = (h + 3) & ~3; }     /* places are whole blocks of 4 x 4 HD pixels */
    if (g_shelfx + w > HD_PAGE) { g_shelfx = 0; g_shelfy += g_shelfh; g_shelfh = 0; }
    if (h > g_shelfh && g_shelfh && g_shelfx + w <= HD_PAGE) { g_shelfx = 0; g_shelfy += g_shelfh; g_shelfh = 0; }
    if (g_shelfy + h > HD_PAGE) { g_shelfx = g_shelfy = g_shelfh = 0; g_shelfp++; }
    if (g_shelfp >= pages && (g_shelfp >= HD_MAXPAGE || !grow(pages ? min(pages + 2, HD_MAXPAGE) : 1))) return 0;
    g->page = (s16)g_shelfp; g->x = (s16)g_shelfx; g->y = (s16)g_shelfy; g_shelfx += w; g_shelfh = max(g_shelfh, h); return 1;
}
int hd_load_all(int (*load)(int i)) {
    int i, again; for (again = 0; again < 2; again++) { for (i = 0; i < hd_n; i++) if (HAS_IMG(hd_op[i].mode) && !load(hd_op[i].img)) break; if (i == hd_n) return 1;
        LOG("hd art: pages full, starting over"); hd_forget(); g_shelfx = g_shelfy = g_shelfh = g_shelfp = 0; } return 0;
}
static void glow(int e, float *o) {                   /* what a picture shines with: the colour of its hot parts, and how much of it is hot */
    const HdEnt *t = &hd_ent[e]; const u8 *b = hd_file + t->col; int i, k, n = (int)(HD_SIZE(t) / 16), all = 0, hot = 0, pale = 0; float s[3] = {0}; o[3] = 0; if (t->w * t->h > 256 * 256) return;
    for (i = 0; i < n; i++, b += 16) { if (b[0] + b[1] < 200) continue; all++; for (k = 0; k < 2; k++) { int c = b[8 + 2 * k] | b[9 + 2 * k] << 8, R = (c >> 11) * 8, G = (c >> 5 & 63) * 4, B = (c & 31) * 8; if (R > 110 && G > 110 && B > 80 && max(R, G) - B < 60) pale++; if (R > 170 && G > 70 && R * 2 > B * 3 && R + G > 270) { hot++; s[0] += R; s[1] += G; s[2] += B; } } }
    if (pale > all) o[3] = -1; if (hot * 16 < 8 * HX * HX || hot * 4 < all) return;     /* -1: smoke and dust, never lit */ for (k = 0; k < 3; k++) o[k] = s[k] / hot / 255; o[3] = min(1.f, .35f + hot * 16 / (260.f * HX * HX));
}
static const float *shine(int e) {                    /* the same, remembered */
    static struct { u8 known; float c[4]; } *g; static int room; static const HdEnt *of; static const float none[4]; if (of != hd_ent) { of = hd_ent; free(g); g = NULL; room = 0; }
    if (hd_ent[e].kind != 1) return none; if (e >= room) { int r = e + 256; void *q = realloc(g, r * sizeof *g); if (!q) return none; g = q; memset(g + room, 0, (r - room) * sizeof *g); room = r; }
    if (!g[e].known) { g[e].known = 1; glow(e, g[e].c); } return g[e].c;
}
static u8 *whole(const char *n, int *size) { FILE *f = file_open(n); u8 *d = NULL; if (!f) return NULL; fseek(f, 0, SEEK_END); *size = ftell(f); rewind(f); if ((d = malloc(*size + 1)) && fread(d, 1, *size, f) != (size_t)*size) { free(d); d = NULL; } fclose(f); return d; }
int hd_made(int id) {                                 /* from the game's lists of units, buildings and tile groups; the same rules as looks() and MADE_OF in tools/hdart/make_art.py */
    static u8 made[8192]; static int done; if (!done) { int gz = 0, z, at[2048], kind[2048] = {0}, n = 0, i, j, k, l, p = 4, side, pass; u8 *g = whole("static\\groups.000", &gz), *d; done = 1;
#define I16(o) ((int)*(s16 *)(d + p + (o)))
        if (g) { n = min(*(int *)g, 2048); for (i = 0; i < n && p + 4 <= gz; i++) { at[i] = p; side = *(int *)(g + p); p += 4; for (j = 0; j < side * side && p + 4 <= gz; j++) p += 4 + 8 * g[p]; } n = i; }
        for (pass = 0; g && pass < 2; pass++) { static const char *const steel[] = {"Cannon Tower", "SSSAM", "Cannon Turret", "Rocket tower", "Ledus logo", "Research centre", "Radar", "Oil platform", "Oil refinery", "Oil drill", "Ship Yard", "Repair centre", "Refinery", "Storage facility", "Seed Factory", "Advanced vehicul"};
            if (!(d = whole(pass ? "static\\building.000" : "static\\unit.000", &z))) continue; k = *(int *)d;
            for (p = 4, i = 0; i < k && p + (pass ? 0x114 : 0x2b2) <= z; i++) { char name[17] = ""; int m = pass ? 5 : I16(0x14) == 1 ? 1 : 2; memcpy(name, d + p, 16); for (j = 0; j < 16; j++) if (!strcmp(name, steel[j])) m = 6; if (!strcmp(name, "Barracks") || !strcmp(name, "Civilian buildin")) m = 3; if (!strcmp(name, "Quantum plant")) m = 4;
                for (j = 0; j < (pass ? 20 : 160); j++) { l = I16((pass ? 0x24 : 0x22) + 2 * j); if (l >= 0 && l < n) kind[l] = m; } p += pass ? 0x114 + 4 * I16(0x7a) + 2 * I16(0x98) + 2 * I16(0xbc) + 2 * I16(0xc2) : 0x2b2 + 2 * I16(0x1f6) + 2 * I16(0x1fe); }
            LOG("hd art: %d of %d entries in %s", i, k, pass ? "building.000" : "unit.000"); free(d); }
        for (i = 0; i < n; i++) if (kind[i]) { p = at[i]; side = *(int *)(g + p); p += 4; for (j = 0; j < side * side; j++) { k = g[p]; p += 4; for (l = 0; l < k; l++, p += 8) { int t = *(int *)(g + p); if (t >= 0 && t < 8192) made[t] = (u8)kind[i]; } } } free(g); }
    return id >= 0 && id < 8192 ? made[id] : 0;
}
static int flat(HdEnt *e) { int m = e->kind || e->flags & E_MODERN ? 0 : hd_made(e->id); return m ? m : e->kind == 1 && ((e->w <= 24 && e->h <= 24) || (e->id >= 27 && e->id <= 34) || e->id == 59) ? 7 : 0; }     /* 7: LED plants and craters lie on the ground */
int hd_instances(HdInst *o) {                        /* room for HD_MAXOP + 1 + HD_LIGHTS; returns how many */
    int i, lit = HD_LOOK > 0 && playing(); for (i = 0; i < hd_n; i++) { HdOp *p = &hd_op[i]; HdInst t = {(float)p->x, (float)p->y, (float)p->w, (float)p->h, (float)p->u, (float)p->v}; t.mode = p->mode; memcpy(t.p, p->p, 12); memcpy(t.q, p->q, 12); if (p->mode & M_PAINT) t.p[3] = (float)p->paint;
        if (HAS_IMG(p->mode)) { HdImg *g = &hd_img[p->img]; HdEnt *e = &hd_ent[p->img]; t.ax = g->x; t.ay = g->y; t.page = g->page; t.iw = e->w; t.ih = e->h; if (e->mask) t.mode |= M_MASK; if (e->flags & E_MODERN) t.mode |= M_NEW; if (g->has) t.mode |= M_AUX; if (g->has == 2) t.mode |= M_BLINK; if (lit && e->kind < 2 && (p->mode & 15) <= O_BLEND && ((p->mode & 15) == O_UNIT || shine(p->img)[3] == 0)) t.mode |= M_LIT | flat(e) << 18; if (lit && e->kind == 1 && e->id >= 73 && e->id <= 76) { double T = fmod(now_ms() / 1000, 600), X = p->x + (int)M32(0x458484), Y = p->y + (int)M32(0x458488), a = T * 1.1 + X * .008 + Y * .014; t.mode |= M_SWAY; t.q[0] = (float)((2.6 * sin(a) + 1.4 * sin(a * 2.7 + X * .05) + 2.2 * sin(a * .37)) * min(HD_LOOK, 1)); } } o[i] = t; }
    return hd_n + hd_scene(o + hd_n);
}
int hd_scene(HdInst *o) {
    int i, j, n = 0, lit = HD_LOOK > 0 && playing(); HdInst *l = o + 1; memset(o, 0, sizeof *o); if (!lit) return 1;
    for (i = 0; i < hd_n; i++) { HdOp *p = &hd_op[i]; int m = p->mode & 15; float c[4], x, y; if (m == O_FX && p->u >= 5 && p->u < 8) continue; if (m == O_FX && (p->u || p->q[0] < .6f)) { memcpy(c, p->p, 12); c[3] = p->u ? .16f : (1 - p->q[0]) * .6f; x = (p->x + p->w * (p->u ? p->mode & M_FLIP ? .15f : .85f : .5f)) * 4; y = (p->y + p->h * (p->u ? p->mode & M_FLIPY ? .15f : .85f : .5f)) * 4; goto add; } if (p->img < 0 || (m != O_RAW && m != O_BLEND && m != O_TINT) || hd_ent[p->img].kind != 1) continue;
        memcpy(c, shine(p->img), sizeof c); if (c[3] <= 0) continue; if (p->mode & M_HUE) memcpy(c, p->q, 12); x = (p->x + p->w * .5f) * 4; y = (p->y + p->h * .5f) * 4;
    add:
        for (j = 0; j < n; j++) if (fabsf(l[j].x - x) + fabsf(l[j].y - y) < 100) break; if (j < n) { l[j].h = min(l[j].h + c[3] * .3f, 1.4f); continue; }     /* fires side by side are one light */
        if (n == HD_LIGHTS) { for (j = 0, n--; j < n; j++) if (l[j].h < l[n].h) { HdInst t = l[j]; l[j] = l[n]; l[n] = t; } if (l[n].h >= c[3]) { n++; continue; } } memset(&l[n], 0, sizeof *l); l[n].x = x; l[n].y = y; l[n].w = 90 + 2.4f * 4 * min(max(p->w, p->h), 90); l[n].h = c[3]; memcpy(l[n].p, c, 12); n++; }
    o->x = (float)n; o->y = (float)fmod(now_ms() / 1000, 600); o->u = (float)M32(0x45872c); o->v = (float)M32(0x458730); return 1 + n;
}
int hd_cells(u32 *c) {                                /* only the parts of the screen that need the filter */
    static u8 on[GH / HD_CELL + 2][GWMAX / HD_CELL + 2]; int x, y, i, j, n = 0; memset(on, HD_LOOK < 0, sizeof on);     /* all of it when the original pixels show through */
    for (y = 0; y < GH; y++) for (x = 0; x < g_w; x += 8) if (*(u64 *)(hd_mask + y * g_w + x)) { int cx = x / HD_CELL + 1, cy = y / HD_CELL + 1; on[cy][cx] = 1; if (!(y % HD_CELL)) on[cy - 1][cx] = 1; if (y % HD_CELL == HD_CELL - 1) on[cy + 1][cx] = 1; if (hd_mask[y * g_w + x] && !(x % HD_CELL)) on[cy][cx - 1] = 1; if (hd_mask[y * g_w + x + 7] && x % HD_CELL == HD_CELL - 8) on[cy][cx + 1] = 1; }
    for (j = 0; j < GH / HD_CELL; j++) for (i = 0; i < g_w / HD_CELL; i++) if (on[j + 1][i + 1]) c[n++] = i | j << 16; return n;
}
