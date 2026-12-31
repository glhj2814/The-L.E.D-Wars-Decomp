/* ledwars-launcher: the window. One custom-drawn surface: a list of pages on the left, the rows of the page in the middle,
   help and the Play button below. The settings are the same ones the in-game pages use (src/settings_table.h). */
#include "launcher.h"
#include <windowsx.h>
#include <shellapi.h>
#define COBJMACROS
#include <shlobj.h>
#include <dxgi.h>
#include <xinput.h>

enum { P_GAME, P_DISPLAY, P_GRAPHICS, P_PERF, P_AUDIO, P_CONTROLS, P_KEYS, P_SYSTEM, P_BUILD, P_HD, P_MODS, P_CRASH, PAGES };     /* 1 to 7 are the rows of g_rows */
enum { I_HDR, I_PICK, I_SLIDE, I_BUTTON, I_BIND, I_TOGGLE, I_INFO, I_NOTE, I_BAR, I_CHECK, I_RADIO };
enum { A_NONE, A_BROWSE, A_FIND, A_GAMEDIR, A_USERDIR, A_LOG, A_HDLOG, A_RESET_PAGE, A_RESET_ALL, A_RESET_KEYS, A_MAKE, A_REMOVE, A_CANCEL, A_HDDIR, A_MOD, A_MODDIR, A_CLOSE, A_UPDATE, A_RELEASES, A_AI_SETUP, A_AI_REMOVE, A_TICK, A_PYTHON, A_CR_PICK, A_CR_READ, A_CR_SEND, A_CR_DEL, A_CR_DIR, A_BUILDPAGE, A_RENDERER, A_ATTRITION, A_SOURCE, A_BUILD, A_BUILDCHECK, A_BUILDLOG, A_CLIP, A_CLIPDIR };
typedef struct { int type, act, id, off, y, h; wchar_t label[160], value[600]; const char *help; } Item;

#define SIDE 214
#define HEAD 78
#define FOOT 104
#define MAXI 256
static HWND g_wnd; static HINSTANCE g_inst; static Item g_it[MAXI]; static int g_ni;
static int g_page, g_zone = 1, g_sel, g_col, g_scroll, g_contenth, g_cap, g_armed, g_hotside = -1, g_hotplay, g_drag = -1, g_dpi = 96, g_forced_dpi, g_test, g_running, g_readonly, g_newer;
static wchar_t g_msg[700], g_update[200]; static unsigned long long g_stamp;
static Mod g_mods[MAXMODS]; static int g_nmods;
static int g_consent, g_foot, g_hotfoot = -1, g_nvidia, g_jobdone; static unsigned g_ticks; static unsigned long long g_aibytes;     /* the consent screen; nothing is ticked at first */
#define CLIP_PAGES 5
static const wchar_t *const g_clip[CLIP_PAGES][2] = {     /* also in docs/battle_sounds.txt */
    {L"fah", L"https://www.myinstants.com/en/instant/original-fah-91906/"}, {L"guha", L"https://www.101soundboards.com/sounds/23987221-guha-calebcity"}, {L"oah", L"https://www.101soundboards.com/sounds/24021346-oah"},
    {L"calebcityj", L"https://www.101soundboards.com/sounds/23987222-calebcityj"}, {L"he needs some milk", L"https://www.101soundboards.com/sounds/31294196-he-needs-some-milk-sound-effect-hd"}};
static int g_war = -1, g_warsel;         /* War of Attrition: 1 build it in, 0 leave it out, -1 not chosen yet; the one marked now */
static int g_renderer = -1, g_rsel;     /* the renderer the player picked, -1: the recommended one; the one marked now */
static HFONT g_font[5]; enum { F_TITLE, F_HEAD, F_BODY, F_SMALL, F_PLAY, F_LABEL };
static unsigned char *g_pic; static int g_picw, g_pich; static wchar_t g_picdir[PATHN];

static const COLORREF C_BG = RGB(14, 12, 10), C_PANEL = RGB(24, 20, 16), C_ROW = RGB(62, 42, 20), C_LINE = RGB(84, 62, 34), C_GOLD = RGB(255, 198, 70), C_ORANGE = RGB(255, 140, 40),
    C_GREEN = RGB(140, 225, 70), C_TEXT = RGB(236, 230, 218), C_DIM = RGB(170, 160, 146), C_GREY = RGB(136, 128, 116), C_WARN = RGB(255, 120, 90);
static const wchar_t *const g_side[PAGES] = {L"Game", L"Display", L"Graphics", L"Performance", L"Audio", L"Controls", L"Buttons and keys", L"System", L"Build the game", L"AI upscaling", L"Mods", L"Crash reports"};

