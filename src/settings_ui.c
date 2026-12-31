/* The PC Settings pages. Drawn into the game's own 640x480 frame with pieces of the player's options.pcx, the game's
   slider knob, fonts and pointer, all read from the running game's memory. Nothing here is stored in the game's saves. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#include "banner.h"
#include "crash.h"
#include "hdart.h"
#include <shellapi.h>
void orig_0043D748(Cpu *c); void orig_0043F730(Cpu *c); void orig_0043143C(Cpu *c); void orig_0043F544(Cpu *c);
#define RH 22
#define RY 66
#define NVIS 13
#define CTL 316                                       /* controls */
static int g_open, g_page, g_sel, g_col, g_top, g_mainsel, g_cap, g_ask, g_drag = -1, g_mx, g_my, g_dirty, g_eatrep, g_hot; static double g_dirtyt, g_note_t; static char g_note[160]; static int g_drew; static Row g_bind[80]; static int g_boot[S_COUNT], g_booted;
static u8 *g_sh; static u8 *FB; static int FW = GW;                   /* frame being drawn and its row length */
static int off(void) { return (g_w - GW) / 2; }     /* pages stay 640 wide, in the middle */
static int g_lim = GW, g_fx = -1; static const u8 *g_map;     /* the title and the sides use the whole width; there the game's colours have other numbers */
static void target_game(void) { FB = MEM(M32(0x4585a4)) + off(); FW = g_w; }
static void target_wide(void) { FB = MEM(M32(0x4585a4)); FW = g_lim = g_w; g_fx = 0; }
static void target_end(void) { g_lim = GW; g_fx = -1; g_map = NULL; g_sh = NULL; }
int settings_open(void) { return g_open == 2 || (g_open == 1 && playing() && M32(0x458840)); }
int settings_capturing(void) { return g_cap && settings_open(); }

/* ---- drawing ---- */
static u8 *g_over; static int g_known;        /* the HD forecast under the frame, and whether what is drawn now is explained to it */
static void px(int x, int y, int c) { if ((unsigned)x < (unsigned)g_lim && (unsigned)y < GH) { FB[y * FW + x] = (u8)c; if (g_sh) g_sh[y * FW + x] = (u8)(g_known ? c : ~c); } }
static int fx(void) { return g_fx >= 0 ? g_fx : FB == g_over ? 0 : off(); }     /* where column 0 of the pages is on the frame */
static void known(u8 *f) { g_known = f != NULL; g_sh = hd_shadow(fx(), 0); }
static void fill(int x, int y, int w, int h, int c) { int i, j; known(hd_solid(x + fx(), y, w, h, g_pal[c & 255])); if (!g_known && w * h > 2000) hd_cover(x + fx(), y, w, h); for (j = 0; j < h; j++) for (i = 0; i < w; i++) px(x + i, y + j, c); }
static int g_live8;                                  /* match the colours on the screen now, not those of missions */
static int nearest(int r, int g, int b) {            /* nearest colour of the game's palette, without the five that are animated */
    int i, best = 1 << 30, k = 0; u32 p = M32(0x488254); if (!p && !g_live8) return 255;
    for (i = 1; i < 256; i++) { int x = (g_live8 ? (int)(g_pal[i] & 255) : M8(p + 3 * i) * 4) - r, y = (g_live8 ? (int)(g_pal[i] >> 8 & 255) : M8(p + 3 * i + 1) * 4) - g, z = (g_live8 ? (int)(g_pal[i] >> 16 & 255) : M8(p + 3 * i + 2) * 4) - b, d = x * x + y * y + z * z; if (i >= 0xb6 && i < 0xbb) continue; if (d < best) { best = d; k = i; } } return k;
}
int ui_nearest(int r, int g, int b) { return nearest(r, g, b); }
enum { T_GOLD, T_ORANGE, T_GREEN, T_WHITE, T_GREY };
static u8 g_col8[5], g_black, g_bar, g_track, g_metal[3], g_field[2]; static const u8 gold[14] = {89, 24, 23, 22, 21, 21, 20, 19, 17, 15, 13, 46, 170, 243};     /* the ramp painted in the button labels */
static void colours(void) { g_col8[1] = (u8)nearest(255, 104, 0); g_col8[2] = (u8)nearest(120, 230, 40); g_col8[3] = (u8)nearest(250, 250, 250); g_col8[4] = (u8)nearest(110, 110, 110); g_black = (u8)nearest(0, 0, 0); g_bar = (u8)nearest(70, 45, 20); g_track = (u8)nearest(60, 60, 60); g_metal[0] = (u8)nearest(220, 133, 66); g_metal[1] = (u8)nearest(220, 230, 242); g_metal[2] = (u8)nearest(255, 204, 46); g_field[0] = (u8)nearest(15, 26, 51); g_field[1] = (u8)nearest(128, 10, 13); }
static u32 game_rgb(int i) { u32 p = M32(0x488254) + 3 * i; return 0xff000000u | M8(p) << 2 | M8(p + 1) << 10 | M8(p + 2) << 18; }
static u32 glyph(int font, int ch) { u32 t = M32(0x4589fc + 4 * font), g; if (!t) return 0; g = M32(t + 4 * (ch & 255)); if (!g && ch != ' ' && g_test) { static u8 told[256]; if (!told[ch & 255]++) LOG("MISSING GLYPH %02x '%c'", ch & 255, ch); } return g; }
static int text_w(int font, const char *s) { int w = 0; for (; *s; s++) { u32 g = glyph(font, *s); w += *s == ' ' || !g ? (int)M32(0x458a14 + 4 * font) : M16(g) + 1; } return w; }
static int text(int font, int x, int y, int tint, const char *s) {
    for (; *s; s++) { u32 g = glyph(font, *s); int i, j, w, h; if (*s == ' ' || !g) { x += (int)M32(0x458a14 + 4 * font); continue; }
        w = M16(g); h = M16(g + 2); { u32 k[14]; int n = tint == T_GOLD ? 14 : 1; for (i = 0; i < n; i++) k[i] = n > 1 && g_map ? game_rgb(gold[i]) : g_pal[n > 1 ? gold[i] : g_col8[tint]]; known(hd_letter(g, x + fx(), y, k, n)); } for (j = 0; j < h; j++) for (i = 0; i < w; i++) if (M8(M32(g + 4) + j * w + i)) px(x + i, y + j, tint == T_GOLD ? (g_map ? g_map[gold[j > 13 ? 13 : j]] : gold[j > 13 ? 13 : j]) : g_col8[tint]); x += w + 1; }
    return x;
}
static void text_mid(int font, int x, int y, int tint, const char *s) { text(font, x - text_w(font, s) / 2, y, tint, s); }
static void clean(char *o, const char *s, int n) {   /* only what the game's font can show */
    int i = 0; for (; *s && i < n - 1; s++) { char ch = *s; if (strchr("()[]{}", ch)) continue; if (ch == '@' || ch == '#' || ch == '$' || ch == '&' || ch == '?' || (u8)ch < 32 || (u8)ch > 122 || ch == '^' || ch == '`') ch = '-'; o[i++] = ch; } o[i] = 0;
}
static void fit(int font, char *s, int w) { int n = (int)strlen(s); if (text_w(font, s) <= w) return; while (n > 0 && text_w(font, s) + text_w(font, "...") > w) s[--n] = 0; strcat(s, "..."); }
static void piece(u32 p, int solid, int sx, int sy, int w, int h, int dx, int dy, int dw, int dh, int flip) {     /* of a picture of the game, mirrored to fill longer edges */
    int i, j, ok = p != 0; for (j = 0; j < dh; j += h) for (i = 0; i < dw; i += w) {
        int fl = (i / w + flip) & 1, fy = j / h & 1, a = min(w, dw - i), b = min(h, dh - j); if (ok && !hd_piece(p + (sy + (fy ? h - b : 0)) * GW + sx + (fl ? w - a : 0), dx + i + fx(), dy + j, a, b, (fl ? M_FLIP : 0) | (fy ? M_FLIPY : 0))) ok = 0; }
    known(ok ? hd_shadow(0, 0) : NULL); for (j = 0; j < dh; j++) for (i = 0; i < dw; i++) {
        int x = (i + flip * w) % (2 * w), y = j % (2 * h), v; if (x >= w) x = 2 * w - 1 - x; if (y >= h) y = 2 * h - 1 - y; v = p ? M8(p + (sy + y) * GW + sx + x) : g_bar; if (v || solid) px(dx + i, dy + j, g_map && p ? g_map[v] : v); }
}
static void copy(int sx, int sy, int w, int h, int dx, int dy, int dw, int dh) { piece(M32(0x458c0c), 0, sx, sy, w, h, dx, dy, dw, dh, 0); }
static void panel(int x, int y, int w, int h) {      /* the empty frame at the bottom of the Options picture, stretched */
    fill(x + 20, y + 10, w - 40, h - 20, g_black);
    copy(268, 360, 100, 10, x + 24, y, w - 48, 10); copy(268, 436, 100, 13, x + 24, y + h - 13, w - 48, 13); copy(243, 380, 20, 48, x, y + 20, 20, h - 40); copy(374, 380, 22, 48, x + w - 22, y + 20, 22, h - 40);
    copy(243, 360, 24, 20, x, y, 24, 20); copy(372, 360, 24, 20, x + w - 24, y, 24, 20); copy(243, 429, 24, 20, x, y + h - 20, 24, 20); copy(372, 429, 24, 20, x + w - 24, y + h - 20, 24, 20);
}
static void plate(int x, int y, int w) {             /* the SAVE button without its label */
    copy(54, 358, 22, 38, x, y, 22, 38); copy(82, 358, 110, 9, x + 22, y, w - 44, 9); copy(82, 384, 110, 12, x + 22, y + 26, w - 44, 12); copy(202, 358, 22, 38, x + w - 22, y, 22, 38); fill(x + 22, y + 9, w - 44, 17, g_black);
}
static void image(u32 im, int x, int y) {            /* the game's own drawing routine: most of its pictures are run-length coded */
    Cpu *c = cur_cpu(); Reg sv[8]; if (!im) return; memcpy(sv, c->r, sizeof sv); EAX = x + off(); EDX = y; EBX = M32(im); ECX = M32(im + 4); guest_call(0x415158, 1, M32(im + 16)); memcpy(c->r, sv, sizeof sv);
}

static u32 knob(void) {                              /* the red slider mark; loaded the way the Options screen does it */
    Cpu *c = cur_cpu(); Reg sv[8]; int k; static const u16 id[2] = {0x133, 0x134}; memcpy(sv, c->r, sizeof sv);
    if ((s32)M32(0x458c08) == -1) for (k = 0; k < 2; k++) { EAX = id[k]; EDX = 0; M32(0x458c04 + 4 * k) = guest_call(0x41f014, 0); memcpy(c->r, sv, sizeof sv); }
    return (s32)M32(0x458c08) >= 0 && M32(0x458534) ? M32(M32(0x458534) + 4 * M32(0x458c08)) : 0;
}

