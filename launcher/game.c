/* The game folder, the settings file, mods, starting the game. Nothing here writes into the game's own files. */
#include "launcher.h"
#include "led_exe.h"
#include <tlhelp32.h>

wchar_t g_base[PATHN], g_userdir[PATHN], g_gamedir[PATHN], g_gamewhy[600];
int g_gameok, g_close_on_play = 1, g_ai_declined;
wchar_t g_source[PATHN];

void join(wchar_t *out, const wchar_t *a, const wchar_t *b) { size_t n = wcslen(a); _snwprintf(out, PATHN - 1, L"%s%s%s", a, n && a[n - 1] == L'\\' ? L"" : L"\\", b); out[PATHN - 1] = 0; }
int file_exists(const wchar_t *p) { DWORD a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
int dir_exists(const wchar_t *p) { DWORD a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_DIRECTORY; }
static void make_dirs(const wchar_t *dir) {
    wchar_t b[PATHN], *p; wcsncpy(b, dir, PATHN - 1); b[PATHN - 1] = 0;
    for (p = b + 3; *p; p++) if (*p == L'\\') { *p = 0; CreateDirectoryW(b, NULL); *p = L'\\'; }
    CreateDirectoryW(b, NULL);
}

/* ---- the launcher's own choices, userdata\launcher.ini in UTF-8 ---- */
static void cfg_path(wchar_t *out) { join(out, g_userdir, L"launcher.ini"); }
void config_save(void) {
    wchar_t p[PATHN], t[PATHN]; char u[PATHN * 3]; FILE *f; make_dirs(g_userdir); cfg_path(p); _snwprintf(t, PATHN - 1, L"%s.new", p); t[PATHN - 1] = 0;
    f = _wfopen(t, L"w"); if (!f) return;
    WideCharToMultiByte(CP_UTF8, 0, g_gamedir, -1, u, sizeof u, NULL, NULL); fprintf(f, "game=%s\nclose_on_play=%d\nai_declined=%d\n", u, g_close_on_play, g_ai_declined);
    if (*g_source) { WideCharToMultiByte(CP_UTF8, 0, g_source, -1, u, sizeof u, NULL, NULL); fprintf(f, "source=%s\n", u); }
    if (!fclose(f)) MoveFileExW(t, p, MOVEFILE_REPLACE_EXISTING);
}
static void config_load(wchar_t *game) {
    wchar_t p[PATHN]; char l[PATHN * 3]; FILE *f; cfg_path(p); f = _wfopen(p, L"r"); if (!f) return;
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0;
        if (!strncmp(l, "game=", 5)) MultiByteToWideChar(CP_UTF8, 0, l + 5, -1, game, PATHN); else if (!strncmp(l, "close_on_play=", 14)) g_close_on_play = atoi(l + 14) != 0; else if (!strncmp(l, "ai_declined=", 12)) g_ai_declined = atoi(l + 12) != 0; else if (!strncmp(l, "source=", 7)) MultiByteToWideChar(CP_UTF8, 0, l + 7, -1, g_source, PATHN);
    }
    fclose(f);
}