/* ---- units: everything is laid out as if at 96 DPI ---- */
static int S(int v) { return MulDiv(v, g_dpi, 96); }
static int U(int v) { return MulDiv(v, 96, g_dpi); }
static void client(int *w, int *h) { RECT r; GetClientRect(g_wnd, &r); *w = U(r.right); *h = U(r.bottom); }
static void fonts(void) {
    static const int size[5] = {30, 14, 15, 13, 20}, weight[5] = {FW_HEAVY, FW_BOLD, FW_NORMAL, FW_NORMAL, FW_BOLD}; int i;
    for (i = 0; i < 5; i++) { if (g_font[i]) DeleteObject(g_font[i]); g_font[i] = CreateFontW(-S(size[i]), 0, 0, 0, weight[i], 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"); }
}

/* ---- the background: the title picture of the player's own game, darkened. Font, logo, buttons and icon come with it ---- */
static void load_picture(void) {
    static int ok = -1, dpi; if (ok == g_gameok && dpi == g_dpi && !wcscmp(g_picdir, g_gamedir)) return; ok = g_gameok; dpi = g_dpi; wcscpy(g_picdir, g_gamedir); free(g_pic); g_pic = look_load(g_wnd, g_dpi, &g_picw, &g_pich);
}

int preset_hd(void) { wchar_t d[PATHN], p[PATHN]; hd_dirname(d); join(p, d, L"art.pack"); return file_exists(p); }
static void load(void) { sf_load(); preset_changed(S_PRESET); }     /* Automatic follows this PC, also when the file was written on another one */

/* ---- numbers that depend on this PC, counted the way the game counts them ---- */
static HMONITOR g_mons[16]; static int g_nmons;
static BOOL CALLBACK mon_cb(HMONITOR h, HDC d, LPRECT r, LPARAM p) { MONITORINFO mi = {sizeof mi}; (void)d; (void)r; (void)p; GetMonitorInfoW(h, &mi); if (g_nmons < 16) { if (mi.dwFlags & MONITORINFOF_PRIMARY) { memmove(g_mons + 1, g_mons, g_nmons * sizeof *g_mons); g_mons[0] = h; } else g_mons[g_nmons] = h; g_nmons++; } return TRUE; }
static int monitors(void) { g_nmons = 0; EnumDisplayMonitors(NULL, NULL, mon_cb, 0); return g_nmons ? g_nmons : 1; }
static int window_sizes(void) {
    MONITORINFO mi = {sizeof mi}; int k = 1, w = GW, n = monitors(); GetMonitorInfoW(g_mons[g_set[S_MONITOR] < n ? g_set[S_MONITOR] : 0], &mi);
    if (g_set[S_WIDE]) { w = (mi.rcMonitor.right - mi.rcMonitor.left) * GH / max(1, mi.rcMonitor.bottom - mi.rcMonitor.top); w = (w + 16) / 32 * 32; w = w < GW ? GW : w > 1728 ? 1728 : w; }
    while (k < 8 && w * (k + 1) <= mi.rcWork.right - mi.rcWork.left - 16 && GH * (k + 1) <= mi.rcWork.bottom - mi.rcWork.top - 40) k++; return k;
}
static wchar_t g_ad[16][128]; static int g_nad = -1;
static int adapters(void) {
    IDXGIFactory *f; IDXGIAdapter *a; DXGI_ADAPTER_DESC d; int i;
    if (g_nad >= 0) return g_nad; g_nad = 0; if (FAILED(CreateDXGIFactory(&IID_IDXGIFactory, (void **)&f))) return 0;
    for (i = 0; i < 16 && SUCCEEDED(IDXGIFactory_EnumAdapters(f, i, &a)); i++) { IDXGIAdapter_GetDesc(a, &d); IDXGIAdapter_Release(a); if (d.VendorId == 0x1414) break; if (d.VendorId == 0x10DE) g_nvidia = 1; wcsncpy(g_ad[g_nad++], d.Description, 127); }
    IDXGIFactory_Release(f); return g_nad;
}
static int top_of(int id) { int a, b; settings_range(id, &a, &b); if (id == S_MONITOR) b = monitors() - 1; if (id == S_WINSIZE) b = window_sizes(); if (id == S_DEVICE) b = adapters() + 1; return b; }
static void value_of(int id, wchar_t *o) {
    char b[64]; int v = g_set[id];
    if (id == S_MONITOR) _snwprintf(o, 120, L"%d of %d", v + 1, monitors());
    else if (id == S_DEVICE && v && v <= adapters()) _snwprintf(o, 120, L"%s", g_ad[v - 1]);
    else { settings_value(id, b); _snwprintf(o, 120, L"%hs", b); }
    o[120] = 0;
}

/* ---- the rows of each page ---- */
static Item *item(int type, int act, int id, const char *help, const wchar_t *fmt, ...) {
    static Item spare; Item *t = g_ni < MAXI ? &g_it[g_ni++] : &spare; va_list ap; memset(t, 0, sizeof *t); t->type = type; t->act = act; t->id = id; t->help = help;
    va_start(ap, fmt); _vsnwprintf(t->label, 159, fmt, ap); va_end(ap); return t;
}
static void val(Item *t, const wchar_t *fmt, ...) { va_list ap; va_start(ap, fmt); _vsnwprintf(t->value, 599, fmt, ap); va_end(ap); t->value[599] = 0; }
#define HEADER(s) item(I_HDR, 0, 0, NULL, L"%s", s)
#define NOTE(s) val(item(I_NOTE, 0, 0, NULL, L""), L"%s", s)
static int armed(int act, int id) { return g_armed == (act << 8 | id) + 1; }
static Item *button(int act, int id, const char *help, const wchar_t *label) { return item(I_BUTTON, act, id, help, L"%s", armed(act, id) ? L"Press again to confirm" : label); }
static void sizes(unsigned long long n, wchar_t *o) { if (n >= 1000000000) _snwprintf(o, 31, L"%.2f GB", n / 1e9); else _snwprintf(o, 31, L"%.1f MB", n / 1e6); o[31] = 0; }

static void page_game(void) {
    wchar_t exe[PATHN]; Item *t;
    HEADER(L"Your copy of L.E.D. Wars");
    t = item(I_INFO, 0, 0, NULL, L"Game folder"); val(t, L"%s", *g_gamedir ? g_gamedir : L"Not chosen");
    t = item(I_INFO, 0, 0, NULL, L"Status"); val(t, L"%s", g_gameok && !*g_gamewhy ? L"Found. LED.exe 1.15b and the game files are in order." : g_gamewhy); t->id = g_gameok ? 1 : 2;
    button(A_BROWSE, 0, "Choose the folder that holds LED.exe. The launcher only reads from it.", L"Choose game folder...");
    button(A_FIND, 0, "Looks next to the launcher for a folder with LED.exe.", L"Look again");
    if (g_gameok) button(A_GAMEDIR, 0, "Shows the game folder in Explorer.", L"Open game folder");
    game_exe(exe);
    HEADER(L"The remaster");
    t = item(I_INFO, 0, 0, NULL, L"ledwars.exe"); val(t, L"%s", file_exists(exe) ? exe : L"Not built yet."); t->id = file_exists(exe) ? 0 : 2;
    button(A_BUILDPAGE, 0, "Makes ledwars.exe on this PC from your own game.", L"Build the game...");
    t = item(I_INFO, 0, 0, NULL, L"Settings and saves"); val(t, L"%s", g_userdir);
    NOTE(L"The launcher and the remaster never write into the game's own files. Saves, settings and upscaled files go into the folder above.");
}
static void page_rows(int page) {
    const Row *r; wchar_t v[128]; Item *t; if (page == P_DISPLAY) { wchar_t exe[PATHN]; hdr_look(installed_renderers(exe) == 1 << R_OPENGL); }
    for (r = g_rows[page]; r->type >= 0; r++) {
        if (r->type == HDR) { if (r->label && *r->label) item(I_HDR, 0, 0, NULL, L"%hs", r->label); }
        else if (r->type == PICK || r->type == SLIDE) {
            const char *why = settings_why_not(r->id, monitors()); if (r->id == S_DEVICE && adapters() == 0) why = "No graphics card was found.";
            t = item(r->type == PICK ? I_PICK : I_SLIDE, 0, r->id, why ? why : r->id == S_PRESET ? preset_help() : r->help, L"%hs", r->label); t->off = why != NULL; value_of(r->id, v); val(t, L"%s", v);
        } else if (r->type == BUTTON && r->id == B_PAGE) { HEADER(L""); button(A_RESET_PAGE, page, r->help, L"Reset this page"); }
        else if (r->type == BUTTON && r->id == B_FOLDER) { button(A_USERDIR, 0, r->help, L"Open settings folder"); }
        else if (r->type == BUTTON && r->id == B_ALL) button(A_RESET_ALL, 0, "Puts every setting, key and button back. Saved games and the mod list stay.", L"Reset all PC settings");
        else if (r->type == INFO && r->id == I_FILE) { wchar_t p[PATHN]; sf_path(p); t = item(I_INFO, 0, 0, NULL, L"%hs", r->label); val(t, L"%s", p); }
    }
    if (page == P_SYSTEM) {
        HEADER(L"Launcher");
        t = item(I_TOGGLE, A_CLOSE, 0, "Whether the launcher closes itself once the game has started.", L"Close the launcher when the game starts"); val(t, L"%s", g_close_on_play ? L"On" : L"Off");
        HEADER(L"Logs");
        button(A_LOG, 0, "The game writes ledwars.log next to ledwars.exe. It helps when something goes wrong.", L"Open game log");
        button(A_HDLOG, 0, "What the HD tools printed the last times they ran.", L"Open HD tools log");
#ifdef LEDWARS_UPDATES
        if (*LEDWARS_REPO) { HEADER(L"Updates"); button(A_UPDATE, 0, "Asks GitHub for the newest release. Nothing is downloaded.", L"Check for a new version"); if (*g_update) NOTE(g_update); if (g_newer) button(A_RELEASES, 0, "Opens the download page in your browser.", L"Open the download page"); }
#endif
    }
}
static void page_keys(void) {
    int i, k; Item *t;
    for (i = 0; i < g_nact; i++) {
        if (g_act[i].kind == 4) { item(I_HDR, 0, 0, NULL, L"%hs", g_act[i].name); continue; }
        t = item(I_BIND, 0, i, "Enter or click: choose a new key or button. Delete: remove. D: default. One that is taken changes places.", L"%hs", g_act[i].name);
        for (k = 0; k < 3; k++) { const char *s = k == 0 ? key_name(g_key[i]) : k == 1 ? mouse_name(g_mouse[i]) : btn_name(g_btn[i]); _snwprintf(t->value + 40 * k, 39, L"%hs", s); }
    }
    HEADER(L""); button(A_RESET_KEYS, 0, "Puts every key and button back to its default.", L"Reset buttons and keys");
}
/* ---- the consent screen: what each part would download, before anything goes over the network ---- */
static unsigned missing_comps(const Plan *p, unsigned ticks) {
    unsigned m = 0; int i, k; for (i = 0; i < AI_FEATURES; i++) if (ticks >> i & 1) for (k = 0; k < p->ncomps; k++) if (p->feat[i].comps >> k & 1 && p->comp[k].state != 1) m |= 1u << k; return m;
}
/* free space on the disk of a folder that may not exist yet; 0: not known */
static unsigned long long room_at(const wchar_t *dir) {
    wchar_t d[PATHN + 2], *s; ULARGE_INTEGER f; wcsncpy(d, dir, PATHN - 1); d[PATHN - 1] = 0;
    while (!dir_exists(d) && (s = wcsrchr(d, L'\\')) != NULL && s - d >= 2) *s = 0;
    s = d + wcslen(d); if (s > d && s[-1] != L'\\') wcscpy(s, L"\\");     /* E: alone would be the current folder there, and network names need it */
    return GetDiskFreeSpaceExW(d, &f, NULL, NULL) ? f.QuadPart : 0;
}
static void totals(const Plan *p, unsigned ticks, unsigned long long *down, unsigned long long *disk, unsigned long long *room) {
    unsigned m = missing_comps(p, ticks); int k;
    *down = *disk = 0; for (k = 0; k < p->ncomps; k++) if (m >> k & 1) { *down += p->comp[k].down; *disk += p->comp[k].disk; }
    *room = room_at(g_userdir);
}
static int can_download(void) {
    Plan p; unsigned long long down, disk, room; ai_plan(&p); if (p.state != PLAN_READY || !missing_comps(&p, g_ticks)) return 0;
    totals(&p, g_ticks, &down, &disk, &room); return down + disk + 300000000 <= room;
}
static void page_consent(void) {
    static Plan p; int i, k; unsigned m; Item *t; wchar_t a[32], b[32], list[600];
    ai_plan(&p);
    HEADER(L"Set up AI tools");
    NOTE(L"Optional. The game, its HD filter and every setting work fully without this. Nothing has been downloaded, and nothing is until you press Download.\n"
         L"The downloads come from other people's sites, listed below. No game files and nothing about you are sent, only the ordinary request for each file. What AI makes is invented detail: a guess, not the original.");
    if (p.state == PLAN_NONE || p.state == PLAN_WORKING) { NOTE(L"Looking at what is already here..."); return; }
    if (p.state == PLAN_NOPYTHON) { NOTE(L"Setting up needs Python 3.10 to 3.13, 64-bit, and none was found. Get it from python.org, install it, then open this screen again. The launcher does not install Python."); button(A_PYTHON, 0, "Opens python.org in your browser.", L"Open python.org"); return; }
    if (p.state == PLAN_FAILED) { NOTE(p.error); return; }
    if (!wcscmp(p.variant, L"cpu")) NOTE(L"No NVIDIA graphics card was found, so the smaller processor-only PyTorch is used. Making HD pictures and films this way is very slow.");
    for (i = 0; i < AI_FEATURES; i++) {
        unsigned long long down = 0, disk = 0; Feature *f = &p.feat[i];
        HEADER(f->name);
        m = missing_comps(&p, 1u << i); for (k = 0; k < p.ncomps; k++) if (m >> k & 1) { down += p.comp[k].down; disk += p.comp[k].disk; }
        t = item(I_CHECK, A_TICK, i, f->installed ? "Already installed." : "Space or Enter ticks or unticks it.", L"%s", f->installed ? L"Installed" : g_ticks >> i & 1 ? L"Selected" : L"Not selected");
        t->off = f->installed; if (!f->installed) { sizes(down, a); sizes(disk, b); val(t, L"%s download, %s on disk", a, b); }
        list[0] = 0; for (k = 0; k < p.ncomps; k++) if (f->comps >> k & 1) { wchar_t *c = wcschr(p.comp[k].title, L','); size_t n = wcslen(list); _snwprintf(list + n, 599 - n, L"%s%.*s", n ? L", " : L"", (int)(c ? c - p.comp[k].title : wcslen(p.comp[k].title)), p.comp[k].title); list[599] = 0; }
        val(item(I_NOTE, 0, 0, NULL, L""), L"%s\nUses: %s.", f->what, list);
    }
    HEADER(L"The downloads, each one once");
    for (k = 0; k < p.ncomps; k++) {
        Comp *c = &p.comp[k]; t = item(I_NOTE, 0, 0, NULL, L""); sizes(c->down, a); sizes(c->disk, b);
        if (c->state == 1) val(t, L"%s\nAlready installed.", c->title);
        else if (c->state == 2) val(t, L"%s\nAlready on this PC, so not downloaded. %s on disk. Licence: %s. First source: %s", c->title, b, c->licence, c->hosts);
        else val(t, L"%s\n%s to download, %s on disk. From %s. Licence: %s.", c->title, a, b, c->hosts, c->licence);
    }
    NOTE(L"Sizes on disk are approximate. Everything goes into the ai folder next to your settings; the system Python is not changed, and one button removes it all.");
}

/* the progress text with the time left, judged by this run on this PC; nothing until there is enough to judge by */
static void progress(Item *t, const Job *j) {
    unsigned long long s = (GetTickCount64() - j->since) / 1000, left;
    if (j->percent < 3 || j->percent > 99 || s < 20) { val(t, L"%s", j->text); return; } left = s * (100 - j->percent) / j->percent;
    if (left < 60) val(t, L"%s  Less than a minute left.", j->text); else val(t, L"%s  About %llu min left.", j->text, (left + 59) / 60);
}
/* where the files go. The page is laid out again at every move of the mouse, so the disk is asked once a second at most. */
static unsigned long long hd_room(void) { static unsigned long long n, at; wchar_t d[PATHN]; if (!at || GetTickCount64() - at > 1000) { hd_dirname(d); n = room_at(d); at = GetTickCount64(); } return n; }

static void page_hd(void) {
    static const wchar_t *const name[] = {L"HD art", L"HD films", L"Enhanced sound"}, *const make[] = {L"Create HD art", L"Create HD films", L"Create enhanced sound"};
    static const char *const help[] = {"Makes sharper versions of the game's pictures from your own copy. Used when Art style is set to AI HD art.",
        "Makes sharper versions of the films from your own copy. This takes the longest.", "Cleans up the game's sounds and film speech from your own copy. Used when Enhanced sound is on. No AI."};
    static const int feature[] = {AI_ART, AI_FILMS, AI_SOUND};
    static const unsigned long long need[] = {210000000, 140000000, 70000000};     /* what the finished files take */
    wchar_t sz[32], fr[32]; Job j; Item *t; int k, voices, have[AI_FEATURES]; unsigned long long room;
    if (g_consent) { page_consent(); return; }
    hd_job(&j); for (k = 0; k < AI_FEATURES; k++) have[k] = !(j.running && j.kind == HD_REMOVE) && ai_installed(k);     /* not looking while it is taken away */ voices = hd_voices();
    NOTE(L"AI upscaling is optional: the game works fully without it. The files are made on this PC from your own game, with tools that are not installed unless you choose to.");
    HEADER(L"AI tools");
    t = item(I_INFO, 0, 0, NULL, L"Installed");
    if (have[0] || have[1] || have[2] || have[3]) { val(t, L"%s%s%s%s", have[AI_SOUND] ? L"Sound without AI.  " : L"", have[AI_ART] ? L"HD art.  " : L"", have[AI_FILMS] ? L"HD films.  " : L"", have[AI_VOICES] ? L"AI voices." : L""); t->id = 1; }
    else val(t, L"Not installed. %s", g_ai_declined ? L"You chose not to; nothing was downloaded." : L"");
    if (j.running && j.kind == HD_SETUP) { t = item(I_BAR, 0, j.percent, NULL, L"Setting up"); val(t, L"%s", j.text); button(A_CANCEL, 0, "Stops. What was downloaded is kept, and Set up continues from there.", L"Cancel"); }
    else if (j.running && j.kind == HD_REMOVE) val(item(I_INFO, 0, 0, NULL, L""), L"Removing...");
    else {
        t = button(A_AI_SETUP, 0, "Shows what there is, the sizes, sources and licences. Nothing is downloaded before you agree.", L"Set up AI tools..."); t->off = j.running;
        if (ai_present()) { t = button(A_AI_REMOVE, 0, "Deletes the ai folder next to your settings, and nothing else. Press twice. Upscaled files already made stay.", L"Remove AI tools"); if (armed(A_AI_REMOVE, 0)) { sizes(g_aibytes, sz); _snwprintf(t->label, 159, L"Press again to remove %s", sz); } t->off = j.running; }
        if (j.done && (j.kind == HD_SETUP || j.kind == HD_REMOVE)) { t = item(I_INFO, 0, 0, NULL, L"Last run"); val(t, L"%s", j.text); t->id = j.failed ? 2 : 1; }
    }
    for (k = 0; k < HD_KINDS; k++) {
        HdInfo i = hd_info(k); HEADER(name[k]); t = item(I_INFO, 0, 0, NULL, L"On disk");
        if (!i.files) val(t, L"%s", g_gameok || k == HD_ART ? L"Not created" : L"Choose the game folder first");
        else if (i.files == i.partial) val(t, L"Not finished. Create again, or delete what is left.");
        else { sizes(i.bytes, sz); val(t, i.files == 1 ? L"%d file, %s" : L"%d files, %s", i.files, sz); t->id = 1; }
        if (j.running && j.kind == k) {
            t = item(I_BAR, 0, j.percent, NULL, L"Creating"); progress(t, &j);
            button(A_CANCEL, k, "Stops the tool and everything it started.", L"Cancel");
        } else {
            int tight; unsigned long long want = need[k] + need[k] / 5;
            if (k != HD_ART) want = (want > i.bytes ? want - i.bytes : 0) + 50000000;     /* films and sounds are replaced one by one, the art as a whole */
            room = hd_room(); tight = room && room < want;
            if (!i.files || tight) { t = item(I_INFO, 0, 0, NULL, L"Needs"); sizes(tight ? want : need[k], sz); sizes(room, fr); if (room) val(t, L"About %s. Free on this disk: %s.", sz, fr); else val(t, L"About %s.", sz); t->id = tight ? 2 : 0; }
            t = button(A_MAKE, k, help[k], make[k]); t->off = j.running || !g_gameok || !have[feature[k]] || tight;
            if (t->off) t->help = tight ? "Not enough free space on this disk." : j.running ? "Wait for the other job, or cancel it." : !g_gameok ? "Choose the game folder first." : "Not installed. Use Set up AI tools above first.";
            if (i.files) { t = button(A_REMOVE, k, "Removes only the files the tool makes. Press twice.", L"Delete"); if (armed(A_REMOVE, k)) { sizes(i.bytes, sz); _snwprintf(t->label, 159, L"Press again to delete %s", sz); } t->off = j.running; }
            if (j.done && j.kind == k) { t = item(I_INFO, 0, 0, NULL, L"Last run"); val(t, L"%s", j.text); t->id = j.failed ? 2 : 1; }
        }
    }
    HEADER(L"AI voices");
    t = item(I_INFO, 0, 0, NULL, L"In the sound"); val(t, L"%s", voices == 1 ? L"Added" : voices == 2 ? L"Not finished. Create enhanced sound again, then add them." : L"Not added"); t->id = voices == 1;
    if (j.running && j.kind == HD_VOICES) { t = item(I_BAR, 0, j.percent, NULL, L"Adding"); progress(t, &j); button(A_CANCEL, 0, "Stops the tool.", L"Cancel"); }
    else {
        HdInfo i = hd_info(HD_SOUND); t = button(A_MAKE, HD_VOICES, "An AI model adds high tones to the voices of the enhanced sound. What it adds is invented.", L"Add AI voices");
        t->off = j.running || !have[AI_VOICES] || !i.files || voices; if (t->off) t->help = j.running ? "Wait for the other job, or cancel it." : !have[AI_VOICES] ? "Not installed. Use Set up AI tools above first." : voices ? "To start over, create enhanced sound again." : "Create enhanced sound first.";
        if (j.done && j.kind == HD_VOICES) { t = item(I_INFO, 0, 0, NULL, L"Last run"); val(t, L"%s", j.text); t->id = j.failed ? 2 : 1; }
    }
    HEADER(L"Files");
    button(A_HDLOG, 0, "What the HD tools and the setup printed the last times they ran.", L"Open HD tools log");
    button(A_HDDIR, 0, "Shows the folder with the upscaled files.", L"Open folder");
}
static void page_mods(void) {
    int i; Item *t;
    HEADER(L"Mods in the game's mods folder");
    g_nmods = mods_list(g_mods, MAXMODS);
    if (!g_gameok) NOTE(L"Choose the game folder first.");
    else if (!g_nmods) NOTE(L"No mods found. A mod is a folder or a .zip file inside \"mods\" in the game folder, with files named and arranged like the game's own, for example mods\\name\\GFX\\TITLE.PCX.");
    for (i = 0; i < g_nmods; i++) {
        t = item(I_TOGGLE, A_MOD, i, g_mods[i].bad ? "The game cannot read this name. Rename it using plain letters." : "Turned off mods stay on disk. The change counts from the next start.", L"%s", g_mods[i].name);
        t->off = g_mods[i].bad; val(t, L"%s", g_mods[i].bad ? L"Unusable name" : g_mods[i].off ? L"Off" : L"On");
    }
    if (g_nmods > 1) NOTE(L"Where two mods have the same file, the one further down the list wins. The game loads at most 32.");
    HEADER(L""); t = button(A_MODDIR, 0, "Shows the mods folder, or the game folder if there is none yet.", L"Open mods folder"); t->off = !g_gameok;
}

static Crash g_cr[MAXCRASH]; static int g_ncr, g_icr;
static void page_crash(void) {
    Item *t; char *s, what[120] = ""; const wchar_t *n;
    HEADER(L"Saved on this PC"); g_ncr = crash_list(g_cr, MAXCRASH); if (g_icr >= g_ncr) g_icr = 0;
    if (!g_ncr) { NOTE(L"No crash reports. When the game crashes, it saves a report here. Nothing is sent by itself."); return; }
    n = g_cr[g_icr].name; if ((s = crash_text(&g_cr[g_icr])) != NULL) crash_what(s, what, sizeof what); free(s);
    t = item(I_TOGGLE, A_CR_PICK, 0, "The newest comes first. The game keeps the last 20.", L"Report"); val(t, L"%d of %d", g_icr + 1, g_ncr);
    t = item(I_INFO, 0, 0, NULL, L"When"); val(t, L"%.4s-%.2s-%.2s  %.2s:%.2s", n + 6, n + 10, n + 12, n + 15, n + 17);
    t = item(I_INFO, 0, 0, NULL, L"What"); val(t, L"%hs", *what ? what : "This report cannot be read.");
    button(A_CR_READ, 0, "Opens the report as text.", L"Read report");
    if (*LEDWARS_REPO) { t = button(A_CR_SEND, 0, "Opens your browser with the report filled in. You decide there whether to submit it.", L"Send to GitHub..."); t->off = !*what; }
    button(A_CR_DEL, 0, "Deletes this report from your PC.", L"Delete report"); button(A_CR_DIR, 0, "Shows the folder with the reports.", L"Open folder");
    HEADER(L"What is in a report");
    NOTE(L"The error, where in the program it happened, the mission, your changed settings, your PC's specs (processor, graphics card, memory and Windows version) and the game's log. Your name, the PC's name, folder names, names of saved games and mods, and network addresses are taken out.");
    if (*LEDWARS_REPO) NOTE(L"Reports on GitHub are public, and you need a free GitHub account. Nothing is posted until you press the button to submit it there.");
}
/* ---- building the game ---- */
static int installed_renderers(wchar_t *exe) {      /* asked again only when the file changed */
    static wchar_t was[PATHN]; static WIN32_FILE_ATTRIBUTE_DATA old; static int bits; WIN32_FILE_ATTRIBUTE_DATA d;
    game_exe(exe); if (!file_exists(exe) || !GetFileAttributesExW(exe, GetFileExInfoStandard, &d)) return 0;
    if (wcscmp(was, exe) || CompareFileTime(&d.ftLastWriteTime, &old.ftLastWriteTime) || d.nFileSizeLow != old.nFileSizeLow) { wcscpy(was, exe); old = d; bits = renderers_in(exe); }
    return bits;
}
static int python_here(void) {      /* the page is laid out again at every move of the mouse: look now and then only */
    static int ok; static ULONGLONG at; wchar_t p[PATHN]; if (!at || GetTickCount64() - at > 2000) { ok = build_python(p); at = GetTickCount64(); } return ok;
}
static void page_build(void) {
    static char why_a[R_COUNT][400]; Pc pc; Rec rec = {R_D3D11, 0, L""}; Item *t; Job j; wchar_t names[80], why[300], exe[PATHN], src[PATHN], list[1500], *line, *next; const wchar_t *stop = NULL; int i, have, known = pc_get(&pc), source, python;
    HEADER(L"This PC");
    if (!known) NOTE(L"Looking at this PC...");
    else {
        if (pc.win_major) { t = item(I_INFO, 0, 0, NULL, L"Windows"); val(t, L"Windows %d, build %d", pc.win_major == 10 && pc.win_build >= 22000 ? 11 : pc.win_major, pc.win_build); }
        for (i = 0; i < pc.ngpu; i++) {
            int own = pc.gpu[i].vram >= 256u << 20; double gb = (own ? pc.gpu[i].vram : pc.gpu[i].shared) / 1073741824.0;     /* as cards are sold */
            t = item(I_INFO, 0, 0, NULL, L"Graphics card"); val(t, own ? L"%s, %.1f GB of its own memory" : L"%s, shares up to %.1f GB with the system", pc.gpu[i].name, gb);
        }
        if (!pc.ngpu) { t = item(I_INFO, 0, 0, NULL, L"Graphics card"); val(t, L"None found"); }
        t = item(I_INFO, 0, 0, NULL, L"Direct3D");
        if (pc.d3d_hw) val(t, L"Feature level %d_%d on the graphics card. Direct3D 12: %s.", pc.d3d_hw >> 12, pc.d3d_hw >> 8 & 15, pc.d3d12 ? L"yes" : L"no"); else val(t, L"Only in software");
        t = item(I_INFO, 0, 0, NULL, L"Vulkan");
        if (pc.vk_major) val(t, L"%d.%d, %hs", pc.vk_major, pc.vk_minor, pc.vk_name); else val(t, L"Not found");
        t = item(I_INFO, 0, 0, NULL, L"OpenGL");
        if (pc.gl_major) val(t, L"%d.%d, %hs", pc.gl_major, pc.gl_minor, pc.gl_name); else val(t, L"Not found");
        rec = recommend(&pc);
    }
    HEADER(L"Renderer: what the game draws with");
    g_rsel = g_renderer >= 0 && !(known && renderer_blocked(&pc, g_renderer, why, 300)) ? g_renderer : rec.renderer;
    for (i = 0; i < R_COUNT; i++) {
        int off = known && renderer_blocked(&pc, i, why, 300), best = known && i == rec.renderer;
        if (off) WideCharToMultiByte(CP_ACP, 0, why, -1, why_a[i], sizeof why_a[i], NULL, NULL);
        t = item(I_RADIO, A_RENDERER, i, off ? why_a[i] : "The game is built with the marked one only. Enter or Space marks it.", L"%s", g_rname[i]); t->off = off;
        val(t, L"%s", off ? L"Cannot run on this PC" : best ? (rec.software ? L"Recommended, in software" : L"Recommended") : L"");
        if (off) NOTE(why);
        else if (best) NOTE(rec.why);
    }
    have = installed_renderers(exe);
    t = item(I_INFO, 0, 0, NULL, L"Built now");
    if (!have) val(t, L"The game is not built yet.");
    else {
        for (names[0] = 0, i = 0; i < R_COUNT; i++) if (have >> i & 1) { if (*names) wcscat(names, L", "); wcscat(names, g_rname[i]); }
        val(t, L"ledwars.exe draws with %s, %s War of Attrition.", names, have & HAS_ATTRITION ? L"with" : L"without"); t->id = 1;
    }
    NOTE(L"Only the marked renderer is built in. To change it later, build the game again.");

    HEADER(L"Optional: War of Attrition");
    g_warsel = g_war >= 0 ? g_war : have ? (have & HAS_ATTRITION) != 0 : 1;      /* at first as it is now */
    NOTE(L"A new mode that was not in the original game: huge maps, up to four armies, alliances, spies, mercenaries and two stories. Without it you have the original campaign and multiplayer with all improvements.");
    t = item(I_RADIO, A_ATTRITION, 1, "The mode and its maps are built into the game. Enter or Space marks it.", L"Install it"); val(t, L"%s", have & HAS_ATTRITION ? L"Installed" : L"");
    t = item(I_RADIO, A_ATTRITION, 0, "The menus do not show the mode, and its maps are left out. Enter or Space marks it.", L"Leave it out"); val(t, L"%s", have && !(have & HAS_ATTRITION) ? L"Not installed" : L"");
    if (have && g_warsel != ((have & HAS_ATTRITION) != 0)) NOTE(g_warsel ? L"Press \"Build the game\" below to add it." : L"Press \"Build the game\" below to remove it. Saved games stay, but battles of this mode cannot go on without it.");

    HEADER(L"Optional: battle sounds");
    NOTE(L"Clips for War of Attrition: one is heard when a soldier falls, and \"fah\" when an enemy surrenders or is destroyed. They belong to other people and are not included. Each button opens a page in your browser. Download the clip there and put it into the sound folder. Without clips you hear the original sounds.");
    for (i = 0; i < CLIP_PAGES; i++) button(A_CLIP, i, "Opens the page of this clip in your browser. The launcher downloads nothing itself.", g_clip[i][0]);
    t = button(A_CLIPDIR, 0, "Makes the folder woa_sounds in your game folder if needed, and shows it.", L"Open sound folder"); t->off = !g_gameok;

    HEADER(L"Source");
    source = source_find(src); python = python_here();
    t = item(I_INFO, 0, 0, NULL, L"Source folder"); val(t, L"%s", source ? src : L"Not found"); t->id = source ? 0 : 2;
    if (!source) NOTE(L"A release holds it in a folder named \"source\" next to the launcher. If yours is somewhere else, choose it here.");
    button(A_SOURCE, 0, "Choose the folder with the remaster's source code, the one that holds CMakeLists.txt.", L"Choose source folder...");

    HEADER(L"Build");
    NOTE(L"The game program is made on this PC from your own LED.exe. It needs Visual Studio 2022 with C++, CMake, Ninja, Python 3.10 or newer and the Python package capstone. Nothing is installed or downloaded for you.");
    if (!python) { NOTE(L"Python 3 was not found. Get it from python.org and install it, then come back to this page."); button(A_PYTHON, 0, "Opens python.org in your browser.", L"Open python.org"); }
    hd_job(&j);
    if (j.running && j.kind == HD_BUILD) { t = item(I_BAR, 0, j.percent, NULL, L"Building"); progress(t, &j); button(A_CANCEL, 0, "Stops the build and everything it started. The game you have stays as it is.", L"Cancel"); }
    else {
        stop = !g_gameok ? L"Choose the game folder first, on the Game page." : !source ? L"Choose the source folder first." : !python ? L"Python 3 is needed." : j.running ? L"Wait for the other job, or cancel it." : NULL;
        t = button(A_BUILD, 0, "Builds with the marked renderer and puts ledwars.exe into your game folder. The old one is kept as ledwars.old.exe.", L"Build the game"); t->off = stop != NULL || !known;
        if (t->off) t->help = !g_gameok ? "Choose the game folder first, on the Game page." : !source ? "Choose the source folder first." : !python ? "Python 3 is needed." : j.running ? "Wait for the other job, or cancel it." : "Still looking at this PC.";
        t = button(A_BUILDCHECK, 0, "Looks whether everything the build needs is here. Builds nothing.", L"Check what is needed"); t->off = stop != NULL;
        if (stop) NOTE(stop);
        if (j.done && j.kind == HD_BUILD) {
            t = item(I_INFO, 0, 0, NULL, L"Last run"); val(t, L"%s", j.text); t->id = j.failed ? 2 : 1;
            if (j.failed) { job_missing(list, 1500); for (line = list; *line; line = next) { next = wcschr(line, L'\n'); if (next) *next++ = 0; else next = line + wcslen(line); NOTE(line); } }
        }
    }
    button(A_BUILDLOG, 0, "What the last build printed.", L"Open build log");
}
static int selectable(const Item *t) { return t->type == I_RADIO || t->type == I_PICK || t->type == I_SLIDE || t->type == I_BUTTON || t->type == I_BIND || t->type == I_TOGGLE || t->type == I_CHECK; }
static int is_path(const wchar_t *s) { return s[0] && s[1] == L':' && s[2] == L'\\'; }
static int top_h(void);
static void view(int *y0, int *y1) { int w, h; client(&w, &h); *y0 = HEAD + 14 + top_h(); *y1 = h - FOOT - 14; }
static int text_height(const wchar_t *s, int w) { HDC dc = GetDC(g_wnd); RECT r = {0, 0, S(w), 0}; HGDIOBJ o = SelectObject(dc, g_font[F_BODY]); DrawTextW(dc, s, -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL); SelectObject(dc, o); ReleaseDC(g_wnd, dc); return U(r.bottom) + 1; }
/* the warning above the rows, as many lines as it needs; paths break anywhere */
static const wchar_t *banner(void) { return *g_msg ? g_msg : g_running ? L"The game is running. Close it to change settings here." : g_readonly ? L"The settings file is read only. Changes cannot be saved." : NULL; }
static int banner_h(void) { int w, h; client(&w, &h); return banner() ? text_height(banner(), w - SIDE - 74) + 16 : 0; }
static int top_h(void) { int b = banner_h(); return (b ? b + 6 : 0) + (g_page == P_KEYS ? 26 : 0); }
static void rebuild(void) {
    int i, y = 4, w, h, y0, y1, cw; client(&w, &h); cw = w - SIDE - 56; g_ni = 0;
    if (g_page == P_GAME) page_game(); else if (g_page == P_KEYS) page_keys(); else if (g_page == P_HD) page_hd(); else if (g_page == P_MODS) page_mods(); else if (g_page == P_CRASH) page_crash(); else if (g_page == P_BUILD) page_build(); else page_rows(g_page);
    for (i = 0; i < g_ni; i++) {
        Item *t = &g_it[i]; t->y = y;
        t->h = t->type == I_HDR ? (*t->label ? 36 : 12) : t->type == I_NOTE ? text_height(t->value, cw - 24) + 14 : t->type == I_INFO ? (is_path(t->value) ? 30 : max(30, text_height(t->value, cw - 212) + 10)) : t->type == I_BAR ? 48 : 36;
        if (g_running && (t->type == I_PICK || t->type == I_SLIDE || t->type == I_BIND || t->act == A_RESET_ALL || t->act == A_RESET_KEYS || t->act == A_RESET_PAGE || t->act == A_MOD || t->act == A_MAKE || t->act == A_REMOVE || t->act == A_BUILD)) { t->off = 1; t->help = "Close the game first."; }
        y += t->h;
    }
    g_contenth = y + 4; view(&y0, &y1);
    if (g_scroll > g_contenth - (y1 - y0)) g_scroll = g_contenth - (y1 - y0); if (g_scroll < 0) g_scroll = 0;
    if (g_sel >= g_ni || g_sel < 0 || !selectable(&g_it[g_sel])) { for (i = max(0, g_sel); i < g_ni && !selectable(&g_it[i]); i++) ; if (i >= g_ni) for (i = g_ni - 1; i >= 0 && !selectable(&g_it[i]); i--) ; g_sel = max(0, i); }
}
static void refresh(void) { rebuild(); InvalidateRect(g_wnd, NULL, FALSE); }
static void see(void) {
    int y0, y1; view(&y0, &y1); if (g_sel < 0 || g_sel >= g_ni) return;
    if (g_it[g_sel].y - 40 < g_scroll) g_scroll = g_it[g_sel].y - 40; if (g_it[g_sel].y + g_it[g_sel].h + 4 > g_scroll + y1 - y0) g_scroll = g_it[g_sel].y + g_it[g_sel].h + 4 - (y1 - y0);
    if (g_scroll < 0) g_scroll = 0;
}
static void go(int page) {
    int i; g_consent = 0; g_page = page; g_scroll = 0; g_cap = g_armed = 0; g_drag = -1; g_sel = 0; rebuild(); for (i = 0; i < g_ni && !selectable(&g_it[i]); i++) ; g_sel = i < g_ni ? i : 0;
    if (page == P_HD) g_aibytes = ai_present() ? ai_bytes() : 0; InvalidateRect(g_wnd, NULL, FALSE);
}
static void check_state(int force) {          /* the game may run, or may have changed the file */
    int run = game_running(), ro = sf_readonly(); unsigned long long s = sf_stamp();
    if (force || run != g_running || ro != g_readonly || s != g_stamp) { g_running = run; g_readonly = ro; g_stamp = s; load(); if (run) g_cap = g_armed = 0; refresh(); }
}

/* ---- changing things. The file is read again right before every change, so nothing the game wrote is lost ---- */
static int begin(void) {
    g_msg[0] = 0; if (game_running()) { check_state(1); MessageBeep(MB_ICONWARNING); return 0; }
    load(); return 1;
}
static void commit(void) { if (!sf_save(g_msg, 700)) { load(); MessageBeep(MB_ICONWARNING); } g_stamp = sf_stamp(); }
static void set_value(int id, int v) {
    int a, b; if (!begin()) return; settings_range(id, &a, &b); b = top_of(id); v = v < a ? a : v > b ? b : v;
    if (!settings_why_not(id, monitors()) && v != g_set[id]) { g_set[id] = v; preset_changed(id); commit(); }
}
static void step(int id, int d, int wrap) {
    int a, b, h; load(); settings_range(id, &a, &b); h = top_of(id);
    if (g_it[g_sel].type == I_SLIDE) set_value(id, g_set[id] + d * (b - a >= 300 ? (b - a) / 20 : b - a >= 50 ? 5 : 2));
    else set_value(id, settings_next(id, g_set[id], d, h, wrap));
}
static void bind_change(int a, int col, int code, int def) {
    if (!begin()) return; if (def) bind_default(a, col); else bind_set(a, col, code); commit();
}
static void open_path(const wchar_t *p) {
    if (g_test) return;
    if ((INT_PTR)ShellExecuteW(g_wnd, L"open", p, NULL, NULL, SW_SHOWNORMAL) <= 32) _snwprintf(g_msg, 699, L"Could not open %s", p);
}
static int pick_folder(const wchar_t *title, wchar_t *out) {
    IFileOpenDialog *d; IShellItem *it; wchar_t *p; int got = 0;
    if (FAILED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void **)&d))) return 0;
    IFileOpenDialog_SetOptions(d, FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); IFileOpenDialog_SetTitle(d, title);
    if (SUCCEEDED(IFileOpenDialog_Show(d, g_wnd)) && SUCCEEDED(IFileOpenDialog_GetResult(d, &it))) {
        if (SUCCEEDED(IShellItem_GetDisplayName(it, SIGDN_FILESYSPATH, &p))) { wcsncpy(out, p, PATHN - 1); out[PATHN - 1] = 0; got = 1; CoTaskMemFree(p); }
        IShellItem_Release(it);
    }
    IFileOpenDialog_Release(d); return got;
}
static void choose_folder(void) { wchar_t p[PATHN]; if (pick_folder(L"Choose the folder with LED.exe", p)) { game_set(p); if (g_gameok) config_save(); } load_picture(); }
static void choose_source(void) {
    wchar_t p[PATHN]; if (!pick_folder(L"Choose the folder with the remaster's source code", p)) return;
    if (!source_valid(p)) wcscpy(g_msg, L"This folder does not hold the source: it needs CMakeLists.txt, tools\\recomp and tools\\build_game.py.");
    else { wcscpy(g_source, p); config_save(); }
}
static void play(void) {
    g_msg[0] = 0; if (!game_play(g_msg, 700)) { MessageBeep(MB_ICONWARNING); check_state(1); return; }
    config_save(); if (g_close_on_play) DestroyWindow(g_wnd); else { g_running = 1; refresh(); }
}
static void consent_open(void);
static void go(int page);
static void crash_send(void) {
    static wchar_t url[8000]; char *s; wchar_t q[800], f[PATHN], page[PATHN]; if (g_icr >= g_ncr || !(s = crash_text(&g_cr[g_icr]))) { wcscpy(g_msg, L"The report cannot be read."); return; }
    _snwprintf(q, 799, L"This opens github.com/%hs in your browser with the report filled in.\n\nOpening the page passes the report to GitHub. It becomes public when you submit it there. You can read and change it first, or just close the page.\n\nA long report is shortened to fit. The whole report is also copied to the clipboard, in place of what is there now.\n\nOpen the page?", LEDWARS_REPO); q[799] = 0;
    if (!crash_url(s, url, 8000) || !crash_page(url, page)) wcscpy(g_msg, L"The report could not be prepared.");
    else if (g_test) { if (GetEnvironmentVariableW(L"LEDWARS_LAUNCHER_URL", f, PATHN)) { FILE *o = _wfopen(f, L"w"); if (o) { fprintf(o, "%ls", url); fclose(o); } } }
    else if (MessageBoxW(g_wnd, q, L"Send crash report", MB_YESNO | MB_ICONQUESTION) == IDYES) { clip_text(g_wnd, s); open_path(page); if (*g_msg) wcscpy(g_msg, L"The browser could not be opened. The report is on the clipboard."); }
    free(s);
}
static void activate(Item *t) {
    wchar_t p[PATHN]; int i, key = (t->act << 8 | t->id) + 1;
    if (t->off) { MessageBeep(MB_ICONWARNING); return; }
    if (t->type == I_PICK) { step(t->id, 1, 1); refresh(); return; }
    if (t->type == I_BIND) { if (begin()) g_cap = 1; refresh(); return; }
    if (t->act == A_RESET_PAGE || t->act == A_RESET_ALL || t->act == A_RESET_KEYS || t->act == A_REMOVE || t->act == A_CR_DEL || t->act == A_AI_REMOVE) { if (g_armed != key) { g_armed = key; if (t->act == A_AI_REMOVE) g_aibytes = ai_bytes(); refresh(); return; } }     /* a second press confirms */
    g_armed = 0; g_msg[0] = 0;
    switch (t->act) {
    case A_BROWSE: choose_folder(); break;
    case A_FIND: if (game_find(p)) { game_set(p); config_save(); load_picture(); } else wcscpy(g_msg, L"No folder with LED.exe was found near the launcher. Use Choose game folder."); break;
    case A_GAMEDIR: open_path(g_gamedir); break;
    case A_USERDIR: CreateDirectoryW(g_userdir, NULL); open_path(g_userdir); break;
    case A_LOG: { wchar_t *e; game_exe(p); if ((e = wcsrchr(p, L'\\')) != NULL) wcscpy(e + 1, L"ledwars.log"); } if (file_exists(p)) open_path(p); else wcscpy(g_msg, L"There is no game log yet. It is written when the game runs."); break;
    case A_HDLOG: join(p, g_userdir, L"hd_tools.log"); if (file_exists(p)) open_path(p); else wcscpy(g_msg, L"There is no HD tools log yet."); break;
    case A_HDDIR: hd_dirname(p); if (dir_exists(p)) open_path(p); else wcscpy(g_msg, L"There is no HD folder yet. It appears when something is created."); break;
    case A_CR_PICK: g_icr = g_ncr ? (g_icr + 1) % g_ncr : 0; break;
    case A_CR_READ: if (g_icr < g_ncr) { crash_path(&g_cr[g_icr], p); open_path(p); } break;
    case A_CR_SEND: crash_send(); break;
    case A_CR_DIR: join(p, g_userdir, L"crashes"); open_path(p); break;
    case A_CR_DEL: if (g_icr < g_ncr) { crash_path(&g_cr[g_icr], p); if (!DeleteFileW(p)) wcscpy(g_msg, L"The report could not be deleted."); } break;
    case A_MODDIR: join(p, g_gamedir, L"mods"); open_path(dir_exists(p) ? p : g_gamedir); break;
    case A_RESET_PAGE: if (begin()) { const Row *r; for (r = g_rows[t->id]; r->type >= 0; r++) if (r->type == PICK || r->type == SLIDE) settings_default(r->id); preset_changed(t->id == P_PERF ? S_FPS : S_PRESET); commit(); } break;
    case A_RESET_ALL: if (begin()) { settings_defaults(); preset_changed(S_PRESET); commit(); } break;
    case A_RESET_KEYS: if (begin()) { binds_default(); commit(); } break;
    case A_MAKE: hd_start(t->id); break;
    case A_BUILDPAGE: go(P_BUILD); return;
    case A_RENDERER: g_renderer = t->id; break;
    case A_ATTRITION: g_war = t->id; break;
    case A_SOURCE: choose_source(); break;
    case A_BUILD: case A_BUILDCHECK: if (!build_start(g_rsel, g_warsel, t->act == A_BUILDCHECK)) wcscpy(g_msg, L"The build could not be started."); break;
    case A_BUILDLOG: join(p, g_userdir, L"build.log"); if (file_exists(p)) open_path(p); else wcscpy(g_msg, L"There is no build log yet."); break;
    case A_AI_SETUP: consent_open(); return;
    case A_AI_REMOVE: ai_remove(); break;
    case A_TICK: g_ticks ^= 1u << t->id; break;
    case A_CLIP: open_path(g_clip[t->id][1]); break;
    case A_CLIPDIR: join(p, g_gamedir, L"woa_sounds"); if (!g_test) CreateDirectoryW(p, NULL); open_path(p); break;
    case A_PYTHON: open_path(L"https://www.python.org/downloads/windows/"); break;
    case A_CANCEL: hd_cancel(); break;
    case A_REMOVE: if (!game_running()) { i = hd_delete(t->id); if (!i) wcscpy(g_msg, L"Nothing could be deleted. The files may be in use."); } break;
    case A_MOD: if (begin()) { if (!mod_set(&g_mods[t->id], !g_mods[t->id].off, g_msg, 700)) MessageBeep(MB_ICONWARNING); load(); g_stamp = sf_stamp(); } break;
    case A_CLOSE: g_close_on_play = !g_close_on_play; config_save(); break;
    case A_UPDATE: g_newer = (int)update_check(g_update, 200); break;
#ifdef LEDWARS_UPDATES
    case A_RELEASES: { wchar_t u[300]; _snwprintf(u, 299, L"https://github.com/%hs/releases", LEDWARS_REPO); u[299] = 0; open_path(u); } break;
#endif
    }
    refresh();
}