/* ---- what the rows show ---- */
static const Row *rows(int *n) {
    int i; if (g_page == 6) { static const Row r = {BUTTON, B_KEYS, "Reset buttons and keys", "Puts every key and button back to its default."};
        for (i = 0; i < g_nact; i++) { g_bind[i].type = g_act[i].kind == 4 ? HDR : BIND; g_bind[i].id = i; g_bind[i].label = g_act[i].name; g_bind[i].help = "Pick a column, then select it to choose a new key or button."; } g_bind[i].type = HDR; g_bind[i++].label = ""; g_bind[i++] = r; *n = i; return g_bind; }
    for (i = 0; g_rows[g_page][i].type >= 0; i++); *n = i; return g_rows[g_page];
}
static int hi(int id) { int a, b; settings_range(id, &a, &b); if (id == S_MONITOR) b = monitor_count() - 1; if (id == S_WINSIZE) b = window_sizes(); if (id == S_DEVICE) b = video_adapters() + 1; return b; }
static const char *why_not(int id) { if (id == S_HDR) hdr_look(video_hdr_not()); return settings_why_not(id, monitor_count()); }
static void value(int id, char *o) {
    int v = g_set[id];
    if (id == S_MONITOR) sprintf(o, "%d of %d", v + 1, monitor_count()); else if (id == S_DEVICE && video_adapters() < 0) strcpy(o, "Chosen by Windows"); else if (id == S_DEVICE && v && v <= video_adapters()) clean(o, video_adapter(v - 1), 60); else settings_value(id, o);
}
static int usable(const Row *r) { return r->type == PICK || r->type == SLIDE || r->type == BUTTON || r->type == BIND; }
static int restart_needed(void) { return g_booted && g_set[S_DEVICE] != g_boot[S_DEVICE]; }
static int prompts(void) { return g_set[S_PROMPTS] == 2 ? 2 : g_set[S_PROMPTS] == 1 && g_device == 2 ? 1 : g_device; }
void notice(const char *s) { if (war_elsewhere()) return; strncpy(g_note, s, sizeof g_note - 1); g_note_t = now_ms() + 6000; }

static void hint(int y) {
    static const char *l[3] = {"Left click: select   Right click: back   Wheel: scroll", "Enter: select   Esc: back   Arrows: change   Delete: default", "A: select   B: back   D-pad: change   X: default"}; const char *s = l[prompts()];
    if (g_page == 6) s = prompts() == 2 ? "A: change   B: back   X: default   LB / RB: page" : prompts() == 1 ? "Enter: change   Esc: back   Arrows: move   Delete: remove" : "Left click: change   Right click: back   Wheel: scroll"; if (!g_page && prompts() != 0) s = prompts() == 2 ? "A: select   B: back" : "Enter: select   Esc: back";
    text_mid(3, 320, y, T_GREEN, s);
}
static void wrap(int x, int y, int tint, const char *s) {     /* one or two lines */
    char b[200]; char *p; if (text_w(3, s) <= 510) { text_mid(3, x, y + 7, tint, s); return; } strncpy(b, s, 199); b[199] = 0; p = b + strlen(b); do { while (p > b && *--p != ' '); *p = 0; } while (p > b && text_w(3, b) > 510); text_mid(3, x, y, tint, b); s += p - b + 1; strncpy(b, s, 199); fit(3, b, 516); text_mid(3, x, y + 15, tint, b);
}
/* The list of pages. In a mission it ends with "Quit to Desktop", which asks first. */
static int g_quit, g_yes;
static int entries(void) { return NPAGE + (g_open == 1); }
static int entry_y(int i) { return g_open == 1 ? 47 + 40 * i : 52 + 43 * i; }
static const char *entry(int i) { return i == entries() - 1 ? "Back" : i == NPAGE - 1 ? "Quit" : g_title[i + 1]; }
static int entry_at(int x, int y) { int i; for (i = 0; i < entries(); i++) if (x >= 190 && x < 450 && y >= entry_y(i) && y < entry_y(i) + 38) return i; return -1; }
static int answer_at(int x, int y) { int i; if (y < 270 || y >= 308) return -1; for (i = 0; i < 3; i++) if (x >= 85 + 160 * i && x < 235 + 160 * i) return i; return -1; }
static void draw_page(void) {
    int i, n, y; const Row *r; char b[160]; colours();
    if (g_quit) {
        static const char *const what[3] = {"Stay", "Main menu", "Desktop"}; panel(70, 140, 500, 190); text_mid(3, 320, 168, T_GOLD, "Quit"); text_mid(3, 320, 205, T_WHITE, "Back to the main menu, or close the game?"); text_mid(3, 320, 226, T_ORANGE, "Everything since your last save will be lost.");
        for (i = 0; i < 3; i++) { plate(85 + 160 * i, 270, 150); if (i == g_yes) fill(97 + 160 * i, 279, 126, 17, g_bar); text_mid(3, 160 + 160 * i, 281, i == g_yes ? T_WHITE : T_GOLD, what[i]); }
        plate(40, 410, 560); hint(421); return;
    }
    if (!g_page) {
        plate(170, 6, 300); text_mid(3, 320, 17, T_GOLD, g_title[0]);
        for (i = 0; i < entries(); i++) { y = entry_y(i); plate(190, y, 260); if (i == g_mainsel) fill(212, y + 9, 216, 17, g_bar); text_mid(3, 320, y + 11, i == g_mainsel ? T_WHITE : T_GOLD, entry(i)); }
        plate(40, 410, 560); hint(421); return;
    }
    panel(30, 40, 580, 396); plate(170, 6, 300); text_mid(3, 320, 17, T_GOLD, g_title[g_page]); r = rows(&n);
    if (g_page == 6) { text_mid(3, 352, 52, T_GREY, "Key"); text_mid(3, 444, 52, T_GREY, "Mouse"); text_mid(3, 524, 52, T_GREY, "Pad"); }
    for (i = g_top; i < n && i < g_top + NVIS; i++) {
        int sel = i == g_sel, off = (r[i].type == PICK || r[i].type == SLIDE) && why_not(r[i].id), tint = off ? T_GREY : sel ? T_WHITE : T_ORANGE; y = RY + (i - g_top) * RH;
        if (r[i].type == HDR) { if (*r[i].label) { text(3, 58, y + 4, T_GOLD, r[i].label); fill(58, y + 19, 490, 1, g_bar); } continue; }
        if (sel) fill(54, y, 510, RH - 1, g_bar);
        text(3, r[i].type == BUTTON ? 66 : 66, y + 4, tint, r[i].label);
        if (r[i].type == PICK) {
            value(r[i].id, b); fit(3, b, 200); text_mid(3, CTL + 118, y + 4, off ? T_GREY : sel ? T_WHITE : T_GREEN, b);
            if (sel && !off) { b[1] = 0; if (g_set[r[i].id] > 0 || hi(r[i].id) == 1) { b[0] = (char)201; text(3, CTL, y + 4, T_WHITE, b); } if (g_set[r[i].id] < hi(r[i].id) || hi(r[i].id) == 1) { b[0] = (char)200; text(3, CTL + 230, y + 4, T_WHITE, b); } }
        } else if (r[i].type == SLIDE) {
            int lo, h, k; u32 im = knob(); settings_range(r[i].id, &lo, &h); k = im ? (int)M32(im) : 8;
            copy(225, 56, 198, 16, CTL, y + 2, 198, 16); value(r[i].id, b); text(3, CTL + 204, y + 4, off ? T_GREY : sel ? T_WHITE : T_GREEN, b);
            if (im && !off) image(im, CTL + (198 - k) * (g_set[r[i].id] - lo) / (h - lo), y + 10 - (int)M32(im + 4) / 2);
        } else if (r[i].type == BIND) {
            int k, a = r[i].id; for (k = 0; k < 3; k++) { static const int cx[3] = {352, 444, 524}; const char *t = k == 0 ? key_name(g_key[a]) : k == 1 ? mouse_name(g_mouse[a]) : btn_name(g_btn[a]); int on = sel && g_col == k;
                strcpy(b, on && g_cap ? "..." : t); fit(3, b, k == 0 ? 96 : 78); if (on) fill(cx[k] - (k ? 39 : 48), y + 1, k ? 78 : 96, RH - 3, g_track); text_mid(3, cx[k], y + 4, on ? T_WHITE : T_GREEN, b); }
        } else if (r[i].type == INFO) { if (r[i].id == I_GPU) clean(b, video_current(), 80); else strcpy(b, "userdata\\pc_settings.ini"); fit(3, b, 300); text(3, 250, y + 4, T_GREEN, b); }
    }
    if (n > NVIS) { int h = NVIS * RH, t = h * NVIS / n; fill(570, RY, 8, h, g_track); fill(570, RY + (h - t) * g_top / (n - NVIS), 8, t, g_col8[T_ORANGE]); }
    if (r[g_sel].type != HDR) {
        const char *w = r[g_sel].type == PICK || r[g_sel].type == SLIDE ? why_not(r[g_sel].id) : NULL; const char *h = r[g_sel].help; if (r[g_sel].type == PICK && r[g_sel].id == S_PRESET) h = preset_help();
        if (g_cap) h = "Press the new key, mouse button or controller button. Esc cancels."; else if (g_ask) h = "Do that once more to reset."; else if (w) h = w; else if (r[g_sel].id == S_DEVICE && r[g_sel].type == PICK && restart_needed()) h = "Restart the game to use this graphics card.";
        if (!h) h = ""; wrap(320, 360, g_cap || g_ask || (h && strstr(h, "Restart")) ? T_WHITE : T_ORANGE, h);
    }
    if (restart_needed()) text_mid(3, 320, 390, T_WHITE, "Restart the game to use the new graphics card."); hint(406);
}

