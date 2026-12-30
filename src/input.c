/* Movable keys and the game controller. Presses become the characters, key releases and clicks the game expects. */
#define PAD_NAMES
#include "settings.h"
#include "tutorial.h"
#include <xinput.h>
int g_device, g_padok; u32 g_fakepad; int g_fakestick[4];
static u8 g_held[4], g_dragon; static int g_wx, g_wy, g_dgx, g_dgy; static int g_eatchar, g_eatup; static double g_rx, g_ry; extern u8 g_keys[256];

static int in_mission(void) { return playing(); }
static void act(int a, int down) {
    Action *p = &g_act[a]; if (M32(0x458840) && p->kind < 2 && p->code != 'o' && in_mission()) return;     /* the mission stands still behind the Options screen */
    switch (p->kind) {
    case 0: if (down && p->code == 'a' && large_on()) pact_toggle(); else if (down) guest_message(WM_CHAR, p->code, 1); break;
    case 1: if (!down) guest_message(WM_KEYUP, p->code, 1); break;
    case 2: g_held[p->code] = (u8)down; break;
    case 6: if (down) rts_key(p->code); break;
    case 5: g_dragon = (u8)down; g_dgx = (int)M32(0x488220); g_dgy = (int)M32(0x488240); break;
    case 3: game_post_mouse(p->code ? (down ? WM_RBUTTONDOWN : WM_RBUTTONUP) : (down ? WM_LBUTTONDOWN : WM_LBUTTONUP)); break;
    }
}
int drag_active(void) { return g_dragon; }
int input_mouse(int b, int down) {                   /* middle and side buttons, wheel notches (down = 2: one short pulse) */
    int i; g_device = 0;
    if (settings_open()) { if (down && settings_capture(1, b)) return 1; if (down == 2 && b <= WDOWN) settings_message(WM_MOUSEWHEEL, b == WUP ? 1 : (WPARAM)-1, 0); else if (down == 1 && b == SIDE1) settings_nav(NAV_BACK); return 1; }
    if (title_idle()) { if (down == 2 && b <= WDOWN) title_message(WM_MOUSEWHEEL, b == WUP ? 1 : (WPARAM)-1, 0); return 0; }
    if (!in_mission()) return 0;
    for (i = 0; i < g_nact; i++) if (g_act[i].kind != 4 && g_mouse[i] == b) {
        if (down == 2 && g_act[i].kind == 2) { int k = g_act[i].code, v = 64; if (k < 2) g_wy += k ? v : -v; else g_wx += k == 3 ? v : -v; }
        else if (down == 2 && g_act[i].kind == 5) ; else if (down == 2) { act(i, 1); act(i, 0); } else act(i, down);
        return 1; }
    return 0;
}
int input_key(UINT m, WPARAM w, LPARAM l) {
    int i, moved = 0;
    if (m == WM_KILLFOCUS) { memset(g_held, 0, 4); g_dragon = 0; return 0; }
    if (m == WM_KEYDOWN) g_device = 1;
    if (w == VK_ESCAPE && (m == WM_CHAR || m == WM_KEYDOWN) && l & 1 << 30 && !in_mission()) return 1;     /* Esc still held after a film would leave the briefing too */
    if (g_eatup && (m == WM_KEYUP || m == WM_CHAR || (m == WM_KEYDOWN && (int)w == g_eatup && l & 1 << 30))) { if (m == WM_KEYUP && (int)w == g_eatup) g_eatup = 0; return 1; }
    if (settings_open()) { if (m == WM_KEYUP) settings_message(m, w, l); if (m == WM_KEYDOWN) { settings_message(m, w, l); if (!settings_open()) g_eatup = (int)w; } return 1; }
    if (m == WM_CHAR && w == VK_ESCAPE && in_mission() && !M32(0x458738)) return 1;     /* the original answered it with a hint */
    if (m == WM_KEYDOWN) g_eatchar = 0; if (m == WM_CHAR) return g_eatchar;
    if (!in_mission() || M32(0x458738)) return 0;                       /* 458738: a chat line is being typed */
    if (m == WM_KEYDOWN && w == VK_ESCAPE) { if (!(l & 1 << 30)) { guest_message(WM_CHAR, 'o', 1); g_eatup = VK_ESCAPE; } return 1; }     /* Options, and back */
    if (m == WM_KEYDOWN && w == VK_RETURN && M32(0x458840)) { settings_open_mission(); g_eatup = VK_RETURN; return 1; }
    if (w == 'Q' && GetKeyState(VK_SHIFT) < 0) return 0;
    for (i = 0; i < g_nact; i++) if (g_act[i].kind != 4) {
        if (g_key[i] == (int)w) { if (m == WM_KEYUP) act(i, 0); else if (!(l & 1 << 30)) act(i, 1); g_eatchar = 1; return 1; }
        if (g_act[i].key == (int)w) moved = 1;                         /* its action lives on another key now */
    }
    if (moved) { g_eatchar = 1; return 1; }
    return 0;
}
/* Map movement since the last frame. The original moved the map a fixed distance for every frame drawn, so it raced on a fast PC. Here it is
   pixels per second: 20 times the scroll speed, about what the game did at the 20 frames per second of its day. */
