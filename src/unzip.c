/* Mods as .zip files. A zip is unpacked once into <user folder>\modcache and used from there like a mod folder.
   A zip comes from a stranger: names that leave the folder, programs, damaged data and absurd sizes are refused. */
#include "host.h"
#include "unzip.h"
#define MAXFILES 20000
#define MAXBYTES (1u << 30)                           /* all files together */
typedef struct { const u8 *p, *e; u8 *o; size_t n, room; u32 bits; int nb, bad; } In;
static int bits(In *s, int k) { u32 v; while (s->nb < k) { if (s->p >= s->e) { s->bad = 1; return 0; } s->bits |= (u32)*s->p++ << s->nb; s->nb += 8; } v = s->bits & ((1u << k) - 1); s->bits >>= k; s->nb -= k; return (int)v; }
typedef struct { s16 count[16], sym[288]; } Huff;
static int huff(Huff *h, const u8 *len, int n) {      /* < 0: more codes than fit */
    s16 at[16]; int i, left = 1; memset(h->count, 0, sizeof h->count); for (i = 0; i < n; i++) h->count[len[i]]++;
    for (i = 1; i < 16; i++) { left = left * 2 - h->count[i]; if (left < 0) return -1; }
    for (at[1] = 0, i = 1; i < 15; i++) at[i + 1] = at[i] + h->count[i]; for (i = 0; i < n; i++) if (len[i]) h->sym[at[len[i]]++] = (s16)i; return left;
}
static int sym(In *s, const Huff *h) { int code = 0, first = 0, at = 0, l; for (l = 1; l < 16; l++) { code |= bits(s, 1); if (s->bad) return -1; if (code - h->count[l] < first) return h->sym[at + code - first]; at += h->count[l]; first = (first + h->count[l]) << 1; code <<= 1; } s->bad = 1; return -1; }
static int codes(In *s, const Huff *l, const Huff *d) {
    static const s16 lb[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258}, lx[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
    static const u16 db[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577}; static const s16 dx[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
    for (;;) {
        int c = sym(s, l), n; size_t back; if (c < 0) return 0; if (c == 256) return 1;
        if (c < 256) { if (s->n >= s->room) return 0; s->o[s->n++] = (u8)c; continue; }
        if ((c -= 257) >= 29) return 0; n = lb[c] + bits(s, lx[c]); c = sym(s, d); if (c < 0 || c >= 30) return 0; back = db[c] + bits(s, dx[c]);
        if (s->bad || back > s->n || (size_t)n > s->room - s->n) return 0; while (n--) { s->o[s->n] = s->o[s->n - back]; s->n++; }
    }
}
static int inflate_(const u8 *in, size_t nin, u8 *out, size_t nout) {
    In s = {in, in + nin, out, 0, nout}; int last, type, i; static const u8 order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15}; u8 len[320]; Huff l, d;
    do {
        last = bits(&s, 1); type = bits(&s, 2); if (s.bad) return 0;
        if (type == 0) { u32 n; s.nb = 0; s.bits = 0; if (s.e - s.p < 4) return 0; n = s.p[0] | s.p[1] << 8; if ((n ^ 0xffff) != (u32)(s.p[2] | s.p[3] << 8)) return 0; s.p += 4; if ((size_t)(s.e - s.p) < n || n > s.room - s.n) return 0; memcpy(s.o + s.n, s.p, n); s.p += n; s.n += n; continue; }
        if (type == 3) return 0;
        if (type == 1) { for (i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8; huff(&l, len, 288); for (i = 0; i < 30; i++) len[i] = 5; huff(&d, len, 30); }
        else {
            int nl = bits(&s, 5) + 257, nd = bits(&s, 5) + 1, nc = bits(&s, 4) + 4, r; if (s.bad || nl > 286 || nd > 30) return 0; memset(len, 0, sizeof len);
            for (i = 0; i < nc; i++) len[order[i]] = (u8)bits(&s, 3); if (huff(&l, len, 19) != 0) return 0;
            { u8 t[320]; for (i = 0; i < nl + nd;) { int c = sym(&s, &l), v = 0; if (c < 0) return 0; if (c < 16) { t[i++] = (u8)c; continue; } if (c == 16) { if (!i) return 0; v = t[i - 1]; r = 3 + bits(&s, 2); } else r = c == 17 ? 3 + bits(&s, 3) : 11 + bits(&s, 7); if (i + r > nl + nd) return 0; while (r--) t[i++] = (u8)v; }
              if (!t[256]) return 0; r = huff(&l, t, nl); if (r < 0 || (r > 0 && nl - l.count[0] != 1)) return 0; r = huff(&d, t + nl, nd); if (r < 0 || (r > 0 && nd - d.count[0] != 1)) return 0; }
        }
        if (!codes(&s, &l, &d)) return 0;
    } while (!last);
    return !s.bad && s.n == nout;
}
int unpack_raw(const u8 *in, u32 nin, u8 *out, u32 nout) { return inflate_(in, nin, out, nout); }     /* the great maps, large.c */
static u32 crc(const u8 *p, size_t n) { static u32 t[256]; u32 c, i, k; if (!t[1]) for (i = 0; i < 256; i++) { for (c = i, k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xedb88320u : c >> 1; t[i] = c; } for (c = ~0u; n--; p++) c = t[(c ^ *p) & 255] ^ c >> 8; return ~c; }
#define R2(p) ((u32)((p)[0] | (p)[1] << 8))
#define R4(p) (R2(p) | R2((p) + 2) << 16)

static int name_ok(char *n) {                         /* turns / into \; 0: not a plain file inside the folder */
    static const char *const bad[] = {".exe", ".dll", ".com", ".bat", ".cmd", ".scr", ".pif", ".ps1", ".vbs", ".js", ".lnk", ".msi", ".ini"};
    static const char *const dev[] = {"con", "prn", "aux", "nul", "com", "lpt"}; char *p, *q; size_t k; int i;
    for (p = n; *p; p++) { if (*p == '/') *p = '\\'; if ((u8)*p < 32 || (u8)*p > 126 || strchr(":*?\"<>|", *p)) return 0; }
    for (p = n;; p = q + 1) {
        q = strchr(p, '\\'); k = q ? (size_t)(q - p) : strlen(p); if (!k || p[k - 1] == '.' || p[k - 1] == ' ') return 0;     /* also "." and ".." */
        for (i = 0; i < 6; i++) { size_t d = i < 4 ? 3 : 4; if (!_strnicmp(p, dev[i], 3) && (i < 4 || (p[3] >= '0' && p[3] <= '9')) && (k == d || (k > d && p[d] == '.'))) return 0; }
        if (!q) break;
    }
    for (q = strrchr(p, '.'), i = 0; q && i < (int)(sizeof bad / sizeof *bad); i++) if (!_stricmp(q, bad[i])) return 0; return 1;
}
static int write_file(const char *dir, const char *rel, const u8 *d, size_t n) {
    char b[MAX_PATH], *p; FILE *f; int ok; if (strlen(dir) + strlen(rel) + 2 > MAX_PATH) return 0; sprintf(b, "%s\\%s", dir, rel);
    for (p = b + strlen(dir) + 1; *p; p++) if (*p == '\\') { *p = 0; CreateDirectoryA(b, NULL); *p = '\\'; }
    if (!(f = fopen(b, "wb"))) return 0; ok = fwrite(d, 1, n, f) == n; return !fclose(f) && ok;
}
static void remove_tree(const char *dir) {            /* only ever called on folders inside modcache; links are removed, not followed */
    char q[MAX_PATH]; WIN32_FIND_DATAA f; HANDLE h; if (strlen(dir) + 3 > MAX_PATH) return; sprintf(q, "%s\\*", dir); h = FindFirstFileA(q, &f);
    if (h != INVALID_HANDLE_VALUE) { do { if (!strcmp(f.cFileName, ".") || !strcmp(f.cFileName, "..") || strlen(dir) + strlen(f.cFileName) + 2 > MAX_PATH) continue; sprintf(q, "%s\\%s", dir, f.cFileName);
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileA(q); else if (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) RemoveDirectoryA(q); else remove_tree(q); } while (FindNextFileA(h, &f)); FindClose(h); }
    RemoveDirectoryA(dir);
}
static const char *unpack(const u8 *z, size_t n, const char *game, const char *dir) {     /* what is wrong, or NULL */
    const u8 *e, *c, *end; u32 i, cnt, total = 0, done = 0; size_t strip = 0; char top[256] = "", name[256], t[MAX_PATH]; int pass, same = 1;
    if (n < 22) return "it is not a zip file"; for (e = z + n - 22; R4(e) != 0x06054b50; e--) if (e == z || z + n - e > 65557) return "it is not a zip file";
    cnt = R2(e + 10); if (R2(e + 8) != cnt || cnt == 0xffff || cnt > MAXFILES) return "it has too many files or parts"; if (R4(e + 16) > (size_t)(e - z) || R4(e + 12) > (size_t)(e - z) - R4(e + 16)) return "its list of files is damaged"; end = z + R4(e + 16) + R4(e + 12);
    for (pass = 0; pass < 2; pass++) {
        for (i = 0, c = z + R4(e + 16); i < cnt; i++) {
            u32 how, sum, in, out, nl, at; const u8 *h; u8 *b; char *s; int ok; if (end - c < 46 || R4(c) != 0x02014b50 || (size_t)(end - c) < 46 + R2(c + 28) + R2(c + 30) + R2(c + 32)) return "its list of files is damaged";
            how = R2(c + 10); sum = R4(c + 16); in = R4(c + 20); out = R4(c + 24); nl = R2(c + 28); at = R4(c + 42); ok = nl && nl < sizeof name; if (ok) { memcpy(name, c + 46, nl); name[nl] = 0; ok = strlen(name) == nl; }
            h = c; c += 46 + nl + R2(c + 30) + R2(c + 32); if (ok && (name[nl - 1] == '/' || name[nl - 1] == '\\')) continue;     /* a folder */
            if (!ok || !name_ok(name)) { if (!pass) LOG("zip: skipped \"%.100s\"", ok ? name : "?"); continue; }
            if (!pass) { s = strchr(name, '\\'); if (!s) same = 0; else { *s = 0; if (!*top) strcpy(top, name); else if (_stricmp(top, name)) same = 0; } continue; }
            if (R2(h + 8) & 1) return "it is protected by a password"; if (how != 0 && how != 8) return "it uses a packing method that is not supported"; if (out > MAXBYTES - total) return "it is too large"; total += out;
            if (at > n - 30 || R4(z + at) != 0x04034b50) return "it is damaged"; at += 30 + R2(z + at + 26) + R2(z + at + 28); if (at > n || in > n - at) return "it is damaged"; if (how == 8 && out / 1100 > in) return "it is damaged";
            if (!(b = malloc(out + 1))) return "there is not enough memory"; ok = how ? inflate_(z + at, in, b, out) : in == out && (memcpy(b, z + at, out), 1); ok = ok && crc(b, out) == sum;
            if (!ok) { free(b); return "it is damaged"; } ok = write_file(dir, name + strip, b, out); free(b); if (!ok) return "a file could not be written"; done++;
        }
        if (!pass && same && *top && strlen(game) + strlen(top) + 2 < MAX_PATH) { DWORD a; sprintf(t, "%s\\%s", game, top); a = GetFileAttributesA(t); if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) strip = strlen(top) + 1; }     /* everything inside one extra folder */
    }
    return done ? NULL : "it holds no files for the game";
}
const char *mod_unzip(const char *zip, const char *name, const char *game, const char *user, char *out) {
    char base[MAX_PATH], tmp[MAX_PATH + 8], q[MAX_PATH]; WIN32_FILE_ATTRIBUTE_DATA a; WIN32_FIND_DATAA f; HANDLE h; u8 *z; FILE *fp; const char *why; size_t n; int tail;
    if (!GetFileAttributesExA(zip, GetFileExInfoStandard, &a)) return "it cannot be read"; if (a.nFileSizeHigh || a.nFileSizeLow > MAXBYTES) return "it is too large"; if (strlen(user) + strlen(name) + 40 > MAX_PATH) return "its path is too long";
    sprintf(base, "%s\\modcache", user); CreateDirectoryA(base, NULL); { u32 k[4] = {a.nFileSizeLow, a.ftLastWriteTime.dwLowDateTime, a.ftLastWriteTime.dwHighDateTime, 1}; sprintf(out, "%s\\%s-%08x", base, name, crc((u8 *)k, sizeof k)); }
    if (GetFileAttributesA(out) != INVALID_FILE_ATTRIBUTES) return NULL;
    sprintf(q, "%s\\%s-*", base, name); tail = (int)strlen(name) + 9; h = FindFirstFileA(q, &f);     /* what an older version of this zip left */
    if (h != INVALID_HANDLE_VALUE) { do { size_t l = strlen(f.cFileName); if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && ((int)l == tail || ((int)l == tail + 4 && !strcmp(f.cFileName + tail, ".tmp"))) && strspn(f.cFileName + tail - 8, "0123456789abcdef") >= 8) { sprintf(q, "%s\\%s", base, f.cFileName); remove_tree(q); } } while (FindNextFileA(h, &f)); FindClose(h); }
    n = a.nFileSizeLow; z = malloc(n + 1); fp = fopen(zip, "rb"); if (!z || !fp || fread(z, 1, n, fp) != n) { free(z); if (fp) fclose(fp); return "it cannot be read"; } fclose(fp);
    sprintf(tmp, "%s.tmp", out); CreateDirectoryA(tmp, NULL); why = unpack(z, n, game, tmp); free(z); if (!why && !MoveFileA(tmp, out)) why = "the unpacked files could not be stored"; if (why) remove_tree(tmp); return why;
}
