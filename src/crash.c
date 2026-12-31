/* Crash reports. When the game fails, a text file goes into <user folder>\crashes. It is written by a thread of its own that only waits for
   this, so it also works when the failed thread has no stack left. Nothing is ever sent from here: the launcher can open a report as an issue
   on GitHub, and only the player can submit it. Folder names, file names chosen by the player, names of the PC and its user, and network
   addresses are taken out before anything is written. */
#include "settings.h"
#include "crash.h"
#include <signal.h>
#include <dbghelp.h>
#ifndef LEDWARS_VERSION
#define LEDWARS_VERSION "unknown"
#endif
#define FIRST 30
#define LAST 60
#define WIDE 240
static char g_first[FIRST][WIDE], g_last[LAST][WIDE]; static volatile LONG g_lines; static char g_who[2][64];
static HANDLE g_go, g_written, g_ask, g_asked; static volatile LONG g_busy; static DWORD g_worker, g_started;
static struct { Cpu *c; const char *why; u32 at; EXCEPTION_RECORD rec; CONTEXT ctx; int hasrec; DWORD thread; } g_bad;
static char g_path[MAX_PATH], g_exedir[MAX_PATH]; static const char *g_specs = "";
void crash_specs(const char *lines) { g_specs = lines; }

/* ---- what may be in a report ---- */
static void hide_word(char *s, const char *w) {      /* without regard to case, whole words only */
    size_t n = strlen(w); char *p; if (n < 3) return;
    for (p = s; *p; p++) if (!_strnicmp(p, w, n) && (p == s || !isalnum((u8)p[-1])) && !isalnum((u8)p[n])) memset(p, '*', n);
}
void crash_clean(char *s) {
    static const char *const drop[] = {"chosen file", "file dialog", "mod: ", "mod ", "zip: ", "kept game file", "cannot write", "cannot replace", "open folder"}; char *p, *q; int i;
    for (i = 0; i < (int)(sizeof drop / sizeof *drop); i++) if (!strncmp(s, drop[i], strlen(drop[i]))) { strcpy(s + strlen(drop[i]), " <hidden>"); return; }
    for (p = s; *p; p++) if ((isalpha((u8)*p) && p[1] == ':' && (p[2] == '\\' || p[2] == '/') && (p == s || !isalnum((u8)p[-1]))) || (*p == '\\' && p[1] == '\\')) { strcpy(p, "<path>"); break; }     /* a path may hold blanks: the rest of the line goes */
    for (p = s; *p; p++) if (isdigit((u8)*p) && (p == s || (!isalnum((u8)p[-1]) && p[-1] != '.'))) {      /* 1.2.3.4 */
        for (i = 0, q = p; isdigit((u8)*q); ) { while (isdigit((u8)*q)) q++; if (++i < 4 && *q == '.' && isdigit((u8)q[1])) q++; else break; }
        if (i == 4) memset(p, '*', q - p); p = q - 1;
    }
    for (i = 0; i < 2; i++) hide_word(s, g_who[i]);
}
void crash_line(const char *text) {                   /* every line of the log passes here; the start and the end of it are kept */
    LONG n = InterlockedIncrement(&g_lines) - 1; char *d = n < FIRST ? g_first[n] : g_last[n % LAST], b[WIDE + 8]; strncpy(b, text, WIDE - 12); b[WIDE - 12] = 0; crash_clean(b); strcpy(d, b);
}

