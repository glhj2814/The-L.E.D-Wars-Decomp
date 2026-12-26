/* Scripted network tests: two or more copies on this PC, bound to 127.0.0.1. Active only in scripted runs.
   LEDWARS_NETTEST   "host N MAP" waits for N players, "join" looks for the game, "address" joins LEDWARS_NETADDR. Menu command 113 opens the lobby.
   LEDWARS_NETASK=ADDRESS types into the real address window.
   LEDWARS_NETHASH=1 logs a checksum of the whole game state at every tick, for tests/net_compare.py.
   LEDWARS_NETAI=N adds N computer players. LEDWARS_NETSPEED=10 sets the shortest tick.
   LEDWARS_NETWIPE="TICK PLAYER" makes a player lose everything at that tick.
   LEDWARS_NETPLAY=N gives random orders, N out of 100 ticks.   LEDWARS_NETEVIL=N damages outgoing messages from tick N on. */
#include "settings.h"
#include "net.h"
static u32 g_rng; static u32 rnd(u32 n) { g_rng = g_rng * 1103515245u + 12345u; return n ? (g_rng >> 8) % n : 0; }
#define DLG ((HWND)HND(M32(0x4587cc)))
static void pick(int id, int i) { SendDlgItemMessageA(DLG, id, CB_SETCURSEL, i, 0); PostMessageA(DLG, WM_COMMAND, MAKEWPARAM(id, CBN_SELENDOK), 0); }
static void picture(HWND w, const char *name) {       /* LEDWARS_NETSHOTS=folder: pictures of the lobby and the address window, drawn by the windows themselves */
    const char *d = getenv("LEDWARS_NETSHOTS"); RECT r; HDC s, m; HBITMAP b; BITMAPINFO bi = {0}; u8 *px; FILE *f; char p[MAX_PATH]; BITMAPFILEHEADER h = {0}; int cx, cy; if (!d || !w) return;
    GetWindowRect(w, &r); cx = r.right - r.left; cy = r.bottom - r.top; bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = cx; bi.bmiHeader.biHeight = cy; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    s = GetDC(NULL); m = CreateCompatibleDC(s); b = CreateDIBSection(m, &bi, DIB_RGB_COLORS, (void **)&px, NULL, 0); SelectObject(m, b); PrintWindow(w, m, 0); GdiFlush();
    _snprintf(p, MAX_PATH - 1, "%s/%s.bmp", d, name); p[MAX_PATH - 1] = 0; h.bfType = 0x4d42; h.bfOffBits = 54; h.bfSize = 54 + cx * cy * 4; if ((f = fopen(p, "wb"))) { fwrite(&h, 14, 1, f); fwrite(&bi, 40, 1, f); fwrite(px, cx * cy, 4, f); fclose(f); } DeleteDC(m); DeleteObject(b); ReleaseDC(NULL, s);
}
static DWORD WINAPI typist(void *arg) {
    HWND w = NULL; DWORD pid; int i; char t[64] = ""; (void)arg; for (i = 0; i < 200; i++) { w = FindWindowExA(NULL, w, NULL, "Join by address"); if (w && (GetWindowThreadProcessId(w, &pid), pid == GetCurrentProcessId())) break; if (!w) Sleep(20); } if (!w) { LOG("nettest: no address window"); return 0; }
    Sleep(300); SetDlgItemTextA(w, 10, "my friend"); SendMessageA(w, WM_COMMAND, IDOK, 0); GetDlgItemTextA(w, 11, t, sizeof t); LOG("nettest: wrong address, the window says: %s", t); picture(w, "address"); SetDlgItemTextA(w, 10, getenv("LEDWARS_NETASK")); PostMessageA(w, WM_COMMAND, IDOK, 0); return 0;
}
int nettest_ask(void) { if (!getenv("LEDWARS_NETASK")) return 0; CloseHandle(CreateThread(NULL, 0, typist, NULL, 0, NULL)); return 1; }
static DWORD WINAPI lobby(void *arg) {
    char what[16] = "", map[64] = "", b[16]; int n = 0, i, k, t; (void)arg; sscanf(getenv("LEDWARS_NETTEST"), "%15s %d %63s", what, &n, map);
    for (i = 0; i < 200 && !M32(0x4587cc); i++) Sleep(20); Sleep(300); sprintf(b, "%.4s%lu", what, GetCurrentProcessId() % 10000); SetDlgItemTextA(DLG, 0x66, b);
    pick(0x67, !strcmp(what, "address")); for (i = 0; i < 300 && !M32(0x458588); i++) Sleep(20); Sleep(200);
    if (!strcmp(what, "host")) {
        PostMessageA(DLG, WM_COMMAND, 0x76, 0); for (i = 0; i < 2000; i++) { for (k = 1, t = 0; k < 8; k++) t += M32(0x477288 + 0x8e * k) == 2; if (t >= n) break; Sleep(20); }
        LOG("nettest: %d of %d joined", t, n); i = (int)SendDlgItemMessageA(DLG, 0x65, CB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)map); LOG("nettest: map %s is entry %d", map, i); if (getenv("LEDWARS_NETAI")) for (k = n + 1; k <= n + atoi(getenv("LEDWARS_NETAI")) && k < 8; k++) { pick(0x69 + k, 1); Sleep(200); }
        pick(0x65, i); Sleep(600); picture(DLG, "lobby"); PostMessageA(DLG, WM_COMMAND, 0x71, 0);
    } else {
        for (i = 0; i < 20 && !M32(0x4589a0); i++) { Sleep(1500); if (!M32(0x4589a0)) PostMessageA(DLG, WM_COMMAND, 0x77, 0); }
        SendDlgItemMessageA(DLG, 0x68, CB_GETLBTEXT, 0, (LPARAM)map); LOG("nettest: joining \"%.60s\"", map); pick(0x68, 0); Sleep(400); picture(DLG, "lobby");
    }
    return 0;
}
void nettest_lobby(void) { if (getenv("LEDWARS_NETTEST")) CloseHandle(CreateThread(NULL, 0, lobby, NULL, 0, NULL)); }

