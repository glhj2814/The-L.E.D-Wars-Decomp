/* USER32, GDI32 and KERNEL32 calls the game makes. Handles fit in 32 bits on Win64; structures are converted. */
#include "settings.h"
#include "tutorial.h"
#include "net.h"
#include "crash.h"
#define H(n) static u32 n(Cpu *c, u32 *a)
#define P(n, k, e) static u32 h_##n(Cpu *c, u32 *a) { return (u32)(uintptr_t)(e); }

HWND g_hwnd; int g_w = GW; int g_vmx = 320, g_vmy = 240;
static u32 g_mainproc, g_dlgclass; static u32 g_bmkey[256];
HANDLE guest_thread(u32 fn, u32 arg, u32 stack, DWORD flags, DWORD *id);

/* ---- the 640x480 screen inside the window ---- */
static int g_film; void film_view(int on) { g_film = on; }     /* the big films are 640x360, already 16:9: they fill the window, and the empty bands above and below stay outside */
static void layout(int *x, int *y, int *w, int *h) {
    RECT r; GetClientRect(g_hwnd, &r);
    if (g_film) { double a = r.right / 640., b = r.bottom / 360., k = min(a, b); if (g_set[S_SHAPE] == 1 && k >= 1) a = b = k = (int)k; if (g_set[S_SHAPE] != 2 && max(a, b) > k * 1.025) a = b = k; if (a < .01) a = .01; if (b < .01) b = .01;
        *w = (int)(g_w * a + .5); *h = (int)(GH * b + .5); *x = (r.right - *w) / 2; *y = (r.bottom - *h) / 2; return; }
    *w = r.right; *h = r.right * GH / g_w; if (*h > r.bottom) { *h = r.bottom; *w = r.bottom * g_w / GH; }
    if (g_set[S_SHAPE] == 1 && *w >= g_w) { int k = *w / g_w; *w = k * g_w; *h = k * GH; } if (g_set[S_SHAPE] == 2 || (!g_set[S_SHAPE] && (r.right - *w) * 40 < r.right && (r.bottom - *h) * 40 < r.bottom)) { *w = r.right; *h = r.bottom; }
    if (*w < 1) *w = 1; if (*h < 1) *h = 1;
    *x = (r.right - *w) / 2; *y = (r.bottom - *h) / 2;
}
void to_virtual(int *px, int *py) {
    int x, y, w, h; layout(&x, &y, &w, &h);
    *px = MulDiv(*px - x, g_w, w); *py = MulDiv(*py - y, GH, h);
    if (*px < 0) *px = 0; if (*px >= g_w) *px = g_w - 1; if (*py < 0) *py = 0; if (*py >= GH) *py = GH - 1;
}
void to_client(int *px, int *py) { int x, y, w, h; layout(&x, &y, &w, &h); *px = x + MulDiv(*px, w, g_w); *py = y + MulDiv(*py, h, GH); }

/* ---- messages ---- */
static struct { HWND h; UINT m; WPARAM w; LPARAM l; } g_cur[16]; static int g_ncur;     /* messages being handled, with 64-bit parameters */
static MSG g_ring[16]; static int g_nring;
static int find_cur(HWND h, UINT m) { int i; for (i = g_ncur - 1; i >= 0; i--) if (g_cur[i].h == h && g_cur[i].m == m) return i; return -1; }
static u32 to_guest(u32 proc, HWND h, UINT m, WPARAM w, LPARAM l) {
    u32 r; int n = g_ncur;
    if (n < 16) { g_cur[n].h = h; g_cur[n].m = m; g_cur[n].w = w; g_cur[n].l = l; g_ncur++; }
    r = guest_call(proc, 4, (u32)(uintptr_t)h, (u32)m, (u32)w, (u32)l); g_ncur = n; return r;
}
static void put_msg(u32 p, const MSG *m) {
    LPARAM l = m->lParam;
    if (m->message >= WM_MOUSEFIRST && m->message <= WM_MBUTTONDBLCLK && m->hwnd == g_hwnd && !g_test) { int x = (short)LOWORD(l), y = (short)HIWORD(l); to_virtual(&x, &y); l = MAKELPARAM(x, y); }
    M32(p) = (u32)(uintptr_t)m->hwnd; M32(p + 4) = m->message; M32(p + 8) = (u32)m->wParam; M32(p + 12) = (u32)l; M32(p + 16) = m->time; M32(p + 20) = m->pt.x; M32(p + 24) = m->pt.y;
    g_ring[g_nring++ & 15] = *m;
}
static MSG get_msg(u32 p) {
    MSG m = {0}; int i;
    for (i = 1; i <= 16; i++) { MSG *r = &g_ring[(g_nring - i) & 15]; if ((u32)(uintptr_t)r->hwnd == M32(p) && r->message == M32(p + 4) && r->time == M32(p + 16) && (u32)r->wParam == M32(p + 8)) return *r; }
    m.hwnd = HND(M32(p)); m.message = M32(p + 4); m.wParam = M32(p + 8); m.lParam = (s32)M32(p + 12); m.time = M32(p + 16); return m;
}
/* Missions need the pointer at the edges of the picture, and with a second monitor it runs off them. The original never locks it: it had the
   only screen. 0: free, 1: the picture, 2: the whole window, whose menu bar is outside the picture. */
