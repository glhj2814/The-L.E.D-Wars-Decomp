/* Scripted network tests: two or more copies on this PC, bound to 127.0.0.1. Active only in scripted runs.
   LEDWARS_NETTEST   "host N MAP" waits for N players, "join" looks for the game, "address" joins LEDWARS_NETADDR. Menu command 113 opens the lobby.
   LEDWARS_NETASK=ADDRESS types into the real address window.
   LEDWARS_NETHASH=1 logs a checksum of the whole game state at every tick, for tests/net_compare.py.
   LEDWARS_NETAI=N adds N computer players. LEDWARS_NETSPEED=10 sets the shortest tick.
   LEDWARS_NETWIPE="TICK PLAYER" makes a player lose everything at that tick.
   LEDWARS_NETPLAY=N gives random orders, N out of 100 ticks.   LEDWARS_NETEVIL=N damages outgoing messages from tick N on. */
#include "settings.h"
#include "net.h"
#include "tutorial.h"
#include "people.h"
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
    HWND w = NULL; DWORD pid; int i; char t[64] = ""; (void)arg; for (i = 0; i < 200; i++) { w = FindWindowExA(NULL, w, NULL, "Join by code or address"); if (w && (GetWindowThreadProcessId(w, &pid), pid == GetCurrentProcessId())) break; if (!w) Sleep(20); } if (!w) { LOG("nettest: no address window"); return 0; }
    Sleep(300); SetDlgItemTextA(w, 10, "my friend"); SendMessageA(w, WM_COMMAND, IDOK, 0); GetDlgItemTextA(w, 11, t, sizeof t); LOG("nettest: wrong address, the window says: %s", t); picture(w, "address"); { static const char *const bad[2] = {"26AB-CDEF-GHJK", "0000-0000-0000"}; for (i = 0; i < 2; i++) { SetDlgItemTextA(w, 10, bad[i]); SendMessageA(w, WM_COMMAND, IDOK, 0); GetDlgItemTextA(w, 11, t, sizeof t); LOG("nettest: wrong code, the window says: %s", t); } } SetDlgItemTextA(w, 10, getenv("LEDWARS_NETASK")); PostMessageA(w, WM_COMMAND, IDOK, 0); return 0;
}
static DWORD WINAPI clerk(void *title) { HWND w = NULL; DWORD pid; int i; for (i = 0; i < 200; i++) { w = FindWindowExA(NULL, NULL, "#32770", title); if (w && (GetWindowThreadProcessId(w, &pid), pid == GetCurrentProcessId())) break; Sleep(20); } if (!w) { LOG("nettest: no window \"%s\"", (char *)title); return 0; } Sleep(400); picture(w, "window"); PostMessageA(w, WM_COMMAND, IDOK, 0); return 0; }
void nettest_window(const char *title) { CloseHandle(CreateThread(NULL, 0, clerk, (void *)title, 0, NULL)); }
int nettest_ask(void) { if (!getenv("LEDWARS_NETASK")) return 0; CloseHandle(CreateThread(NULL, 0, typist, NULL, 0, NULL)); return 1; }
static DWORD WINAPI lobby(void *arg) {
    char what[16] = "", map[64] = "", b[16]; int n = 0, i, k, t; (void)arg; sscanf(getenv("LEDWARS_NETTEST"), "%15s %d %63s", what, &n, map);
    for (i = 0; i < 200 && !M32(0x4587cc); i++) Sleep(20); Sleep(300); sprintf(b, "%.4s%lu", what, GetCurrentProcessId() % 10000); SetDlgItemTextA(DLG, 0x66, b);
    pick(0x67, !strcmp(what, "address")); for (i = 0; i < 300 && !M32(0x458588); i++) Sleep(20); Sleep(200);
    if (!strcmp(what, "host")) {
        PostMessageA(DLG, WM_COMMAND, 0x76, 0); for (i = 0; i < 2000; i++) { for (k = 1, t = 0; k < 8; k++) t += M32(0x477288 + 0x8e * k) == 2; if (t >= n) break; Sleep(20); }
        LOG("nettest: %d of %d joined", t, n); if (getenv("LEDWARS_NETINVITE")) { picture(DLG, "invite1"); PostMessageA(DLG, WM_COMMAND, 0x2002, 0); Sleep(400); if (atoi(getenv("LEDWARS_NETINVITE")) == 2) { GetDlgItemTextA(DLG, 0x2003, b, sizeof b); LOG("nettest: before anybody is asked the code is \"%s\"", b); picture(DLG, "invite3"); PostMessageA(DLG, WM_COMMAND, 0x2005, 0); Sleep(400); } GetDlgItemTextA(DLG, 0x2003, b, sizeof b); LOG("nettest: the lobby shows the code %s", b); picture(DLG, "invite2"); } i = (int)SendDlgItemMessageA(DLG, 0x65, CB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)map); LOG("nettest: map %s is entry %d", map, i); if (!strcmp(map, "PICK")) { PostMessageA(DLG, WM_COMMAND, 0x2006, 0); Sleep(1500); i = (int)SendDlgItemMessageA(DLG, 0x65, CB_FINDSTRING, (WPARAM)-1, (LPARAM)"WOA-"); } else if (!strncmp(map, "WOA-", 4)) i = (int)SendDlgItemMessageA(DLG, 0x65, CB_ADDSTRING, 0, (LPARAM)map); if (getenv("LEDWARS_NETAI")) for (k = n + 1; k <= n + atoi(getenv("LEDWARS_NETAI")) && k < 8; k++) { pick(0x69 + k, 1); Sleep(200); }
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
    static const u16 cu[] = {0, 16, 0x1c, 4, 0x1f2, 4, 0x1fa, 4, 0x24c, 4, 0xffff}, ce[] = {0x0c, 4, 0x18, 4, 0x26, 2, 0xffff}, cb[] = {0x76, 4, 0x7c, 4, 0x94, 4, 0xb8, 4, 0xbe, 4, 0xffff}, cp[] = {0, 4, 0x54, 4, 0x64, 16, 0xffff}, cj[] = {0x14, 8, 0xffff};
    u32 z = 2166136261u, u = z, b = z, p = z, m, r = z, j = z; int i, w = M32(0x4585d4), h = M32(0x4585d8), n;
    n = M32(0x4585fc); for (i = 0; i < n; i++) { u32 k = M32(0x4585f8) + i * 0x266; u = skip(u, k, 0x266, cu); if (M32(k + 0x1c)) u = skip(u, M32(k + 0x1c), 0x4c, ce); }
    for (i = 0; i < (int)M32(0x4586bc); i++) b = skip(b, M32(0x4586b8) + i * 0x114, 0x114, cb); for (i = 0; i < 8; i++) p = skip(p, 0x477288 + i * 0x8e, 0x8e, cp);
    m = mix(z, M32(0x4585dc), w * h * 8); for (i = 0; i < (int)(M32(0x488248) * M32(0x488244)); i++) r = mix(r, M32(0x4585e8) + i * 0x1a, 4); for (i = 0; i < (int)M32(0x458c60); i++) if (!(M8(M32(0x458c5c) + i * 0x26 + 0x12) & 1)) j = skip(j, M32(0x458c5c) + i * 0x26, 0x26, cj);
    for (i = 0; i < w * h; i++) r = mix(r, M32(0x4584d8) + i * 2, 2);
    LOG("nethash %u units %08x buildings %08x players %08x map %08x area %08x shots %08x mode %08x rand %u interval %u ai %08x limit %d %d n %d %d width %d", tick, u, b, p, m, r, j, war_sum(), M32(0x45880c), M32(0x458714), mix(z, 0x45a060, 8 * 0x308), M32(0x458918), M32(0x458b20), n, M32(0x4586bc), g_w);
}
/* LEDWARS_TRACE=FILE: every random number with the step and its caller, 16 bytes each, to find where two runs part */
void war_trace(u32 who, u32 v) { static FILE *f; static int on = -1; u32 r[4]; if (on < 0) { const char *e = g_test ? getenv("LEDWARS_TRACE") : NULL; on = e && (f = fopen(e, "wb")) != NULL; } if (!on) return; r[0] = M32(0x4585cc); r[1] = who; r[2] = v; r[3] = M32(0x45880c); fwrite(r, 4, 4, f); fflush(f); }
void orig_0040EE4C(Cpu *c); void hook_0040EE4C(Cpu *c) { u32 from = M32(ESP); orig_0040EE4C(c); if (g_test) war_trace(from, EAX); }
static void units_file(u32 t) {                       /* LEDWARS_WARUNITS="FROM,TO FILE": all unit records after each of these steps: step, number, then as in LEDWARS_NETDUMP. Kept in memory until the end, writing would change the timing */
    static int a = -1, b, done; static char f[MAX_PATH]; static u8 *m; static size_t n; u32 h[2]; int i; FILE *o; if (a < 0) { const char *e = getenv("LEDWARS_WARUNITS"); a = b = 0; if (e && sscanf(e, "%d,%d %259[^\n]", &a, &b, f) == 3) m = malloc(64 << 20); }
    if (!m || done || (int)t < a) return; h[0] = t; h[1] = M32(0x4585fc); if ((int)t > b || n + 8 + h[1] * 0x2b2 > 64 << 20) { done = 1; if ((o = fopen(f, "wb")) != NULL) { fwrite(m, 1, n, o); fclose(o); } return; }
    memcpy(m + n, h, 8); n += 8; for (i = 0; i < (int)h[1]; i++) { u32 k = M32(0x4585f8) + i * 0x266; memcpy(m + n, MEM(k), 0x266); memcpy(m + n + 0x266, MEM(M32(k + 0x1c)), 0x4c); n += 0x2b2; }
}
void mission_hash(void) {                              /* LEDWARS_MISSIONHASH=N: the same after every step of a mission, to compare two versions of the program */
    static int n = -1; static u32 was; if (n < 0) { const char *e = getenv("LEDWARS_MISSIONHASH"); n = e ? atoi(e) : 0; } if (!n || M32(0x4585cc) == was) return; was = M32(0x4585cc); if (was % n == 0) state(M32(0x4585cc));
}
void war_hash(void) {                                 /* LEDWARS_WARHASH=N: the same check sums for a war of attrition, every N steps */
    static int n = -1; static u32 was = ~0u; u32 t = M32(0x4585cc); if (n < 0) { const char *e = getenv("LEDWARS_WARHASH"); n = e ? atoi(e) : 0; } if (t != was) units_file(t); if (!n || t == was || t % n) return; was = t; state(t);
    { static int a = -1, b; int i, k; if (a < 0) { const char *e = getenv("LEDWARS_SHOTS"); a = b = 0; if (e) sscanf(e, "%d,%d", &a, &b); } if ((int)t < a || (int)t > b) return; for (i = 0; i < (int)M32(0x458c60); i++) { u32 s = M32(0x458c5c) + i * 0x26; char o[90]; for (k = 0; k < 0x26; k++) sprintf(o + 2 * k, "%02x", M8(s + k)); LOG("shotdump %u %d %s", t, i, o); } }
}
static void dump(u32 tick) {                         /* LEDWARS_NETDUMP="TICK file": raw unit, extra and building records for a closer look */
    static u32 at = ~0u; static char f[MAX_PATH]; FILE *o; int i; if (!*f) { const char *e = getenv("LEDWARS_NETDUMP"); if (!e || sscanf(e, "%u %259[^\n]", &at, f) != 2) strcpy(f, "-"); } if (tick != at || *f == '-' || !(o = fopen(f, "wb"))) return;
    for (i = 0; i < (int)M32(0x4585fc); i++) { u32 k = M32(0x4585f8) + i * 0x266; fwrite(MEM(k), 0x266, 1, o); fwrite(MEM(M32(k + 0x1c)), 0x4c, 1, o); } fclose(o);
    strcat(f, ".ai"); if ((o = fopen(f, "wb"))) { fwrite(MEM(0x45a060), 0x308, 8, o); fclose(o); } f[strlen(f) - 2] = 'p'; if ((o = fopen(f, "wb"))) { fwrite(MEM(0x477288), 0x8e, 8, o); fclose(o); } strcpy(f, "-");
}