/* ---- is this the game we know? ---- */
/* can this file be used? *changed: its changed parts. why, if given: what is wrong with it */
static int led_check(const wchar_t *path, int *changed, wchar_t *why, int room) {
    WIN32_FILE_ATTRIBUTE_DATA a; unsigned char *d; FILE *f; int ok, code; wchar_t none[1]; if (!why) { why = none; room = 1; }
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &a)) { _snwprintf(why, room - 1, L"LED.exe cannot be read."); return 0; }
    if (!a.nFileSizeHigh && a.nFileSizeLow == LED_OLD) { _snwprintf(why, room - 1, L"This LED.exe is older than version 1.15b. Install the two official patches, 1.14b and then 1.15b, and look again."); return 0; }
    if (a.nFileSizeHigh || a.nFileSizeLow != LED_SIZE) { _snwprintf(why, room - 1, L"This LED.exe is another version (%llu bytes). The remaster needs version 1.15b, 394,752 bytes.", (unsigned long long)a.nFileSizeHigh << 32 | a.nFileSizeLow); return 0; }
    f = _wfopen(path, L"rb"); d = malloc(LED_SIZE); ok = f && d && fread(d, 1, LED_SIZE, f) == LED_SIZE; if (f) fclose(f);
    if (!ok) { free(d); _snwprintf(why, room - 1, L"LED.exe cannot be read."); return 0; }
    *changed = led_changed(d, &code); free(d);
    if (*changed < 0) { _snwprintf(why, room - 1, L"This LED.exe has the size of version 1.15b, but is laid out differently. It is another version, a packed or a damaged copy."); return 0; }
    if (code > LED_LIMIT) { _snwprintf(why, room - 1, L"This LED.exe has the size of version 1.15b, but %d of its %d parts differ. It is another version or a damaged copy.", *changed, LED_PARTS); return 0; }
    return 1;
}
/* a patch made another version of LED.exe: the kept copy, or any backup in the folder that still is 1.15b */
static int led_other(const wchar_t *dir, wchar_t *name) {
    wchar_t p[PATHN]; WIN32_FIND_DATAW f; HANDLE h; int n, best = LED_PARTS + 1;
    join(p, dir, LED_KEPT); if (file_exists(p) && led_check(p, &n, NULL, 0)) { wcscpy(name, LED_KEPT); return 1; }
    join(p, dir, L"*"); h = FindFirstFileW(p, &f); if (h == INVALID_HANDLE_VALUE) return 0;
    do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !f.nFileSizeHigh && f.nFileSizeLow == LED_SIZE) { join(p, dir, f.cFileName); if (led_check(p, &n, NULL, 0) && n < best) { best = n; wcscpy(name, f.cFileName); } } while (FindNextFileW(h, &f));
    FindClose(h); return best <= LED_PARTS;
}
int game_check(const wchar_t *dir, wchar_t *why, int room) {
    static const wchar_t *need[] = {L"GFX\\TITLE.PCX", L"GFX\\OPTIONS.PCX", L"GFX\\FONT1.PCX", L"GFX\\FONT2.PCX", L"GFX\\FONT3.PCX", L"GFX\\FONT4.PCX", L"GFX\\FONT5.PCX",
        L"STATIC\\GAMEPAL.PAL", L"STATIC\\IMAGE_D.000", L"STATIC\\IMAGE_I.000", L"STATIC\\PICLIST.2", L"STATIC\\GROUPS.000", L"STATIC\\BUILDING.000", L"STATIC\\UNIT.000", L"STATIC\\ANIMT.000", L"STATIC\\COL.000",
        L"LEVELS\\LEVEL1.MAP", L"LEVELS\\LEVEL1.DAT", L"DEFAULT.DAT"};
    wchar_t p[PATHN], missing[400] = L"", other[MAX_PATH] = L""; int i, n = 0, changed = 0;
    why[0] = 0;
    if (!*dir) { _snwprintf(why, room - 1, L"No game folder chosen yet. Choose the folder that holds LED.exe."); return 0; }
    if (!dir_exists(dir)) { _snwprintf(why, room - 1, L"The folder does not exist."); return 0; }
    join(p, dir, L"LED.exe");
    if (!file_exists(p)) _snwprintf(why, room - 1, L"There is no LED.exe in this folder. Choose the folder where L.E.D. Wars is installed.");
    if (*why || !led_check(p, &changed, why, room)) {
        if (!led_other(dir, other)) { if (file_exists(p) && (int)wcslen(why) < room - 140) wcscat(why, L" If you installed another patch, put the LED.exe from before it into this folder too, under any other name."); return 0; }
        why[0] = 0;
    }
    for (i = 0; i < (int)(sizeof need / sizeof *need); i++) { join(p, dir, need[i]); if (!file_exists(p)) { if (n++ < 6) { if (*missing) wcscat(missing, L", "); wcscat(missing, need[i]); } } }
    if (n) { _snwprintf(why, room - 1, L"%d needed files are missing, for example %s. Install the game again or choose another folder.", n, missing); why[room - 1] = 0; return 0; }
    if (*other) _snwprintf(why, room - 1, L"Found. LED.exe is not usable here, so %s is used, which is version 1.15b.", other);
    else if (changed) _snwprintf(why, room - 1, L"Found. This LED.exe is version 1.15b with small changes (%d of %d parts). It should work, but has not been tested.", changed, LED_PARTS);
    return 1;
}
void game_set(const wchar_t *dir) {
    if (dir != g_gamedir) { wchar_t full[PATHN]; if (*dir && GetFullPathNameW(dir, PATHN, full, NULL)) dir = full; wcsncpy(g_gamedir, dir, PATHN - 1); }
    g_gameok = game_check(g_gamedir, g_gamewhy, 600);
}
static int has_game(const wchar_t *d) { wchar_t p[PATHN]; join(p, d, L"LED.exe"); return file_exists(p); }
/* the launcher's folder, the folders inside it and above it */
int game_find(wchar_t *out) {
    wchar_t p[PATHN], q[PATHN], *s; WIN32_FIND_DATAW f; HANDLE h; int up;
    wcscpy(p, g_base);
    for (up = 0; up < 3; up++) {
        if (has_game(p)) { wcscpy(out, p); return 1; }
        join(q, p, L"*"); h = FindFirstFileW(q, &f);
        if (h != INVALID_HANDLE_VALUE) { do if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && f.cFileName[0] != L'.') { join(q, p, f.cFileName); if (has_game(q)) { FindClose(h); wcscpy(out, q); return 1; } } while (FindNextFileW(h, &f)); FindClose(h); }
        s = wcsrchr(p, L'\\'); if (!s || s - p < 3) break; *s = 0;
    }
    return 0;
}
void paths_init(const wchar_t *gamearg) {
    wchar_t *s, saved[PATHN] = L"", u[PATHN];
    GetModuleFileNameW(NULL, g_base, PATHN); s = wcsrchr(g_base, L'\\'); if (s) *s = 0;
    if (GetEnvironmentVariableW(L"LEDWARS_USERDIR", u, PATHN)) GetFullPathNameW(u, PATHN, g_userdir, NULL); else join(g_userdir, g_base, L"userdata");     /* the same place the game uses */
    config_load(saved);
    if (gamearg) game_set(gamearg); else if (*saved) game_set(saved); else if (GetEnvironmentVariableW(L"LEDWARS_DIR", u, PATHN)) game_set(u); else if (game_find(u)) game_set(u); else game_set(L"");
}

