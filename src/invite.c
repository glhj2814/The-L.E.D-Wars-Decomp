/* Playing with friends outside the own network. While somebody hosts, the lobby gets a few lines and a button of ours. Only that button asks the router
   to open the game's port; then a code appears that friends type in instead of an address. src/join.c does the asking, here is the window.
   When the router does not tell the internet address, a second button appears that says what it does: only when the host presses that one, a server of Google,
   or of Cloudflare if Google does not answer, is asked for the address (STUN, 20 bytes that hold nothing about the player). No address is ever written to the log. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "settings.h"
#include "net.h"
#include "join.h"
enum { I_TEXT = 0x2001, I_OPEN, I_CODE, I_COPY, I_ASK, I_WAR, I_CLOCK };
static HWND g_lobby; static int g_port, g_shown, g_asked, g_query; static HFONT g_big;
static void note(const char *s) { LOG("%s", s); }
static void state(JoinInfo *i) {                      /* scripted runs never talk to a router: they get a code for this PC. g_asked 2: a pretended router that does not answer */
    if (!g_test) { join_info(i); return; } memset(i, 0, sizeof *i); if (!g_asked) return; i->state = g_asked == 1 ? JOIN_OPEN : g_query ? JOIN_BY_HAND : JOIN_NO_ANSWER; if (i->state != JOIN_NO_ANSWER) join_make(INVITE_GAME, 0x7f000001, (u16)g_port, i->code);
}
static void show(int now) {
    JoinInfo i; char b[700]; const char *t; HWND w = GetDlgItem(g_lobby, I_OPEN); if (!w) return; state(&i); if (!now && i.state == g_shown) return; g_shown = i.state;
    if (i.state == JOIN_IDLE) { _snprintf(b, sizeof b - 1, "Playing with friends over the internet: this PC can ask your router to let them in through TCP port %d while you host. They then join with a code.\n\nThe code contains your internet address, and anybody who has it can join until you press Begin. Give it only to people you trust.", g_port); b[sizeof b - 1] = 0; t = b; }
    else if (i.state == JOIN_OPEN) t = "Your router opened the port. Friends can join with this code: Multiplayer, By Code or Address. It contains your internet address, so give it only to people you trust. The port is closed again when the game ends.";
    else if (i.state == JOIN_NO_ANSWER) { _snprintf(b, sizeof b - 1, g_query ? "Neither Google nor Cloudflare answered, so there is no code. Players on your own network can still join. If your internet connection works, ask once more or let someone else host." : "Your router did not open the port and did not say your internet address. This PC can ask a server of Google for the address, or of Cloudflare if Google does not answer. The one that is asked sees your internet address; nothing else is sent. After that you still have to forward TCP port %d to this PC on your router by hand.", g_port); b[sizeof b - 1] = 0; t = b; }
    else if (i.state == JOIN_BY_HAND) { _snprintf(b, sizeof b - 1, "The port is not open yet. Forward TCP port %d to this PC on your router, then friends can join with this code. It contains your internet address, so give it only to people you trust.", (int)(i.port ? i.port : g_port)); b[sizeof b - 1] = 0; t = b; }
    else if (i.state == JOIN_WORKING && g_query) t = "Asking Google or Cloudflare for your internet address...";
    else t = join_text(i.state);
    ShowWindow(GetDlgItem(g_lobby, I_ASK), i.state == JOIN_NO_ANSWER ? SW_SHOW : SW_HIDE);
    SetDlgItemTextA(g_lobby, I_TEXT, t); SetDlgItemTextA(g_lobby, I_CODE, i.code); ShowWindow(GetDlgItem(g_lobby, I_CODE), *i.code ? SW_SHOW : SW_HIDE); ShowWindow(GetDlgItem(g_lobby, I_COPY), *i.code ? SW_SHOW : SW_HIDE); SetDlgItemTextA(g_lobby, I_COPY, "Copy the code");
    SetWindowTextA(w, i.state == JOIN_IDLE ? "Open the port on my router" : i.state == JOIN_WORKING ? "Please wait" : i.state == JOIN_OPEN ? "Close the port" : "Try again"); EnableWindow(w, i.state != JOIN_WORKING);
}
static void copy(void) {
    char b[JOIN_CODE] = ""; HGLOBAL m; int ok = 0; GetDlgItemTextA(g_lobby, I_CODE, b, sizeof b); if (!*b || !(m = GlobalAlloc(GMEM_MOVEABLE, sizeof b))) return; memcpy(GlobalLock(m), b, sizeof b); GlobalUnlock(m);
    if (OpenClipboard(g_lobby)) { EmptyClipboard(); ok = SetClipboardData(CF_TEXT, m) != NULL; CloseClipboard(); } if (!ok) GlobalFree(m); SetDlgItemTextA(g_lobby, I_COPY, ok ? "Copied" : "Not copied");
}
void invite_host(void *lobby, int port) {             /* the game listens on this port now; called by the thread that owns the lobby */
    HINSTANCE in = GetModuleHandleA(NULL); HWND d = lobby, w; RECT r; HFONT f; int x, y, k; g_port = port; g_asked = g_query = 0; g_shown = -1; join_log(note); if (!d || !IsWindow(d)) return;
    g_lobby = d; if (GetDlgItem(d, I_OPEN)) { show(1); return; }
    if (!(w = GetDlgItem(d, 0x71)) || !GetWindowRect(w, &r)) return; MapWindowPoints(NULL, d, (POINT *)&r, 2); x = r.left; y = r.bottom + 26; f = (HFONT)SendMessageA(d, WM_GETFONT, 0, 0); if (!g_big) g_big = CreateFontA(-24, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, FIXED_PITCH, "Courier New");
    CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_NOPREFIX, x, y, 516, 84, d, (HMENU)I_TEXT, in, NULL); CreateWindowExA(0, "BUTTON", "", WS_CHILD | WS_VISIBLE | WS_TABSTOP, x, y + 92, 200, 26, d, (HMENU)I_OPEN, in, NULL);
    CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_BORDER | WS_TABSTOP | ES_READONLY | ES_CENTER, x + 212, y + 90, 230, 30, d, (HMENU)I_CODE, in, NULL); CreateWindowExA(0, "BUTTON", "", WS_CHILD | WS_TABSTOP, x + 212, y + 126, 110, 24, d, (HMENU)I_COPY, in, NULL);
    CreateWindowExA(0, "BUTTON", "Ask Google or Cloudflare for my address", WS_CHILD | WS_TABSTOP, x + 212, y + 92, 260, 26, d, (HMENU)I_ASK, in, NULL);