/* The game leaves its own "in a mission" flag set when a new mission is started from inside one, so the pages that come first in its main loop have to be off as well. */
int playing(void) { return M32(0x45856c) && !M32(0x458778) && !M32(0x45877c) && !M32(0x488208); }
static int clip_want(void) {
    if (g_test || !g_hwnd || !g_set[S_CLIP] || GetForegroundWindow() != g_hwnd || IsIconic(g_hwnd)) return 0;
    if (playing() && !M32(0x458840) && !M32(0x45871c) && !settings_open()) return 1; return g_set[S_FULLSCREEN] ? 2 : 0;     /* in a window, Options and pause let it out */
}
static int g_clipnow; static RECT g_cliprect;
static void apply_clip(void) {
    RECT r; POINT o = {0, 0}; int x, y, k = clip_want(); if (g_test || !g_hwnd) return;
    if (!k) { if (g_clipnow) { ClipCursor(NULL); LOG("pointer free"); } g_clipnow = 0; return; }
    if (k == 2) { GetWindowRect(g_hwnd, &r); goto set; }
    ClientToScreen(g_hwnd, &o); x = y = 0; to_client(&x, &y); r.left = x + o.x; r.top = y + o.y; x = g_w; y = GH; to_client(&x, &y); r.right = x + o.x; r.bottom = y + o.y;
set: if (k != g_clipnow || !EqualRect(&r, &g_cliprect)) LOG("pointer kept in %ld,%ld to %ld,%ld", r.left, r.top, r.right, r.bottom); g_clipnow = k; g_cliprect = r; ClipCursor(&r);
}
static void clip_poll(void) { static double t; if (clip_want() != g_clipnow || (g_clipnow && now_ms() > t)) { t = now_ms() + 500; apply_clip(); } }     /* other programs may undo it */
int game_paused(void) { return !g_test && g_set[S_PAUSE] && GetForegroundWindow() != g_hwnd && !M32(0x4587d4); }    /* another program is in front; never in a network game */
void clip_apply(void) { apply_clip(); }
#define ID_PCSET 0x1f0
/* window size, monitor and fullscreen */
static HMONITOR g_mons[16]; static int g_nmons;
static BOOL CALLBACK mon_cb(HMONITOR h, HDC d, LPRECT r, LPARAM p) { MONITORINFO mi = {sizeof mi}; (void)d; (void)r; (void)p; GetMonitorInfoA(h, &mi); if (g_nmons < 16) { if (mi.dwFlags & MONITORINFOF_PRIMARY) { memmove(g_mons + 1, g_mons, g_nmons * sizeof *g_mons); g_mons[0] = h; } else g_mons[g_nmons] = h; g_nmons++; } return TRUE; }
int monitor_count(void) { static DWORD t; if (!g_nmons || GetTickCount() - t > 1000) { t = GetTickCount(); g_nmons = 0; EnumDisplayMonitors(NULL, NULL, mon_cb, 0); if (!g_nmons) { g_mons[0] = MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY); g_nmons = 1; } } return g_nmons; }
static void mon_info(MONITORINFO *mi) { int n = monitor_count(); mi->cbSize = sizeof *mi; GetMonitorInfoA(g_mons[g_set[S_MONITOR] < n ? g_set[S_MONITOR] : 0], mi); }
int wide_width(void) {                               /* whole tiles of 32, as close to the monitor's shape as they come */
    MONITORINFO mi; int w; if (!g_set[S_WIDE]) return GW; static int env = -1; if (env < 0) env = getenv("LEDWARS_WIDTH") ? atoi(getenv("LEDWARS_WIDTH")) : 0; if (g_test) return env ? env : 864;
    mon_info(&mi); w = (mi.rcMonitor.right - mi.rcMonitor.left) * GH / max(1, mi.rcMonitor.bottom - mi.rcMonitor.top); w = (w + 16) / 32 * 32; return w < GW ? GW : w > GWMAX ? GWMAX : w;
}
void wide_update(void) {                              /* the pages of 640x480 stand in the middle of it, see src/settings_ui.c */
    static u32 small, big; int w = wide_width(); if (page_off()) return; if (w == g_w || !g_frame || !M32(0x4585a4)) return;
    if (!small) { small = M32(0x4585a4); big = gpages(GWMAX * (GH + 64)); if (!big) { g_set[S_WIDE] = 0; return; } }
    g_w = w; M32(0x4585a4) = w == GW ? small : big; M32(0x45859c) = M32(0x457eec) = M32(0x4584a4) = w; memset(MEM(big), 0, GWMAX * GH); memset(MEM(g_frame), 0, GWMAX * GH); LOG("picture is %d wide", w); apply_clip();
}
int window_sizes(void) { MONITORINFO mi; int k = 1, W = wide_width(); mon_info(&mi); while (k < 8 && W * (k + 1) <= mi.rcWork.right - mi.rcWork.left - 16 && GH * (k + 1) <= mi.rcWork.bottom - mi.rcWork.top - 40) k++; return k; }
void window_apply(void) {
    MONITORINFO mi; RECT r = {0, 0, wide_width(), GH}; LONG st; int k; if (!g_hwnd || g_test) return; mon_info(&mi); st = GetWindowLongA(g_hwnd, GWL_STYLE);
    if (g_set[S_FULLSCREEN]) { SetWindowLongA(g_hwnd, GWL_STYLE, (st & ~(WS_OVERLAPPEDWINDOW | WS_MAXIMIZE)) | WS_POPUP); SetWindowPos(g_hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED); }
    else { if (IsZoomed(g_hwnd)) ShowWindow(g_hwnd, SW_RESTORE); SetWindowLongA(g_hwnd, GWL_STYLE, (GetWindowLongA(g_hwnd, GWL_STYLE) & ~WS_POPUP) | WS_OVERLAPPEDWINDOW); k = window_sizes(); if (g_set[S_WINSIZE] && g_set[S_WINSIZE] < k) k = g_set[S_WINSIZE]; r.right *= k; r.bottom *= k; AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, GetDpiForWindow(g_hwnd)); r.right -= r.left; r.bottom -= r.top;
        SetWindowPos(g_hwnd, HWND_NOTOPMOST, (mi.rcWork.left + mi.rcWork.right - r.right) / 2, max(mi.rcWork.top, (mi.rcWork.top + mi.rcWork.bottom - r.bottom) / 2), r.right, r.bottom, SWP_FRAMECHANGED); }
    apply_clip(); if (g_frame) present();
}
/* mouse: the game reads its pointer from the messages, 16 pixels above the tip it draws */
static double g_padmove;
static LRESULT mouse_msg(HWND h, UINT m, WPARAM w, int x, int y) {
    static int lx, ly; if (settings_open()) { settings_message(m, w, MAKELPARAM(x, y)); if (m != WM_MOUSEMOVE) return 0; }
    if (m == WM_MOUSEMOVE) { if ((x != lx || y != ly) && now_ms() - g_padmove > 150) g_device = 0; lx = x; ly = y; } else if (now_ms() - g_padmove > 150 && g_device != 2) g_device = 0;
    return (LRESULT)(s32)to_guest(g_mainproc, h, m, w, MAKELPARAM(x, y - (int)M32(0x488234)));
}
void guest_message(UINT m, WPARAM w, LPARAM l) { to_guest(g_mainproc, g_hwnd, m, w, l); }
static void pointer(int *x, int *y) { POINT p; if (g_test) { *x = g_vmx; *y = g_vmy; return; } GetCursorPos(&p); ScreenToClient(g_hwnd, &p); *x = p.x; *y = p.y; to_virtual(x, y); }
void game_post_mouse(UINT m) { int x, y; pointer(&x, &y); mouse_msg(g_hwnd, m, m == WM_LBUTTONDOWN ? MK_LBUTTON : m == WM_RBUTTONDOWN ? MK_RBUTTON : 0, x, y); }
void pointer_move(int dx, int dy) {
    int x, y, a, b, w, h; g_padmove = now_ms(); if (!dx && !dy) return; if (g_test) { g_vmx = max(0, min(g_w - 1, g_vmx + dx)); g_vmy = max(0, min(GH - 1, g_vmy + dy)); PostMessageA(g_hwnd, WM_MOUSEMOVE, 0, MAKELPARAM(g_vmx, g_vmy)); return; }
    layout(&x, &y, &w, &h); { POINT p; GetCursorPos(&p); a = dx * w / g_w; b = dy * h / GH; SetCursorPos(p.x + (a ? a : dx), p.y + (b ? b : dy)); }
}
/* A mouse can report thousands of times a second. The original handles one message per turn and only draws or steps the game when none is
   waiting, so a fast mouse slowed it down. Here all movement since the last frame becomes one message, and a frame is never held up. */