int input_scroll(int edgex, int edgey, int *dx, int *dy) {
    static double last, ramp, fx, fy; double t = now_ms(), dt = (t - last) / 1000, v, x, y; last = t; if (dt > .05) dt = .05;
    x = g_held[3] - g_held[2] + edgex; y = g_held[1] - g_held[0] + edgey; x = x > 1 ? 1 : x < -1 ? -1 : x; y = y > 1 ? 1 : y < -1 ? -1 : y; if (!x) x = g_rx; if (!y) y = -g_ry;
    if (!x && !y) ramp = fx = fy = 0; else { ramp += dt * 4; if (ramp > 1) ramp = 1; v = 20.0 * M32(0x458844) * dt * (.25 + .75 * ramp); fx += x * v; fy += y * v; }
    if (g_wx || g_wy) { double k = dt * 14; int a, b; if (k > 1) k = 1; a = (int)(g_wx * k), b = (int)(g_wy * k); if (abs(g_wx) < 8) a = g_wx; else if (!a) a = g_wx > 0 ? 1 : g_wx < 0 ? -1 : 0; if (abs(g_wy) < 8) b = g_wy; else if (!b) b = g_wy > 0 ? 1 : g_wy < 0 ? -1 : 0; fx += a; fy += b; g_wx -= a; g_wy -= b; }     /* the wheel glides */
    if (g_dragon) { fx += g_dgx - (int)M32(0x488220); fy += g_dgy - (int)M32(0x488240); g_dgx = (int)M32(0x488220); g_dgy = (int)M32(0x488240); }
    *dx = (int)fx & ~3; *dy = (int)fy & ~3; if (fx < 0) *dx = -((int)-fx & ~3); if (fy < 0) *dy = -((int)-fy & ~3); fx -= *dx; fy -= *dy; return *dx || *dy;      /* the game's tiles need steps of 4 */
}