#ifndef LEDWARS_NO_ATTRITION
    CreateWindowExA(0, "BUTTON", "War of Attrition...", WS_CHILD | WS_VISIBLE | WS_TABSTOP, x, y + 126, 200, 24, d, (HMENU)I_WAR, in, NULL);
#endif
    for (k = I_TEXT; k <= I_WAR; k++) if ((w = GetDlgItem(d, k)) != NULL) SendMessageA(w, WM_SETFONT, (WPARAM)(k == I_CODE ? g_big : f), 0); SetTimer(d, I_CLOCK, 200, NULL); show(1);
}
static void war(void) {                               /* the war becomes one more line of the list of maps, and the original's lobby does the rest */
    char b[40]; int i; if (!net_war_choice(g_lobby, b)) return; i = (int)SendDlgItemMessageA(g_lobby, 0x65, CB_FINDSTRING, (WPARAM)-1, (LPARAM)"WOA-"); if (i >= 0) SendDlgItemMessageA(g_lobby, 0x65, CB_DELETESTRING, i, 0);
    i = (int)SendDlgItemMessageA(g_lobby, 0x65, CB_ADDSTRING, 0, (LPARAM)b); SendDlgItemMessageA(g_lobby, 0x65, CB_SETCURSEL, i, 0); PostMessageA(g_lobby, WM_COMMAND, MAKEWPARAM(0x65, CBN_SELENDOK), 0); LOG("invite: the host has set up %s", b);
}
static int crowded(void) {                            /* Begin: a war has room for as many as it has armies */
    int p, n = 0; char b[160]; if (sscanf((const char *)MEM(0x4587e8), "WOA-%d", &n) != 1) return 0; for (p = n; p < 8 && M32(0x477288 + 0x8e * p) == 3; p++); if (p == 8) return 0;
    _snprintf(b, sizeof b - 1, "This war has only %d armies, but place %d is taken. Choose a war with more armies or free that place.", n, p + 1); b[sizeof b - 1] = 0; LOG("invite: %s", b); if (!g_test) MessageBoxA(g_lobby, b, "War of Attrition", 0); return 1;
}
int invite_message(void *dialog, unsigned m, uintptr_t w) {     /* the messages of our own controls do not reach the original's lobby */
    if (!g_lobby || dialog != (void *)g_lobby) return 0; if (m == WM_DESTROY) { KillTimer(g_lobby, I_CLOCK); g_lobby = NULL; return 0; }
    if (m == WM_TIMER && w == I_CLOCK) { show(0); return 1; } if (m != WM_COMMAND || LOWORD(w) < I_TEXT || LOWORD(w) > I_WAR) return m == WM_COMMAND && w == 0x71 && crowded(); if (HIWORD(w) != BN_CLICKED) return 1;
    if (LOWORD(w) == I_COPY) copy(); if (LOWORD(w) == I_WAR) war();
    if (LOWORD(w) == I_ASK && g_shown == JOIN_NO_ANSWER) { g_query = 1; if (!g_test) join_ask(); show(1); }
    if (LOWORD(w) == I_OPEN) { g_query = 0; int open = g_shown == JOIN_OPEN; if (g_test) { const char *e = getenv("LEDWARS_NETINVITE"); g_asked = open ? 0 : e && atoi(e) == 2 ? 2 : 1; } else { if (g_shown != JOIN_IDLE) join_close(); if (!open) join_open(INVITE_GAME, "The L.E.D. Wars", (u16)g_port, JOIN_TCP); } show(1); }
    return 1;
}
void invite_end(void) { join_close(); }               /* the connections are gone, or the program ends. Does nothing when no port was opened */
