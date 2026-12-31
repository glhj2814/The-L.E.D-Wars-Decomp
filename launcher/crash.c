/* Crash reports: the list, and the address that opens one as a filled-in issue on GitHub. The launcher itself sends nothing. */
#include "launcher.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define URLMAX 4000                                   /* the sign-in page of GitHub encodes the address once more, and 8000 is its limit */

static int newest(const void *a, const void *b) { return -wcscmp(a, b); }
static int name_ok(const wchar_t *n) {                /* crash-YYYYMMDD-HHMMSS.txt, with -N before the dot for a second one in that second */
    int i; for (i = 0; i < 21; i++) if (i < 6 ? n[i] != L"crash-"[i] : i == 14 ? n[i] != L'-' : (n[i] < L'0' || n[i] > L'9')) return 0;
    n += 21; if (*n == L'-') for (n++; *n >= L'0' && *n <= L'9'; n++) ; return !wcscmp(n, L".txt");
}
int crash_list(Crash *c, int max) {
    wchar_t dir[PATHN], q[PATHN]; WIN32_FIND_DATAW f; HANDLE h; int n = 0; join(dir, g_userdir, L"crashes"); join(q, dir, L"crash-*.txt"); if ((h = FindFirstFileW(q, &f)) == INVALID_HANDLE_VALUE) return 0;
    do if (n < max && !(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && wcslen(f.cFileName) < 40 && name_ok(f.cFileName)) wcscpy(c[n++].name, f.cFileName); while (FindNextFileW(h, &f)); FindClose(h);
    qsort(c, n, sizeof *c, newest); return n;
}
void crash_path(const Crash *c, wchar_t *out) { wchar_t d[PATHN]; join(d, g_userdir, L"crashes"); join(out, d, c->name); }
char *crash_text(const Crash *c) {                    /* free() it; carriage returns are gone */
    wchar_t p[PATHN]; FILE *f; char *b, *s, *d; size_t n; crash_path(c, p); if (!(f = _wfopen(p, L"rb"))) return NULL;
    b = malloc(65537); n = b ? fread(b, 1, 65536, f) : 0; fclose(f); if (!b) return NULL; b[n] = 0; for (s = d = b; s < b + n; s++) if (*s != '\r') *d++ = *s && ((unsigned char)*s >= 32 || *s == '\n') && (unsigned char)*s < 127 ? *s : ' '; *d = 0; return b;
}
void crash_what(const char *text, char *out, int room) {
    const char *p = strstr(text, "\nWhat: "), *e; int n; *out = 0; if (!p) return; p += 7; e = strchr(p, '\n'); n = e ? (int)(e - p) : (int)strlen(p); if (n >= room) n = room - 1; memcpy(out, p, n); out[n] = 0;
}
static int put(char *u, int at, const char *s, int n) { static const char hex[] = "0123456789ABCDEF"; int i; for (i = 0; i < n; i++) { unsigned char c = s[i]; if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || strchr("-_.~", c)) u[at++] = c; else if (c == ' ') u[at++] = '+'; else { u[at++] = '%'; u[at++] = hex[c >> 4]; u[at++] = hex[c & 15]; } } u[at] = 0; return at; }
static int cost(const char *s, const char *e) { int n = 0; for (; s < e; s++) n += isalnum((unsigned char)*s) || strchr("-_.~ ", *s) ? 1 : 3; return n; }
#define PUT(s) at = put(u, at, s, (int)strlen(s))
int crash_url(const char *text, wchar_t *out, int room) {     /* the whole report if it fits, otherwise its first part and the newest lines of the log */
    static char u[URLMAX * 4 + 1000]; char what[120], ver[80] = "", title[260]; const char *log = strstr(text, "\nLog:\n"), *p, *e, *end = text + strlen(text), *from; int at, left, i;
    if (!*LEDWARS_REPO) return 0; crash_what(text, what, sizeof what); if ((p = strstr(text, "\nProgram: ")) != NULL) sscanf(p + 10, "%79[^\n]", ver);
    _snprintf(title, sizeof title - 1, "Crash: %s (%s)", *what ? what : "unknown", ver); title[sizeof title - 1] = 0;
    at = _snprintf(u, 400, "https://github.com/%s/issues/new?title=", LEDWARS_REPO); PUT(title); at += sprintf(u + at, "&body="); PUT("What were you doing when it happened?\n\n\n\nYour PC: if the report below lacks any of them, add your processor, graphics card, memory and Windows version.\n\n\n\nReport written by the game:\n```\n");
    left = URLMAX - at - 60; if (!log) log = end; else log++;
    for (p = text; p < log; p = e) { e = strchr(p, '\n'); e = e ? e + 1 : end; if (cost(p, e) > left) { PUT("(cut)\n"); break; } left -= cost(p, e); at = put(u, at, p, (int)(e - p)); }
    if (p >= log && log < end) {
        e = strchr(log, '\n') + 1; left -= cost(log, e) + 40; for (from = end; from > e; from = p) { for (p = from - 1; p > e && p[-1] != '\n'; p--) ; if (cost(p, from) > left) break; left -= cost(p, from); }
        at = put(u, at, log, (int)(e - log)); if (from > e) PUT("  (earlier lines cut)\n"); at = put(u, at, from, (int)(end - from));
    }
    PUT("```\n"); if (at >= room) return 0; for (i = 0; i <= at; i++) out[i] = (unsigned char)u[i]; return 1;
}
/* Windows may refuse to open an address longer than about 2000 characters, so a small page beside the reports leads there. The address holds
   nothing but letters, digits and -_.~%+=&?:/ and needs no other quoting than &. */
int crash_page(const wchar_t *url, wchar_t *page) {
    wchar_t d[PATHN]; FILE *f; const wchar_t *p; int bad; join(d, g_userdir, L"crashes"); join(page, d, L"open-on-github.html"); if (!(f = _wfopen(page, L"w"))) return 0;
    fprintf(f, "<!doctype html><meta charset=utf-8><title>L.E.D. Wars crash report</title><body style=\"font:16px sans-serif;margin:3em\"><p>Opening the crash report on GitHub. <a id=a href=\"");
    for (p = url; *p; p++) if (*p == L'&') fputs("&amp;", f); else fputc((char)*p, f); fprintf(f, "\">Continue to GitHub</a></p><script>location.replace(document.getElementById('a').href)</script>\n"); bad = ferror(f); return !fclose(f) && !bad;
}
int clip_text(HWND w, const char *s) {                /* the full report, to paste if the player wants to */
    size_t n = 0; const char *p; char *d; HGLOBAL g; for (p = s; *p; p++) n += *p == '\n' ? 2 : 1; if (!(g = GlobalAlloc(GMEM_MOVEABLE, n + 1))) return 0; d = GlobalLock(g); for (p = s; *p; p++) { if (*p == '\n') *d++ = '\r'; *d++ = *p; } *d = 0; GlobalUnlock(g);
    if (!OpenClipboard(w)) { GlobalFree(g); return 0; } EmptyClipboard(); if (!SetClipboardData(CF_TEXT, g)) { CloseClipboard(); GlobalFree(g); return 0; } CloseClipboard(); return 1;
}