/* ---- pc_settings.ini ---- */
void sf_path(wchar_t *out) { join(out, g_userdir, L"pc_settings.ini"); }
static char *sf_text(void) { wchar_t p[PATHN]; FILE *f; int i; sf_path(p); for (i = 0; i < 5; i++) { if ((f = _wfopen(p, L"rb")) != NULL) return settings_read(f); if (!file_exists(p)) break; Sleep(20); } return NULL; }
int sf_load(void) { char *t = sf_text(); settings_defaults(); settings_parse(t); free(t); return t != NULL; }
unsigned long long sf_stamp(void) {
    wchar_t p[PATHN]; WIN32_FILE_ATTRIBUTE_DATA d; sf_path(p); if (!GetFileAttributesExW(p, GetFileExInfoStandard, &d)) return 0;
    return ((unsigned long long)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime) ^ ((unsigned long long)d.nFileSizeLow << 40) ^ d.dwFileAttributes;
}
int sf_readonly(void) { wchar_t p[PATHN]; DWORD a; sf_path(p); a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_READONLY; }
/* old is what the file holds now; extra, if given, replaces the text the unknown lines are taken from */
static int sf_write(const char *old, wchar_t *err, int room) {
    wchar_t p[PATHN], t[PATHN]; FILE *f; int i, bad;
    make_dirs(g_userdir); sf_path(p); _snwprintf(t, PATHN - 1, L"%s.launcher", p); t[PATHN - 1] = 0;
    if (sf_readonly()) { _snwprintf(err, room - 1, L"Not saved: the settings file is read only. %s", p); err[room - 1] = 0; return 0; }
    f = _wfopen(t, L"w"); if (!f) { _snwprintf(err, room - 1, L"Not saved: the settings folder cannot be written. %s", g_userdir); err[room - 1] = 0; return 0; }
    settings_write(f, old); bad = ferror(f); bad |= fclose(f);
    for (i = 0; !bad && i < 10; i++) { if (MoveFileExW(t, p, MOVEFILE_REPLACE_EXISTING)) return 1; Sleep(20); }     /* a virus scanner may hold it for a moment */
    DeleteFileW(t); _snwprintf(err, room - 1, L"Not saved: the settings file could not be replaced. %s", p); err[room - 1] = 0; return 0;
}
int sf_save(wchar_t *err, int room) { char *old = sf_text(); int r; wchar_t p[PATHN]; sf_path(p); if (!old && file_exists(p)) { _snwprintf(err, room - 1, L"Not saved: the settings file cannot be read."); return 0; } r = sf_write(old, err, room); free(old); return r; }