static void give(u32 type, u32 a1, u32 a2, u32 a3) { u32 n = M32(0x4585c4), k = 0x475648 + 20 * n; if (n >= 100) return; M32(0x4585c4) = n + 1; M32(k) = order_code(type, a1, a2, a3); M16(k + 8) = (u16)a1; M16(k + 10) = (u16)a2; M16(k + 12) = (u16)M32(0x4585b4); M16(k + 14) = (u16)a3; M32(k + 4) = M32(0x4585cc); }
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
/* LEDWARS_NETORDERS=101: a page order full of nonsense in every tick; every copy must refuse it or do the same. LEDWARS_NETORDERS=N: in N out of 100 ticks a button on one of the pages of War of Attrition, by the same functions as a click */
static int some_unit(int type) { u32 n = M32(0x4585fc), i, k = rnd(n); for (i = 0; i < n; i++, k = (k + 1) % n) { u32 u = M32(0x4585f8) + k * 0x266; if ((s16)M16(u + 0x212) == (s16)M32(0x4585b4) && !(M8(u + 0x21c) & 2) && (type < 0 || (s16)M16(u + 0x264) == type)) return (int)k; } return -1; }
static int some_house(int a, int b) { u32 n = M32(0x4586bc), i, k = rnd(n); for (i = 0; i < n; i++, k = (k + 1) % n) { u32 h = M32(0x4586b8) + k * 0x114; int t = (s16)M16(h + 0xde); if ((s16)M16(h + 0x92) == (s16)M32(0x4585b4) && !(M8(h + 0xc8) & 2) && (a < 0 || t == a || t == b)) return (int)k; } return -1; }
static void press(void) {
    static const u8 deals[] = {1, 2, 2, 3, 5, 6, 7, 8, 8, 8, 9, 10, 10, 12, 14, 15, 34, 46}; u32 was[3] = {M32(0x458604), M32(0x458608), M32(0x4586c4)}; int q = (int)rnd(4), k, w; if (!large_on() || !M32(0x4585fc)) return; M32(0x458604) = 0; M32(0x458608) = M32(0x4586c4) = ~0u;
    switch (rnd(16)) {
    case 0: case 1: k = deals[rnd(sizeof deals)]; if ((k == 5 || k == 14) && rnd(4)) k = 1; pact_do(k, q); if (k == 5 || k == 14) pact_do(k, q); break;     /* those two ask once more */
    case 2: case 3: plan_do(2 + rnd(6), q); break; case 4: k = (int)rnd(9); duty_do(k < 7 ? 10 + k : 20, q); break;
    case 5: k = (int)rnd(8); hire_do(k < 6 ? 1 + k : k == 6 ? 10 : 12, 0); break; case 6: intel_do(2, q); break;
    case 7: case 8: if ((k = some_unit(12)) < 0) { pact_do(10, q); break; } M32(0x458608) = (u32)k; if (rnd(3)) spy_mission(rnd(2) ? 200 + q : rnd(11)); else spy_uniform(q - (int)rnd(2)); break;
    case 9: if ((k = some_house(-1, -1)) >= 0) { static const u8 f[] = {0, 1, 2, 5, 6, 10, 11}; M32(0x4586c4) = (u32)k; fort_do(f[rnd(7)]); } break;
    case 10: k = some_unit(22 + rnd(2)); if (k >= 0) M32(0x458608) = (u32)k; w = (int)rnd(5); if (k >= 0 || w > 2) tower_do(w); break;
    case 11: if ((k = some_house(8, 8)) >= 0) { M32(0x4586c4) = (u32)k; rnd_do(rnd(4)); } break;
    case 12: if (rnd(2)) { M32(0x458604) = 2; rank_do(0); } else rank_do(1); break;
    case 13: lead_do(0); lead_do(1); break;
    case 14: if ((k = some_unit(-1)) >= 0) { M32(0x458608) = (u32)k; assassin_do(); } break;
    case 15: if ((k = some_house(rnd(2) ? 5 : 9, 6)) >= 0) { M32(0x4586c4) = (u32)k; for (w = 0; w < 12; w++) sub_do(w); } break;
    } M32(0x458604) = was[0]; M32(0x458608) = was[1]; M32(0x4586c4) = was[2];
}
void nettest_tick(u32 tick) {
    static int on = -1, pct; static u32 last = ~0u; if (!g_test) return; if (on < 0) { const char *e = getenv("LEDWARS_NETPLAY"); on = getenv("LEDWARS_NETHASH") != NULL; pct = e ? atoi(e) : 0; g_rng = 1 + 7919 * M32(0x4585b4); }
    if (tick == last) return; last = tick; if (on) { state(tick); dump(tick); } if (pct && tick == 2) { int i; for (i = 0; i < 8; i++) M32(0x477288 + 0x8e * i + 0x40) = M32(0x477288 + 0x8e * i + 0x48) = M32(0x477288 + 0x8e * i + 0x4c) = 200000; }     /* the same in every copy */
    if (tick == 5 && !M32(0x4585b4) && getenv("LEDWARS_NETSPEED")) give(0xd9, atoi(getenv("LEDWARS_NETSPEED")), 0, 0);
    { static int at = -1; int i; if (at < 0) at = getenv("LEDWARS_NETBEHEAD") ? atoi(getenv("LEDWARS_NETBEHEAD")) : 0; if (at && (int)tick > at + 3600) for (i = 0; i < 4; i++) M32(0x477288 + 0x8e * i + 0x40) = max((int)M32(0x477288 + 0x8e * i + 0x40), 20000);
        if (at && (int)tick == at) for (i = 0; i < (int)M32(0x4585fc); i++) { u32 k = M32(0x4585f8) + i * 0x266; if ((s16)M16(k + 0x264) == 11) M8(k + 0x21c) |= 2; } }     /* all leaders fall at once, so that new ones can be hired */
    { const char *e = getenv("LEDWARS_NETWIPE"); int at = 0, who = 0, i; if (e && sscanf(e, "%d %d", &at, &who) == 2 && (int)tick >= at) {     /* this player loses everything, in every copy */
        for (i = 0; i < (int)M32(0x4585fc); i++) { u32 k = M32(0x4585f8) + i * 0x266; if ((M32(k + 0x210) >> 16) == (u32)who) M8(k + 0x21c) |= 2; } for (i = 0; i < (int)M32(0x4586bc); i++) { u32 k = M32(0x4586b8) + i * 0x114; if ((M32(k + 0x90) >> 16) == (u32)who) M8(k + 0xc8) |= 2; }
        return; } }
    if (pct && tick > 3 && rnd(100) < (u32)pct) play(); { static int n = -1; if (n < 0) n = getenv("LEDWARS_NETORDERS") ? atoi(getenv("LEDWARS_NETORDERS")) : 0; if (n && tick > 60 && rnd(100) < (u32)n) { u32 was = M32(0x4585d0); M32(0x4585d0) = 1; if (n > 100) give(0xde, rnd(65536), rnd(65536), rnd(65536)); else press(); M32(0x4585d0) = was; } }     /* this step is being sent already: they belong to the next one, as those of play() */
}
int nettest_evil(u8 *m, int n) {                      /* a peer that breaks the rules; the ready messages stay whole for a while so that the orders arrive */
    static int from = -2; static u32 k; u32 t; if (from == -2) { const char *e = getenv("LEDWARS_NETEVIL"); from = e ? atoi(e) : -1; } if (from < 0 || !M32(0x4587d4) || (int)M32(0x4585cc) < from) return 0;
    memcpy(&t, m, 4); if (t >= 0xc8) { u32 v = rnd(65536); memcpy(m + 8 + 2 * (rnd(2) ? 0 : rnd(2) ? 1 : 3), &v, 2); }
    if ((int)M32(0x4585cc) > from + 300) { k = 0xffffffff; if (t == 0x6e) memcpy(m + 10, &k, 2); LOG("nettest: sending a message with player number 65535"); }
    (void)n; return 0;
}