/* ---- the consent screen. It opens only from its button; No thanks is what has the focus ---- */
static void consent_open(void) { adapters(); g_consent = 1; g_ticks = 0; g_scroll = 0; g_sel = 0; g_zone = 2; g_foot = 0; g_armed = 0; g_msg[0] = 0; ai_plan_start(g_nvidia); refresh(); }
static void consent_close(void) { g_consent = 0; g_scroll = 0; g_zone = 1; g_sel = 0; refresh(); }
static void decline(void) { g_ai_declined = 1; config_save(); consent_close(); }
static void download(void) {
    static const char *const id[] = {"sound", "art", "films", "voices"}; char list[64] = ""; int i;
    if (!can_download()) { MessageBeep(MB_ICONWARNING); return; }
    for (i = 0; i < AI_FEATURES; i++) if (g_ticks >> i & 1) { if (*list) strcat(list, ","); strcat(list, id[i]); }
    g_ai_declined = 0; config_save(); consent_close(); ai_setup(list); refresh();
}

/* ---- drawing ---- */
static void fill(HDC dc, int x, int y, int w, int h, COLORREF c) { RECT r = {S(x), S(y), S(x + w), S(y + h)}; SetBkColor(dc, c); ExtTextOutW(dc, 0, 0, ETO_OPAQUE, &r, NULL, 0, NULL); }
static void shade(HDC dc, int x, int y, int w, int h, COLORREF c, int alpha) {
    static HDC m; static HBITMAP b; BLENDFUNCTION f = {AC_SRC_OVER, 0, 0, 0}; RECT r = {0, 0, 1, 1};
    if (!m) { m = CreateCompatibleDC(dc); b = CreateCompatibleBitmap(dc, 1, 1); SelectObject(m, b); }
    SetBkColor(m, c); ExtTextOutW(m, 0, 0, ETO_OPAQUE, &r, NULL, 0, NULL); f.SourceConstantAlpha = (BYTE)alpha; AlphaBlend(dc, S(x), S(y), S(x + w) - S(x), S(y + h) - S(y), m, 0, 0, 1, 1, f);
}
static void ring(HDC dc, int x, int y, int w, int h) { fill(dc, x, y, w, 2, C_GOLD); fill(dc, x, y + h - 2, w, 2, C_GOLD); fill(dc, x, y, 2, h, C_GOLD); fill(dc, x + w - 2, y, 2, h, C_GOLD); }
#define LINE (DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS)
#define MID (DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS)
static void text(HDC dc, int f, COLORREF c, int x, int y, int w, int h, UINT how, const wchar_t *s) {     /* titles, headings and names are in the game's font when it is there, running text never is */
    static const int cap[] = {24, 11, 0, 0, 15, 10}; RECT r = {S(x), S(y), S(x + w), S(y + h)};
    if (cap[f] && look_text(dc, &r, S(cap[f]), c, f == F_TITLE, how, s)) return; if (f == F_LABEL) f = F_BODY;
    SelectObject(dc, g_font[f]); SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT); DrawTextW(dc, s, -1, &r, how | DT_NOPREFIX);
}
static int metal(HDC dc, int x, int y, int w, int h, int state, const wchar_t *s) {      /* a large button; 0: draw it plain */
    RECT r = {S(x), S(y), S(x + w), S(y + h)}, in; if (look_width(1, s) < 0 || !look_button(dc, &r, state)) return 0; look_face(&r, &in); look_text(dc, &in, S(15), C_GREY, state != 2, MID, s); return 1;
}