typedef DWORD(WINAPI *GetState)(DWORD, XINPUT_STATE *);
static double axis(int v) { double x = v / 32767.0, d = g_set[S_DEADZONE] / 100.0; if (x < -1) x = -1; if (fabs(x) < d) return 0; return (x < 0 ? x + d : x - d) / (1 - d); }
void pad_poll(void) {
    static GetState get; static int tried, slot = -1; static u32 prev; static double last, retry, rep, fx, fy; XINPUT_STATE s = {0}; double t = now_ms(), lx, ly; u32 now = 0, hit, rel; int i, step;
    if (t - last < 7) return; step = (int)(t - last); if (step > 50) step = 50; last = t;
    if (!tried) { HMODULE h = LoadLibraryExA("xinput1_4.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32); tried = 1; if (h) get = (GetState)(void *)GetProcAddress(h, "XInputGetState"); }
    if (g_test) { now = g_fakepad; s.Gamepad.sThumbLX = (SHORT)g_fakestick[0]; s.Gamepad.sThumbLY = (SHORT)g_fakestick[1]; s.Gamepad.sThumbRX = (SHORT)g_fakestick[2]; s.Gamepad.sThumbRY = (SHORT)g_fakestick[3]; g_padok = now || g_fakestick[0] || g_padok; }
    else {
        if (slot >= 0 && (!get || get(slot, &s))) { slot = -1; LOG("controller removed"); }
        if (slot < 0 && get && t > retry) { retry = t + 1500; for (i = 0; i < 4 && slot < 0; i++) if (!get(i, &s)) { slot = i; LOG("controller %d connected", i + 1); } }     /* plugged in at any time */
        g_padok = slot >= 0; if (!g_padok) memset(&s, 0, sizeof s);
        if (GetForegroundWindow() != g_hwnd) memset(&s, 0, sizeof s);
        now = (s.Gamepad.wButtons & 0x3ff) | (s.Gamepad.bLeftTrigger > 60) << LT | (s.Gamepad.bRightTrigger > 60) << RT | (u32)(s.Gamepad.wButtons >> 12) << A;
    }
    if (!g_set[S_PAD]) { now = 0; memset(&s, 0, sizeof s); }
    hit = now & ~prev; rel = prev & ~now; prev = now; if (hit) g_device = 2;
    lx = axis(s.Gamepad.sThumbLX); ly = axis(s.Gamepad.sThumbLY); g_rx = axis(s.Gamepad.sThumbRX); g_ry = axis(s.Gamepad.sThumbRY); if (lx || ly || g_rx || g_ry) g_device = 2;
    for (i = 0; i < g_nact; i++) if (g_btn[i] >= 0 && rel >> g_btn[i] & 1 && g_act[i].kind != 1) { if (g_act[i].kind != 3 || !settings_open()) act(i, 0); }
    if (settings_open()) {
        u32 dir = (now & 15) | (ly > .5) << UP | (ly < -.5) << DOWN | (lx < -.5) << LEFT | (lx > .5) << RIGHT, e; static u32 pdir;
        g_rx = g_ry = 0;
        if (settings_capturing()) { pdir = dir; for (i = 0; i < 16; i++) if (hit >> i & 1) { settings_capture(2, i); break; } return; }
        e = dir & ~pdir; pdir = dir; if (e) rep = t + 350; else if (dir && t > rep) { e = dir; rep = t + 90; }
        for (i = 0; i < 4; i++) if (e >> i & 1) settings_nav(NAV_UP + i);
        if (hit >> A & 1) settings_nav(NAV_OK); if (hit >> B & 1) settings_nav(NAV_BACK); if (hit >> X & 1) settings_nav(NAV_RESET); if (hit >> LB & 1) settings_nav(NAV_PGUP); if (hit >> RB & 1) settings_nav(NAV_PGDN);
        return;
    }
    if (title_idle()) {
        u32 dir = (now & 15) | (ly > .5) << UP | (ly < -.5) << DOWN, e; static u32 pdir; e = dir & ~pdir; pdir = dir; for (i = 0; i < 4; i++) if (e >> i & 1) title_nav(NAV_UP + i);
        if (hit & (1u << A | 1u << START)) title_nav(NAV_OK); else if (hit >> B & 1) title_nav(NAV_BACK); return; }
    if (lx || ly) { double v = g_set[S_PADSPEED] * 0.012 * step; fx += lx * fabs(lx) * v; fy -= ly * fabs(ly) * v; pointer_move((int)fx, (int)fy); fx -= (int)fx; fy -= (int)fy; }
    g_keys[VK_ESCAPE] = !in_mission() && now >> B & 1 ? 2 : g_keys[VK_ESCAPE] == 2 ? 0 : g_keys[VK_ESCAPE];      /* skips videos */
    if (in_mission()) {
        if (M32(0x458840) && hit >> X & 1) { settings_open_mission(); return; }
        for (i = 0; i < g_nact; i++) if (g_btn[i] >= 0) { if (hit >> g_btn[i] & 1) act(i, 1); if (g_act[i].kind == 1 && rel >> g_btn[i] & 1) act(i, 0); }
    } else { if (hit >> A & 1) game_post_mouse(WM_LBUTTONDOWN); if (rel >> A & 1) game_post_mouse(WM_LBUTTONUP); if (hit >> START & 1) guest_message(WM_CHAR, 13, 1); if (hit >> B & 1) guest_message(WM_CHAR, 27, 1); }
}