/* ---- moving and changing ---- */
static void dirty(void) { g_dirty = 1; g_dirtyt = now_ms() + 400; }
void settings_flush(int now) { if (g_dirty && (now || now_ms() > g_dirtyt)) { g_dirty = 0; settings_save(); } }
static void see(void) { int n; rows(&n); if (g_sel < g_top) g_top = g_sel; if (g_sel == 1) g_top = 0; if (g_sel >= g_top + NVIS) g_top = g_sel - NVIS + 1; if (g_top > n - NVIS) g_top = n - NVIS; if (g_top < 0) g_top = 0; }
static void go(int page) { const Row *r; int n; g_page = page; g_sel = g_top = g_cap = g_ask = 0; g_drag = -1; if (page) { r = rows(&n); while (!usable(&r[g_sel])) g_sel++; } }
static void follow(int id) { static const u8 w[3] = {S_FILTER, S_FPS, S_SMOOTH}; int i, b = preset_changed(id); for (i = 0; i < 3; i++) if (b >> i & 1) settings_changed(w[i]); }     /* presets and what they set */
int preset_hd(void) { char p[MAX_PATH]; _snprintf(p, MAX_PATH - 1, "%s\\art.pack", hd_dir()); p[MAX_PATH - 1] = 0; return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; }
void preset_start(void) { char w[300]; preset_changed(S_PRESET); preset_why(w, sizeof w); LOG("graphics preset %d. Automatic: %s", g_set[S_PRESET], w); crash_specs(pc_specs()); }
static void set(int id, int v) { int a, b; settings_range(id, &a, &b); b = hi(id); v = v < a ? a : v > b ? b : v; if (why_not(id) || v == g_set[id]) return; g_set[id] = v; settings_changed(id); follow(id); dirty(); }
static void step(const Row *r, int d, int wrap) {
    int a, b; if (r->type == PICK) { set(r->id, settings_next(r->id, g_set[r->id], d, hi(r->id), wrap)); }
    else if (r->type == SLIDE) { settings_range(r->id, &a, &b); set(r->id, g_set[r->id] + d * (b - a >= 300 ? (b - a) / 20 : b - a >= 50 ? 5 : 2)); }
}
void settings_leave(void) { g_open = g_quit = 0; }
static void leave(void) { g_open = g_quit = 0; g_cap = g_ask = 0; g_drag = -1; settings_flush(1); }
static void reset_id(int id) { if (id == S_DEVICE || g_set[id] >= 0) { int o = g_set[id]; settings_default(id); if (o != g_set[id]) settings_changed(id); } follow(id); dirty(); }
static void press(const Row *r) {
    int i; if (r->type == PICK) { step(r, 1, 1); return; } if (r->type == BIND) { g_cap = 1; return; } if (r->type != BUTTON) return;
    if (r->id == B_FOLDER) { if (!g_test) ShellExecuteA(NULL, "open", user_dir(), NULL, NULL, SW_SHOWNORMAL); else LOG("open folder %s", user_dir()); return; }
    if (!g_ask) { g_ask = 1; return; } g_ask = 0;       /* a second press confirms */
    if (r->id == B_PAGE) { for (i = 0; g_rows[g_page][i].type >= 0; i++) if (g_rows[g_page][i].type == PICK || g_rows[g_page][i].type == SLIDE) reset_id(g_rows[g_page][i].id); }
    else if (r->id == B_KEYS) binds_default(); else { for (i = 0; i < S_COUNT; i++) reset_id(i); binds_default(); }
    if (r->id == B_ALL || (r->id == B_PAGE && g_page == 2)) { g_set[S_PRESET] = P_AUTO; follow(S_PRESET); }
    dirty(); LOG("settings reset (%d)", r->id);
}
void settings_nav(int nav) {
    const Row *r; int n, i; if (!settings_open()) return;
    if (g_cap) { if (nav == NAV_BACK) g_cap = 0; return; }
    if (g_quit) { if (nav == NAV_BACK || (nav == NAV_OK && !g_yes)) g_quit = 0; else if (nav == NAV_OK) { int out = g_yes == 2; LOG(out ? "quit to desktop" : "quit to the main menu"); leave(); if (out) PostMessageA(g_hwnd, WM_CLOSE, 0, 0); else PostMessageA(g_hwnd, WM_CHAR, 'Q', 1); } else if (nav >= NAV_UP && nav <= NAV_RIGHT) g_yes = (g_yes + (nav == NAV_LEFT || nav == NAV_UP ? 2 : 1)) % 3; return; }     /* as if the window were closed */
    if (!g_page) { if (nav == NAV_UP) g_mainsel = (g_mainsel + entries() - 1) % entries(); if (nav == NAV_DOWN) g_mainsel = (g_mainsel + 1) % entries(); if (nav == NAV_BACK || (nav == NAV_OK && g_mainsel == entries() - 1)) leave(); else if (nav == NAV_OK && g_mainsel == NPAGE - 1) { g_quit = 1; g_yes = 1; } else if (nav == NAV_OK) go(g_mainsel + 1); return; }
    r = rows(&n); if (nav != NAV_OK) { if (g_ask && nav == NAV_BACK) { g_ask = 0; return; } g_ask = 0; }
    switch (nav) {
    case NAV_UP: case NAV_DOWN: i = g_sel; do i = (i + (nav == NAV_UP ? n - 1 : 1)) % n; while (!usable(&r[i])); g_sel = i; see(); break;
    case NAV_PGUP: case NAV_PGDN: i = g_sel + (nav == NAV_PGUP ? -NVIS + 1 : NVIS - 1); if (i < 0) i = 0; if (i >= n) i = n - 1; while (!usable(&r[i]) && i < n - 1) i++; g_sel = i; see(); break;
    case NAV_LEFT: case NAV_RIGHT: if (r[g_sel].type == BIND) g_col = (g_col + (nav == NAV_LEFT ? 2 : 1)) % 3; else step(&r[g_sel], nav == NAV_LEFT ? -1 : 1, 0); break;
    case NAV_OK: press(&r[g_sel]); break; case NAV_BACK: go(0); break;
    case NAV_RESET: if (r[g_sel].type == BIND) { if (g_device == 2) bind_default(r[g_sel].id, g_col); else bind_set(r[g_sel].id, g_col, g_col ? -1 : 0); dirty(); } else if (r[g_sel].type == PICK || r[g_sel].type == SLIDE) reset_id(r[g_sel].id); break;
    }
}
int settings_capture(int col, int code) {             /* a key, mouse button or controller button while a new one is awaited */
    const Row *r; int n; if (!settings_capturing()) return 0; r = rows(&n);
    if (col == 0 && !key_allowed(code)) return 1;
    g_cap = 0; bind_set(r[g_sel].id, col, code); g_col = col; dirty(); LOG("bound %s to %s", r[g_sel].label, col == 0 ? key_name(code) : col == 1 ? mouse_name(code) : btn_name(code)); return 1;
}
static void slide_to(const Row *r, int x) { int a, b; settings_range(r->id, &a, &b); x -= CTL + 5; if (x < 0) x = 0; if (x > 188) x = 188; set(r->id, a + (x * (b - a) + 94) / 188); }
static void click(int x, int y) {
    const Row *r; int n, i; if (g_cap) { g_cap = 0; return; }
    if (g_quit) { if ((i = answer_at(x, y)) >= 0) { g_yes = i; settings_nav(NAV_OK); } return; }
    if (!g_page) { if ((i = entry_at(x, y)) >= 0) { g_mainsel = i; settings_nav(NAV_OK); } return; }
    r = rows(&n); if (x >= 564 && x < 584 && n > NVIS) { g_drag = -2; return; }
    i = (y - RY) / RH + g_top; if (y < RY || y >= RY + NVIS * RH || i >= n || !usable(&r[i])) { g_ask = 0; return; }
    if (i != g_sel) g_ask = 0; g_sel = i;
    if (r[i].type == SLIDE) { if (x >= CTL - 6 && x < CTL + 206 && !why_not(r[i].id)) { g_drag = i; slide_to(&r[i], x); } return; }
    if (r[i].type == PICK) { if (x >= CTL - 8) step(&r[i], x < CTL + 118 && hi(r[i].id) > 1 ? -1 : 1, 1); return; }
    if (r[i].type == BIND) { if (x < 304) return; g_col = x < 404 ? 0 : x < 486 ? 1 : 2; } press(&r[i]);
}
int settings_message(UINT m, WPARAM w, LPARAM l) {    /* mouse positions are already in 640x480 */
    const Row *r; int n, i, x = (short)LOWORD(l) - off(), y = (short)HIWORD(l);
    switch (m) {
    case WM_KEYDOWN: if (g_eatrep == (int)w) break; g_eatrep = 0;
        if (g_cap) { if (w == VK_ESCAPE) g_cap = 0; else { settings_capture(0, (int)w); if (!g_cap) g_eatrep = (int)w; } break; }
        settings_nav(w == VK_UP ? NAV_UP : w == VK_DOWN ? NAV_DOWN : w == VK_LEFT ? NAV_LEFT : w == VK_RIGHT ? NAV_RIGHT : w == VK_RETURN || w == VK_SPACE ? NAV_OK : w == VK_ESCAPE || w == VK_BACK ? NAV_BACK : w == VK_DELETE ? NAV_RESET : w == VK_PRIOR ? NAV_PGUP : w == VK_NEXT ? NAV_PGDN : 0); break;
    case WM_KEYUP: if (g_eatrep == (int)w) g_eatrep = 0; break;      /* a key just chosen does nothing until it is let go */
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: g_mx = x; g_my = y; click(x, y); /* fall through */
    case WM_MOUSEMOVE:
        if (m == WM_MOUSEMOVE && x == g_mx && y == g_my) break; g_mx = x; g_my = y; if (g_cap) break;
        if (g_quit) { if ((i = answer_at(x, y)) >= 0) g_yes = i; break; }
        if (!g_page) { if ((i = entry_at(x, y)) >= 0) g_mainsel = i; break; }
        r = rows(&n); if (g_drag >= 0) { slide_to(&r[g_drag], x); break; } if (g_drag == -2) { g_top = (y - RY - 40) * (n - NVIS) / (NVIS * RH - 80); if (g_top > n - NVIS) g_top = n - NVIS; if (g_top < 0) g_top = 0; break; }
        i = (y - RY) / RH + g_top; if (y >= RY && y < RY + NVIS * RH && x > 50 && x < 564 && i < n && usable(&r[i]) && i != g_sel) { g_sel = i; g_ask = 0; } break;
    case WM_LBUTTONUP: g_drag = -1; break;
    case WM_RBUTTONDOWN: settings_nav(NAV_BACK); break;
    case WM_MOUSEWHEEL: if (!g_page) { settings_nav((int)w > 0 ? NAV_UP : NAV_DOWN); break; } rows(&n); g_top -= (int)w * 3; if (g_top > n - NVIS) g_top = n - NVIS; if (g_top < 0) g_top = 0; break;
    }
    return 1;
}

/* ---- during a mission: the Options screen gets one more button ---- */
void settings_open_mission(void) { g_open = 1; g_page = g_quit = 0; if (g_mainsel >= NPAGE - 1) g_mainsel = 0; g_cap = g_ask = 0; g_drag = -1; LOG("PC settings opened from the Options screen"); }
void hook_0043D748(Cpu *c) {
    int x = (int)M32(0x488220) + (int)M32(0x488230), y = (int)M32(0x488240) + (int)M32(0x488234), over; u32 bb = M32(0x4585a4), mx = M32(0x488220); target_game(); x -= off();
    if (settings_open()) { u32 r[8]; int i; for (i = 0; i < 8; i++) r[i] = c->r[i].d; M32(0x48822c) = 0; draw_page(); for (i = 0; i < 8; i++) c->r[i].d = r[i]; RET(0); return; }
    over = x >= 243 && x < 396 && y >= 360 && y < 449; if (over && M32(0x48822c) == 1) { M32(0x48822c) = 0; settings_open_mission(); }
    M32(0x4585a4) = bb + off(); M32(0x488220) = mx - off(); orig_0043D748(c); M32(0x4585a4) = bb; M32(0x488220) = mx; if (!M32(0x458840) || settings_open()) return; colours();
    text_mid(3, 319, 384, over ? T_WHITE : T_GOLD, "PC"); text_mid(3, 319, 401, over ? T_WHITE : T_GOLD, "SETTINGS"); if (prompts()) text_mid(3, 319, 420, T_GREEN, prompts() == 2 ? "Button X" : "Enter");
    if ((int)M32(0x458844) != g_set[S_SCROLL] || (int)M32(0x4588f8) != g_set[S_SFX]) { g_set[S_SCROLL] = M32(0x458844); g_set[S_SFX] = M32(0x4588f8); dirty(); }     /* the game's own sliders moved */
}