/* ---- mods ---- */
static int by_name(const void *a, const void *b) { return _stricmp(((const Mod *)a)->acp, ((const Mod *)b)->acp); }     /* the order files.c uses */
int mods_list(Mod *m, int max) {
    wchar_t q[PATHN]; WIN32_FIND_DATAW f; HANDLE h; int n = 0; char *t;
    if (!g_gameok) return 0; join(q, g_gamedir, L"mods\\*"); h = FindFirstFileW(q, &f); if (h == INVALID_HANDLE_VALUE) return 0;
    t = sf_text();
    do if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY || (wcslen(f.cFileName) > 4 && !_wcsicmp(f.cFileName + wcslen(f.cFileName) - 4, L".zip"))) && f.cFileName[0] != L'.' && n < max) {
        BOOL lost = FALSE; memset(&m[n], 0, sizeof m[n]); wcsncpy(m[n].name, f.cFileName, MAX_PATH - 1);
        if (!WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, f.cFileName, -1, m[n].acp, MAX_PATH, NULL, &lost) || lost) m[n].bad = 1; else m[n].off = settings_mod_off(t, m[n].acp);
        n++;
    } while (FindNextFileW(h, &f));
    FindClose(h); free(t); qsort(m, n, sizeof *m, by_name); return n;
}
/* rewrite [mods]: every other line stays, this mod's line goes and comes back if it is off */
int mod_set(const Mod *m, int off, wchar_t *err, int room) {
    char *old = sf_text(), *out, *p, *o; size_t n = old ? strlen(old) : 0; int inmods = 0, had = 0, r; wchar_t path[PATHN];
    sf_path(path); if (!old && file_exists(path)) { _snwprintf(err, room - 1, L"Not saved: the settings file cannot be read."); return 0; }
    out = malloc(n + MAX_PATH + 32); o = out; p = old;
    while (p && *p) {
        char *e = strchr(p, '\n'); size_t len = e ? (size_t)(e - p + 1) : strlen(p), name = strlen(m->acp);
        if (*p == '[') inmods = !_strnicmp(p, "[mods]", 6);
        if (!(inmods && len > name && !_strnicmp(p, m->acp, name) && p[name] == '=')) { memcpy(o, p, len); o += len; if (inmods && *p == '[' && off) { if (o[-1] != '\n') *o++ = '\n'; o += sprintf(o, "%s=0\n", m->acp); had = 1; } }
        p += len;
    }
    if (off && !had) { if (o > out && o[-1] != '\n') *o++ = '\n'; o += sprintf(o, "[mods]\n%s=0\n", m->acp); }
    *o = 0; settings_defaults(); settings_parse(old); r = sf_write(out, err, room); free(out); free(old); return r;
}