/* ---- the whole state, leaving out pointers and what is local to one PC (fog, camera, controller kinds, network ids), and the unit
        serial numbers, which go on counting from an earlier game and are only compared with each other ---- */
static u32 mix(u32 h, u32 p, int n) { const u8 *b = MEM(p); while (n--) h = (h ^ *b++) * 16777619u; return h; }
static u32 skip(u32 h, u32 p, int n, const u16 *cut) { int at = 0; for (; cut[0] != 0xffff; cut += 2) { h = mix(h, p + at, cut[0] - at); at = cut[0] + cut[1]; } return mix(h, p + at, n - at); }
static void state(u32 tick) {
    static const u16 cu[] = {0x1c, 4, 0x1f2, 4, 0x1fa, 4, 0x24c, 4, 0xffff}, ce[] = {0x0c, 4, 0x18, 4, 0x26, 2, 0xffff}, cb[] = {0x76, 4, 0x7c, 4, 0x94, 4, 0xb8, 4, 0xbe, 4, 0xffff}, cp[] = {0, 4, 0x54, 4, 0x64, 16, 0xffff}, cj[] = {0x14, 8, 0xffff};
    u32 z = 2166136261u, u = z, b = z, p = z, m, r = z, j = z; int i, w = M32(0x4585d4), h = M32(0x4585d8), n;
    n = M32(0x4585fc); for (i = 0; i < n; i++) { u32 k = M32(0x4585f8) + i * 0x266; u = skip(u, k, 0x266, cu); if (M32(k + 0x1c)) u = skip(u, M32(k + 0x1c), 0x4c, ce); }
    for (i = 0; i < (int)M32(0x4586bc); i++) b = skip(b, M32(0x4586b8) + i * 0x114, 0x114, cb); for (i = 0; i < 8; i++) p = skip(p, 0x477288 + i * 0x8e, 0x8e, cp);
    m = mix(z, M32(0x4585dc), w * h * 8); for (i = 0; i < (int)(M32(0x488248) * M32(0x488244)); i++) r = mix(r, M32(0x4585e8) + i * 0x1a, 4); for (i = 0; i < (int)M32(0x458c60); i++) if (!(M8(M32(0x458c5c) + i * 0x26 + 0x12) & 1)) j = skip(j, M32(0x458c5c) + i * 0x26, 0x26, cj);
    LOG("nethash %u units %08x buildings %08x players %08x map %08x area %08x shots %08x rand %u interval %u n %d %d width %d", tick, u, b, p, m, r, j, M32(0x45880c), M32(0x458714), n, M32(0x4586bc), g_w);
}