/* ---- writing. No allocation: the failed thread may hold the lock of the heap ---- */
static HANDLE g_f; static char g_b[4096];
static void out(const char *fmt, ...) { va_list ap; DWORD w; int n; va_start(ap, fmt); n = _vsnprintf(g_b, sizeof g_b - 1, fmt, ap); va_end(ap); if (n < 0) n = sizeof g_b - 1; WriteFile(g_f, g_b, n, &w, NULL); }
static u32 build_id(void) { u8 *m = (u8 *)GetModuleHandleA(NULL); return ((IMAGE_NT_HEADERS *)(m + ((IMAGE_DOS_HEADER *)m)->e_lfanew))->FileHeader.TimeDateStamp; }
static BOOL (WINAPI *p_sym)(HANDLE, DWORD64, PDWORD64, PSYMBOL_INFO); static int g_syms;
static void symbols(void) {                           /* names of functions, if ledwars.pdb lies next to the program; looks nowhere else */
    HMODULE d = LoadLibraryExA("dbghelp.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32); BOOL (WINAPI *init)(HANDLE, PCSTR, BOOL); DWORD64 (WINAPI *load)(HANDLE, HANDLE, PCSTR, PCSTR, DWORD64, DWORD, PMODLOAD_DATA, DWORD); DWORD (WINAPI *opt)(DWORD); char self[MAX_PATH]; if (!d) return;
    init = (void *)GetProcAddress(d, "SymInitialize"); load = (void *)GetProcAddress(d, "SymLoadModuleEx"); opt = (void *)GetProcAddress(d, "SymSetOptions"); p_sym = (void *)GetProcAddress(d, "SymFromAddr"); if (!init || !load || !opt || !p_sym) return;
    opt(SYMOPT_UNDNAME | SYMOPT_FAIL_CRITICAL_ERRORS | SYMOPT_IGNORE_NT_SYMPATH); GetModuleFileNameA(NULL, self, MAX_PATH); if (!init(GetCurrentProcess(), g_exedir, FALSE)) return; g_syms = load(GetCurrentProcess(), NULL, self, NULL, (DWORD64)GetModuleHandleA(NULL), 0, NULL, 0) != 0;
}
static void frame(int i, DWORD64 pc) {
    HMODULE m = NULL; char f[MAX_PATH], *n; static union { SYMBOL_INFO s; char room[sizeof(SYMBOL_INFO) + 128]; } y; DWORD64 off = 0;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)pc, &m); if (!m || !GetModuleFileNameA(m, f, MAX_PATH)) { out("  %2d unknown %016llx\r\n", i, pc); return; } n = strrchr(f, '\\'); n = n ? n + 1 : f;
    memset(&y, 0, sizeof y); y.s.SizeOfStruct = sizeof(SYMBOL_INFO); y.s.MaxNameLen = 120;
    if (g_syms && m == GetModuleHandleA(NULL) && p_sym(GetCurrentProcess(), pc - (i ? 1 : 0), &off, &y.s)) out("  %2d %s+%llx %s+%llx\r\n", i, n, pc - (DWORD64)m, y.s.Name, off + (i ? 1 : 0)); else out("  %2d %s+%llx\r\n", i, n, pc - (DWORD64)m);
}
static void stack(void) {
    static CONTEXT x; int i; x = g_bad.ctx;
    __try {
        for (i = 0; i < 40 && x.Rip; i++) {
            DWORD64 base, est; void *hd; PRUNTIME_FUNCTION f; frame(i, x.Rip); f = RtlLookupFunctionEntry(x.Rip, &base, NULL);
            if (!f) { x.Rip = *(DWORD64 *)x.Rsp; x.Rsp += 8; } else RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, x.Rip, f, &x, &hd, &est, NULL);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { out("  (the stack is damaged below this)\r\n"); }
}
static void write_report(void) {
    SYSTEMTIME t; OSVERSIONINFOW v = {sizeof v}; LONG (WINAPI *ver)(OSVERSIONINFOW *) = (void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetVersion"); MEMORYSTATUSEX mem = {sizeof mem}; Cpu *c = g_bad.c; int i, n; char d[MAX_PATH]; LONG lines = g_lines;
    if (*user_dir()) _snprintf(d, MAX_PATH - 1, "%s\\crashes", user_dir()); else _snprintf(d, MAX_PATH - 1, "%s\\userdata", g_exedir); d[MAX_PATH - 1] = 0; if (!*user_dir()) { CreateDirectoryA(d, NULL); strncat(d, "\\crashes", MAX_PATH - 1 - strlen(d)); } CreateDirectoryA(d, NULL);
    GetLocalTime(&t); g_f = INVALID_HANDLE_VALUE;
    for (i = 0; i < 20 && g_f == INVALID_HANDLE_VALUE; i++) { n = _snprintf(g_path, MAX_PATH - 1, "%s\\crash-%04d%02d%02d-%02d%02d%02d%s%.0d.txt", d, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, i ? "-" : "", i); if (n < 0) break; g_f = CreateFileA(g_path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_NEW, 0, NULL); if (g_f == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS) break; }
    if (g_f == INVALID_HANDLE_VALUE) { g_path[0] = 0; return; }
    if (ver) ver(&v); GlobalMemoryStatusEx(&mem);
    out("L.E.D. Wars remaster, crash report\r\nWhat: %s at %08X\r\nProgram: version %s, build %08x\r\nWhen: %04d-%02d-%02d %02d:%02d, %lu seconds after the start\r\n", g_bad.why, g_bad.at, LEDWARS_VERSION, build_id(), t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, (GetTickCount() - g_started) / 1000);
    out("%sWindows: %s%lu.%lu.%lu\r\nMemory: %llu GB, %llu GB free\r\n", g_specs, v.dwMajorVersion != 10 ? "" : v.dwBuildNumber >= 22000 ? "11, " : "10, ", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber, (mem.ullTotalPhys + (1 << 29)) >> 30, mem.ullAvailPhys >> 30);
    if (g_mem) __try { out("Game: mission %d, step %u, %s, %s, %d units, %d buildings, picture %d wide\r\n", (int)M32(0x45881c), M32(0x4585cc), M32(0x458778) ? "briefing" : M32(0x45856c) ? "playing" : "menus", M32(0x4587d4) ? "network" : "single player", (int)M32(0x4585fc), (int)M32(0x4586bc), g_w); } __except (EXCEPTION_EXECUTE_HANDLER) { }
    for (n = i = 0; i < S_COUNT; i++) if (g_set[i] != g_defs[i].def) out("%s%s=%d", n++ ? ", " : "Settings changed: ", g_defs[i].name, g_set[i]); out(n ? "\r\n" : "Settings changed: none\r\n");
    if (g_bad.hasrec) { ULONG_PTR *a = g_bad.rec.ExceptionInformation; out("Exception: %08lx", g_bad.rec.ExceptionCode); if (g_bad.rec.NumberParameters > 1) out(", %s %016llx", a[0] == 0 ? "reading" : a[0] == 1 ? "writing" : "running", (unsigned long long)a[1]); out("\r\n"); }
    if (c) { out("Registers: eax=%08x ebx=%08x ecx=%08x edx=%08x esi=%08x edi=%08x ebp=%08x esp=%08x\r\n", EAX, EBX, ECX, EDX, ESI, EDI, EBP, ESP); out("Recent functions, oldest first:"); for (i = 24; i > 0; i--) out(" %08x", c->trail[(c->ntrail - i) & 63]); out("\r\n"); } else out("The game's own code was not running on this thread.\r\n");
    FlushFileBuffers(g_f); out("Stack:\r\n"); symbols(); stack();
    out("Log:\r\n"); for (i = 0; i < min(lines, FIRST); i++) out("  %s\r\n", g_first[i]); if (lines > FIRST + LAST) out("  ... %ld lines left out\r\n", lines - FIRST - LAST);
    for (i = max(FIRST, lines - LAST); i < lines; i++) out("  %s\r\n", g_last[i % LAST]); CloseHandle(g_f);
}
static void ask(void) {
    char b[MAX_PATH + 400], l[MAX_PATH + 40]; int have; ClipCursor(NULL); _snprintf(l, sizeof l - 1, "%s\\ledwars-launcher.exe", g_exedir); l[sizeof l - 1] = 0; have = *g_path && GetFileAttributesA(l) != INVALID_FILE_ATTRIBUTES;
    _snprintf(b, sizeof b - 1, "L.E.D. Wars hit an internal error and has to close.\n\n%s at %08X\n\n%s%s%s", g_bad.why, g_bad.at, *g_path ? "A crash report was saved on this PC. Nothing was sent.\n\n" : "The crash report could not be saved. Details are in ledwars.log.", *g_path ? g_path : "", have ? "\n\nOpen the launcher to read the report, or to send it to the developers?" : ""); b[sizeof b - 1] = 0;
    if (MessageBoxA(NULL, b, "L.E.D. Wars", (have ? MB_YESNO : MB_OK) | MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND) == IDYES) {
        STARTUPINFOA si = {sizeof si}; PROCESS_INFORMATION pi; char cmd[MAX_PATH + 60]; _snprintf(cmd, sizeof cmd - 1, "\"%s\" --crashes", l); cmd[sizeof cmd - 1] = 0; if (CreateProcessA(l, cmd, NULL, NULL, FALSE, 0, NULL, g_exedir, &si, &pi)) { AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    }
}
static DWORD WINAPI worker(void *p) {
    (void)p; WaitForSingleObject(g_go, INFINITE); __try { write_report(); } __except (EXCEPTION_EXECUTE_HANDLER) { }
    SetEvent(g_written); WaitForSingleObject(g_ask, INFINITE); ask(); SetEvent(g_asked); return 0;
}
void crash_report(Cpu *c, const char *why, u32 at, EXCEPTION_POINTERS *e) {
    int box = !g_test || getenv("LEDWARS_CRASHBOX") != NULL; DWORD me = GetCurrentThreadId();
    if (me == g_worker || (InterlockedExchange(&g_busy, 1) && g_bad.thread == me)) TerminateProcess(GetCurrentProcess(), 70);     /* it failed again while reporting */
    if (g_bad.thread) Sleep(INFINITE); g_bad.thread = me;                                       /* another thread is already reporting and will end the program */
    g_bad.c = c; g_bad.why = why; g_bad.at = at; if (e) { g_bad.rec = *e->ExceptionRecord; g_bad.ctx = *e->ContextRecord; g_bad.hasrec = 1; } else RtlCaptureContext(&g_bad.ctx);
    if (g_worker) { SetEvent(g_go); if (WaitForSingleObject(g_written, 15000) != WAIT_OBJECT_0) box = 0; }
    LOG("FATAL %s at %08x, report %s", why, at, *g_path ? g_path : "not written");
    if (box && g_worker) {
        if (g_hwnd && GetWindowThreadProcessId(g_hwnd, NULL) == me) { SetWindowLongPtrA(g_hwnd, GWLP_WNDPROC, (LONG_PTR)DefWindowProcA); ShowWindow(g_hwnd, SW_HIDE); }     /* the message must not hide behind a full screen */
        SetEvent(g_ask); WaitForSingleObject(g_asked, INFINITE);
    }
    TerminateProcess(GetCurrentProcess(), 70);
}
static LONG WINAPI on_crash(EXCEPTION_POINTERS *e) {
    EXCEPTION_RECORD *r = e->ExceptionRecord; ULONG_PTR a = r->NumberParameters > 1 ? r->ExceptionInformation[1] : 0, g = a - (ULONG_PTR)g_mem; int in = g_mem && g < 0x100000000ull;
    crash_report(cur_cpu(), r->ExceptionCode == EXCEPTION_STACK_OVERFLOW ? "stack overflow" : r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION ? "unexpected error" : in ? "memory access error in the game" : "memory access error in the remaster", in ? (u32)g : (u32)a, e); return EXCEPTION_EXECUTE_HANDLER;
}
static void on_abort(int s) { (void)s; crash_report(cur_cpu(), "abort", 0, NULL); }
static void on_param(const wchar_t *a, const wchar_t *b, const wchar_t *c, unsigned d, uintptr_t e) { (void)a; (void)b; (void)c; (void)d; (void)e; crash_report(cur_cpu(), "invalid parameter", 0, NULL); }
static void on_pure(void) { crash_report(cur_cpu(), "invalid call", 0, NULL); }
void crash_thread(void) { ULONG n = 64 << 10; SetThreadStackGuarantee(&n); }     /* room to report a stack overflow */
void crash_init(void) {
    char *p; DWORD n; GetModuleFileNameA(NULL, g_exedir, MAX_PATH); if ((p = strrchr(g_exedir, '\\')) != NULL) *p = 0; g_started = GetTickCount();
    n = sizeof g_who[0]; GetEnvironmentVariableA("USERNAME", g_who[0], n); n = sizeof g_who[1]; GetComputerNameA(g_who[1], &n);
    g_go = CreateEventA(NULL, TRUE, FALSE, NULL); g_written = CreateEventA(NULL, TRUE, FALSE, NULL); g_ask = CreateEventA(NULL, TRUE, FALSE, NULL); g_asked = CreateEventA(NULL, TRUE, FALSE, NULL);
    CloseHandle(CreateThread(NULL, 0x40000, worker, NULL, 0, &g_worker)); crash_thread(); SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    SetUnhandledExceptionFilter(on_crash); _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT); signal(SIGABRT, on_abort); _set_invalid_parameter_handler(on_param); _set_purecall_handler(on_pure);
}
static int by_name(const void *a, const void *b) { return -strcmp(a, b); }
void crash_tidy(void) {                               /* keeps the newest 20 reports */
    static char n[200][40]; char q[MAX_PATH]; WIN32_FIND_DATAA f; HANDLE h; int k = 0, i; _snprintf(q, MAX_PATH - 1, "%s\\crashes\\crash-????????-??????*.txt", user_dir()); q[MAX_PATH - 1] = 0; if ((h = FindFirstFileA(q, &f)) == INVALID_HANDLE_VALUE) return;
    do if (k < 200 && strlen(f.cFileName) < 40 && !(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) strcpy(n[k++], f.cFileName); while (FindNextFileA(h, &f)); FindClose(h); qsort(n, k, 40, by_name);
    for (i = 20; i < k; i++) { _snprintf(q, MAX_PATH - 1, "%s\\crashes\\%s", user_dir(), n[i]); DeleteFileA(q); }
}

/* ---- test aid: the script line "crash N" fails in one of these ways ---- */
static DWORD WINAPI other(void *p) { *(volatile int *)p = 1; return 0; }
#pragma warning(disable: 4717)
static int deep(volatile char *p) { volatile char b[4000]; b[0] = *p; return deep(b) + b[1]; }
void crash_test(int kind) {
    char z = 0; Cpu *c = cur_cpu(); LOG("crash test %d for %s at 192.168.1.77 in %s", kind, g_who[0], g_exedir); LOG("chosen file my secret plan is C:\\Us" "ers\\someone\\x.map");
    switch (kind) {
    case 1: *(volatile int *)16 = 1; break; case 2: M32(0xE0000000u) = 1; break; case 3: call_ind(c, 0x12345678); break; case 4: deep(&z); break; case 5: abort(); case 6: CreateThread(NULL, 0, other, NULL, 0, NULL); Sleep(20000); break;
    case 7: printf(NULL); break; case 8: PostMessageA(g_hwnd, WM_APP + 77, 0, 0); break;
    }
}
