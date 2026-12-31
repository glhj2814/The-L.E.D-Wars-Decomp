/* Where files are really opened. The game's own folder is never written to:
   writes go to <user folder>\same\relative\path, and reads look there first, then in mods\*, then in the game folder. */
#include "host.h"
#include "settings_table.h"
#include "unzip.h"
#include "tutorial.h"
static char g_game[MAX_PATH], g_user[MAX_PATH], g_mods[32][MAX_PATH]; static int g_nmods;
static int exists(const char *p) { DWORD a = GetFileAttributesA(p); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static int cmp(const void *a, const void *b) { return _stricmp(a, b); }
static int is_zip(const char *n) { size_t l = strlen(n); return l > 4 && !_stricmp(n + l - 4, ".zip"); }
const char *user_dir(void) { return g_user; }
const char *game_dir(void) { return g_game; }
const char *hd_dir(void) {                            /* pictures, films and sounds made from the player's own files */
    static char d[MAX_PATH]; const char *e = getenv("LEDWARS_HDDIR"); if (!*d) _snprintf(d, MAX_PATH - 1, "%s%s", e ? e : g_user, e ? "" : "\\hd"); return d;
}

static void make_dirs(const char *file) {
    char b[MAX_PATH], *p; strncpy(b, file, MAX_PATH - 1); b[MAX_PATH - 1] = 0;
    for (p = b + 3; *p; p++) if (*p == '\\') { *p = 0; CreateDirectoryA(b, NULL); *p = '\\'; }
}
void files_init(const char *exe_dir) {                /* the current directory is the game folder */
    const char *u = getenv("LEDWARS_USERDIR"); char q[MAX_PATH]; WIN32_FIND_DATAA f; HANDLE h; int i, n;
    GetCurrentDirectoryA(MAX_PATH, g_game);
    if (u) GetFullPathNameA(u, MAX_PATH, g_user, NULL); else _snprintf(g_user, MAX_PATH - 1, "%s\\userdata", exe_dir);
    _snprintf(q, MAX_PATH - 1, "%s\\", g_user); make_dirs(q);
    _snprintf(q, MAX_PATH - 1, "%s\\mods\\*", g_game); h = FindFirstFileA(q, &f);
    if (h != INVALID_HANDLE_VALUE) {
        char *set; _snprintf(q, MAX_PATH - 1, "%s\\pc_settings.ini", g_user); set = settings_read(fopen(q, "r"));     /* [mods] name=0 turns one off */
        do if (f.cFileName[0] != '.' && (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY || is_zip(f.cFileName)) && !settings_mod_off(set, f.cFileName) && g_nmods < 32) strcpy(g_mods[g_nmods++], f.cFileName); while (FindNextFileA(h, &f));
        free(set); FindClose(h); qsort(g_mods, g_nmods, MAX_PATH, cmp);
        for (i = n = 0; i < g_nmods; i++) {
            char name[MAX_PATH]; const char *why = NULL; strcpy(name, g_mods[i]); _snprintf(q, MAX_PATH - 1, "%s\\mods\\%s", g_game, name); q[MAX_PATH - 1] = 0;
            if (!(GetFileAttributesA(q) & FILE_ATTRIBUTE_DIRECTORY)) { char o[MAX_PATH]; why = mod_unzip(q, name, g_game, g_user, o); strcpy(q, o); }
            if (why) { LOG("mod %s not used: %s", name, why); if (!getenv("LEDWARS_SCRIPT")) { char t[MAX_PATH + 100]; _snprintf(t, sizeof t - 1, "The mod %s is not used: %s.", name, why); t[sizeof t - 1] = 0; MessageBoxA(NULL, t, "L.E.D. Wars", MB_ICONWARNING); } continue; }
            strcpy(g_mods[n++], q); LOG("mod: %s", q);
        }
        g_nmods = n;
    }
    LOG("game folder %s, user folder %s", g_game, g_user);
}
static const char *inside(const char *full, const char *dir) { size_t n = strlen(dir); return !_strnicmp(full, dir, n) && full[n] == '\\' ? full + n + 1 : NULL; }

/* The game cuts a chosen file name at its first dot, folders included, so saving in a folder such as "L.E.D._Wars" went astray.
   Dialog results are handed over as "~ledN.map", and file_path turns "~ledN" back into the real name. */
static char g_alias[8][MAX_PATH]; static int g_nalias;
void file_alias(char *path, size_t room) {
    char *b = strrchr(path, '\\'), *s = strrchr(path, '/'), *d, ext[16] = ""; int k = g_nalias++ & 7; if (s > b) b = s; d = strrchr(b ? b : path, '.');
    if (d && (!_stricmp(d, ".map") || !_stricmp(d, ".dat"))) { strcpy(ext, d); *d = 0; }
    strncpy(g_alias[k], path, MAX_PATH - 1); _snprintf(path, room - 1, "~led%d%s", k, *ext ? ext : ".map"); LOG("chosen file %s is %s", path, g_alias[k]);
}

/* mode: 0 read, 1 change an existing file, 2 replace it */
const char *file_path(const char *in, int mode, char *out) {
    char full[MAX_PATH], t[MAX_PATH * 2]; const char *rel, *q = strstr(in, "~led"); int i; DWORD n;
    if (!_stricmp(in, "trace.000")) return strcpy(out, "NUL");     /* a log of the developers: the game empties this file on every turn, 20 times a second, and never reads it */
    if (q && q[4] >= '0' && q[4] < '8' && g_alias[q[4] - '0'][0]) { _snprintf(out, MAX_PATH - 1, "%s%s", g_alias[q[4] - '0'], q + 5); out[MAX_PATH - 1] = 0; return out; }
    { const char *b = strrchr(in, '\\'), *e; b = b ? b + 1 : in; if (!strncmp(b, "WOA-", 4) && (e = strrchr(b, '.')) != NULL && !mode) { char m[64]; _snprintf(m, sizeof m - 1, "%.*s.map", (int)min(e - b, 40), b); m[sizeof m - 1] = 0; large_net(m); return strcpy(out, large_net_file(!_stricmp(e, ".map"))); } }     /* a war for the network, large.c */
    n = GetFullPathNameA(in, MAX_PATH, full, NULL);
    if (!n || n >= MAX_PATH || inside(full, g_user) || !(rel = inside(full, g_game))) return strncpy(out, in, MAX_PATH - 1), out[MAX_PATH - 1] = 0, out;
    _snprintf(t, sizeof t - 1, "%s\\%s", g_user, rel); t[sizeof t - 1] = 0; if (strlen(t) >= MAX_PATH) return strcpy(out, full);
    if (mode) { make_dirs(t); if (mode == 1 && !exists(t) && exists(full)) CopyFileA(full, t, TRUE); return strcpy(out, t); }
    if (exists(t)) return strcpy(out, t);
    for (i = g_nmods; i--;) { _snprintf(t, sizeof t - 1, "%s\\%s", g_mods[i], rel); if (strlen(t) < MAX_PATH && exists(t)) return strcpy(out, t); }
    return strcpy(out, full);
}
FILE *file_open(const char *in) { char b[MAX_PATH]; return fopen(file_path(in, 0, b), "rb"); }
/* The game trusts every count in a map or saved game, so a damaged file crashes it. Walk the records first:
   size, buildings and their lists, units and theirs, overlays, then in saved games the fog. */
int save_ok(const char *map) {
    FILE *f = file_open(map); u8 *d, *p, *e; long len; s32 w, h, n, i, ok = 0; u32 mark; if (!f) return 0;
    fseek(f, 0, SEEK_END); len = ftell(f); rewind(f); if (len < 8 || len > 1 << 24 || !(d = malloc(len))) { fclose(f); return 0; }
    len = (long)fread(d, 1, len, f); fclose(f); p = d; e = d + len;
#define NEED(k) if ((s64)(e - p) < (s64)(k)) goto out
#define NUM(v, max) NEED(4); memcpy(&v, p, 4); p += 4; if (v < 0 || v > (max)) goto out
#define LIST(at, v) { s16 k_; memcpy(&k_, at, 2); if (k_ < 0 || k_ > 256) goto out; v = k_; }
    NUM(w, 1024); NUM(h, 1024); if (!w || !h) goto out; NEED(w * h * 8); p += w * h * 8;
    NUM(n, 4096); for (i = 0; i < n; i++) { int a, b, c, x, y; NEED(0x114); LIST(p + 0x7a, a) LIST(p + 0x98, b) LIST(p + 0xbc, c) LIST(p + 0xc2, x) y = 2 * (2 * a + b + c + x); p += 0x114; NEED(y); p += y; }
    NUM(n, 4096); for (i = 0; i < n; i++) { int a, b, c; NEED(0x266); LIST(p + 0x1fe, a) LIST(p + 0x1f6, b) p += 0x266; NEED(2 * (a + b) + 0x4c); p += 2 * (a + b); LIST(p + 0xa, c) p += 0x4c; NEED(2 * c); p += 2 * c; }
    if (e - p >= 4) { NUM(n, 256); if (e - p >= 4 && (memcpy(&mark, p, 4), mark == 0xabcdef00u)) { p += 4; NEED(16 * n); p += 16 * n; } else { NEED(12 * n); p += 12 * n; } }
    if (e - p >= 4 && (memcpy(&mark, p, 4), mark == 0xbabababau)) { NEED(4 + w * h); }
    ok = 1;
out:
    free(d); return ok;
#undef NEED
#undef NUM
#undef LIST
}
int file_delete(const char *in) { char b[MAX_PATH], u[MAX_PATH]; const char *p = file_path(in, 0, b), *f; GetFullPathNameA(p, MAX_PATH, u, NULL); f = inside(u, g_game); if (f && !inside(u, g_user)) { LOG("kept game file %s", u); SetLastError(ERROR_ACCESS_DENIED); return 0; } return DeleteFileA(p); }