/* ---- on the title screen: our own small loop ---- */
static double g_last;                                 /* the title menu was last drawn */
void settings_open_title(void) {
    static u8 back[GWMAX * GH]; u32 pal[256]; u8 map[256], *old, *keep; int i; MSG m; u32 pp = M32(0x488254); int was = g_w; if (!g_frame || g_open || !pp) return;
    old = malloc(g_w * GH); keep = MEM(g_frame); memcpy(old, keep, g_w * GH); memcpy(pal, g_pal, sizeof pal); LOG("PC settings opened from the title screen");
    for (i = 0; i < 256; i++) map[i] = (u8)nearest((pal[i] & 255) / 2, (pal[i] >> 8 & 255) / 2, (pal[i] >> 16 & 255) / 2); for (i = 0; i < g_w * GH; i++) back[i] = map[old[i]];     /* the title picture, dimmed, in the colours of the menu */
    hd_keep(); for (i = 0; i < 256; i++) g_pal[i] = 0xff000000u | M8(pp + 3 * i) << 2 | M8(pp + 3 * i + 1) << 10 | M8(pp + 3 * i + 2) << 18;
    g_open = 2; g_page = g_quit = 0; if (g_mainsel >= NPAGE - 1) g_mainsel = 0; g_cap = g_ask = 0; g_drag = -1;
    while (g_open) {
        script_poll(); while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) { PostQuitMessage((int)m.wParam); g_open = 0; break; } TranslateMessage(&m); DispatchMessageA(&m); if (!g_open) break; }
        pad_poll(); if (!IsWindow(g_hwnd)) break; wide_update(); target_game(); memcpy(MEM(M32(0x4585a4)), back, g_w * GH); hd_back(back); draw_page(); if (g_device != 2) image(M32(0x458534) ? M32(M32(0x458534)) : 0, g_mx - 16, g_my - 16); memcpy(keep, MEM(M32(0x4585a4)), g_w * GH); settings_flush(0); frame();
    }
    g_open = 0; g_last = now_ms(); hd_drop(); hd_frame(); settings_flush(1); memcpy(keep, old, was * GH); memcpy(g_pal, pal, sizeof pal); free(old); if (IsWindow(g_hwnd)) { InvalidateRect(g_hwnd, NULL, FALSE); }
}

/* ---- pages of 640x480 in a wider picture ----
   The game draws them as ever, into the middle: its frame starts further right and its pointer is counted from there. Before such a page is
   shown, the empty sides are filled with pieces of the page's own picture. */
typedef void (*Fn)(Cpu *); static int g_poff, g_kind; static u32 g_pic;
int page_off(void) { return g_poff; }
void page(Cpu *c, Fn f, int kind, u32 pic) {
    int o = (g_w - GW) / 2; u32 bb = M32(0x4585a4), mx; if (!o || g_poff) { f(c); return; }
    g_poff = o; g_kind = kind; g_pic = pic; M32(0x4585a4) = bb + o; mx = M32(0x488220) -= o; f(c); M32(0x4585a4) = bb; if (M32(0x488220) == mx) M32(0x488220) += o; g_poff = 0;
}
void page_copy(Cpu *c) { int i; for (i = 0; i < GH; i++) memcpy(MEM(EDI + i * (M32(0x45859c))), MEM(ESI + i * GW), GW); EDI += 4 * ECX; ESI += GW * GH; ECX = 0; }     /* the briefing and the credits copy their picture in one go */
static void sides(void) {
    int o = g_poff, r = o + GW, y, i; const u8 *b = MEM(M32(0x4585a4)); u32 p = g_pic; for (y = 0; y < GH && !b[y * g_w + o + 200] && !b[y * g_w + o + 440]; y += 7); target_wide();
    if (y >= GH || !g_kind || !p) { for (y = 0; y < GH; y++) { memset(FB + y * g_w, 0, o); memset(FB + y * g_w + r, 0, o); } target_end(); return; }     /* a black page */
    if (g_kind == 1) { piece(p, 1, 300, 165, 280, 110, 0, 0, o, GH, 0); piece(p, 1, 300, 165, 280, 110, r, 0, o, GH, 1); piece(p, 1, 268, 165, 21, 200, o - 21, 0, 21, GH, 0); piece(p, 1, 268, 165, 21, 200, r, 0, 21, GH, 1); }     /* rock, behind the frame of the big screen */
    if (g_kind == 2) { piece(p, 1, 345, 95, 58, 225, 0, 0, o, GH, 0); piece(p, 1, 345, 95, 58, 225, r, 0, o, GH, 1); piece(p, 1, 404, 110, 20, 170, o - 20, 0, 20, GH, 0); piece(p, 1, 404, 110, 20, 170, r, 0, 20, GH, 1); }     /* rock and a pipe */
    if (g_kind == 3) { fill(0, 0, o, GH, (g_live8 = 1, i = nearest(0, 0, 0), g_live8 = 0, i)); piece(p, 1, 0, 0, o, 250, 0, 0, o, 250, 1); piece(p, 1, GW - o, 0, o, GH, r, 0, o, GH, 1); }     /* the falling digits go on */
    target_end();
}
void orig_0040FDD0(Cpu *c); void orig_0040FEC0(Cpu *c); void orig_0041B6E0(Cpu *c);
static void show(Cpu *c, Fn f, int side) { int o = g_poff; if (!o) { f(c); return; } M32(0x4585a4) -= o; M32(0x488220) += o; if (!side) g_kind = 0; sides(); g_poff = 0; f(c); g_poff = o; M32(0x4585a4) += o; M32(0x488220) -= o; }
void hook_0040FDD0(Cpu *c) { show(c, orig_0040FDD0, 1); }
void hook_0040FEC0(Cpu *c) { show(c, orig_0040FEC0, 0); }
void hook_0041B6E0(Cpu *c) { page(c, orig_0041B6E0, 0, 0); }

/* ---- the title screen's menu: what the menu bar of the original window offered ---- */
enum { C_MUSIC = 117, C_PRIO = 118, C_SETTINGS = 0x1f0, C_BACK = 1000, C_NEW, C_OPTIONS, C_HELP, C_MULTI, C_HOST, C_LAN, C_ADDRESS, C_TUTORIAL, C_LARGE, C_TWO, C_TWOBIG, C_FOUR, C_FOURBIG, C_ZEAL, C_MAP, C_LEAD, C_TALE, C_BASICS = 990, C_WARS }; static int g_terrain, g_side = 1, g_tale;
typedef struct { int id; const char *label, *help; } Item; typedef struct { const char *name; int n; Item i[20]; } Menu;
#ifdef LEDWARS_NO_ATTRITION
enum { WAR = 0 };                                     /* left out when the game was built: neither menu shows it */
#define IF_WAR(...)
#else
enum { WAR = 1 };
#define IF_WAR(...) __VA_ARGS__
#endif
/* Every kind of war, in one list that scrolls: first a free war of two sides, then the stories, then the mission of the zealots */
enum { C_KIND = 9000, KIND_TALE = 13, KIND_ZEAL = 18, KINDS };
static const Menu g_menus[8] = {
    {"", 7, {{C_NEW, "New Game", "Start the campaign, or play with others."}, {128, "Continue", "Go on with the campaign where you left it."}, {102, "Open Map", "Load a saved game or a map from a file."}, {C_OPTIONS, "Options", "Music, picture, sound and controls."}, {C_HELP, "Help", "The mouse and the keys."}, {126, "Credits", "The people who made the game."}, {105, "Quit to Desktop", "Leave the game. Esc does the same."}}},
    {"New Game", 6 + WAR, {{C_TUTORIAL, "Tutorial", "Learn the game step by step."}, {129, "Easy", "The campaign, with weaker enemies."}, {130, "Medium", "The campaign, as it was meant to be."}, {131, "Hard", "The campaign, with stronger enemies."}, IF_WAR({C_LARGE, "War of Attrition", "One huge map, whole armies from the start."},) {C_MULTI, "Multiplayer", "Host or join a game with other people."}, {C_BACK, "Back", ""}}},
    {"Options", 4, {{C_MUSIC, "Music", "Play the music of the CD."}, {C_PRIO, "Priority", "Let the game go before other programs."}, {C_SETTINGS, "PC Settings", "Picture, sound, mouse, keys and controller."}, {C_BACK, "Back", ""}}},
    {"Help", 1, {{C_BACK, "Back", ""}}},
    {"Multiplayer", 4, {{C_HOST, "Host Game", "Create a game that others can join."}, {C_LAN, "Local Network", "Look for a game on your own network."}, {C_ADDRESS, "By Code or Address", "Join a game with the code that its host sends you, or by its address."}, {C_BACK, "Back", ""}}},
    {"War of Attrition", 9, {{C_TALE, "Story", "Five long stories, or a free war. Your battles decide how they go on."}, {C_TWO, "2 Armies", "You against one enemy, 60 units each."}, {C_TWOBIG, "2 Big Armies", "You against one enemy, 150 units each."}, {C_FOUR, "4 Armies", "Everyone against everyone, 60 units each."}, {C_FOURBIG, "4 Big Armies", "Everyone against everyone, 150 units each. For fast PCs."}, {C_ZEAL, "Zealot Mission", "Leave a failing nation and take the land back, 60 against 450."}, {C_MAP, "Map", "Open Sea has fleets, Coast has landlocked countries."}, {C_LEAD, "You", "You are the first one. Victories help countries, companies pay."}, {C_BACK, "Back", ""}}},
    {"Tutorial", 2 + WAR, {{C_BASICS, "The Basics", "Your first base and battles, on a small map."}, IF_WAR({C_WARS, "War of Attrition", "Alliances, spies, ranks, zealots and the rest, one by one."},) {C_BACK, "Back", ""}}},
    {"War of Attrition", KINDS + 1, {{C_KIND, "Any War", "Chance decides who fights whom, and why."}, {C_KIND + 1, "Country - Country", "Two nations fight about land, LED and old debts."}, {C_KIND + 2, "Country - Company", "You lead a country against a company."}, {C_KIND + 3, "Company - Country", "You lead a company against a country."}, {C_KIND + 4, "Zealots - Mercs", "Faith in the nation against soldiers for money."}, {C_KIND + 5, "Mercs - Zealots", "Soldiers for money against faith in the nation."}, {C_KIND + 6, "Mercs - Country", "A small, strong band without a base takes on a country."}, {C_KIND + 7, "Company - Company", "Two companies fight for the top."},
        {C_KIND + 8, "State 30% Company", "A nation that is run a little like a company."}, {C_KIND + 9, "State 50% Company", "Half nation, half company."}, {C_KIND + 10, "State 70% Company", "More company than nation."}, {C_KIND + 11, "Rebels", "You break away from your own side."}, {C_KIND + 12, "Assassins Guild", "Few, dear and deadly: the guild against a country."}, {C_KIND + 13, "Mercenary Story", "From a band of soldiers to a company."}, {C_KIND + 14, "Zealot Story", "Restore the empire your people once had."}, {C_KIND + 15, "Country Story", "Build an empire, border by border."}, {C_KIND + 16, "Company Story", "Fight your way to the top of the companies."}, {C_KIND + 17, "Rebel Story", "A rebellion, and what becomes of it."},
        {C_KIND + 18, "Zealot Mission", "Leave a failing nation and take the land back, 60 against 450."}, {C_BACK, "Back", ""}}}};
