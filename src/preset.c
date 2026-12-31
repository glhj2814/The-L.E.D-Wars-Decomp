/* The graphics presets, built into the game and the launcher: what Low to Ultra set, and what Automatic picks for this PC and why.
   They only touch the art style, the frame rate limit and smooth movement: the settings that cost speed. Everything else is taste. */
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#define COBJMACROS
#include "settings_table.h"
#include <dxgi1_6.h>
#include <intrin.h>
#include <stdlib.h>
#include <string.h>
typedef struct { char gpu[80]; unsigned mb; int w, h, hz, hd; } Pc;     /* mb: the card's own memory */
typedef struct { int art, fps, smooth; } Choice;
enum { ART_ORIGINAL = 0, ART_PIXEL = 3, ART_HD = 4 };
static const Choice g_choice[P_CUSTOM] = {{0}, {ART_ORIGINAL, 0, 0}, {ART_PIXEL, 0, 1}, {ART_HD, 1, 1}, {ART_HD, 3, 1}};
static const int g_rate[] = {60, 120, 144, 240};

static struct { char name[80]; unsigned mb; } g_card[16]; static int g_ncard = -1;
static void cards(void) {                             /* in the order of the "Graphics card" setting */
    static const GUID iid = {0x7b7166ec, 0x21c7, 0x44ae, {0xb2, 0x1a, 0xc9, 0xae, 0x32, 0x1a, 0xe3, 0x69}}; HMODULE m; HRESULT(WINAPI *make)(REFIID, void **); IDXGIFactory *f; IDXGIAdapter *a; DXGI_ADAPTER_DESC d; int i;
    if (g_ncard >= 0) return; g_ncard = 0; m = LoadLibraryExA("dxgi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32); make = m ? (void *)GetProcAddress(m, "CreateDXGIFactory") : NULL; if (!make || FAILED(make(&iid, (void **)&f))) return;
    for (i = 0; i < 16 && SUCCEEDED(IDXGIFactory_EnumAdapters(f, i, &a)); i++) {
        HRESULT r = IDXGIAdapter_GetDesc(a, &d); IDXGIAdapter_Release(a); if (FAILED(r) || d.VendorId == 0x1414) break;     /* Microsoft's software one comes last */
        WideCharToMultiByte(CP_ACP, 0, d.Description, -1, g_card[g_ncard].name, 79, NULL, NULL); g_card[g_ncard].name[79] = 0; g_card[g_ncard++].mb = (unsigned)(d.DedicatedVideoMemory >> 20);
    }
    IDXGIFactory_Release(f);
}
/* The processor and the graphics cards, for crash reports. The game asks at the start: after a crash it is too late to call Windows for them. */
const char *pc_specs(void) {
    static char b[800]; char name[49] = "", *q, *w; int r[4], i, n; if (*b) return b;
    __cpuid(r, 0x80000000); if ((unsigned)r[0] >= 0x80000004u) for (i = 0; i < 3; i++) { __cpuid(r, 0x80000002 + i); memcpy(name + 16 * i, r, 16); }
    for (q = w = name; *q; q++) if (*q > 32 || (*q == 32 && w > name && w[-1] != 32)) *w++ = *q; *w = 0;     /* some are padded with blanks */
    n = sprintf(b, "Processor: %s, %lu threads\r\n", *name ? name : "unknown", GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)); cards();
    for (i = 0; i < g_ncard && i < 4; i++) n += sprintf(b + n, "Graphics card: %s, %u MB\r\n", g_card[i].name, g_card[i].mb); if (!g_ncard) strcpy(b + n, "Graphics card: none found\r\n"); return b;
}
typedef struct { int n; HMONITOR m[16]; } Mons;
static BOOL CALLBACK mon(HMONITOR h, HDC d, LPRECT r, LPARAM p) {     /* the primary one first, as the "Monitor" setting counts */
    Mons *s = (Mons *)p; MONITORINFO mi = {sizeof mi}; (void)d; (void)r; GetMonitorInfoA(h, &mi); if (s->n > 15) return TRUE;
    if (mi.dwFlags & MONITORINFOF_PRIMARY) { memmove(s->m + 1, s->m, s->n * sizeof *s->m); s->m[0] = h; } else s->m[s->n] = h; s->n++; return TRUE;
}
/* Does the screen of the "Monitor" setting show HDR right now? Windows tells it only to those who ask with a fresh list of the screens */
void hdr_look(int opengl) {
    static const GUID iid = {0x7b7166ec, 0x21c7, 0x44ae, {0xb2, 0x1a, 0xc9, 0xae, 0x32, 0x1a, 0xe3, 0x69}}, six = {0x068346e8, 0xaaec, 0x4b84, {0xad, 0xd7, 0x13, 0x7f, 0x51, 0x3f, 0x77, 0xa1}}; static DWORD at; static int found; const char *e = getenv("LEDWARS_HDR_SCREEN");
    HMODULE m; HRESULT(WINAPI *make)(REFIID, void **); IDXGIFactory *f; IDXGIAdapter *a; IDXGIOutput *o; IDXGIOutput6 *o6; DXGI_OUTPUT_DESC1 d; Mons s = {0}; HMONITOR want; int i, k;
    if (e) { g_hdr_no = opengl ? 1 : atoi(e) ? 0 : 2; return; } if (at && GetTickCount() - at < 2000) { g_hdr_no = opengl ? 1 : found ? 0 : 2; return; } at = GetTickCount() | 1; found = 0;
    m = LoadLibraryExA("dxgi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32); make = m ? (void *)GetProcAddress(m, "CreateDXGIFactory1") : NULL; EnumDisplayMonitors(NULL, NULL, mon, (LPARAM)&s); want = s.n ? s.m[g_set[S_MONITOR] < s.n ? g_set[S_MONITOR] : 0] : NULL;
    if (make && SUCCEEDED(make(&iid, (void **)&f))) {
        for (i = 0; i < 16 && SUCCEEDED(IDXGIFactory_EnumAdapters(f, i, &a)); i++) { for (k = 0; k < 16 && SUCCEEDED(IDXGIAdapter_EnumOutputs(a, k, &o)); k++) {
            if (SUCCEEDED(IDXGIOutput_QueryInterface(o, &six, (void **)&o6))) { if (SUCCEEDED(IDXGIOutput6_GetDesc1(o6, &d)) && d.Monitor == want && d.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020) found = 1; IDXGIOutput6_Release(o6); } IDXGIOutput_Release(o); } IDXGIAdapter_Release(a); }
        IDXGIFactory_Release(f); }
    g_hdr_no = opengl ? 1 : found ? 0 : 2;
}
static const Pc *pc(int fresh) {
    static Pc p; static DWORD at; Mons s = {0}; MONITORINFOEXA mi; DEVMODEA d = {0}; int k = g_set[S_DEVICE]; const char *e = getenv("LEDWARS_PRESET_PC");
    if (!fresh && at && GetTickCount() - at < 2000) return &p; at = GetTickCount() | 1; memset(&p, 0, sizeof p); p.hd = preset_hd();
    if (e && sscanf(e, "%79[^|]|%u|%d|%d|%d|%d", p.gpu, &p.mb, &p.w, &p.h, &p.hz, &p.hd) == 6) return &p;     /* tests: pretend to be another PC */
    cards(); k = k ? k - 1 : 0; if (k < g_ncard) { strcpy(p.gpu, g_card[k].name); p.mb = g_card[k].mb; }
    EnumDisplayMonitors(NULL, NULL, mon, (LPARAM)&s); mi.cbSize = sizeof mi; d.dmSize = sizeof d;
    if (s.n && GetMonitorInfoA(s.m[g_set[S_MONITOR] < s.n ? g_set[S_MONITOR] : 0], (MONITORINFO *)&mi) && EnumDisplaySettingsA(mi.szDevice, ENUM_CURRENT_SETTINGS, &d)) { p.w = d.dmPelsWidth; p.h = d.dmPelsHeight; p.hz = d.dmDisplayFrequency; }
    if (p.hz < 2) p.hz = 60; return &p;               /* 0 and 1 mean "the default" */
}
/* Cards with little memory of their own are the ones built into processors. */
static Choice automatic(const Pc *p) {
    Choice c = {ART_HD, 0, 1}; int i, top = p->mb < 1000 ? 60 : p->mb < 3000 || (p->w * p->h > 2560 * 1600 && p->mb < 6000) ? 120 : 240;
    for (i = 0; i < 4; i++) if (g_rate[i] <= top && g_rate[i] <= p->hz + 5) c.fps = i;     /* 239 Hz is a 240 */
    if (!*p->gpu) c.art = ART_ORIGINAL; else if (p->mb < 1000 || !p->hd) c.art = ART_PIXEL; return c;
}
static Choice wanted(int preset, const Pc *p) { return preset == P_AUTO ? automatic(p) : g_choice[preset]; }
int preset_changed(int id) {
    Choice c; int was[3] = {g_set[S_FILTER], g_set[S_FPS], g_set[S_SMOOTH]}, p = g_set[S_PRESET]; if (p >= P_CUSTOM) return 0;
    c = wanted(p, pc(1));
    if (id == S_FILTER || id == S_FPS || id == S_SMOOTH) { if (c.art != was[0] || c.fps != was[1] || c.smooth != was[2]) g_set[S_PRESET] = P_CUSTOM; return 0; }
    if (id != S_PRESET && id != S_MONITOR && id != S_DEVICE) return 0;
    g_set[S_FILTER] = c.art; g_set[S_FPS] = c.fps; g_set[S_SMOOTH] = c.smooth; return (c.art != was[0]) | (c.fps != was[1]) << 1 | (c.smooth != was[2]) << 2;
}
static const char *art(int a) { return a == ART_HD ? "AI HD art" : a == ART_PIXEL ? "upscaled pixel art" : "the original art"; }
void preset_why(char *o, int room) {                  /* one sentence for Automatic: the PC, the choice, the reason */
    const Pc *p = pc(0); Choice c = automatic(p); char name[80], *q, *w = name; const char *r;
    for (q = strcpy(name, p->gpu); *q; q++) if (*q == '(' && strchr(q, ')') && strchr(q, ')') - q < 4) q = strchr(q, ')'); else if (*q > 31 && *q < 127) *w++ = *q; *w = 0;     /* without (R) and (TM) */
    r = !*name ? "no graphics card was found" : p->mb < 1000 ? "this chip shares the PC's memory" : !p->hd ? "the launcher has not made the HD art yet" : g_rate[c.fps] + 24 <= p->hz && c.fps < 3 ? "that is safe for this card" : "this card is fast enough";
    _snprintf(o, room - 1, "%s%s%d x %d at %d Hz: %s and %d frames a second, as %s.", !strncmp(name, "NVIDIA GeForce ", 15) ? name + 15 : name, *name ? ", " : "", p->w, p->h, p->hz, art(c.art), g_rate[c.fps], r); o[room - 1] = 0;
}
const char *preset_help(void) {
    static char b[400]; static const char *const t[] = {"", "Original art, 60 frames a second, units move in steps as in 1997. For very slow PCs.", "Upscaled pixel art and 60 frames a second.", "AI HD art and up to 120 frames a second.", "AI HD art and up to 240 frames a second."}; int p = g_set[S_PRESET]; const Pc *c = pc(0);
    if (p == P_AUTO) { preset_why(b, sizeof b); return b; }
    if (p >= P_CUSTOM) { Choice a = automatic(c); sprintf(b, "Your own choice. Automatic would use %s and %d frames a second on this PC.", art(a.art), g_rate[a.fps]); return b; }
    if (g_choice[p].art == ART_HD && !c->hd) { sprintf(b, "%s Until you make the HD art in the launcher, you see upscaled pixel art.", t[p]); return b; } return t[p];
}