static void dump(u32 tick) {                         /* LEDWARS_NETDUMP="TICK file": raw unit, extra and building records for a closer look */
    static u32 at = ~0u; static char f[MAX_PATH]; FILE *o; int i; if (!*f) { const char *e = getenv("LEDWARS_NETDUMP"); if (!e || sscanf(e, "%u %259[^\n]", &at, f) != 2) strcpy(f, "-"); } if (tick != at || *f == '-' || !(o = fopen(f, "wb"))) return;
    for (i = 0; i < (int)M32(0x4585fc); i++) { u32 k = M32(0x4585f8) + i * 0x266; fwrite(MEM(k), 0x266, 1, o); fwrite(MEM(M32(k + 0x1c)), 0x4c, 1, o); } fclose(o);
}

static void give(u32 type, u32 a1, u32 a2, u32 a3) { u32 n = M32(0x4585c4), k = 0x475648 + 20 * n; if (n >= 100) return; M32(0x4585c4) = n + 1; M32(k) = type; M16(k + 8) = (u16)a1; M16(k + 10) = (u16)a2; M16(k + 12) = (u16)M32(0x4585b4); M16(k + 14) = (u16)a3; M32(k + 4) = M32(0x4585cc); }
static int can_place(int x, int y, int type, int unit) { Cpu *c = cur_cpu(); Reg sv[8]; u32 r; memcpy(sv, c->r, sizeof sv); EAX = x; EDX = y; EBX = M32(0x4586b0) + type * 0x114; ECX = unit; r = guest_call(0x40a79c, 0); memcpy(c->r, sv, sizeof sv); return r != 0; }
static void base(void) {                             /* let an idle constructor put up something the player may build, close by */
    int me = M32(0x4585b4), i, k, t, x, y, w = M32(0x4585d4), h = M32(0x4585d8); u32 av = M32(0x477288 + me * 0x8e + 0x64);
    for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; if ((s16)M16(u + 0x212) != me || M8(u + 0x21c) & 2 || (s16)M16(u + 0x264) != 20 || M16(u + 0x200) || M16(M32(u + 0x1c) + 0x10)) continue;
        for (k = 0; k < 400; k++) { t = rnd(19); if (!av || !M32(av + 4 * t)) continue; x = (s16)M16(u + 0x222) / 32 + (int)rnd(17) - 8; y = (s16)M16(u + 0x224) / 32 + (int)rnd(17) - 8; if (x < 2 || y < 2 || x > w - 7 || y > h - 7 || !can_place(x, y, t, i)) continue; give(0xca, i, y * w + x, t); return; } }
}
static void play(void) {                              /* orders as the player's clicks would queue them */
    u32 me = M32(0x4585b4), nu = M32(0x4585fc), nb = M32(0x4586bc), w = M32(0x4585d4), cells = w * M32(0x4585d8), u = rnd(nu), k, i, e = rnd(nu), b = rnd(nb); if (!nu || !cells) return;
    for (i = 0; i < nu; i++, u = (u + 1) % nu) { k = M32(0x4585f8) + u * 0x266; if ((s16)M16(k + 0x212) == (s16)me && !(M8(k + 0x21c) & 2)) break; } if (i == nu) return;
    if (rnd(3) == 0) { base(); return; }
    switch (rnd(16)) {
    case 0: case 1: case 2: give(0xc8, u, 0xffff, rnd(cells)); break;
    case 3: give(0xd4, rnd(cells), rnd(cells), 0); give(0xc8, 0, 0, rnd(cells)); break;
    case 4: case 5: give(0xc9, u, 0xffff, e); break;
    case 6: if (nb) give(0xd3, u, 0xffff, b); break;
    case 7: give(0xca, u, rnd(cells), rnd(28)); break;
    case 8: case 9: for (i = 0; i < nb; i++, b = (b + 1) % nb) { k = M32(0x4586b8) + b * 0x114; if ((s16)M16(k + 0x92) == (s16)me && !(M8(k + 0xc8) & 2) && M16(k + 0x7a)) { give(0xcb, b, 0, rnd(M16(k + 0x7a))); break; } } break;
    case 10: give(0xcc, u, rnd(cells), 0); break; case 11: give(0xcd, u, rnd(cells), 0); break;
    case 12: give(0xe0, u, 0xffff, e); break; case 13: give(0xe3, u, 0xffff, rnd(2)); break;
    case 14: i = rnd(8); give(0xe1, i, 0, 0); give(0xe2, i, 0, 0); break;
    case 15: give(0xd7, 'a' + rnd(26), 1, 0); break;
    }
}
void nettest_tick(u32 tick) {
    static int on = -1, pct; static u32 last = ~0u; if (!g_test) return; if (on < 0) { const char *e = getenv("LEDWARS_NETPLAY"); on = getenv("LEDWARS_NETHASH") != NULL; pct = e ? atoi(e) : 0; g_rng = 1 + 7919 * M32(0x4585b4); }
    if (tick == last) return; last = tick; if (on) { state(tick); dump(tick); } if (pct && tick == 2) { int i; for (i = 0; i < 8; i++) M32(0x477288 + 0x8e * i + 0x40) = M32(0x477288 + 0x8e * i + 0x48) = M32(0x477288 + 0x8e * i + 0x4c) = 200000; }     /* the same in every copy */
    if (pct && tick == 5 && !M32(0x4585b4) && getenv("LEDWARS_NETSPEED")) give(0xd9, atoi(getenv("LEDWARS_NETSPEED")), 0, 0);
    { const char *e = getenv("LEDWARS_NETWIPE"); int at = 0, who = 0, i; if (e && sscanf(e, "%d %d", &at, &who) == 2 && (int)tick >= at) {     /* this player loses everything, in every copy */
        for (i = 0; i < (int)M32(0x4585fc); i++) { u32 k = M32(0x4585f8) + i * 0x266; if ((M32(k + 0x210) >> 16) == (u32)who) M8(k + 0x21c) |= 2; } for (i = 0; i < (int)M32(0x4586bc); i++) { u32 k = M32(0x4586b8) + i * 0x114; if ((M32(k + 0x90) >> 16) == (u32)who) M8(k + 0xc8) |= 2; }
        return; } }
    if (pct && tick > 3 && rnd(100) < (u32)pct) play();
}
int nettest_evil(u8 *m, int n) {                      /* a peer that breaks the rules; the ready messages stay whole for a while so that the orders arrive */
    static int from = -2; static u32 k; u32 t; if (from == -2) { const char *e = getenv("LEDWARS_NETEVIL"); from = e ? atoi(e) : -1; } if (from < 0 || !M32(0x4587d4) || (int)M32(0x4585cc) < from) return 0;
    memcpy(&t, m, 4); if (t >= 0xc8) { u32 v = rnd(65536); memcpy(m + 8 + 2 * (rnd(2) ? 0 : rnd(2) ? 1 : 3), &v, 2); }
    if ((int)M32(0x4585cc) > from + 300) { k = 0xffffffff; if (t == 0x6e) memcpy(m + 10, &k, 2); LOG("nettest: sending a message with player number 65535"); }
    (void)n; return 0;
}