static int g_first; static int g_menu, g_item, g_tx, g_ty, g_ready; static double g_since; static u32 g_title_p, g_cred_p, g_tpal[256]; static u8 g_tmap[256], g_cmap[256], g_spr[64 * 64]; static double g_last;
static u8 *g_ban[BANNERS], *g_ban8[BANNERS]; static u32 g_banpal[BANNERS];     /* the banners: in full colour, and in the colours of the title */
static u32 load(u32 name, int palette) {              /* with the game's own loader */
    Cpu *c = cur_cpu(); Reg sv[8]; static u32 wh; u32 r; if (!wh) wh = galloc(16); memcpy(sv, c->r, sizeof sv); EAX = name; r = guest_call(0x423f68, 0); memcpy(c->r, sv, sizeof sv);
    EAX = r; EDX = wh; EBX = wh + 4; r = guest_call(palette ? 0x41ab34 : 0x41ab08, 0); memcpy(c->r, sv, sizeof sv); return r;
}
static void sprite(void) {                            /* which pixels of the game's pointer are solid */
    static u32 t; Cpu *c = cur_cpu(); Reg sv[8]; u32 im = M32(0x458534) ? M32(M32(0x458534)) : 0, bb = M32(0x4585a4); int i, x, y; if (!im) return; if (!t) t = galloc(GWMAX * GH); if (!t) return;
    for (i = 0; i < 2; i++) { memset(MEM(t), i, GWMAX * GH); memcpy(sv, c->r, sizeof sv); M32(0x4585a4) = t; EAX = EDX = 8; EBX = M32(im); ECX = M32(im + 4); guest_call(0x415158, 1, M32(im + 16)); M32(0x4585a4) = bb; memcpy(c->r, sv, sizeof sv);
        for (y = 0; y < 64; y++) for (x = 0; x < 64; x++) { int v = M8(t + y * g_w + x); if (!i) g_spr[y * 64 + x] = (u8)v; else if (v == 1 && !g_spr[y * 64 + x]) g_spr[y * 64 + x] = 0; } }
}
void title_paint(void) {                              /* the game has just drawn its picture and set its palette */
    int i; u32 cp; if (!M32(0x458a08) || !M32(0x488254) || !M32(0x458c0c)) return;
    if (!g_title_p) { g_title_p = load(0x455e40, 0); g_cred_p = load(0x454a58, 0); } if (!g_title_p) return;
    memcpy(g_tpal, g_pal, sizeof g_tpal); g_live8 = 1; for (i = 0; i < 256; i++) { u32 q = game_rgb(i); g_tmap[i] = (u8)nearest(q & 255, q >> 8 & 255, q >> 16 & 255); }
    if ((cp = load(0x454a58, 1)) != 0) { for (i = 0; i < 256; i++) g_cmap[i] = (u8)nearest(M8(cp + 3 * i), M8(cp + 3 * i + 1), M8(cp + 3 * i + 2)); { Cpu *c = cur_cpu(); Reg sv[8]; memcpy(sv, c->r, sizeof sv); EAX = cp; guest_call(0x444686, 0); memcpy(c->r, sv, sizeof sv); } }
    g_live8 = 0; sprite(); g_ready = 1; strcpy((char *)MEM(0x455520), "Press Esc for the options and pause");     /* the hint shown when a mission starts */
}
static void leave_game(void) { if (g_test && getenv("LEDWARS_STAY")) LOG("title menu: stays open for the test"); else PostMessageA(g_hwnd, WM_COMMAND, 105, 0); }
static int slim(void) { return g_w < GW + 224; }      /* no room beside the picture: the menu covers its upper right corner */
static int picx(void) { return slim() ? 0 : (g_w - GW - 224) / 2; }
#define ROWH (slim() ? 30 : 39)
static int shown(void) { return min(g_menus[g_menu].n, g_menu != 7 ? 99 : slim() ? 12 : 8); } static int last_first(void) { return g_menus[g_menu].n - shown(); }
static void into_view(void) { if (g_first > g_item) g_first = g_item; if (g_first < g_item - shown() + 1) g_first = g_item - shown() + 1; g_first = max(min(g_first, last_first()), 0); }
static void place(int i, int *x, int *y, int *w) { i -= g_first; *w = slim() ? 176 : 196; *x = slim() ? g_w - 200 : picx() + GW + 14; *y = slim() ? (g_menu ? 34 : 4) + ROWH * i : 60 + ROWH * i; if (last_first() > 0 && !slim()) *w -= 20; }
static void bar_at(int *x, int *y, int *h) { int w; place(g_first, x, y, &w); *x += slim() ? -14 : w + 6; *y += 4; *h = ROWH * shown() - 8; }
static int bar(int x, int y) { int a, b, h; if (last_first() <= 0) return 0; bar_at(&a, &b, &h); if (x < a - 4 || x > a + 12 || y < b || y >= b + h) return 0; g_first = max(min(((y - b) * g_menus[g_menu].n / h) - shown() / 2, last_first()), 0); g_item = max(g_first, min(g_item, g_first + shown() - 1)); return 1; }
static int at(int x, int y) { int i, a, b, w; if (g_menu == 3) return x >= picx() + 230 && x < picx() + 410 && y >= 432 && y < 470 ? 0 : -1; for (i = g_first; i < g_first + shown(); i++) { place(i, &a, &b, &w); if (x >= a && x < a + w && y >= b + 4 && y < b + 4 + ROWH) return i; } return -1; }
static void button(int x, int y, int w, int sel, const char *s) { plate(x, y, w); if (sel) fill(x + 22, y + 9, w - 44, 17, g_bar); text_mid(3, x + w / 2, y + 11, sel ? T_WHITE : T_GOLD, s); }
static void help_page(int x) {
    static const char *const m[][2] = {{"Left click", "Select. Drag a box for several"}, {"Shift and click", "Add to the selection, or take away"}, {"Double click", "All of that type in view"}, {"Right click", "Move, attack, board, repair"}, {"Drag the wheel", "Move the map"}};
    static const char *const o[][2] = {{"Left click", "Select, or give an order"}, {"Shift and click", "Add to the selection, or take away"}, {"Double click", "All of that type in view"}, {"Right click", "Cancel, or select nothing"}, {"Drag the wheel", "Move the map"}};
    const char *const (*t)[2] = g_set[S_MODERN] ? m : o; int i, n = 0, y = 54; char b[48]; panel(x + 14, 26, 612, 410); plate(x + 170, 4, 300); text_mid(3, x + 320, 15, T_GOLD, "Help");
    for (i = 0; i < 5; i++, y += 17) { text(3, x + 44, y, T_ORANGE, t[i][0]); text(3, x + 200, y, T_WHITE, t[i][1]); } y += 6;
    for (i = 0; i < g_nact && n < 36; i++) { const char *k; if (g_act[i].kind == 4 || g_act[i].kind == 3 || (k = key_name(g_key[i])) == NULL || g_key[i] <= 0 || (!strncmp(g_act[i].id, "group", 5) && g_act[i].id[5] != '1') || (!strncmp(g_act[i].id, "mark", 4) && g_act[i].id[4] != '1')) continue;
        strcpy(b, g_act[i].name); fit(3, b, 180); text(3, x + 44 + n % 2 * 276, y + n / 2 * 15, T_ORANGE, b); strcpy(b, k); fit(3, b, 90); text(3, x + 226 + n % 2 * 276, y + n / 2 * 15, T_WHITE, b); n++; }
    text_mid(3, x + 320, 406, T_ORANGE, "Esc: Options and pause in a mission, skips a film, exit on this screen"); button(x + 230, 432, 180, 1, "Back");
}
static void say(int x, int y, const char *s) { char b[100]; while (*s) { int n = (int)min(strlen(s), sizeof b - 1); do { memcpy(b, s, n); b[n] = 0; if (text_w(3, b) <= 172) break; while (n > 1 && s[--n] != ' '); } while (n > 1); text_mid(3, x, y, T_ORANGE, b); y += 15; s += n; while (*s == ' ') s++; } }
static void banner(int slot, int k, int X, int Y, const char *who) {
    static const char *const name[BANNERS] = {"Democracy", "Federation", "Monarchy", "Council state", "Military rule", "Company", "Mercenaries", "Zealots", "State company", "Rebels", "Assassins Guild"}; int i, j, x, y; u32 h = 0; k = k ? k + 4 : (int)(fmod(now_ms() / 4000, 5) + 2 * slot) % 5;     /* countries show one form of rule after the other */
    if (!g_ban[k]) { if ((g_ban[k] = malloc(BANNER_W * BANNER_H * BANNER_S * BANNER_S * 4)) == NULL || (g_ban8[k] = malloc(BANNER_W * BANNER_H)) == NULL) return; banner_draw(k, g_ban[k]); }
    for (i = 0; i < 256; i++) h = h * 31 + g_pal[i]; if (h != g_banpal[k]) { g_banpal[k] = h; for (y = 0; y < BANNER_H; y++) for (x = 0; x < BANNER_W; x++) { int c[3] = {0, 0, 0}, m; for (j = 0; j < BANNER_S; j++) for (i = 0; i < BANNER_S; i++) for (m = 0; m < 3; m++) c[m] += g_ban[k][4 * ((y * BANNER_S + j) * BANNER_W * BANNER_S + x * BANNER_S + i) + m]; m = BANNER_S * BANNER_S; g_ban8[k][y * BANNER_W + x] = (u8)nearest(c[0] / m, c[1] / m, c[2] / m); } }
    fill(X - 3, Y - 3, BANNER_W + 6, BANNER_H + 44, g_black); known(hd_picture(slot, X, Y, BANNER_W, BANNER_H, g_ban[k], BANNER_W * BANNER_S, BANNER_H * BANNER_S)); for (y = 0; y < BANNER_H; y++) for (x = 0; x < BANNER_W; x++) px(X + x, Y + y, g_ban8[k][y * BANNER_W + x]);
    text_mid(3, X + BANNER_W / 2, Y + BANNER_H + 3, T_WHITE, who); text_mid(3, X + BANNER_W / 2, Y + BANNER_H + 20, T_GOLD, name[k]);
}
static void banners(int px0) {                        /* who fights whom, beside the menu of War of Attrition */
    static const s8 sides[13][2] = {{-1, -1}, {0, 0}, {0, 1}, {1, 0}, {3, 2}, {2, 3}, {2, 0}, {1, 1}, {4, -1}, {4, -1}, {4, -1}, {5, 0}, {6, 0}}; int id = g_menus[g_menu].i[g_item].id, kind = id >= C_KIND ? id - C_KIND : -1, zeal = id == C_ZEAL || kind == KIND_ZEAL, tale = kind < 0 ? g_tale : kind >= KIND_TALE && kind < KIND_ZEAL ? kind - KIND_TALE + 1 : 0, side = kind >= 0 && kind < KIND_TALE ? kind : g_side, you = zeal ? 3 : tale == 1 ? 2 : tale == 2 ? 3 : tale == 3 ? 0 : tale == 5 ? 5 : tale ? 1 : sides[side][0], foe = zeal ? 0 : tale == 3 ? 0 : tale == 4 ? 1 : tale ? -1 : sides[side][1], x = slim() ? 40 : px0 + 80, gap = slim() ? 210 : 330, y = 100;
    if (you < 0) { hd_picture(0, 0, 0, 0, 0, NULL, 0, 0); hd_picture(1, 0, 0, 0, 0, NULL, 0, 0); return; } if (foe < 0) { hd_picture(1, 0, 0, 0, 0, NULL, 0, 0); banner(0, you, x + gap / 2, y, "You"); return; } banner(0, you, x, y, "You"); banner(1, foe, x + gap, y, "Enemy");
}
void title_frame(void) {
    static const char *const off_[2] = {": Off", ": On"}; const Menu *m; int i, x, y, w, px0 = picx(); char b[60]; u32 im; if (!title_idle()) return;
    if (now_ms() - g_last > 700) { g_since = now_ms(); g_menu = g_item = g_first = 0; } g_last = now_ms(); wide_update();
    if (!g_ready || memcmp(g_tpal, g_pal, sizeof g_tpal)) return; if (g_menu != 3 && g_item >= g_menus[g_menu].n) g_item = 0; m = &g_menus[g_menu];
    hd_begin(); hd_trust = 1; target_wide(); g_live8 = 1; g_map = g_tmap; colours(); fill(0, 0, g_w, GH, g_black); g_map = NULL; piece(g_title_p, 1, 0, 0, GW, GH, px0, 0, GW, GH, 0);
    if (g_cred_p && !slim()) { g_map = g_cmap; if (px0) piece(g_cred_p, 1, 440, 0, 200, GH, 0, 0, px0, GH, 1); if (g_w - px0 - GW - 224 > 0) piece(g_cred_p, 1, 440, 0, 200, GH, px0 + GW + 224, 0, g_w - px0 - GW - 224, GH, 1); }
    g_map = g_tmap; if (g_menu == 5 || g_menu == 7) banners(px0); else { hd_picture(0, 0, 0, 0, 0, NULL, 0, 0); hd_picture(1, 0, 0, 0, 0, NULL, 0, 0); }
    if (g_menu == 3) help_page(px0);
    if (g_menu != 3 || !slim()) { if (!slim()) panel(px0 + GW, 0, 224, GH);
        if (g_menu == 3) m = &g_menus[0]; place(g_first, &x, &y, &w); if (*m->name) text_mid(3, x + w / 2, y - 24, T_WHITE, m->name); else if (!slim()) text_mid(3, x + w / 2, y - 24, T_WHITE, "Main Menu");
        if (last_first() > 0) { int X, Y, H; bar_at(&X, &Y, &H); fill(X, Y, 8, H, g_track); fill(X + 1, Y + 1 + (H - 2) * g_first / m->n, 6, (H - 2) * shown() / m->n, g_col8[1]); }
        for (i = g_first; i < g_first + min(shown(), m->n); i++) { place(i, &x, &y, &w); strcpy(b, m->i[i].label); if (m->i[i].id == C_MAP) { static const char *const t[] = {": By Chance", ": Landlocked", ": Open Sea", ": Coast", ": Small Land", ": Small Sea", ": Small Coast"}; strcat(b, t[g_terrain]); } if (m->i[i].id == C_LEAD) { static const char *const t[] = {"Sides: By Chance", "Country - Country", "Country - Company", "Company - Country", "Zealots - Mercs", "Mercs - Zealots", "Mercs - Country", "Company - Company", "You: 30% Company", "You: 50% Company", "You: 70% Company", "You: Rebels", "You: Assassins Guild"}; strcpy(b, g_tale == 1 ? "You: Mercenaries" : g_tale == 2 ? "You: Zealots" : g_tale == 3 ? "You: A Country" : g_tale == 5 ? "You: Rebels" : g_tale ? "You: A Company" : t[g_side]); } if (m->i[i].id == C_TALE) strcpy(b, g_tale == 1 ? "Mercenary Story" : g_tale == 2 ? "Zealot Story" : g_tale == 3 ? "Country Story" : g_tale == 5 ? "Rebel Story" : g_tale ? "Company Story" : "Free War"); if (m->i[i].id == C_MUSIC) strcat(b, off_[M32(0x458758) != 0]); if (m->i[i].id == C_PRIO) strcat(b, off_[M32(0x4587b0) != 0]); button(x, y, w, g_menu != 3 && i == g_item, b); }
        if (!slim() && g_menu != 3) say(x + w / 2, shown() > 8 ? 418 : 388, m->i[g_item].help); }
    if (g_device != 2 && (im = M32(0x458534) ? M32(M32(0x458534)) : 0) != 0) { int X = g_tx - 16, Y = g_ty - 16, o = off(), j; image(im, X - o, Y); known(NULL); g_sh = hd_shadow(0, 0);     /* the game's pointer, its colours moved to this palette */
        for (j = 0; j < 56; j++) for (i = 0; i < 56; i++) { int v = g_spr[(j + 8) * 64 + i + 8], p = Y + j, q = X + i; if (v && (unsigned)q < (unsigned)g_w && (unsigned)p < GH) { u8 *f = FB + p * g_w + q; if (g_sh) { u8 *s = g_sh + p * g_w + q; *s = *s == *f ? g_tmap[v] : (u8)~g_tmap[v]; } *f = g_tmap[v]; } } }
    memcpy(MEM(g_frame), FB, g_w * GH); target_end(); g_live8 = 0; hd_trust = 0; settings_flush(0); frame();
}
static void enter(int menu, int item) { g_menu = menu; g_item = item; g_first = 0; into_view(); }
static void upper(void) { if (g_menu == 4) enter(1, 4 + WAR); else if (g_menu == 5) enter(7, g_tale ? KIND_TALE + g_tale - 1 : g_side); else if (g_menu == 7) enter(1, 4); else if (g_menu == 6) enter(1, 0); else enter(0, g_menu == 1 ? 0 : g_menu + 1); }     /* back to the entry that led here */
static void choose(void) {
    int id = g_menus[g_menu].i[g_item].id; if (now_ms() - g_since < 400) return; LOG("title menu: %s", g_menus[g_menu].i[g_item].label);
    if (id == C_NEW) enter(1, 2); else if (id == C_TUTORIAL) enter(6, 0); else if (id == C_WARS) war_tutorial(); else if (id == C_BASICS) { if (tutorial_begin()) PostMessageA(g_hwnd, WM_COMMAND, 102, 0); } else if (id == C_LARGE) { if (g_test && !getenv("LEDWARS_KINDS")) enter(5, 1); else enter(7, g_tale ? KIND_TALE + g_tale - 1 : g_side); }     /* older test scripts expect the next list at once */
    else if (id >= C_KIND) { int k = id - C_KIND; war_story(g_tale = k >= KIND_TALE && k < KIND_ZEAL ? k - KIND_TALE + 1 : 0); if (k < KIND_TALE) war_sides(g_side = k); enter(5, k == KIND_ZEAL ? 5 : 1); } else if (id == C_MAP) g_terrain = (g_terrain + 1) % 7; else if (id == C_TALE) war_story(g_tale = (g_tale + 1) % 6); else if (id == C_LEAD && g_tale) return; else if (id == C_LEAD) war_sides(g_side = (g_side + 1) % 13); else if (id >= C_TWO) { war_mission(id == C_ZEAL); large_begin(id >= C_FOUR ? 4 : 2, id == C_TWOBIG || id == C_FOURBIG || id == C_ZEAL ? 150 : 60, g_terrain); } else if (id == C_OPTIONS) enter(2, 0); else if (id == C_HELP) enter(3, 0); else if (id == 105) leave_game(); else if (id == C_MULTI) enter(4, 0); else if (id == C_BACK) upper(); else if (id >= C_HOST) { net_lobby(id - C_HOST + 1); PostMessageA(g_hwnd, WM_COMMAND, 113, 0); } else PostMessageA(g_hwnd, WM_COMMAND, id, 0);
}
void title_nav(int nav) {
    int n = g_menus[g_menu].n; if (!title_idle()) return;
    if (nav == NAV_UP) g_item = (g_item + n - 1) % n; else if (nav == NAV_DOWN) g_item = (g_item + 1) % n; else if (nav == NAV_OK) choose(); else if (nav == NAV_BACK && g_menu) upper(); if (nav == NAV_UP || nav == NAV_DOWN) into_view();
}
int title_message(UINT m, WPARAM w, LPARAM l) {       /* 1: that key was for the menu */
    int i, x = (short)LOWORD(l), y = (short)HIWORD(l);
    if (m == WM_KEYDOWN) { int nav = w == VK_UP ? NAV_UP : w == VK_DOWN ? NAV_DOWN : w == VK_RETURN || w == VK_SPACE ? NAV_OK : w == VK_ESCAPE || w == VK_BACK ? NAV_BACK : 0; if (!nav) return 0; if (g_device != 1) g_device = 1; if (nav >= NAV_OK && l & 1 << 30) return 1;
        if (w == VK_ESCAPE && !g_menu) { if (now_ms() - g_since > 700) { LOG("title menu: Esc"); leave_game(); } } else title_nav(nav); return 1; }     /* the first moment is for those who skip the films with Esc */
    if (m == WM_MOUSEMOVE) { if (w & MK_LBUTTON && bar(x, y)) { g_tx = x; g_ty = y; return 0; } if ((x != g_tx || y != g_ty) && (i = at(x, y)) >= 0) g_item = i; g_tx = x; g_ty = y; }
    else if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) { g_tx = x; g_ty = y; if (!bar(x, y) && (i = at(x, y)) >= 0) { g_item = i; choose(); } } else if (m == WM_RBUTTONDOWN) title_nav(NAV_BACK); else if (m == WM_MOUSEWHEEL && last_first() > 0) { g_first = max(min(g_first + ((int)w > 0 ? -1 : 1), last_first()), 0); i = at(g_tx, g_ty); g_item = i >= 0 ? i : max(g_first, min(g_item, g_first + shown() - 1)); } else if (m == WM_MOUSEWHEEL) title_nav((int)w > 0 ? NAV_UP : NAV_DOWN);
    return 0;
}