/* where the parts of a row are */
static int box(HDC dc, int x, int y, int on, int off) {      /* a small screen of metal, lit when chosen */
    RECT r = {S(x), S(y), S(x + 22), S(y + 20)}; if (!look_frame(dc, &r, S(6))) return 0; fill(dc, x + 6, y + 3, 9, 13, C_BG); if (on) fill(dc, x + 7, y + 5, 7, 9, off ? C_GREY : C_ORANGE); return 1;
}
static void row_box(int *x, int *w) { int cw, ch; client(&cw, &ch); *x = SIDE + 20; *w = cw - SIDE - 50; }
static void cell(int col, int *x, int *w) { int rx, rw; row_box(&rx, &rw); *w = min(124, (rw - 190) / 3); *x = rx + rw - (3 - col) * *w - 8; }
static void control(int *x, int *w) { int rx, rw; row_box(&rx, &rw); *w = min(380, rw - 250); *x = rx + rw - *w - 8; }
static int side_h(void) { int w, h; client(&w, &h); return min(38, (h - HEAD - FOOT - 16) / PAGES); }
static void play_box(int *x, int *y, int *w, int *h) { int cw, ch; client(&cw, &ch); *w = 190; *h = 56; *x = cw - *w - 20; *y = ch - FOOT + 22; }