static int g_moved, g_wheel[2]; static MSG g_mv; static double g_since; static u32 g_sincef; static int g_nmsg;
static void flush_move(void) { if (g_moved) { int x = (short)LOWORD(g_mv.lParam), y = (short)HIWORD(g_mv.lParam); g_moved = 0; if (!g_test) to_virtual(&x, &y); else { x = max(0, min(g_w - 1, x)); y = max(0, min(GH - 1, y)); } mouse_msg(g_hwnd, WM_MOUSEMOVE, g_mv.wParam, x, y); } }
static void wheel(int axis, int d) { int n; g_wheel[axis] += d; n = g_wheel[axis] / WHEEL_DELTA; g_wheel[axis] -= n * WHEEL_DELTA; if (n > 8) n = 8; if (n < -8) n = -8; for (; n > 0; n--) input_mouse(axis ? 6 : 3, 2); for (; n < 0; n++) input_mouse(axis ? 5 : 4, 2); }     /* finely stepped wheels add up to whole notches */
static int gather(void) {                             /* 1: let the game draw a frame now */
    MSG m; int i; double t; static int raw = -1; if (raw < 0) raw = getenv("LEDWARS_RAWMOUSE") != NULL; if (raw) return 0; if (!M32(0x4587b8)) { flush_move(); return 0; }
    if (g_sincef != g_frames) { g_sincef = g_frames; g_since = now_ms(); g_nmsg = 0; }
    t = now_ms() + 2; for (i = 0; now_ms() < t && PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE); i++) { if (m.message != WM_MOUSEMOVE || m.hwnd != g_hwnd) { flush_move(); if (++g_nmsg > 64 && now_ms() - g_since > 25) { g_nmsg = 0; return 1; } return 0; } PeekMessageA(&m, g_hwnd, WM_MOUSEMOVE, WM_MOUSEMOVE, PM_REMOVE); g_mv = m; g_moved = 1; }
    flush_move(); return i > 0;
}
static int g_titleon = 1;                             /* the game thinks its menu bar is there */
int title_idle(void) { return g_hwnd && g_titleon && !M32(0x4587b8) && !M32(0x4587d0) && !M32(0x4587d4) && !film_open() && !settings_open(); }     /* the title screen waits for a choice */
static struct { UINT m; WPARAM w; double at; } g_last[8]; static int g_nlast;
void mode_watch(void) {                               /* test runs: say when the game leaves or enters a mission or stands still, and what reached the window just before */
    Cpu *c = cur_cpu(); static u32 was[2], frames, seen; static double at; u32 v[2] = {M32(0x45856c), M32(0x4587b8)}; double t = now_ms(); int i, quiet; if (!g_test) return;
    if (frames != g_frames) { frames = g_frames; at = t; seen = 0; } quiet = v[0] && !seen && t - at > 3000; if (quiet) seen = 1; if (v[0] == was[0] && v[1] == was[1] && !quiet) return;
    LOG("mode: playing %u, menu hidden %u%s, result %d, tick %u, frame %u, called from %08x", v[0], v[1], quiet ? ", no frame for 3 s" : "", (s16)M16(0x45847c), M32(0x4585cc), g_frames, M32(ESP)); was[0] = v[0]; was[1] = v[1];
    for (i = max(0, g_nlast - 8); i < g_nlast; i++) LOG("mode: message %04x %llx, %.0f ms before", g_last[i & 7].m, (unsigned long long)g_last[i & 7].w, t - g_last[i & 7].at);
}
static int g_menukey;                                 /* the last key was for the title menu */
static LRESULT CALLBACK main_wnd(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (!g_hwnd && m == WM_CREATE) g_hwnd = h;
    if (g_test && m != WM_MOUSEMOVE && m != WM_SETCURSOR && m != WM_NCHITTEST && m != WM_TIMER && m != WM_PAINT && m < WM_APP) { g_last[g_nlast & 7].m = m; g_last[g_nlast & 7].w = w; g_last[g_nlast++ & 7].at = now_ms(); }
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_APP + 77: if (g_test) crash_test(1); return 0;
    case WM_DISPLAYCHANGE: if (g_set[S_HDR]) hdr_look(video_hdr_not()); break;
    case WM_SIZE: if (g_frame) present(); apply_clip(); break;
    case WM_KILLFOCUS: input_key(m, 0, 0); apply_clip(); break; case WM_EXITSIZEMOVE: case WM_SETFOCUS: apply_clip(); break;
   
    case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL: wheel(m == WM_MOUSEHWHEEL, (short)HIWORD(w)); return 0;
    case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK: input_mouse(0, 1); return 0; case WM_MBUTTONUP: input_mouse(0, 0); return 0;
    case WM_XBUTTONDOWN: case WM_XBUTTONDBLCLK: input_mouse(HIWORD(w), 1); return TRUE; case WM_XBUTTONUP: input_mouse(HIWORD(w), 0); return TRUE;
    case WM_CLOSE: settings_flush(1); if (settings_open()) { PostMessageA(h, WM_CLOSE, 0, 0); settings_leave(); return 0; } break;
    case WM_PAINT: if (film_open()) { ValidateRect(h, NULL); present(); return 0; }     /* the original drew the title screen behind the film */
        if (settings_open() && !playing()) { ValidateRect(h, NULL); return 0; } wide_update(); g_hold = !M32(0x4587b8); to_guest(g_mainproc, h, m, w, l); g_hold = 0; ValidateRect(h, NULL); if (!M32(0x4587b8)) title_paint(); present(); return 0;      /* the game draws its title screen here */
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { SetCursor(NULL); return 1; } break;
    case WM_SYSKEYDOWN: if (w == VK_RETURN) {                     /* Alt+Enter: borderless fullscreen */
        if (l & 1 << 30) return 0; if (!g_set[S_FULLSCREEN]) { int i, n = monitor_count(); HMONITOR q = MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST); for (i = 0; i < n; i++) if (g_mons[i] == q) g_set[S_MONITOR] = i; }
        g_set[S_FULLSCREEN] ^= 1; window_apply(); settings_save();
        return 0; } break;
    case MM_MCINOTIFY: if (w != MCI_NOTIFY_SUCCESSFUL) return 0; return (LRESULT)(s32)to_guest(g_mainproc, h, m, w, l);     /* the game would take "aborted" for "finished" and restart the track */
    case WM_ACTIVATEAPP: apply_clip(); sound_apply(); music_volume(); if (g_test || !w) return 0;    /* the original drops to the title and loses the mission; we pause (game_paused), a network game goes on */ /* fall through */
    case WM_TIMER: return (LRESULT)(s32)to_guest(g_mainproc, h, m, w, l);
    case WM_LBUTTONDBLCLK: if (!settings_open()) { if (rts_double()) return 0; m = WM_LBUTTONDOWN; } goto rest;     /* the original threw the second of two quick clicks away */
    case WM_KEYDOWN: g_menukey = title_idle() && title_message(m, w, l); if (g_menukey) return 0; /* fall through */
    case WM_KEYUP: case WM_CHAR: if (m == WM_CHAR && g_menukey) return 0;     /* the credits would take the Enter that opened them for their end */
        if (input_key(m, w, l)) return 0; return (LRESULT)(s32)to_guest(g_mainproc, h, m, w, l);
    case WM_COMMAND: if (LOWORD(w) == ID_PCSET) { settings_open_title(); return 0; } LOG("menu command %d", LOWORD(w)); if (LOWORD(w) == 126) M32(0x458568) = 0xffffffff;     /* a key pressed long before closed the credits at once */
        { LRESULT r = (LRESULT)(s32)to_guest(g_mainproc, h, m, w, l); if (LOWORD(w) == 0x75) { g_set[S_MUSIC] = M32(0x458758) != 0; settings_save(); } return r; }
    case WM_DESTROY:
        return (LRESULT)(s32)to_guest(g_mainproc, h, m, w, l);
    default: rest:
        if (m >= WM_MOUSEFIRST && m <= WM_RBUTTONDBLCLK) { int x = (short)LOWORD(l), y = (short)HIWORD(l); if (!g_test) to_virtual(&x, &y); else { x = max(0, min(g_w - 1, x)); y = max(0, min(GH - 1, y)); } if (title_idle()) title_message(m, w, MAKELPARAM(x, y)); return mouse_msg(h, m, w, x, y); }
        if (m >= WM_USER && m < 0xC000) return (LRESULT)(s32)to_guest(g_mainproc, h, m, w, l);
    }
    return DefWindowProcA(h, m, w, l);
}
static LRESULT CALLBACK dlg_class(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m >= WM_CTLCOLOREDIT - 1 && m <= WM_CTLCOLORSTATIC) return (LRESULT)(s32)to_guest(g_dlgclass, h, m, w, l);
    return DefDlgProcA(h, m, w, l);
}
static u32 g_pending;
static INT_PTR CALLBACK dlg_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    u32 p = (u32)(uintptr_t)GetPropA(h, "ledproc");
    if (!p) { if (!g_pending) return 0; p = g_pending; g_pending = 0; SetPropA(h, "ledproc", (HANDLE)(uintptr_t)p); }
    if (m == WM_NCDESTROY) RemovePropA(h, "ledproc"); if (invite_message(h, m, (uintptr_t)w)) return 1;
    if (m == WM_MEASUREITEM || m == WM_DRAWITEM || m == WM_NOTIFY || m == WM_GETMINMAXINFO || m == WM_WINDOWPOSCHANGED || m == WM_WINDOWPOSCHANGING || m == WM_NCCALCSIZE) return 0;
    return (INT_PTR)(s32)to_guest(p, h, m, w, l);
}
/* resources stay in the player's image */
static const void *res(u32 type, u32 name) {
    u32 root = 0x49b000, d = root, i, k, want = 0; const char *n = name >> 16 ? (char *)MEM(name) : NULL;
    for (k = 0; k < 3; k++) {
        u32 cnt = M16(d + 12) + M16(d + 14), hit = 0; want = k == 0 ? type : name;
        for (i = 0; i < cnt && !hit; i++) {
            u32 id = M32(d + 16 + 8 * i), off = M32(d + 20 + 8 * i);
            if (k == 2 || (!(id >> 31) && id == want && !(k == 1 && n))) hit = off;
            else if (k == 1 && n && id >> 31) { u32 s = root + (id & 0x7fffffff), len = M16(s), j; for (j = 0; j < len && n[j] && toupper(n[j]) == M16(s + 2 + 2 * j); j++); if (j == len && !n[j]) hit = off; }
        }
        if (!hit) { LOG("resource %u/%s not found", type, n ? n : "#"); return NULL; }
        d = root + (hit & 0x7fffffff);
    }
    return MEM(0x400000 + M32(d));
}
H(h_RegisterClassA) {
    WNDCLASSA w = {0}; const char *n = GP(M32(a[0] + 36)); int dlg = strstr(n, "DIALOG") != NULL;
    w.style = M32(a[0]); w.lpszClassName = n; w.hInstance = GetModuleHandleA(NULL); w.cbWndExtra = dlg ? DLGWINDOWEXTRA : 0;
    if (dlg) { g_dlgclass = M32(a[0] + 4); w.lpfnWndProc = dlg_class; w.hbrBackground = GetStockObject(BLACK_BRUSH); w.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW); }
    else { g_mainproc = M32(a[0] + 4); w.lpfnWndProc = main_wnd; w.style = CS_DBLCLKS & w.style; w.hIcon = LoadIconA(w.hInstance, MAKEINTRESOURCEA(1)); }
    return RegisterClassA(&w);
}
H(h_CreateWindowExA) {
    RECT r = {0, 0, GW, GH}, wa; HWND h; int k = 1, W = g_test ? GW : wide_width();
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0);
    while (W * (k + 1) <= wa.right - wa.left - 16 && GH * (k + 1) <= wa.bottom - wa.top - 40) k++;
    r.right = W * k; r.bottom *= k; if (g_test) { r.right = GW; r.bottom = GH; }
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    h = CreateWindowExA(g_test ? WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW : 0, GP(a[1]), "L.E.D. Wars", WS_OVERLAPPEDWINDOW, wa.left + (wa.right - wa.left - (r.right - r.left)) / 2, wa.top + (wa.bottom - wa.top - (r.bottom - r.top)) / 2, r.right - r.left, r.bottom - r.top, NULL, NULL, GetModuleHandleA(NULL), NULL);
    g_hwnd = h; if (h) { if (g_set[S_FULLSCREEN] || g_set[S_MONITOR] || g_set[S_WINSIZE]) window_apply(); ShowWindow(h, g_test ? SW_SHOWNOACTIVATE : SW_SHOW); if (g_test) SetWindowPos(h, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
    { const char *e = getenv("LEDWARS_TESTSIZE"); int w, q; if (g_test && e && sscanf(e, "%dx%d", &w, &q) == 2) { SetWindowLongPtrA(h, GWL_STYLE, WS_POPUP | WS_VISIBLE); SetWindowPos(h, HWND_BOTTOM, 0, 0, w, q, SWP_NOACTIVATE | SWP_FRAMECHANGED); } }     /* test aid: as large as a full screen, behind everything */
    if (h && getenv("LEDWARS_FILM") && atoi(getenv("LEDWARS_FILM")) == 1) { RECT q = {0, 0, min(1600, wa.right - wa.left - 40), 0}; q.bottom = q.right * 9 / 16; AdjustWindowRect(&q, WS_OVERLAPPEDWINDOW, FALSE); SetWindowPos(h, HWND_TOPMOST, wa.left + (wa.right - wa.left - (q.right - q.left)) / 2, wa.top + 20, q.right - q.left, q.bottom - q.top, SWP_NOACTIVATE); SetWindowPos(h, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
    LOG("window %p, %dx%d", h, (int)r.right, (int)r.bottom);
    return (u32)(uintptr_t)h;
}
H(h_DefWindowProcA) { int i = find_cur(HND(a[0]), a[1]); if (a[1] == WM_MOUSEMOVE) return 0; return (u32)(i >= 0 ? DefWindowProcA(g_cur[i].h, a[1], g_cur[i].w, g_cur[i].l) : DefWindowProcA(HND(a[0]), a[1], a[2], (s32)a[3])); }
H(h_DefDlgProcA) { int i = find_cur(HND(a[0]), a[1]); return (u32)(i >= 0 ? DefDlgProcA(g_cur[i].h, a[1], g_cur[i].w, g_cur[i].l) : DefDlgProcA(HND(a[0]), a[1], a[2], (s32)a[3])); }
extern void wipe_poll(void); H(h_PeekMessageA) { MSG m; static int first; script_poll(); mode_watch(); wipe_poll(); pad_poll(); wide_update(); clip_poll(); if (!first) { first = 1; if (!g_set[S_MUSIC]) M32(0x458758) = 0; } if (!a[2] && !a[3] && gather()) return 0; if (!PeekMessageA(&m, HND(a[1]), a[2], a[3], a[4])) return 0; put_msg(a[0], &m); return 1; }
H(h_GetMessageA) { MSG m; BOOL r; if (g_test || M32(0x4587d0)) { int n = 0; while (!PeekMessageA(&m, HND(a[1]), a[2], a[3], PM_REMOVE)) { if (g_test) script_poll(); Sleep(1); if (M32(0x4587d0) && ++n > 20) { memset(&m, 0, sizeof m); break; } } r = m.message != WM_QUIT; }     /* in the lobby the original waited here for the mouse to move before it looked at the network again */ else r = GetMessageA(&m, HND(a[1]), a[2], a[3]); put_msg(a[0], &m); return r; }
int g_titled; H(h_WaitMessage) { g_titled = 1; if (title_idle()) { if (g_test) { script_poll(); mode_watch(); } title_frame(); MsgWaitForMultipleObjects(0, NULL, FALSE, GetForegroundWindow() == g_hwnd || g_test ? 5 : 50, QS_ALLINPUT); } else if (g_test) { script_poll(); mode_watch(); Sleep(1); } else MsgWaitForMultipleObjects(0, NULL, FALSE, 50, QS_ALLINPUT); return 1; }
H(h_TranslateMessage) { MSG m = get_msg(a[0]); return TranslateMessage(&m); }
H(h_DispatchMessageA) { MSG m = get_msg(a[0]); return (u32)DispatchMessageA(&m); }
static LPARAM text_param(u32 m, u32 l) {              /* messages whose lParam is a pointer into guest memory */
    switch (m) { case WM_SETTEXT: case WM_GETTEXT: case LB_ADDSTRING: case LB_INSERTSTRING: case LB_GETTEXT: case LB_SELECTSTRING: case LB_FINDSTRING: case LB_DIR: case LB_FINDSTRINGEXACT: case LB_SETTABSTOPS: case LB_GETSELITEMS:
    case CB_ADDSTRING: case CB_INSERTSTRING: case CB_GETLBTEXT: case CB_SELECTSTRING: case CB_FINDSTRING: case CB_DIR: case CB_FINDSTRINGEXACT: case EM_REPLACESEL: return (LPARAM)GP(l); }
    return (s32)l;
}
H(h_SendMessageA) { return (u32)SendMessageA(HND(a[0]), a[1], a[2], text_param(a[1], a[3])); }
H(h_SendDlgItemMessageA) { return (u32)SendDlgItemMessageA(HND(a[0]), a[1], a[2], a[3], text_param(a[2], a[4])); }
H(h_DialogBoxParamA) { const void *t = res(5, a[1]); if (!t) return ~0u; g_pending = a[3]; while (ShowCursor(TRUE) < 0); { u32 r = (u32)DialogBoxIndirectParamA(GetModuleHandleA(NULL), t, HND(a[2]), dlg_proc, (s32)a[4]); return r; } }
H(h_CreateDialogParamA) { const void *t = res(5, a[1]); if (!t) return 0; g_pending = a[3]; return (u32)(uintptr_t)CreateDialogIndirectParamA(GetModuleHandleA(NULL), t, HND(a[2]), dlg_proc, (s32)a[4]); }
H(h_LoadMenuA) { const void *t = res(4, a[1]); return (u32)(uintptr_t)(t ? LoadMenuIndirectA(t) : NULL); }
H(h_BeginPaint) { PAINTSTRUCT p; HDC d = BeginPaint(HND(a[0]), &p); u32 g = a[1]; memset(MEM(g), 0, 64); M32(g) = (u32)(uintptr_t)d; M32(g + 4) = p.fErase; memcpy(MEM(g + 8), &p.rcPaint, 16); return (u32)(uintptr_t)d; }
H(h_EndPaint) { PAINTSTRUCT p = {0}; u32 g = a[1]; p.hdc = HND(M32(g)); p.fErase = M32(g + 4); memcpy(&p.rcPaint, MEM(g + 8), 16); return EndPaint(HND(a[0]), &p); }
H(h_GetCursorPos) { POINT p; if (g_test) { p.x = g_vmx; p.y = g_vmy; } else if (GetForegroundWindow() != g_hwnd) { p.x = g_w / 2; p.y = GH / 2; } else { int x, y; GetCursorPos(&p); ScreenToClient(g_hwnd, &p); x = p.x; y = p.y; to_virtual(&x, &y); p.x = x; p.y = y; } p.y -= (int)M32(0x488234); memcpy(MEM(a[0]), &p, 8); return 1; }
H(h_ScreenToClient) { return HND(a[0]) == (void *)g_hwnd ? 1 : ScreenToClient(HND(a[0]), GP(a[1])); }
H(h_ClientToScreen) { return HND(a[0]) == (void *)g_hwnd ? 1 : ClientToScreen(HND(a[0]), GP(a[1])); }
H(h_GetClientRect) { RECT r = {0, 0, GW, GH}; if (HND(a[0]) != (void *)g_hwnd) return GetClientRect(HND(a[0]), GP(a[1])); memcpy(MEM(a[1]), &r, 16); return 1; }
H(h_GetWindowRect) { RECT r = {0, 0, GW, GH}; if (HND(a[0]) != (void *)g_hwnd) return GetWindowRect(HND(a[0]), GP(a[1])); memcpy(MEM(a[1]), &r, 16); return 1; }
H(h_MoveWindow) {                                     /* the game centres dialogs on its 640x480 screen: centre them on our window */
    RECT r; if (HND(a[0]) == (void *)g_hwnd) return 1;
    GetWindowRect(g_hwnd, &r); return MoveWindow(HND(a[0]), (r.left + r.right - (int)a[3]) / 2, (r.top + r.bottom - (int)a[4]) / 2, a[3], a[4], a[5]);
}
H(h_ClipCursor) {
    apply_clip(); return 1;      /* the game only ever sets it free */
}
H(h_GetWindowPlacement) { return GetWindowPlacement(HND(a[0]), GP(a[1])); }
H(h_SetWindowPlacement) { return HND(a[0]) == (void *)g_hwnd ? 1 : SetWindowPlacement(HND(a[0]), GP(a[1])); }  /* no forced minimise when focus is lost */
H(h_GetSystemMetrics) { return a[0] == SM_CXSCREEN ? GW : a[0] == SM_CYSCREEN ? GH : (u32)GetSystemMetrics(a[0]); }
H(h_MessageBoxA) { LOG("message box from %08x: %s | %s", M32(ESP), (char *)GP(a[2]), a[1] ? (char *)GP(a[1]) : ""); if (g_test) return IDOK; while (ShowCursor(TRUE) < 0); return MessageBoxA(HND(a[0]), GP(a[1]), GP(a[2]), a[3]); }
extern u8 g_keys[256];
u32 film_skip(u32 esc, int mouse);
static u32 key_down(u32 k) { if (g_test) { script_poll(); return g_keys[k & 255] ? 0x8001u : 0; } if (g_keys[k & 255] == 2) return 0x8001u; if (GetForegroundWindow() != g_hwnd) return 0; return (u32)(s32)GetAsyncKeyState(k); }
H(h_GetAsyncKeyState) { u32 s = key_down(a[0]); return a[0] == VK_ESCAPE ? film_skip(s, (key_down(VK_LBUTTON) & 0x8000) != 0) : s; }
H(h_ShowCursor) { return g_test ? 0 : (u32)ShowCursor(a[0]); }
H(h_SetCapture) { return g_test ? 0 : (u32)(uintptr_t)SetCapture(HND(a[0])); }
H(h_ShowWindow) { return HND(a[0]) == (void *)g_hwnd ? InvalidateRect(g_hwnd, NULL, FALSE) : ShowWindow(HND(a[0]), a[1]); }
H(h_LoadCursorA) { return (u32)(uintptr_t)LoadCursorA(NULL, (LPCSTR)(uintptr_t)(a[1] >> 16 ? 32512 : a[1])); }
H(h_wsprintfA) { LOG("wsprintfA unused"); return 0; }
P(CheckDlgButton, 3, CheckDlgButton(HND(a[0]), a[1], a[2])) P(CheckMenuItem, 3, CheckMenuItem(HND(a[0]), a[1], a[2])) H(h_DestroyMenu) { return a[0] ? DestroyMenu(HND(a[0])) : 0; }
H(h_SetMenu) { if (HND(a[0]) == (void *)g_hwnd) { g_titleon = a[1] != 0; if (a[1]) DestroyMenu(HND(a[1])); return 1; }     /* never shown: the title screen has a menu of its own */ return SetMenu(HND(a[0]), HND(a[1])); }
 P(DestroyWindow, 1, DestroyWindow(HND(a[0])))
P(DrawMenuBar, 1, DrawMenuBar(HND(a[0]))) P(EnableMenuItem, 3, EnableMenuItem(HND(a[0]), a[1], a[2])) P(EnableWindow, 2, EnableWindow(HND(a[0]), a[1])) P(EndDialog, 2, EndDialog(HND(a[0]), (s32)a[1]))
P(GetDC, 1, GetDC(HND(a[0]))) P(ReleaseDC, 2, ReleaseDC(HND(a[0]), HND(a[1]))) P(GetDlgItem, 2, GetDlgItem(HND(a[0]), a[1])) P(GetMenu, 1, GetMenu(HND(a[0]))) P(InvalidateRect, 3, InvalidateRect(HND(a[0]), GP(a[1]), a[2]))
P(IsDlgButtonChecked, 2, IsDlgButtonChecked(HND(a[0]), a[1])) P(MapDialogRect, 2, MapDialogRect(HND(a[0]), GP(a[1]))) P(MessageBeep, 1, g_test ? 1 : MessageBeep(a[0])) P(PostQuitMessage, 1, (PostQuitMessage(a[0]), 0)) P(ReleaseCapture, 0, ReleaseCapture())
P(SetCursor, 1, SetCursor(HND(a[0]))) P(UpdateWindow, 1, UpdateWindow(HND(a[0]))) P(WinHelpA, 4, 0) P(CharUpperBuffA, 2, CharUpperBuffA(GP(a[0]), a[1]))
P(DlgDirListComboBoxA, 5, DlgDirListComboBoxA(HND(a[0]), GP(a[1]), a[2], a[3], a[4])) P(DlgDirSelectComboBoxExA, 4, DlgDirSelectComboBoxExA(HND(a[0]), GP(a[1]), a[2], a[3]))

/* ---- GDI ---- */
P(GetStockObject, 1, GetStockObject(a[0])) P(SetBkColor, 2, SetBkColor(HND(a[0]), a[1])) P(SetBkMode, 2, SetBkMode(HND(a[0]), a[1])) P(SetTextColor, 2, SetTextColor(HND(a[0]), a[1]))
H(h_GetSystemPaletteEntries) {                        /* the 20 fixed colours of a 256-colour Windows desktop */
    static const u32 st[20] = {0, 0x80, 0x8000, 0x8080, 0x800000, 0x800080, 0x808000, 0xc0c0c0, 0xc0dcc0, 0xf0caa6, 0xf0fbff, 0xa4a0a0, 0x808080, 0xff, 0xff00, 0xffff, 0xff0000, 0xff00ff, 0xffff00, 0xffffff};
    u32 i; if (a[3]) for (i = 0; i < a[2]; i++) { u32 k = a[1] + i; M32(a[3] + 4 * i) = k < 10 ? st[k] : k >= 246 && k < 256 ? st[k - 236] : 0; } return a[2];
}

/* ---- KERNEL32 ---- */
static u32 gstr(const char *s) { u32 p = galloc((u32)strlen(s) + 2); strcpy((char *)MEM(p), s); return p; }
H(h_CreateFileA) {
    char b[MAX_PATH]; int wr = (a[1] & GENERIC_WRITE) || a[4] == CREATE_ALWAYS || a[4] == TRUNCATE_EXISTING; const char *n = file_path(GP(a[0]), wr ? (a[4] == CREATE_ALWAYS ? 2 : 1) : 0, b);
    HANDLE h = CreateFileA(n, a[1], a[2] | FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, strcmp(n, "NUL") ? a[4] : OPEN_EXISTING, a[5], NULL); if (h == INVALID_HANDLE_VALUE) LOG("open failed: %s (%lu)", (char *)GP(a[0]), GetLastError()); return (u32)(uintptr_t)h; }
H(h_ReadFile) { DWORD n = 0; BOOL r = ReadFile(HND(a[0]), GP(a[1]), a[2], &n, NULL); if (a[3]) M32(a[3]) = n; return r; }
H(h_WriteFile) { DWORD n = 0; BOOL r = WriteFile(HND(a[0]), GP(a[1]), a[2], &n, NULL); if (a[3]) M32(a[3]) = n; return r; }
H(h_SetFilePointer) { return SetFilePointer(HND(a[0]), a[1], GP(a[2]), a[3]); }
H(h_CreateThread) { DWORD id = 0; HANDLE h = guest_thread(a[2], a[3], a[1], a[4], &id); if (a[5]) M32(a[5]) = id; return (u32)(uintptr_t)h; }
H(h_GetCommandLineA) { static u32 p; if (!p) p = gstr("LED.exe"); return p; }
H(h_GetCommandLineW) { static u32 p; if (!p) { p = galloc(32); memcpy(MEM(p), L"LED.exe", 16); } return p; }
H(h_GetEnvironmentStrings) { static u32 p; if (!p) p = galloc(16); return p; }
H(h_GetModuleFileNameA) { char d[MAX_PATH]; GetCurrentDirectoryA(MAX_PATH - 10, d); strcat(d, "\\LED.exe"); strncpy(GP(a[1]), d, a[2]); return (u32)strlen(d); }
H(h_GetModuleFileNameW) { return 0; }
H(h_GetVersion) { return 0xC0000004u; }               /* Windows 95: keeps the runtime on its ANSI paths */
H(h_GetModuleHandleA) { return a[0] ? 0 : 0x400000; }
H(h_GetProcAddress) { return 0; }
H(h_LoadLibraryA) { LOG("LoadLibrary %s refused", (char *)GP(a[0])); return 0; }
H(h_GetCPInfo) { memset(MEM(a[1]), 0, 18); M32(a[1]) = 1; M8(a[1] + 4) = '?'; return 1; }
H(h_GetFullPathNameA) { char *f = NULL; DWORD r = GetFullPathNameA(GP(a[0]), a[1], GP(a[2]), &f); if (a[3]) M32(a[3]) = f ? (u32)((u8 *)f - g_mem) : 0; return r; }
H(h_GlobalAlloc) { return galloc(a[1]); }
H(h_GlobalFree) { gfree(a[0]); return 0; }
H(h_VirtualAlloc) { if (a[0]) return VirtualAlloc(MEM(a[0]), a[1], MEM_COMMIT, PAGE_READWRITE) ? a[0] : 0; return gpages(a[1]); }
H(h_VirtualFree) { if (a[2] & MEM_RELEASE) { MEMORY_BASIC_INFORMATION m; if (VirtualQuery(MEM(a[0]), &m, sizeof m) && m.State == MEM_COMMIT) VirtualFree(MEM(a[0]), m.RegionSize, MEM_DECOMMIT); return 1; } return VirtualFree(MEM(a[0]), a[1], MEM_DECOMMIT) != 0; }
H(h_VirtualQuery) {
    MEMORY_BASIC_INFORMATION m; u32 g = a[1], tib = c->fs; memset(MEM(g), 0, 28); if (!VirtualQuery(MEM(a[0]), &m, sizeof m)) return 0;
    M32(g) = a[0] & ~0xfffu; M32(g + 4) = a[0] >= M32(tib + 8) && a[0] < M32(tib + 4) ? M32(tib + 8) : (u32)((u8 *)m.BaseAddress - g_mem); M32(g + 8) = PAGE_READWRITE; M32(g + 12) = (u32)m.RegionSize; M32(g + 16) = m.State; M32(g + 20) = m.Protect; M32(g + 24) = MEM_PRIVATE; return 28;
}
static CRITICAL_SECTION g_cs[256]; static LONG g_ncs;
static CRITICAL_SECTION *cs(u32 p) { return &g_cs[M32(p) & 255]; }
H(h_InitializeCriticalSection) { LONG k = InterlockedIncrement(&g_ncs); if (k > 255) { LOG("too many critical sections"); k = 255; } else InitializeCriticalSection(&g_cs[k]); memset(MEM(a[0]), 0, 24); M32(a[0]) = k; return 0; }
H(h_EnterCriticalSection) { EnterCriticalSection(cs(a[0])); return 0; }
H(h_LeaveCriticalSection) { LeaveCriticalSection(cs(a[0])); return 0; }
H(h_ExitProcess) { LOG("game exited with code %u", a[0]); ClipCursor(NULL); invite_end(); ExitProcess(a[0]); }
H(h_DebugBreak) { LOG("DebugBreak at %08x ignored", M32(ESP)); return 0; }
H(h_QueryPerformanceFrequency) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); M64(a[0]) = f.QuadPart; return 1; }
P(CloseHandle, 1, CloseHandle(HND(a[0]))) P(CreateEventA, 4, CreateEventA(NULL, a[1], a[2], NULL)) P(DeleteCriticalSection, 1, 0) P(DeleteFileA, 1, file_delete(GP(a[0]))) P(ExitThread, 1, (ExitThread(a[0]), 0))
P(FlushFileBuffers, 1, FlushFileBuffers(HND(a[0]))) P(GetACP, 0, 1252) P(GetOEMCP, 0, 437) P(GetConsoleMode, 2, 0) P(SetConsoleMode, 2, 0) P(ReadConsoleInputA, 4, 0) P(SetConsoleCtrlHandler, 2, 1) P(WriteConsoleA, 5, 0)
P(GetCurrentDirectoryA, 2, GetCurrentDirectoryA(a[0], GP(a[1]))) P(SetCurrentDirectoryA, 1, SetCurrentDirectoryA(GP(a[0]))) P(GetCurrentProcess, 0, 0xffffffffu) P(GetCurrentProcessId, 0, GetCurrentProcessId()) P(GetCurrentThreadId, 0, GetCurrentThreadId()) P(GetCurrentThread, 0, 0xfffffffeu)
P(GetFileType, 1, GetFileType(HND(a[0]))) P(GetLastError, 0, GetLastError()) P(SetLastError, 1, (SetLastError(a[0]), 0)) P(GetStdHandle, 1, GetStdHandle(a[0])) P(SetStdHandle, 2, 1) P(GetTickCount, 0, GetTickCount())
P(GlobalHandle, 1, a[0]) P(GlobalLock, 1, a[0]) P(GlobalUnlock, 1, 0) P(SetEnvironmentVariableA, 2, 1) P(SetEvent, 1, SetEvent(HND(a[0]))) P(SetPriorityClass, 2, 1) P(SetUnhandledExceptionFilter, 1, 0) P(UnhandledExceptionFilter, 1, 1)
P(TlsAlloc, 0, TlsAlloc()) P(TlsFree, 1, TlsFree(a[0])) P(TlsGetValue, 1, TlsGetValue(a[0])) P(TlsSetValue, 2, TlsSetValue(a[0], (void *)(uintptr_t)a[1])) P(WaitForSingleObject, 2, WaitForSingleObject(HND(a[0]), a[1]))
P(MultiByteToWideChar, 6, MultiByteToWideChar(a[0], a[1], GP(a[2]), a[3], GP(a[4]), a[5])) P(WideCharToMultiByte, 8, WideCharToMultiByte(a[0], a[1], GP(a[2]), a[3], GP(a[4]), a[5], NULL, NULL))
char g_dlgfile[MAX_PATH];
static int save_refused(const char *chosen) {        /* chosen is "~ledN.map" or "~ledN.dat" */
    char b[16]; strncpy(b, chosen, 15); b[15] = 0; if (strlen(b) < 4) return 0; strcpy(b + strlen(b) - 4, ".map"); if (save_ok(b)) return 0;
    LOG("damaged saved game, not loaded"); if (!g_test) MessageBoxA(g_hwnd, "This saved game or map is damaged and cannot be loaded.", "L.E.D. Wars", MB_ICONWARNING); return 1;
}
static int save_blocked(const char *chosen) {        /* the game quits (here it crashed) if it cannot write a save, so try first */
    char b[16], path[MAX_PATH]; int i; HANDLE h; DWORD was; strncpy(b, chosen, 15); b[15] = 0; if (strlen(b) < 4) return 0;
    for (i = 0; i < 2; i++) { strcpy(b + strlen(b) - 4, i ? ".dat" : ".map"); file_path(b, 2, path); was = GetFileAttributesA(path);
        h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); if (h == INVALID_HANDLE_VALUE) break;
        CloseHandle(h); if (was == INVALID_FILE_ATTRIBUTES) DeleteFileA(path); }
    if (i == 2) return 0;
    LOG("cannot write %s, not saved", path); if (!g_test) MessageBoxA(g_hwnd, "The game cannot be saved to this file. Choose another name or folder.", "L.E.D. Wars", MB_ICONWARNING); return 1;
}
static int file_dialog(u32 g, int save) {             /* OPENFILENAMEA, 32-bit layout */
    OPENFILENAMEA o = {sizeof o}; int r; o.hwndOwner = g_hwnd; o.lpstrFilter = GP(M32(g + 12)); o.nFilterIndex = M32(g + 24); o.lpstrFile = GP(M32(g + 28)); o.nMaxFile = M32(g + 32); o.lpstrFileTitle = GP(M32(g + 36)); o.nMaxFileTitle = M32(g + 40);
    o.lpstrInitialDir = GP(M32(g + 44)); o.lpstrTitle = GP(M32(g + 48)); o.Flags = M32(g + 52) & ~(OFN_ENABLEHOOK | OFN_ENABLETEMPLATE | OFN_ENABLETEMPLATEHANDLE | OFN_SHOWHELP); o.lpstrDefExt = GP(M32(g + 60));
    if (!save && tutorial_file(o.lpstrFile, o.nMaxFile)) { file_alias(o.lpstrFile, o.nMaxFile); return 1; }
    if (g_test) { LOG("file dialog (%s): %s", save ? "save" : "open", *g_dlgfile ? g_dlgfile : "cancelled"); if (!*g_dlgfile) return 0; strncpy(o.lpstrFile, g_dlgfile, o.nMaxFile - 1); *g_dlgfile = 0; file_alias(o.lpstrFile, o.nMaxFile); return !(save ? save_blocked(o.lpstrFile) : save_refused(o.lpstrFile)); }
    if (!o.lpstrInitialDir || !strcmp(o.lpstrInitialDir, ".")) o.lpstrInitialDir = user_dir();     /* the game asks for ".", its own folder */
    while (ShowCursor(TRUE) < 0); r = save ? GetSaveFileNameA(&o) : GetOpenFileNameA(&o); SetCurrentDirectoryA(game_dir()); if (r) { M16(g + 56) = o.nFileOffset; M16(g + 58) = o.nFileExtension; M32(g + 24) = o.nFilterIndex; file_alias(o.lpstrFile, o.nMaxFile); if (save ? save_blocked(o.lpstrFile) : save_refused(o.lpstrFile)) r = 0; } return r;
}
H(h_GetOpenFileNameA) { return file_dialog(a[0], 0); }
H(h_GetSaveFileNameA) { return file_dialog(a[0], 1); }