/* ---- the lessons of src/tutorial.c ---- */
static int flow(int x, int y, int w, int tint, const char *s, int draw) {     /* broken into lines; gives the height */
    char b[120]; int h = 0; while (*s) { int len = (int)strlen(s), n = min(len, (int)sizeof b - 1); memcpy(b, s, n); b[n] = 0; while (n > 1 && (text_w(3, b) > w || (n < len && s[n] != ' '))) b[--n] = 0; if (draw) text(3, x, y + h, tint, b); h += 15; s += n; while (*s == ' ') s++; } return h;
}
int lesson_low(const char *head, const char *body, const char *b, int done) {     /* along the lower edge, beside the minimap: the panels of War of Attrition need the rest */
    int x = 150, w = min(g_w - 300 + (g_w < 768 ? 130 : 0), 640), h, y, mx = (int)M32(0x488220) + (int)M32(0x488230), my = (int)M32(0x488240) + (int)M32(0x488234), on, bx; target_wide(); colours(); h = 49 + flow(0, 0, w - 52, 0, body, 0); y = 478 - h; bx = x + w - 30 - text_w(3, b);
    panel(x, y, w, h); on = mx >= x && mx < x + w && my >= y && my < y + h; if (on && mx >= bx - 10 && my < y + 30) on = 2; text(3, x + 26, y + 14, T_ORANGE, head); flow(x + 26, y + 31, w - 52, T_WHITE, body, 1); text(3, bx, y + 14, done ? T_GREEN : on == 2 ? T_WHITE : T_ORANGE, b); target_end(); return on;
}
int lesson_panel(const char *head, const char *body, const char *button_, int done) {
    int wide = g_w >= 768, x = wide ? 300 : 150, y = wide ? 2 : 70, w = min(400, g_w - x - 234), h, mx = (int)M32(0x488220) + (int)M32(0x488230), my = (int)M32(0x488240) + (int)M32(0x488234), on, bx, by;
    target_wide(); colours(); h = 62 + flow(0, 0, w - 52, 0, body, 0); panel(x, y, w, h); bx = x + w - 30 - text_w(3, button_); by = y + h - 28; on = mx >= x && mx < x + w && my >= y && my < y + h; if (on && *button_ && mx >= bx - 10 && my >= by - 6) on = 2;
    text(3, x + 26, y + 14, T_ORANGE, head); flow(x + 26, y + 31, w - 52, T_WHITE, body, 1); if (*button_) text(3, bx, by, done ? T_GREEN : on == 2 ? T_WHITE : T_ORANGE, button_); target_end(); return on;
}
static int pointed(int x, int y, int w, int h) { int mx = (int)M32(0x488220) + (int)M32(0x488230), my = (int)M32(0x488240) + (int)M32(0x488234); return mx >= x && mx < x + w && my >= y && my < y + h; }
/* A panel is as large as what stands in it: what reached over its edge in one picture makes it larger in the next. Texts that lie over each other or leave the screen are written to the log, for the tests */
static struct { u32 key; short r, b; } g_fit[32]; static struct { short x, y, w, h; char s[28]; } g_put[96]; static int g_puts, g_pan, g_pr, g_pb, g_nr, g_nb; static u32 g_told_[64]; static int g_ntold;
static void complain(const char *what, const char *a, const char *b) { u32 k = 5381; const char *p; int i; for (p = what; *p; p++) k = k * 33 + (u8)*p; for (p = a; *p; p++) k = k * 33 + (u8)*p; for (p = b; *p; p++) k = k * 33 + (u8)*p; for (i = 0; i < min(g_ntold, 64); i++) if (g_told_[i] == k) return; g_told_[g_ntold++ % 64] = k; LOG("ui: \"%s\" %s %s", a, what, b); }
static void put_at(int x, int y, int w, int h, const char *s) {
    int i; if (!g_pan || !*s) return; g_nr = max(g_nr, x + w + 20 - g_pr); g_nb = max(g_nb, y + h + 14 - g_pb); if (x < 2 || x + w > g_w - 2 || y + h > 478) complain("leaves the screen", s, "");
    for (i = 0; i < g_puts; i++) if (x + 2 < g_put[i].x + g_put[i].w && g_put[i].x + 2 < x + w && y + 3 < g_put[i].y + g_put[i].h && g_put[i].y + 3 < y + h) complain("lies over", s, g_put[i].s);
    if (g_puts < 96) { g_put[g_puts].x = (short)x; g_put[g_puts].y = (short)y; g_put[g_puts].w = (short)w; g_put[g_puts].h = (short)h; strncpy(g_put[g_puts].s, s, 27); g_put[g_puts++].s[27] = 0; }
}
int g_tops[2];                                        /* where the last panel and the last page stand: test scripts click on them */
int ui_mid(int h) { return g_tops[0] = max((GH - h) / 2, 2); } int ui_page(int h, int top) { return g_tops[1] = min(max((GH - h) / 2, 2), top); }     /* the top of a panel that stands in the middle of the screen */
/* Nobody is attacked while he reads. Panels of units and buildings come up with every selection, so they do not stop the game by themselves: it waits as soon as the pointer has rested on one
   for a moment, and goes on when he leaves it. The tutorials do not count: their lessons ask for things to be done */