/* ---- numbers that the original never sets ---- */
#ifdef LEDWARS_POISON                                /* LEDWARS_POISON=HEX: the pattern; two wars with different patterns have to be the same */
u32 g_poison; int g_poison_on, g_poison_skip;
void poison_stack(Cpu *c) { u32 *p = (u32 *)MEM(ESP - 512); int i; if (g_poison_skip) { g_poison_skip = 0; return; } for (i = 0; i < 128; i++) p[i] = g_poison; }
void poison(int on) { static int k = -1; if (k < 0) { const char *e = getenv("LEDWARS_POISON"); k = e != NULL; if (e) g_poison = strtoul(e, NULL, 16); LOG("poison %d %08x", k, g_poison); } g_poison_on = on && k; }
void orig_00444599(Cpu *c); void hook_00444599(Cpu *c) { u32 n = EAX, i; orig_00444599(c); if (EAX && getenv("LEDWARS_POISON")) for (i = 0; i < n; i++) M8(EAX + i) = (u8)(g_poison >> 8 * (i & 3)); }     /* malloc of the game */
#else
void poison(int on) { (void)on; }
#endif
void stack_clean(Cpu *c) {                           /* before a routine of the original that reads a number it never set: 0, not what happens to lie there */
    if (!M32(0x4587d4) && !large_on()) return;       /* missions stay as they were. Over the network two copies with a different past did part: in 4 of 9 games with three computer armies */
#ifdef LEDWARS_POISON
    if (getenv("LEDWARS_NOCLEAN")) return;           /* proves that the test notices the mistake */
    g_poison_skip = g_poison_on;
#endif
    memset(MEM(ESP - 512), 0, 512);
}
static void types_clean(void);
/* Looking for a place to build, the original also asks which piece of land the rows below the map belong to, and reads what happens to lie in memory there: another answer on every PC. Here they are rows closed to all */
static void regions_clean(void) { u32 n = M32(0x4585d4) * M32(0x4585d8) * 2, more = M32(0x4585d4) * 32; M32(0x4584d8) = game(0x444af6, M32(0x4584d8), n + more, 0, 0); memset(MEM(M32(0x4584d8) + n), 0, more); }
static int g_beginning;                              /* a network game is being loaded; the original marks it as one only afterwards */
void orig_0042A3B4(Cpu *c); void hook_0042A3B4(Cpu *c) { g_beginning = 1; types_clean(); orig_0042A3B4(c); g_beginning = 0; regions_clean();
    { const char *e = g_test ? getenv("LEDWARS_NETMEM") : NULL; FILE *o; if (e && (o = fopen(e, "wb"))) { fwrite(MEM(0x450000), 1, 0x43000, o); for (u32 i = 0; i < M32(0x4585f4); i++) fwrite(MEM(M32(0x4585f0) + i * 0x266), 1, 0x266, o); for (u32 i = 0; i < M32(0x4586b4); i++) fwrite(MEM(M32(0x4586b0) + i * 0x114), 1, 0x114, o); fclose(o); } }     /* the memory of the original as the game begins, to find what an earlier game has left */
}
void orig_00408BE4(Cpu *c); void hook_00408BE4(Cpu *c) {     /* the armies as the game begins. The original clears one army after the other and compares each with the rest in between: with what they had in the game before */
    if (g_beginning) M32(0x458c60) = 0;              /* the shots that were in the air when the last game ended keep their places in the list, and shots are carried out in the order of the list */
    if (g_beginning) M32(0x458918) = 16;             /* the most units of a kind: as in a program that has just been started. The original sets it to 20 after this, too late for a second game */
    if (g_beginning || large_on()) memset(MEM(0x45a060), 0, 8 * 0x308); orig_00408BE4(c);
}
static void types_clean(void) { u32 i; for (i = 0; i < M32(0x4585f4); i++) M8(M32(0x4585f0) + i * 0x266 + 0x210) &= ~0x40; }     /* when a building becomes a unit the original marks the kind of unit as an attacker, not the unit, and the mark stays for the next game */