#define E(n, k) {#n, k, h_##n}
const HostEntry g_host_win[] = {
    E(RegisterClassA, 1), E(CreateWindowExA, 12), E(DefWindowProcA, 4), E(DefDlgProcA, 4), E(PeekMessageA, 5), E(GetMessageA, 4), E(WaitMessage, 0), E(TranslateMessage, 1), E(DispatchMessageA, 1), E(SendMessageA, 4), E(SendDlgItemMessageA, 5),
    E(DialogBoxParamA, 5), E(CreateDialogParamA, 5), E(LoadMenuA, 2), E(BeginPaint, 2), E(EndPaint, 2), E(GetCursorPos, 1), E(ScreenToClient, 2), E(ClientToScreen, 2), E(GetClientRect, 2), E(GetWindowRect, 2), E(MoveWindow, 6), E(ClipCursor, 1),
    E(GetWindowPlacement, 2), E(SetWindowPlacement, 2), E(GetSystemMetrics, 1), E(MessageBoxA, 4), E(GetAsyncKeyState, 1), E(ShowCursor, 1), E(SetCapture, 1), E(ShowWindow, 2), E(LoadCursorA, 2), E(wsprintfA, 0), E(CheckDlgButton, 3), E(CheckMenuItem, 3),
    E(DestroyMenu, 1), E(DestroyWindow, 1), E(DrawMenuBar, 1), E(EnableMenuItem, 3), E(EnableWindow, 2), E(EndDialog, 2), E(GetDC, 1), E(ReleaseDC, 2), E(GetDlgItem, 2), E(GetMenu, 1), E(InvalidateRect, 3), E(IsDlgButtonChecked, 2), E(MapDialogRect, 2),
    E(MessageBeep, 1), E(PostQuitMessage, 1), E(ReleaseCapture, 0), E(SetCursor, 1), E(SetMenu, 2), E(UpdateWindow, 1), E(WinHelpA, 4), E(CharUpperBuffA, 2), E(DlgDirListComboBoxA, 5), E(DlgDirSelectComboBoxExA, 4),
    E(GetStockObject, 1), E(SetBkColor, 2), E(SetBkMode, 2), E(SetTextColor, 2), E(GetSystemPaletteEntries, 4),
    E(CreateFileA, 7), E(ReadFile, 5), E(WriteFile, 5), E(SetFilePointer, 4), E(CreateThread, 6), E(GetCommandLineA, 0), E(GetCommandLineW, 0), E(GetEnvironmentStrings, 0), E(GetModuleFileNameA, 3), E(GetModuleFileNameW, 3), E(GetVersion, 0),
    E(GetModuleHandleA, 1), E(GetProcAddress, 2), E(LoadLibraryA, 1), E(GetCPInfo, 2), E(GetFullPathNameA, 4), E(GlobalAlloc, 2), E(GlobalFree, 1), E(VirtualAlloc, 4), E(VirtualFree, 3), E(VirtualQuery, 3), E(InitializeCriticalSection, 1),
    E(EnterCriticalSection, 1), E(LeaveCriticalSection, 1), E(ExitProcess, 1), E(DebugBreak, 0), E(QueryPerformanceFrequency, 1), E(CloseHandle, 1), E(CreateEventA, 4), E(DeleteCriticalSection, 1), E(DeleteFileA, 1), E(ExitThread, 1), E(FlushFileBuffers, 1),
    E(GetACP, 0), E(GetOEMCP, 0), E(GetConsoleMode, 2), E(SetConsoleMode, 2), E(ReadConsoleInputA, 4), E(SetConsoleCtrlHandler, 2), E(WriteConsoleA, 5), E(GetCurrentDirectoryA, 2), E(SetCurrentDirectoryA, 1), E(GetCurrentProcess, 0),
    E(GetCurrentProcessId, 0), E(GetCurrentThreadId, 0), E(GetCurrentThread, 0), E(GetFileType, 1), E(GetLastError, 0), E(SetLastError, 1), E(GetStdHandle, 1), E(SetStdHandle, 2), E(GetTickCount, 0), E(GlobalHandle, 1), E(GlobalLock, 1), E(GlobalUnlock, 1),
    E(SetEnvironmentVariableA, 2), E(SetEvent, 1), E(SetPriorityClass, 2), E(SetUnhandledExceptionFilter, 1), E(UnhandledExceptionFilter, 1), E(TlsAlloc, 0), E(TlsFree, 1), E(TlsGetValue, 1), E(TlsSetValue, 2), E(WaitForSingleObject, 2),
    E(MultiByteToWideChar, 6), E(WideCharToMultiByte, 8), E(GetOpenFileNameA, 1), E(GetSaveFileNameA, 1), {NULL}};