static double g_on_at, g_on_since;
int ui_reading(void) { static int test = -1; double t = now_ms(); if (test < 0) test = getenv("LEDWARS_SCRIPT") && !getenv("LEDWARS_READ"); return !test && !M32(0x4587d4) && playing() && !M32(0x45847c) && t - g_on_at < 200 && t - g_on_since > 350; }
int ui_begin(int x, int y, int w, int h) {
    u32 key = (u32)(x * 7919 + y * 977 + w * 31 + 1); int i = key % 32; target_wide(); colours(); if (g_fit[i].key != key) { g_fit[i].key = key; g_fit[i].r = g_fit[i].b = 0; } w += g_fit[i].r; h += g_fit[i].b; g_pan = i + 1; g_puts = 0; g_nr = g_nb = 0; g_pr = x + w - g_fit[i].r; g_pb = y + h - g_fit[i].b;
    panel(x, y, w, h); i = pointed(x, y, w, h); if (i) { double t = now_ms(); if (t - g_on_at > 200) g_on_since = t; g_on_at = t; if (M32(0x48823c) & 1 || M32(0x48822c)) g_on_since = t + 1e9; /* he acts: the game goes on until the pointer comes back */ } if (i && playing()) M32(0x45883c) = 1; return i;     /* else the game takes a press on the panel for one on the map and lets go of the building */
}
void ui_end(void) { static int trial = -1; if (trial < 0) trial = getenv("LEDWARS_FITTEST") != NULL; if (g_pan && trial) { int r = g_nr, b = g_nb; put_at(40, 40, 60, 14, "control one"); put_at(60, 42, 60, 14, "control two"); g_nr = r; g_nb = b; }     /* proves that the check itself works */ if (g_pan) { g_fit[g_pan - 1].r = (short)max(min(g_nr, 200), 0); g_fit[g_pan - 1].b = (short)max(min(g_nb, 120), 0); g_pan = 0; } target_end(); } int ui_width(const char *s) { return text_w(3, s); }
void ui_wall(int x, int y, int level) {               /* a fortified building or turret: a battlement and one to three lamps */
    static const char *const shape[13] = {" ########## ", " #oo.oo.oo# ", " #oo.oo.oo# ", " #oooooooo# ", " #oo-ooo-o# ", " #--------# ", " #-ooo-oo-# ", " #oooooooo# ", " ##......## ", "  #1.22.3#  ", "   #1223#   ", "    ####    ", "     ##     "};
    int i, j, ink = nearest(190, 194, 200), line = nearest(84, 88, 96), back = nearest(33, 26, 20); target_wide(); known(hd_wall(x, y, level)); for (j = 0; j < 13; j++) for (i = 0; i < 12; i++) { char k = shape[j][i]; if (k != ' ') px(x + i, y + j, k == '#' ? g_metal[1] : k == '.' ? back : k == 'o' ? ink : k == '-' ? line : k - '0' <= level ? g_metal[2] : back); } target_end();
}
void ui_tech(int x, int y, int level) {               /* an upgraded vehicle: a cogwheel and one to three lamps */
    static const char *const shape[13] = {" ########## ", " #.o.oo.o.# ", " #..oooo..# ", " #ooo..ooo# ", " #.o....o.# ", " #ooo..ooo# ", " #..oooo..# ", " #.o.oo.o.# ", " ##......## ", "  #1.22.3#  ", "   #1223#   ", "    ####    ", "     ##     "};
    int i, j, ink, back; ink = nearest(120, 225, 250); back = nearest(20, 45, 60); target_wide(); known(hd_tech(x, y, level)); for (j = 0; j < 13; j++) for (i = 0; i < 12; i++) { char k = shape[j][i]; if (k != ' ') px(x + i, y + j, k == '#' ? g_metal[1] : k == '.' ? back : k == 'o' ? ink : k - '0' <= level ? g_metal[2] : back); } target_end();
}
void ui_flame(int x, int y, int lit) {                /* a zealot: a flame on white */
    static const char *const shape[13] = {" ########## ", " #......o.# ", " #.....oo.# ", " #....ooo.# ", " #.o.oooo.# ", " #.ooo**o.# ", " #.oo***oo# ", " #.oo***oo# ", " ##.o***o## ", "  ##.oo.##  ", "   ##..##   ", "    ####    ", "     ##     "};
    int i, j, a = lit ? nearest(235, 95, 15) : nearest(95, 95, 100), b = lit ? nearest(255, 215, 70) : nearest(145, 145, 150), back = lit ? nearest(236, 228, 205) : nearest(52, 52, 56); target_wide(); known(hd_flame(x, y, lit)); for (j = 0; j < 13; j++) for (i = 0; i < 12; i++) { char k = shape[j][i]; if (k != ' ') px(x + i, y + j, k == '#' ? g_metal[1] : k == '.' ? back : k == 'o' ? a : b); } target_end();
}
void ui_role(int x, int y, int role) {                /* an agent: a bomb, an eye, the white flag of a diplomat, the scales of a lawyer or the words of a negotiator; a dagger for an assassin, white on red in bloodlust; a flame under a halo for a blessed zealot */
    static const char *const shape[9][13] = {{" ########## ", " #......oo# ", " #.....o..# ", " #...oo...# ", " #..oooo..# ", " #.oooooo.# ", " #.oooooo.# ", " #..oooo..# ", " ##..oo..## ", "  ##....##  ", "   ##..##   ", "    ####    ", "     ##     "},
        {" ########## ", " #........# ", " #........# ", " #..oooo..# ", " #.oo..oo.# ", " #oo.oo.oo# ", " #.oo..oo.# ", " #..oooo..# ", " ##......## ", "  ##....##  ", "   ##..##   ", "    ####    ", "     ##     "},
        {" ########## ", " #.ooooo..# ", " #.oooooo.# ", " #.oooooo.# ", " #.oooooo.# ", " #.o......# ", " #.o......# ", " #.o......# ", " ##o.....## ", "  ##....##  ", "   ##..##   ", "    ####    ", "     ##     "},
        {" ########## ", " #...oo...# ", " #oooooooo# ", " #o..oo..o# ", " #oo.oo.oo# ", " #oo.oo.oo# ", " #...oo...# ", " #...oo...# ", " ##.oooo.## ", "  ##....##  ", "   ##..##   ", "    ####    ", "     ##     "},
        {" ########## ", " #........# ", " #.oooooo.# ", " #oooooooo# ", " #o.oo.oo.# ", " #oooooooo# ", " #.oooooo.# ", " #..oo....# ", " ##.o....## ", "  ##....##  ", "   ##..##   ", "    ####    ", "     ##     "},
        {" ########## ", " #...oo...# ", " #...oo...# ", " #...oo...# ", " #...oo...# ", " #...oo...# ", " #.oooooo.# ", " #...oo...# ", " ##..oo..## ", "  ##....##  ", "   ##..##   ", "    ####    ", "     ##     "},
        {" ########## ", " #...oo...# ", " #o..oo..o# ", " #...oo...# ", " #.o.oo.o.# ", " #...oo...# ", " #.oooooo.# ", " #o..oo..o# ", " ##..oo..## ", "  ##.oo.##  ", "   ##..##   ", "    ####    ", "     ##     "},
        {" ########## ", " #..oooo..# ", " #.o....o.# ", " #..oooo..# ", " #....o...# ", " #...oo...# ", " #..oooo..# ", " #..oooo..# ", " ##.oooo.## ", "  ##.oo.##  ", "   ##..##   ", "    ####    ", "     ##     "},
        {" ########## ", " #...oo...# ", " #...oo...# ", " #oooooooo# ", " #.oooooo.# ", " #..oooo..# ", " #.oo..oo.# ", " #........# ", " ##oooooo## ", "  ##....##  ", "   ##oo##   ", "    ####    ", "     ##     "}};
    static u8 field[9], ink[9]; static u32 was; u32 key = 1; int i, j; for (i = 16; i < 246; i += 23) key = key * 31 + g_pal[i];
    if (key != was) { was = key; field[8] = (u8)nearest(190, 80, 10); ink[8] = (u8)nearest(255, 235, 150); field[0] = (u8)nearest(150, 60, 10); field[1] = (u8)nearest(50, 20, 80); field[2] = (u8)nearest(20, 70, 160); field[3] = (u8)nearest(15, 80, 40); field[4] = (u8)nearest(128, 10, 13); ink[4] = (u8)nearest(240, 240, 240); field[5] = (u8)nearest(14, 12, 14); ink[5] = (u8)nearest(225, 25, 30); field[6] = (u8)nearest(150, 8, 12); ink[6] = (u8)nearest(245, 240, 240); field[7] = (u8)nearest(236, 228, 205); ink[7] = (u8)nearest(230, 150, 20); ink[0] = (u8)nearest(20, 20, 20); ink[1] = ink[2] = (u8)nearest(240, 240, 240); ink[3] = (u8)nearest(255, 204, 46); }
    target_wide(); known(hd_role(x, y, role)); for (j = 0; j < 13; j++) for (i = 0; i < 12; i++) { char k = shape[role - 1][j][i]; if (k != ' ') px(x + i, y + j, k == '.' ? field[role - 1] : k == '#' ? g_metal[1] : ink[role - 1]); } target_end();
}
void ui_badge(int x, int y, int rank, int merc) {     /* on the map beside a unit: a shield with one chevron, two, or a star; merc 1: red, 2: the hexagon of a crew, 3: both */
    static const char *const shape[6][13] = {{" ########## ", " #........# ", " #........# ", " #...oo...# ", " #..oooo..# ", " #.oo..oo.# ", " #.o....o.# ", " #........# ", " ##......## ", "  ##....##  ", "   ##..##   ", "    ####    ", "     ##     "},
        {" ########## ", " #...oo...# ", " #..oooo..# ", " #.oo..oo.# ", " #.o.oo.o.# ", " #..oooo..# ", " #.oo..oo.# ", " #.o....o.# ", " ##......## ", "  ##....##  ", "   ##..##   ", "    ####    ", "     ##     "},
        {" ########## ", " #........# ", " #...oo...# ", " #...oo...# ", " #oooooooo# ", " #.oooooo.# ", " #..oooo..# ", " #.oo..oo.# ", " ##......## ", "  ##....##  ", "   ##..##   ", "    ####    ", "     ##     "},
        {"     ##     ", "   ##..##   ", " ##......## ", " #........# ", " #........# ", " #.oooooo.# ", " #.oooooo.# ", " #.oooooo.# ", " #........# ", " #........# ", " ##......## ", "   ##..##   ", "     ##     "},
        {"     ##     ", "   ##..##   ", " ##......## ", " #........# ", " #.oooooo.# ", " #.oooooo.# ", " #........# ", " #.oooooo.# ", " #.oooooo.# ", " #........# ", " ##......## ", "   ##..##   ", "     ##     "},
        {"     ##     ", "   ##..##   ", " ##......## ", " #...oo...# ", " #...oo...# ", " #oooooooo# ", " #.oooooo.# ", " #..oooo..# ", " #.oo..oo.# ", " #........# ", " ##......## ", "   ##..##   ", "     ##     "}};
    int i, j, c = g_metal[rank - 1], f = merc & 1 ? g_field[1] : g_field[0]; target_wide(); known(hd_badge(x, y, rank, merc)); rank += merc & 2 ? 3 : 0; for (j = 0; j < 13; j++) for (i = 0; i < 12; i++) { char k = shape[rank - 1][j][i]; if (k != ' ') px(x + i, y + j, k == '.' ? f : c); } target_end();
}
void ui_bar(int x, int y, int w, int percent) { target_wide(); fill(x, y, w, 6, g_black); fill(x + 1, y + 1, w - 2, 4, g_bar); fill(x + 1, y + 1, (w - 2) * min(max(percent, 0), 100) / 100, 4, g_col8[2]); target_end(); }     /* how far it is */
void ui_cross(int x, int y) { target_wide(); fill(x - 6, y - 2, 13, 5, g_black); fill(x - 2, y - 6, 5, 13, g_black); fill(x - 5, y - 1, 11, 3, g_col8[2]); fill(x - 1, y - 5, 3, 11, g_col8[2]); target_end(); }     /* people work on this building */
void ui_text(int x, int y, int tint, const char *s) { put_at(x, y, text_w(3, s), 14, s); text(3, x, y, tint, s); } void ui_flow(int x, int y, int w, const char *s) { int h = flow(x, y, w, T_WHITE, s, 1); put_at(x, y, h > 15 ? w : min(text_w(3, s), w), h - 1, s); }
int ui_button(int x, int y, int w, const char *s) { int on; w = max(w, text_w(3, s) + 18); put_at(x, y - 3, w, 22, s); on = pointed(x, y - 3, w, 22); fill(x, y - 3, w, 22, on ? g_track : g_bar); text(3, x + 10, y + 1, on ? T_WHITE : T_ORANGE, s); return on; }
void ui_post(int x, int y, u32 four, int corner) { int h = corner ? 16 : 9; if (x < 4 || y < 18 || x > g_w - 12 || y > GH - 4) return; target_wide(); fill(x - 2, y - h, 5, h + 2, g_black); fill(x - 1, y - h + 1, 3, h, (int)M32(four + 8)); if (corner) { fill(x + 3, y - h, 8, 7, g_black); fill(x + 2, y - h + 1, 8, 5, (int)M32(four + 8)); } target_end(); }     /* the border of claimed land: a post, at the corners a flag */
void ui_colours(int x, int y, u32 four) { int i; for (i = 0; i < 4; i++) fill(x + 6 * i, y, 6, 14, (int)M32(four + 4 * i)); }
void lesson_mark(int x, int y, int size) {
    int k, a = 10, c; x -= (int)M32(0x458484); y -= (int)M32(0x458488); if (x + size < 8 || y + size < 8 || x > g_w - 8 || y > GH - 8) { x += size / 2; y += size / 2; size = 24; x = x < 20 ? 8 : x > g_w - 20 ? g_w - 32 : x - 12; y = y < 20 ? 8 : y > GH - 20 ? GH - 32 : y - 12; if (y < 150 && x > 120 && x < 710) y = 150; }     /* out of sight: at the edge in its direction */
    if ((int)(now_ms() / 350) % 3 == 2) return; target_wide(); colours(); c = g_col8[1];
    for (k = 0; k < 4; k++) { int X = k & 1 ? x + size - 3 : x, Y = k & 2 ? y + size - 3 : y; fill(k & 1 ? X - a + 3 : X, Y, a, 3, c); fill(X, k & 2 ? Y - a + 3 : Y, 3, a, c); } target_end();
}