static void foot_box(int b, int *x, int *y, int *w, int *h) { int cw, ch; client(&cw, &ch); *w = 160; *h = 50; *x = cw - 20 - (2 - b) * 172 + 12; *y = ch - FOOT + 26; }
static int foot_at(int x, int y) { int b, px, py, pw, ph; for (b = 0; b < 2 && g_consent; b++) { foot_box(b, &px, &py, &pw, &ph); if (x >= px && x < px + pw && y >= py && y < py + ph) return b; } return -1; }
static void draw_foot(HDC dc, int H) {
    Plan p; unsigned long long down, disk, room; wchar_t a[32], b[32], c[32], line[300]; int i, x, y, w, h, ok = can_download(), short_of;
    ai_plan(&p); foot_box(0, &x, &y, &w, &h);
    if (p.state == PLAN_READY) {
        totals(&p, g_ticks, &down, &disk, &room); short_of = down + disk + 300000000 > room && missing_comps(&p, g_ticks); sizes(down, a); sizes(down + disk, b); sizes(room, c);
        _snwprintf(line, 299, L"Total download: %s", a); line[299] = 0; text(dc, F_HEAD, C_GOLD, 24, H - FOOT + 12, x - 40, 20, LINE, line);
        _snwprintf(line, 299, L"Space needed: %s.  Free on this disk: %s.", b, c); line[299] = 0; text(dc, F_BODY, short_of ? C_WARN : C_TEXT, 24, H - FOOT + 36, x - 40, 22, LINE, line);
        text(dc, F_SMALL, short_of ? C_WARN : C_GREY, 24, H - 30, x - 40, 20, LINE, short_of ? L"Not enough free space for what is ticked." : L"Tab: next area    Space: tick    Enter: select    Esc: no thanks");
    } else text(dc, F_SMALL, C_GREY, 24, H - 30, x - 40, 20, LINE, L"Esc: no thanks");
    for (i = 0; i < 2; i++) {
        int on = i == 0 || ok; foot_box(i, &x, &y, &w, &h);
        if (!metal(dc, x, y, w, h, !on ? 2 : g_hotfoot == i, i ? L"Download" : L"No thanks")) {
            fill(dc, x, y, w, h, !on ? RGB(52, 46, 40) : g_hotfoot == i ? RGB(255, 162, 40) : i ? RGB(232, 124, 20) : C_ROW);
            text(dc, F_PLAY, !on ? C_GREY : i || g_hotfoot == i ? RGB(24, 12, 0) : C_TEXT, x, y, w, h, MID, i ? L"Download" : L"No thanks");
        }
        if (g_zone == 2 && g_foot == i) ring(dc, x - 4, y - 4, w + 8, h + 8);
    }
}
static void draw_item(HDC dc, const Item *t, int y, int sel) {
    int x, w, cx, cw, k, focus = sel && g_zone == 1; COLORREF c = t->off ? C_GREY : C_TEXT;
    row_box(&x, &w);
    if (t->type == I_HDR) { if (*t->label) { wchar_t u[160]; wcscpy(u, t->label); CharUpperW(u); text(dc, F_HEAD, C_GOLD, x + 8, y + 10, w - 16, 20, LINE, u); fill(dc, x + 8, y + 31, w - 16, 1, C_LINE); } return; }
    if (t->type == I_NOTE) { text(dc, F_BODY, C_DIM, x + 12, y + 6, w - 24, t->h - 8, DT_WORDBREAK | DT_EDITCONTROL, t->value); return; }
    if (t->type == I_INFO) { text(dc, F_LABEL, C_DIM, x + 12, y + 5, 170, 22, LINE, t->label); text(dc, F_BODY, t->id == 2 ? C_WARN : t->id == 1 ? C_GREEN : C_TEXT, x + 200, y + 5, w - 212, t->h - 6, is_path(t->value) ? DT_SINGLELINE | DT_PATH_ELLIPSIS : DT_WORDBREAK | DT_EDITCONTROL, t->value); return; }
    if (t->type == I_BAR) {
        wchar_t p[16]; _snwprintf(p, 15, L"%d%%", t->id); text(dc, F_LABEL, C_ORANGE, x + 12, y + 2, 170, 22, LINE, t->label);
        { RECT r = {S(x + 200), S(y), S(x + w - 72), S(y + 24)}; if (!look_gauge(dc, &r, t->id * 10, 0)) { fill(dc, x + 200, y + 8, w - 272, 10, C_ROW); fill(dc, x + 200, y + 8, (w - 272) * t->id / 100, 10, C_ORANGE); } } text(dc, F_BODY, C_TEXT, x + w - 62, y + 2, 54, 22, LINE | DT_RIGHT, p);
        text(dc, F_SMALL, C_DIM, x + 200, y + 24, w - 210, 20, LINE, t->value); return;
    }
    if (t->type == I_BUTTON) {
        SIZE z; HGDIOBJ o = SelectObject(dc, g_font[F_BODY]); RECT r, in; int lw = look_width(S(11), t->label); GetTextExtentPoint32W(dc, t->label, (int)wcslen(t->label), &z); SelectObject(dc, o); k = min(w - 16, max(220, U(max(z.cx, lw)) + 56));
        r.left = S(x + 8); r.top = S(y + 1); r.right = S(x + 8 + k); r.bottom = S(y + t->h - 1); look_face(&r, &in);
        if (look_button(dc, &r, t->off ? 2 : sel)) { if (!look_text(dc, &in, S(11), C_GREY, !t->off, MID, t->label)) text(dc, F_BODY, t->off ? C_GREY : C_ORANGE, x + 8, y, k, t->h - 2, MID, t->label); if (focus) ring(dc, x + 5, y - 1, k + 6, t->h + 2); return; }
        fill(dc, x + 8, y + 3, k, t->h - 6, sel ? C_ROW : C_PANEL); fill(dc, x + 8, y + t->h - 4, k, 1, C_LINE); fill(dc, x + 8, y + 3, k, 1, C_LINE); fill(dc, x + 8, y + 3, 1, t->h - 6, C_LINE); fill(dc, x + 7 + k, y + 3, 1, t->h - 6, C_LINE);
        text(dc, F_BODY, t->off ? C_GREY : C_ORANGE, x + 8, y + 3, k, t->h - 6, MID, t->label); if (focus) ring(dc, x + 8, y + 3, k, t->h - 6); return;
    }
    if (sel) shade(dc, x, y + 1, w, t->h - 2, C_ROW, 190);
    if (t->type == I_BIND) {
        cell(0, &cx, &cw); text(dc, F_LABEL, c, x + 12, y, cx - x - 16, t->h, LINE, t->label);
        for (k = 0; k < 3; k++) {
            int on = sel && g_col == k; cell(k, &cx, &cw); fill(dc, cx + 3, y + 4, cw - 6, t->h - 8, on ? C_BG : C_PANEL);
            text(dc, F_LABEL, t->off ? C_GREY : on && g_cap ? C_GOLD : C_GREEN, cx + 6, y, cw - 12, t->h, MID, on && g_cap ? L"Press..." : t->value + 40 * k); if (on && focus) ring(dc, cx + 3, y + 4, cw - 6, t->h - 8);
        }
        return;
    }
    control(&cx, &cw);
    if (t->type == I_RADIO) {
        int on = t->id == (t->act == A_ATTRITION ? g_warsel : g_rsel) && !t->off; COLORREF edge = t->off ? C_GREY : C_GOLD;
        if (!box(dc, x + 10, y + t->h / 2 - 10, on, 0)) { fill(dc, x + 12, y + t->h / 2 - 9, 18, 18, edge); fill(dc, x + 14, y + t->h / 2 - 7, 14, 14, C_BG); if (on) fill(dc, x + 17, y + t->h / 2 - 4, 8, 8, C_ORANGE); }
        text(dc, F_LABEL, c, x + 42, y, 200, t->h, LINE, t->label); text(dc, F_LABEL, t->off ? C_WARN : C_GREEN, x + 244, y, w - 256, t->h, LINE | DT_RIGHT, t->value);
        if (focus) ring(dc, x, y + 1, w, t->h - 2); return;
    }
    if (t->type == I_CHECK) {
        int on = t->off || g_ticks >> t->id & 1;
        if (!box(dc, x + 10, y + t->h / 2 - 10, on, t->off)) {
        fill(dc, x + 12, y + t->h / 2 - 9, 18, 18, on ? (t->off ? C_GREY : C_ORANGE) : C_GOLD); fill(dc, x + 14, y + t->h / 2 - 7, 14, 14, on ? (t->off ? C_GREY : C_ORANGE) : C_BG);
        if (on) text(dc, F_BODY, C_BG, x + 12, y + t->h / 2 - 10, 18, 18, MID, L"\x2714"); }
        text(dc, F_LABEL, c, x + 42, y, 200, t->h, LINE, t->label); text(dc, F_LABEL, t->off ? C_GREY : C_GREEN, x + 244, y, w - 256, t->h, LINE | DT_RIGHT, t->value);
        if (focus) ring(dc, x, y + 1, w, t->h - 2); return;
    }
    text(dc, F_LABEL, c, x + 12, y, cx - x - 16, t->h, LINE, t->label);
    if (t->type == I_PICK || t->type == I_TOGGLE) {
        RECT r = {S(cx + 34), S(y + 2), S(cx + cw - 34), S(y + t->h - 2)}, in, m = {S(cx), S(y + 4), S(cx + 32), S(y + t->h - 4)}, q = {S(cx + cw - 32), S(y + 4), S(cx + cw), S(y + t->h - 4)};
        if (look_button(dc, &r, 0)) {
            look_face(&r, &in); if (!look_text(dc, &in, S(9), t->off ? C_GREY : C_GREEN, 0, MID, t->value)) text(dc, F_SMALL, t->off ? C_GREY : C_GREEN, cx + 48, y + 1, cw - 96, t->h - 2, MID, t->value);
            if (!t->off) { look_plate(dc, &m, 0, sel); look_plate(dc, &q, 1, sel); } if (focus) ring(dc, x, y + 1, w, t->h - 2); return;
        }
        text(dc, F_BODY, t->off ? C_GREY : C_GREEN, cx + 26, y, cw - 52, t->h, MID, t->value);
        if (!t->off) { text(dc, F_HEAD, sel ? C_GOLD : C_GREY, cx, y, 24, t->h - 2, MID, L"\x25C0"); text(dc, F_HEAD, sel ? C_GOLD : C_GREY, cx + cw - 24, y, 24, t->h - 2, MID, L"\x25B6"); }
    } else {
        int lo, hi, bw = cw - 72; settings_range(t->id, &lo, &hi); k = hi > lo ? (bw - 12) * (g_set[t->id] - lo) / (hi - lo) : 0;
        { RECT r = {S(cx), S(y + 1), S(cx + bw), S(y + t->h - 1)}; if (look_gauge(dc, &r, hi > lo ? 1000 * (g_set[t->id] - lo) / (hi - lo) : 1000, t->off)) goto number; }
        fill(dc, cx, y + t->h / 2 - 3, bw, 6, C_LINE); fill(dc, cx, y + t->h / 2 - 3, k + 6, 6, t->off ? C_GREY : C_ORANGE); fill(dc, cx + k, y + t->h / 2 - 9, 12, 18, t->off ? C_GREY : C_GOLD);
    number:
        text(dc, F_LABEL, t->off ? C_GREY : C_GREEN, cx + bw + 8, y, 64, t->h, LINE | DT_RIGHT, t->value);
    }
    if (focus) ring(dc, x, y + 1, w, t->h - 2);
}
static void paint_all(HDC dc, int W, int H) {
    int i, y0, y1, x, w, y, sh = side_h(), px, py, pw, ph; const wchar_t *help = L""; wchar_t b[700];
    fill(dc, 0, 0, W + 1, H + 1, C_BG);
    if (g_pic) {      /* cover the whole window */
        BITMAPINFO bi = {{sizeof bi.bmiHeader, g_picw, -g_pich, 1, 32}}; int ww = S(W), hh = S(H), dw = ww, dh = MulDiv(ww, g_pich, g_picw); if (dh < hh) { dh = hh; dw = MulDiv(hh, g_picw, g_pich); }
        SetStretchBltMode(dc, HALFTONE); SetBrushOrgEx(dc, 0, 0, NULL); StretchDIBits(dc, (ww - dw) / 2, (hh - dh) / 2, dw, dh, 0, 0, g_picw, g_pich, g_pic, &bi, DIB_RGB_COLORS, SRCCOPY);
    }
    shade(dc, 0, 0, W, HEAD, C_BG, 105); shade(dc, 0, HEAD, SIDE, H - HEAD - FOOT, C_BG, 195); shade(dc, SIDE, HEAD, W - SIDE, H - HEAD - FOOT, C_PANEL, 205); shade(dc, 0, H - FOOT, W, FOOT, C_BG, 215);
    fill(dc, 0, HEAD - 2, W, 2, C_LINE); fill(dc, 0, H - FOOT, W, 2, C_LINE); fill(dc, SIDE, HEAD, 1, H - HEAD - FOOT, C_LINE);
    if (look_logo(dc, S(18), S(3), S(HEAD - 8), &i)) text(dc, F_HEAD, C_ORANGE, 30 + U(i), 30, 240, 18, LINE, L"HD remaster launcher");
    else { text(dc, F_TITLE, C_GOLD, 22, 8, 320, 44, LINE, L"L.E.D. WARS"); text(dc, F_SMALL, C_ORANGE, 24, 50, 300, 18, LINE, L"HD remaster launcher"); }
    text(dc, F_HEAD, g_gameok ? C_GREEN : C_WARN, W - 460, 22, 438, 18, LINE | DT_RIGHT, g_gameok ? L"Game ready" : L"Game not set up");
    text(dc, F_SMALL, C_DIM, W - 460, 42, 438, 18, DT_SINGLELINE | DT_VCENTER | DT_PATH_ELLIPSIS | DT_RIGHT, *g_gamedir ? g_gamedir : L"Choose your game folder on the Game page");
    for (i = 0; i < PAGES; i++) {
        y = HEAD + 8 + i * sh;
        { RECT r = {S(8), S(y), S(SIDE - 8), S(y + sh - 2)}, in;
          if (look_button(dc, &r, i == g_page || i == g_hotside)) { look_face(&r, &in); if (look_text(dc, &in, min(S(10), (in.bottom - in.top) * 4 / 5), i == g_hotside ? C_GOLD : C_DIM, i == g_page, MID, g_side[i])) goto named; text(dc, F_SMALL, C_GOLD, 8, y, SIDE - 16, sh - 2, MID, g_side[i]); goto named; } }
        if (i == g_page) { fill(dc, 8, y, SIDE - 16, sh - 2, C_ROW); fill(dc, 8, y, 4, sh - 2, C_ORANGE); } else if (i == g_hotside) fill(dc, 8, y, SIDE - 16, sh - 2, C_PANEL);
        text(dc, F_LABEL, i == g_page ? C_GOLD : C_TEXT, 24, y, SIDE - 40, sh - 2, LINE, g_side[i]);
    named:
        if (i == g_page && g_zone == 0) ring(dc, 8, y, SIDE - 16, sh - 2);
    }
    { RECT r = {S(SIDE), S(HEAD), S(W), S(H - FOOT + 2)}; look_frame(dc, &r, S(16)); }
    /* banner and column titles */
    y = HEAD + 14; row_box(&x, &w);
    if (banner()) {
        int bh = banner_h(); fill(dc, x, y, w, bh, RGB(70, 28, 18));
        text(dc, F_BODY, C_TEXT, x + 12, y + 8, w - 24, bh - 12, DT_WORDBREAK | DT_EDITCONTROL, banner()); y += bh + 6;
    }
    if (g_page == P_KEYS) { static const wchar_t *const cn[] = {L"Key", L"Mouse", L"Controller"}; for (i = 0; i < 3; i++) { int cx, cw; cell(i, &cx, &cw); text(dc, F_HEAD, C_DIM, cx, y, cw, 24, MID, cn[i]); } }
    view(&y0, &y1);
    { int save = SaveDC(dc); IntersectClipRect(dc, S(SIDE), S(y0), S(W), S(y1));
      for (i = 0; i < g_ni; i++) { y = y0 + g_it[i].y - g_scroll; if (y + g_it[i].h >= y0 && y < y1) draw_item(dc, &g_it[i], y, i == g_sel && selectable(&g_it[i])); }
      RestoreDC(dc, save); }
    if (g_contenth > y1 - y0) { int t = max(24, (y1 - y0) * (y1 - y0) / g_contenth); fill(dc, W - 27, y0, 5, y1 - y0, C_BG); fill(dc, W - 27, y0 + (y1 - y0 - t) * g_scroll / (g_contenth - (y1 - y0)), 5, t, C_ORANGE); }
    if (g_consent) { draw_foot(dc, H); return; }
    /* footer: help for the selected row, keys, Play */
    if (g_zone == 1 && g_sel < g_ni && selectable(&g_it[g_sel]) && g_it[g_sel].help) { _snwprintf(b, 699, L"%hs", g_it[g_sel].help); help = b; }
    if (g_cap) help = L"Press the new key, mouse button or controller button. Esc cancels.";
    else if (g_armed) help = L"Press the same button again to go ahead. Esc cancels.";
    else if (g_zone == 2) help = g_gameok ? L"Starts the game." : g_gamewhy;
    play_box(&px, &py, &pw, &ph);
    text(dc, F_BODY, g_cap || g_armed ? C_GOLD : C_TEXT, 24, H - FOOT + 14, px - 44, 48, DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL, help);
    text(dc, F_SMALL, C_GREY, 24, H - 30, px - 44, 20, LINE, L"Tab: next area    Arrows: move and change    Enter: select    Esc: back    F5: play");
    { int ok = g_gameok && !g_running;
      if (!metal(dc, px, py, pw, ph, !ok ? 2 : g_hotplay, g_running ? L"RUNNING" : L"PLAY")) {
          fill(dc, px, py, pw, ph, !ok ? RGB(52, 46, 40) : g_hotplay ? RGB(255, 162, 40) : RGB(232, 124, 20));
          text(dc, F_PLAY, ok ? RGB(24, 12, 0) : C_GREY, px, py, pw, ph, MID, g_running ? L"RUNNING" : L"PLAY");
      }
      if (g_zone == 2) ring(dc, px - 4, py - 4, pw + 8, ph + 8); }
}
static void paint(HWND h) {
    PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps), m; HBITMAP b, o; RECT r; int w, hh;
    GetClientRect(h, &r); if (r.right && r.bottom) {
        m = CreateCompatibleDC(dc); b = CreateCompatibleBitmap(dc, r.right, r.bottom); o = SelectObject(m, b); client(&w, &hh);
        paint_all(m, w, hh); BitBlt(dc, 0, 0, r.right, r.bottom, m, 0, 0, SRCCOPY); SelectObject(m, o); DeleteObject(b); DeleteDC(m);
    }
    EndPaint(h, &ps);
}

