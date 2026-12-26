/* Checks the address the launcher makes from a crash report: length, characters, and what is kept of a long report. Needs no game. */
#include "../launcher/launcher.h"
wchar_t g_base[PATHN], g_userdir[PATHN], g_gamedir[PATHN];
void join(wchar_t *o, const wchar_t *a, const wchar_t *b) { _snwprintf(o, PATHN - 1, L"%s\\%s", a, b); }
static int check(const char *name, const char *t, const wchar_t *want) {
    static wchar_t u[8000]; const wchar_t *p; int ok = crash_url(t, u, 8000); for (p = u; ok && *p; p++) if (*p > 126 || (!iswalnum(*p) && !wcschr(L"-_.~%+=&?:/", *p))) ok = 0;
    ok = ok && wcslen(u) <= 4100 && !wcsncmp(u, L"https://github.com/", 19) && (!want || wcsstr(u, want)) && !wcscmp(u + wcslen(u) - 12, L"%60%60%60%0A") ; printf("%s %s, %d characters\n", ok ? "ok  " : "FAIL", name, (int)wcslen(u)); return !ok;
}
int main(void) {
    static char b[70000]; char *p; int i, bad = 0; const char *head = "L.E.D. Wars remaster, crash report\nWhat: a <b> & \"c\" #1 at 00000010\nProgram: version 1.0, build 12345678\n";
    bad += check("short", "L.E.D. Wars remaster, crash report\nWhat: x\nProgram: y\nLog:\n  one\n  two\n", L"two%0A"); bad += check("empty", "", NULL); bad += check("no line ends", "What: ", NULL);
    p = b + sprintf(b, "%sStack:\n   0 ledwars.exe+1 f\nLog:\n", head); for (i = 0; i < 900; i++) p += sprintf(p, "  line %d of a long log, 100%% & more\n", i); bad += check("long log keeps the newest lines", b, L"line+899+of"); bad += check("long log keeps the start", b, L"build+12345678");
    p = b + sprintf(b, "%sStack:\n", head); for (i = 0; i < 900; i++) p += sprintf(p, "  %d ledwars.exe+%x name\n", i, i); sprintf(p, "Log:\n  one\n"); bad += check("long stack is cut", b, L"%28cut%29");
    memset(b, '%', 60000); b[60000] = 0; bad += check("one endless line", b, NULL); printf("failures %d\n", bad); return bad;
}