/* ---- per-frame hooks ---- */
void hook_0043F544(Cpu *c);
static s32 g_cx, g_cy; static u32 g_px, g_py; void ui_look(int x, int y) { M32(0x458484) = g_cx = x; M32(0x458488) = g_cy = y; }     /* a jump of the view from inside the frame */
void hook_0043F544(Cpu *c) { orig_0043F544(c); if (g_px) { g_cx = M32(g_px); g_cy = M32(g_py); } }     /* where the map stands before the edge scrolling */
void hook_0043F730(Cpu *c) {                          /* EAX, EDX: map position */
    int dx, dy, lim, x, y, ex = 0, ey = 0, w = (int)M32(0x45859c), h = (int)M32(0x4585a0); g_px = EAX; g_py = EDX; g_cx = M32(g_px); g_cy = M32(g_py);
    settings_flush(0); if (!g_beat) M32(0x458498)++;     /* colour animation: a fixed pace at any frame rate */
    orig_0043F730(c); M32(g_px) = g_cx; M32(g_py) = g_cy;     /* undo its scrolling per frame */
    if (M32(0x458840) || M32(0x45871c) || M32(0x458c1c)) return;
    x = (int)M32(0x488220) + (int)M32(0x488230); y = (int)M32(0x488240) + (int)M32(0x488234);
    dx = g_cx; dy = g_cy; if (film_camera(&dx, &dy)) { lim = (int)M32(0x4585d4) * 32 - w - 16; dx = max(min(dx, lim), 16); lim = (int)M32(0x4585d8) * 32 - h - 4; dy = max(min(dy, lim), 16); M32(g_px) = dx & ~3; M32(g_py) = dy & ~3; return; }
    if (g_set[S_EDGE] && !drag_active()) { ex = x < 16 ? -1 : x > w - 16 ? 1 : 0; ey = y < 16 ? -1 : y > h - 16 ? 1 : 0; }
    if (!input_scroll(ex, ey, &dx, &dy)) return;
    lim = (int)M32(0x4585d4) * 32 - w - 16; dx += g_cx; if (dx > lim) dx = lim; if (dx < 16) dx = lim < 16 ? 0 : 16; lim = (int)M32(0x4585d8) * 32 - h - 4; dy += g_cy; if (dy > lim) dy = lim; if (dy < 16) dy = lim < 16 ? 0 : 16;     /* as in PATCH 0x41756d */ M32(g_px) = dx & ~3; M32(g_py) = dy & ~3;
}
void hook_0043143C(Cpu *c) { u32 f = M32(0x458a2c); orig_0043143C(c); if (!g_beat) M32(0x458a2c) = f; }     /* pointer animation */
void settings_booted(void) { memcpy(g_boot, g_set, sizeof g_boot); g_booted = 1; if (g_was_reset) notice("PC settings were reset to the defaults"); }

void overlay(u8 *out) {
    char b[32]; if (!M32(0x458a08)) return; FB = g_over = out; FW = g_lim = g_w; g_live8 = 1;     /* the whole width: long messages were cut off at column 640 */
    if (g_set[S_SHOWFPS]) { colours(); sprintf(b, "%.0f", g_fpsnow); fill(4, 3, text_w(3, b) + 8, 17, g_black); text(3, 8, 5, T_GREEN, b); }
    if (!film_on() && pact_paused()) { static const char *const w = "Paused while you read"; colours(); fill(g_w / 2 - text_w(3, w) / 2 - 8, 452, text_w(3, w) + 16, 18, g_black); text(3, g_w / 2 - text_w(3, w) / 2, 454, T_WHITE, w); }
    if (g_note_t > now_ms()) { int left = playing() ? 300 : 24, w = min(text_w(3, g_note), g_w - left - 24), h, x = max((g_w - w) / 2, left); colours(); h = flow(0, 0, w, 0, g_note, 0); fill(x - 8, 4, w + 16, h + 5, g_black); flow(x, 7, w, T_WHITE, g_note, 1); }
    g_live8 = 0; g_lim = GW;
}