/* ---- keyboard, mouse, controller ---- */
static void move(int d) {
    int i = g_sel; for (;;) { i += d; if (i < 0 || i >= g_ni) { int y0, y1; view(&y0, &y1); g_scroll = d < 0 ? 0 : g_contenth; rebuild(); return; } if (selectable(&g_it[i])) break; }
    g_sel = i; g_armed = 0; rebuild(); see();
}
static void zone(int z) { if (z == 1) { int i; for (i = 0; i < g_ni && !selectable(&g_it[i]); i++) ; if (i == g_ni) z = g_zone == 0 ? 2 : 0; } g_zone = z; g_armed = 0; }
static void key(WPARAM k) {
    Item *t; int shift = GetKeyState(VK_SHIFT) < 0, ctrl = GetKeyState(VK_CONTROL) < 0, y0, y1;
    rebuild(); t = g_sel < g_ni ? &g_it[g_sel] : NULL; view(&y0, &y1);
    if (g_cap) {
        if (k != VK_ESCAPE && (!key_allowed((int)k) || !t || t->type != I_BIND)) return;
        g_cap = 0; if (k != VK_ESCAPE) { bind_change(t->id, 0, (int)k, 0); g_col = 0; } refresh(); return;
    }
    if (ctrl && (k == VK_TAB || k == VK_PRIOR || k == VK_NEXT)) { go((g_page + ((k == VK_TAB && !shift) || k == VK_NEXT ? 1 : PAGES - 1)) % PAGES); return; }
    if (g_consent) {
        int checks = 0, i; for (i = 0; i < g_ni; i++) checks += selectable(&g_it[i]) && !g_it[i].off;
        if (k == VK_ESCAPE) { decline(); return; }
        if (k == VK_TAB) { if (g_zone == 2 && g_foot == (shift ? 0 : 1) && checks) { g_zone = 1; g_sel = shift ? g_ni : -1; move(shift ? -1 : 1); } else if (g_zone == 2) g_foot ^= 1; else { g_zone = 2; g_foot = shift; } refresh(); return; }
        if (g_zone == 2) {
            if (k == VK_LEFT || k == VK_RIGHT) g_foot = k == VK_RIGHT;
            else if (k == VK_UP && checks) { g_zone = 1; g_sel = g_ni; move(-1); }
            else if (k == VK_RETURN || k == VK_SPACE) { if (g_foot) download(); else decline(); return; }
            else if (k == VK_PRIOR || k == VK_NEXT || k == VK_DOWN) g_scroll += (k == VK_PRIOR ? -1 : 1) * (k == VK_DOWN ? 60 : y1 - y0 - 40);
        } else {
            if (k == VK_DOWN) { int was = g_sel; move(1); if (g_sel == was) { g_zone = 2; g_foot = 0; } }
            else if (k == VK_UP) { int was = g_sel; move(-1); if (g_sel == was) g_scroll = 0; }
            else if ((k == VK_RETURN || k == VK_SPACE) && t && selectable(t)) { activate(t); return; }
            else if (k == VK_PRIOR || k == VK_NEXT) g_scroll += (k == VK_PRIOR ? -1 : 1) * (y1 - y0 - 40);
        }
        refresh(); return;
    }
    switch (k) {
    case VK_F5: play(); return;
    case VK_TAB: zone((g_zone + (shift ? 2 : 1)) % 3); break;
    case VK_ESCAPE: if (g_armed) g_armed = 0; else g_zone = 0; break;
    case VK_UP: if (g_zone == 0) { go((g_page + PAGES - 1) % PAGES); return; } if (g_zone == 2) zone(1); else move(-1); break;
    case VK_DOWN: if (g_zone == 0) { go((g_page + 1) % PAGES); return; } if (g_zone == 1) move(1); break;
    case VK_PRIOR: case VK_NEXT: g_scroll += (k == VK_PRIOR ? -1 : 1) * (y1 - y0 - 40); break;
    case VK_HOME: if (g_zone == 1) { g_sel = -1; move(1); g_scroll = 0; } break;
    case VK_END: if (g_zone == 1) { g_sel = g_ni; move(-1); } break;
    case VK_LEFT: case VK_RIGHT:
        if (g_zone == 0) { if (k == VK_RIGHT) zone(1); break; }
        if (g_zone == 1 && t) {
            if (t->type == I_BIND) g_col = (g_col + (k == VK_LEFT ? 2 : 1)) % 3;
            else if ((t->type == I_PICK || t->type == I_SLIDE) && !t->off) step(t->id, k == VK_LEFT ? -1 : 1, 0);
            else if (t->type == I_TOGGLE && !t->off) { activate(t); return; }
            else if (k == VK_LEFT && !t->off) g_zone = 0;
        }
        break;
    case VK_RETURN: case VK_SPACE:
        if (g_zone == 2) { play(); return; } if (g_zone == 0) { zone(1); break; } if (t && selectable(t)) { activate(t); return; } break;
    case VK_DELETE: if (g_zone == 1 && t && !t->off) { if (t->type == I_BIND) bind_change(t->id, g_col, g_col ? -1 : 0, 0); else if (t->type == I_PICK || t->type == I_SLIDE) { g_msg[0] = 0; set_value(t->id, g_defs[t->id].def); } } break;
    case 'D': if (g_zone == 1 && t && t->type == I_BIND && !t->off) bind_change(t->id, g_col, 0, 1); break;
    }
    refresh();
}
static int side_at(int x, int y) { int i = (y - HEAD - 8) / side_h(); return x >= 8 && x < SIDE - 8 && y >= HEAD + 8 && i < PAGES ? i : -1; }
static int item_at(int x, int y) { int i, y0, y1; view(&y0, &y1); if (x <= SIDE || y < y0 || y >= y1) return -1; for (i = 0; i < g_ni; i++) { int t = y0 + g_it[i].y - g_scroll; if (y >= t && y < t + g_it[i].h) return selectable(&g_it[i]) ? i : -1; } return -1; }
static int play_at(int x, int y) { int px, py, pw, ph; play_box(&px, &py, &pw, &ph); return x >= px && x < px + pw && y >= py && y < py + ph; }
static void slide_to(int i, int x) {
    int cx, cw, lo, hi, bw, v; RECT r; control(&cx, &cw); r.left = cx; r.right = cx + cw - 72; r.top = 0; r.bottom = g_it[i].h - 2; look_gauge_in(&r, &cx, &bw);     /* the lights, not the metal around them */
    settings_range(g_it[i].id, &lo, &hi); x -= cx; x = x < 0 ? 0 : x > bw ? bw : x; v = lo + (x * (hi - lo) + bw / 2) / bw;
    if (v != g_set[g_it[i].id]) { set_value(g_it[i].id, v); refresh(); }
}
static void click(int x, int y) {
    int i, k, cx, cw; Item *t;
    if (g_cap) { g_cap = 0; refresh(); return; }
    if ((i = side_at(x, y)) >= 0) { g_zone = 0; g_msg[0] = 0; go(i); return; }
    if (g_consent) { if ((k = foot_at(x, y)) >= 0) { g_zone = 2; g_foot = k; if (k) download(); else decline(); return; } }
    else if (play_at(x, y)) { g_zone = 2; play(); return; }
    rebuild(); if ((i = item_at(x, y)) < 0) { g_armed = 0; refresh(); return; }
    if (i != g_sel) g_armed = 0; g_sel = i; g_zone = 1; t = &g_it[i];
    if (t->type == I_SLIDE) { control(&cx, &cw); if (!t->off && x >= cx - 6 && x < cx + cw - 60) { g_drag = i; SetCapture(g_wnd); slide_to(i, x); } }
    else if (t->type == I_PICK) { control(&cx, &cw); if (!t->off && x >= cx) { step(t->id, x < cx + 34 ? -1 : 1, 1); refresh(); return; } }
    else if (t->type == I_BIND) { for (k = 0; k < 3; k++) { cell(k, &cx, &cw); if (x >= cx && x < cx + cw) { g_col = k; activate(t); return; } } }
    else if (t->type == I_TOGGLE) { control(&cx, &cw); if (x >= cx) activate(t); }
    else if (t->type == I_CHECK || t->type == I_RADIO) { activate(t); return; }
    else { row_box(&cx, &cw); if (x < cx + 360) { activate(t); return; } }
    refresh();
}
static int capture_mouse(int b) { if (!g_cap) return 0; rebuild(); g_cap = 0; if (g_sel < g_ni && g_it[g_sel].type == I_BIND) { bind_change(g_it[g_sel].id, 1, b, 0); g_col = 1; } refresh(); return 1; }
typedef DWORD(WINAPI *GetState)(DWORD, XINPUT_STATE *);
static void pad_capture(void) {       /* only while a new button is awaited; the order is the one input.c uses */
    static GetState get; static int tried; static unsigned long prev[4]; int i, b; XINPUT_STATE s; unsigned long now;
    if (!tried) { HMODULE h = LoadLibraryExA("xinput1_4.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32); tried = 1; if (h) get = (GetState)(void *)GetProcAddress(h, "XInputGetState"); }
    if (!get) return;
    for (i = 0; i < 4; i++) {
        if (get(i, &s)) { prev[i] = 0; continue; }
        now = (s.Gamepad.wButtons & 0x3ff) | (s.Gamepad.bLeftTrigger > 60) << 10 | (s.Gamepad.bRightTrigger > 60) << 11 | (unsigned long)(s.Gamepad.wButtons >> 12) << 12;
        if (g_cap == 2 && now & ~prev[i] && GetForegroundWindow() == g_wnd) { for (b = 0; !((now & ~prev[i]) >> b & 1); b++) ; g_cap = 0; rebuild(); if (g_sel < g_ni && g_it[g_sel].type == I_BIND) { bind_change(g_it[g_sel].id, 2, b, 0); g_col = 2; } refresh(); }
        prev[i] = now;
    }
    if (g_cap == 1) g_cap = 2;                    /* buttons already held do not count */
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static int mx = -1, my; int x = U(GET_X_LPARAM(l)), y = U(GET_Y_LPARAM(l)), i; static int ticks;
    switch (m) {
    case WM_PAINT: paint(h); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT && look_cursor()) { SetCursor(look_cursor()); return TRUE; } break;
    case WM_SIZE: if (g_wnd) { refresh(); } return 0;
    case WM_GETMINMAXINFO: {
        MONITORINFO mi = {sizeof mi}; MINMAXINFO *q = (MINMAXINFO *)l; GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi);
        q->ptMinTrackSize.x = min(S(860), mi.rcWork.right - mi.rcWork.left); q->ptMinTrackSize.y = min(S(600), mi.rcWork.bottom - mi.rcWork.top); return 0; }
    case WM_DPICHANGED: { RECT *r = (RECT *)l; if (!g_forced_dpi) { g_dpi = HIWORD(w); fonts(); load_picture(); } SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); refresh(); return 0; }
    case WM_KEYDOWN: key(w); return 0;
    case WM_SYSKEYDOWN: if (g_cap && key_allowed((int)w)) { key(w); return 0; } break;
    case WM_MOUSEMOVE:
        if (x == mx && y == my) return 0; mx = x; my = y;
        if (g_drag >= 0) { rebuild(); if (g_drag < g_ni) slide_to(g_drag, x); return 0; }
        { int side = side_at(x, y), pl = !g_consent && play_at(x, y), ft = foot_at(x, y), redraw = side != g_hotside || pl != g_hotplay || ft != g_hotfoot; g_hotside = side; g_hotplay = pl; g_hotfoot = ft;
          if (!g_cap) { rebuild(); i = item_at(x, y); if (i >= 0 && (i != g_sel || g_zone != 1)) { if (i != g_sel) g_armed = 0; g_sel = i; g_zone = 1; redraw = 1; } }
          if (redraw) InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: click(x, y); return 0;
    case WM_LBUTTONUP: if (g_drag >= 0) { g_drag = -1; ReleaseCapture(); } return 0;
    case WM_CAPTURECHANGED: g_drag = -1; return 0;
    case WM_RBUTTONDOWN: if (g_cap) g_cap = 0; else if (g_armed) g_armed = 0; else g_zone = 0; refresh(); return 0;
    case WM_MBUTTONDOWN: capture_mouse(0); return 0;
    case WM_XBUTTONDOWN: capture_mouse(GET_XBUTTON_WPARAM(w) == XBUTTON1 ? 1 : 2); return TRUE;
    case WM_MOUSEWHEEL: if (capture_mouse((short)HIWORD(w) > 0 ? 3 : 4)) return 0; g_scroll -= (short)HIWORD(w) * 72 / WHEEL_DELTA; refresh(); return 0;
    case WM_MOUSEHWHEEL: capture_mouse((short)HIWORD(w) > 0 ? 6 : 5); return 0;
    case WM_ACTIVATE: if (LOWORD(w) != WA_INACTIVE && g_wnd) { game_set(g_gamedir); load_picture(); check_state(1); } else g_cap = 0; return 0;
    case WM_TIMER: if (w == 2) { if (g_cap) pad_capture(); return 0; } if (++ticks) check_state(0); return 0;
    case WM_HD: { Job j; hd_job(&j); if (!j.running && g_jobdone) g_aibytes = ai_present() ? ai_bytes() : 0; g_jobdone = j.running; } refresh(); return 0;
    case WM_CLOSE: { Job j; hd_job(&j); if (j.running && !g_test && MessageBoxW(h, L"Work is still running: a build of the game, AI upscaling or the AI tools setup. Stop and close?", L"L.E.D. Wars", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return 0; hd_cancel(); DestroyWindow(h); return 0; }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show) {
    WNDCLASSW wc = {0}; MSG m; int argc, i, w, h; wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc); const wchar_t *game = NULL, *paint = NULL; int crashes = 0; POINT pt; MONITORINFO mi = {sizeof mi}; HWND wnd; (void)prev; (void)cmd;
    g_inst = inst; SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    g_test = GetEnvironmentVariableW(L"LEDWARS_LAUNCHER_TEST", NULL, 0) != 0;      /* automated checks: no focus taken, nothing opened */
    for (i = 1; argv && i < argc; i++) { if (!wcscmp(argv[i], L"--game") && i + 1 < argc) game = argv[++i]; else if (!wcscmp(argv[i], L"--paint") && i + 1 < argc) paint = argv[++i]; else if (!wcscmp(argv[i], L"--crashes")) crashes = 1; else if (!wcscmp(argv[i], L"--dpi") && i + 1 < argc) g_forced_dpi = _wtoi(argv[++i]); }
    paths_init(game);
    /* for the setup program: --paint JOBS paints the pictures named in a file, one a line: path|w|h|kind|word. Then it ends */
    if (paint) {
        FILE *f = _wfopen(paint, L"rt, ccs=UTF-16LE"); wchar_t line[700], *q[5]; int n, pw, ph; if (!f) return 1; free(look_load(NULL, 96, &pw, &ph));
        while (fgetws(line, 700, f)) { wchar_t *c = line; line[wcscspn(line, L"\r\n")] = 0; for (n = 0; n < 5; n++) { q[n] = c; c += wcscspn(c, L"|"); if (*c) *c++ = 0; }
            look_paint(q[0], _wtoi(q[1]), _wtoi(q[2]), q[3], q[4]);
        }
        fclose(f); return 0;
    }
    wc.style = CS_DBLCLKS; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"LedwarsLauncher"; wc.hCursor = LoadCursorW(NULL, IDC_ARROW); wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); RegisterClassW(&wc);
    GetCursorPos(&pt); GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY), &mi);
    wnd = CreateWindowExW(g_test ? WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW : 0, wc.lpszClassName, L"L.E.D. Wars launcher", WS_OVERLAPPEDWINDOW, mi.rcWork.left, mi.rcWork.top, 400, 300, NULL, NULL, inst, NULL);
    if (!wnd) return 1;
    { BOOL dark = TRUE; HMODULE d = LoadLibraryExA("dwmapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32); HRESULT(WINAPI *set)(HWND, DWORD, LPCVOID, DWORD) = d ? (void *)GetProcAddress(d, "DwmSetWindowAttribute") : NULL; if (set) set(wnd, 20, &dark, sizeof dark); }
    g_dpi = g_forced_dpi >= 72 && g_forced_dpi <= 384 ? g_forced_dpi : (int)GetDpiForWindow(wnd); g_wnd = wnd; fonts(); hd_init(wnd);
    { RECT r = {0, 0, S(980), S(700)}; AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, GetDpiForWindow(wnd)); w = min(r.right - r.left, mi.rcWork.right - mi.rcWork.left); h = min(r.bottom - r.top, mi.rcWork.bottom - mi.rcWork.top);
      SetWindowPos(wnd, g_test ? HWND_BOTTOM : NULL, mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - w) / 2, mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - h) / 2, w, h, g_test ? SWP_NOACTIVATE : SWP_NOZORDER); }
    load(); load_picture(); g_running = game_running(); g_readonly = sf_readonly(); g_stamp = sf_stamp();
    pc_check_start(wnd);     /* once, for the renderer to recommend */
    { wchar_t exe[PATHN]; game_exe(exe); go(crashes ? P_CRASH : !g_gameok ? P_GAME : !file_exists(exe) ? P_BUILD : P_DISPLAY); } if (!g_gameok) rebuild(); else if (g_gameok) config_save();
    ShowWindow(wnd, g_test ? SW_SHOWNOACTIVATE : show); SetTimer(wnd, 1, 1000, NULL); SetTimer(wnd, 2, 30, NULL);
    while (GetMessageW(&m, NULL, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    hd_cancel(); CoUninitialize(); return 0;
}