/* ---- the game itself ---- */
/* the one next to the launcher; or the one built into the game folder, if that is the only one or the newer one */
void game_exe(wchar_t *out) {
    wchar_t b[PATHN]; WIN32_FILE_ATTRIBUTE_DATA x, y; int has;
    join(out, g_base, L"ledwars.exe"); if (!*g_gamedir) return; join(b, g_gamedir, L"ledwars.exe");
    has = file_exists(out) && GetFileAttributesExW(out, GetFileExInfoStandard, &x);
    if (g_gameok && file_exists(b) && GetFileAttributesExW(b, GetFileExInfoStandard, &y) && (!has || CompareFileTime(&y.ftLastWriteTime, &x.ftLastWriteTime) > 0)) wcscpy(out, b);
}
int game_running(void) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W e = {sizeof e}; wchar_t exe[PATHN], built[PATHN], p[PATHN]; int found = 0;
    if (s == INVALID_HANDLE_VALUE) return 0; join(exe, g_base, L"ledwars.exe"); join(built, *g_gamedir ? g_gamedir : g_base, L"ledwars.exe");
    if (Process32FirstW(s, &e)) do if (!_wcsicmp(e.szExeFile, L"ledwars.exe")) {
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID); DWORD n = PATHN;
        if (h) { if (QueryFullProcessImageNameW(h, 0, p, &n) && (!_wcsicmp(p, exe) || !_wcsicmp(p, built))) found = 1; CloseHandle(h); }
    } while (!found && Process32NextW(s, &e));
    CloseHandle(s); return found;
}
/* the game reads paths as ANSI text: use the short name where the long one does not fit */
static int ansi_path(const wchar_t *in, wchar_t *out) {
    char a[PATHN]; BOOL lost = FALSE; wcsncpy(out, in, PATHN - 1); out[PATHN - 1] = 0;
    if (WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, out, -1, a, sizeof a, NULL, &lost) && !lost) return strlen(a) < MAX_PATH - 40;
    lost = FALSE; if (!GetShortPathNameW(in, out, PATHN)) return 0;
    return WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, out, -1, a, sizeof a, NULL, &lost) && !lost && strlen(a) < MAX_PATH - 40;
}
int game_play(wchar_t *err, int room) {
    wchar_t exe[PATHN], game[PATHN], user[PATHN], cmd[PATHN + 4]; STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi;
    game_set(g_gamedir); game_exe(exe);
    if (!g_gameok) { _snwprintf(err, room - 1, L"%s", g_gamewhy); goto no; }
    if (!file_exists(exe)) { _snwprintf(err, room - 1, L"ledwars.exe is not there yet. Make it on the Build the game page."); goto no; }
    if (game_running()) { _snwprintf(err, room - 1, L"The game is already running."); goto no; }
    make_dirs(g_userdir);
    if (!ansi_path(g_gamedir, game) || !ansi_path(g_userdir, user)) { _snwprintf(err, room - 1, L"A folder name is too long, or has characters this Windows cannot pass to a 1997 game. Move the game and the launcher to a shorter, plainer path."); goto no; }
    SetEnvironmentVariableW(L"LEDWARS_DIR", game); SetEnvironmentVariableW(L"LEDWARS_USERDIR", user);
    _snwprintf(cmd, PATHN + 3, L"\"%s\"", exe);
    if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, game, &si, &pi)) { _snwprintf(err, room - 1, L"The game could not be started, Windows error %lu.", GetLastError()); goto no; }
    AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return 1;
no: err[room - 1] = 0; return 0;
}

/* ---- new versions: only in builds made for a repository (LEDWARS_UPDATES and LEDWARS_REPO) ---- */
#ifdef LEDWARS_UPDATES
#include <winhttp.h>
unsigned long update_check(wchar_t *text, int room) {
    HINTERNET s, c = NULL, r = NULL; wchar_t path[300]; static char body[65536]; DWORD got, n = 0, code = 0, len = sizeof code; char *t, tag[64] = ""; unsigned long newer = 0;
    _snwprintf(text, room - 1, L"Could not look for a new version."); text[room - 1] = 0;
    if (!*LEDWARS_REPO) return 0; _snwprintf(path, 299, L"/repos/%hs/releases?per_page=1", LEDWARS_REPO); path[299] = 0;
    s = WinHttpOpen(L"ledwars-launcher", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0); if (!s) return 0;
    WinHttpSetTimeouts(s, 5000, 5000, 5000, 5000);
    if ((c = WinHttpConnect(s, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0)) != NULL) r = WinHttpOpenRequest(c, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (r && WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(r, NULL)) {
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &code, &len, NULL);
        while (n < sizeof body - 1 && WinHttpReadData(r, body + n, sizeof body - 1 - n, &got) && got) n += got; body[n] = 0;
        if (code == 200 && (t = strstr(body, "\"tag_name\"")) != NULL && sscanf(t + 10, " : \"%63[^\"]\"", tag) == 1) {
            newer = strcmp(tag, LEDWARS_VERSION) != 0;
            _snwprintf(text, room - 1, newer ? L"Version %hs is out. You have %hs." : L"You have the latest version, %hs.", tag, LEDWARS_VERSION);
        }
    }
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); WinHttpCloseHandle(s); return newer;
}
#else
unsigned long update_check(wchar_t *text, int room) { if (room) *text = 0; return 0; }
#endif
