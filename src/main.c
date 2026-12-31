/* Loads the player's LED.exe image into guest memory and runs the recompiled code. */
#include "settings.h"
#include "crash.h"
#include "hdsound.h"
#include <stdarg.h>
#include <direct.h>

u8 *g_mem;
int g_test;
static FILE *g_log;
static Fn *g_code; static u32 g_t0, g_t1;           /* direct lookup over the code section */
static HostEntry g_hosts[1024]; static int g_nhosts;
static __declspec(thread) Cpu *t_cpu;
Cpu *cur_cpu(void) { return t_cpu; }

void logf_(const char *fmt, ...) {
    va_list ap; char b[1024]; int n;
    va_start(ap, fmt); n = vsnprintf(b, sizeof b, fmt, ap); va_end(ap); (void)n; crash_line(b);
    if (g_log) { fprintf(g_log, "[%8lu] %s\n", GetTickCount(), b); fflush(g_log); }
}

static void die(Cpu *c, const char *why, u32 at) { crash_report(c, why, at, NULL); }
void trap(Cpu *c, u32 addr, const char *why) { die(c, why, addr); }

u32 host_fn(const char *name, int nargs, HostFn fn) {
    HostEntry *h = &g_hosts[g_nhosts]; h->name = name; h->nargs = nargs; h->fn = fn;
    if (g_nhosts >= 1023) ExitProcess(71);
    return HOST_BASE + 16 * g_nhosts++;
}

void call_ind(Cpu *c, u32 t) {
    if (t >= g_t0 && t < g_t1 && g_code[t - g_t0]) { g_code[t - g_t0](c); return; }
    if (t >= HOST_BASE && t < HOST_BASE + 16 * (u32)g_nhosts) {
        HostEntry *h = &g_hosts[(t - HOST_BASE) / 16]; u32 ret = M32(ESP), sp = ESP, r;
        if (!h->fn) { LOG("missing host function %s, called from %08x", h->name, ret); die(c, h->name, ret); }
        r = h->fn(c, &M32(ESP + 4));
        EAX = r; ESP = sp + 4 + 4 * h->nargs; c->eip = ret; return;
    }
    die(c, "call to unknown code", t);
}

u32 guest_call(u32 addr, int nargs, ...) {
    Cpu *c = t_cpu; Reg save[8]; u32 r, a[16]; int i; va_list ap; u32 eip = c->eip, df = c->df;
    memcpy(save, c->r, sizeof save);
    va_start(ap, nargs); for (i = 0; i < nargs; i++) a[i] = va_arg(ap, u32); va_end(ap);
    ESP = (ESP - 64) & ~3u; c->df = 0;
    for (i = nargs; i--;) PUSH(a[i]);
    PUSH(RETURN_MAGIC); call_ind(c, addr);
    if (c->eip != RETURN_MAGIC) die(c, "unbalanced callback", addr);
    r = EAX; memcpy(c->r, save, sizeof save); c->eip = eip; c->df = df;
    return r;
}

/* ---- guest memory ---- */
static u32 g_brk = 0x01000000; static CRITICAL_SECTION g_hl;
static struct FreeList { u32 head; } g_free[32];
u32 gpages(u32 size) {
    u32 p; size = (size + 0xffff) & ~0xffffu;
    EnterCriticalSection(&g_hl); p = g_brk; g_brk += size + 0x10000; LeaveCriticalSection(&g_hl);     /* unmapped gap after each block */
    if (!VirtualAlloc(MEM(p), size, MEM_COMMIT, PAGE_READWRITE)) return 0;
    return p;
}
static u32 g_small, g_smallend;
u32 galloc(u32 n) {                                  /* power-of-two blocks with a 16-byte header */
    u32 k = 5, p; while ((1u << k) < n + 16) k++;
    if (k >= 20) { p = gpages(n + 16); if (!p) return 0; M32(p) = k; M32(p + 4) = n; return p + 16; }
    EnterCriticalSection(&g_hl);
    p = g_free[k].head;
    if (p) g_free[k].head = M32(p + 8);
    else { if (g_smallend - g_small < (1u << k)) { LeaveCriticalSection(&g_hl); p = gpages(0x200000); EnterCriticalSection(&g_hl); g_small = p; g_smallend = p + 0x200000; } p = g_small; g_small += 1u << k; }
    LeaveCriticalSection(&g_hl);
    memset(MEM(p), 0, 1u << k); M32(p) = k; M32(p + 4) = n; return p + 16;
}
void gfree(u32 p) {
    u32 k; if (!p) return; p -= 16; k = M32(p);
    if (k >= 20) { VirtualFree(MEM(p), (M32(p + 4) + 16 + 0xffff) & ~0xffffu, MEM_DECOMMIT); return; }
    EnterCriticalSection(&g_hl); M32(p + 8) = g_free[k].head; g_free[k].head = p; LeaveCriticalSection(&g_hl);
}
u32 gsize(u32 p) { return p ? M32(p - 12) : 0; }

static Cpu *new_cpu(u32 stack_size) {
    Cpu *c = calloc(1, sizeof *c); u32 s = gpages(stack_size), tib = galloc(4096);
    ESP = s + stack_size - 64; c->fs = tib; fninit(c); c->fcw = 0x27f;
    M32(tib) = 0xffffffffu; M32(tib + 4) = s + stack_size; M32(tib + 8) = s; M32(tib + 0x18) = tib;
    return c;
}
typedef struct { u32 fn, arg; Cpu *c; } Start;
static DWORD WINAPI thread_main(void *p) {
    Start s = *(Start *)p; free(p); t_cpu = s.c; crash_thread(); return guest_call(s.fn, 1, s.arg);
}
HANDLE guest_thread(u32 fn, u32 arg, u32 stack, DWORD flags, DWORD *id) {
    Start *s = malloc(sizeof *s); s->fn = fn; s->arg = arg; s->c = new_cpu(stack < 0x40000 ? 0x40000 : stack);
    return CreateThread(NULL, 0, thread_main, s, flags, id);
}

static const HostEntry *find_host(const char *n) {
    const HostEntry *l[3]; int k; l[0] = g_host_win; l[1] = g_host_media; l[2] = g_host_smack;
    for (k = 0; k < 3; k++) for (; l[k]->name; l[k]++) if (!strcmp(l[k]->name, n)) return l[k];
    return NULL;
}

static u32 crc32(const u8 *p, long n) { u32 c = ~0u; int k; while (n-- > 0) { c ^= *p++; for (k = 0; k < 8; k++) c = c >> 1 ^ (0xedb88320u & (0u - (c & 1))); } return ~c; }
/* exact: only the very file this program was made from. Any other could hold data that does not fit the translated code */
static int load_image(const char *path, int exact) {
    FILE *f = fopen(path, "rb"); long n; u8 *d; IMAGE_NT_HEADERS32 *nt; IMAGE_SECTION_HEADER *s; int i; u32 base;
    if (!f) return 0;
    fseek(f, 0, SEEK_END); n = ftell(f); rewind(f); d = malloc(n); if (fread(d, 1, n, f) != (size_t)n) n = 0; fclose(f);
    if (n < 4096 || exact && crc32(d, n) != g_led_crc) { free(d); return 0; }
    nt = (IMAGE_NT_HEADERS32 *)(d + ((IMAGE_DOS_HEADER *)d)->e_lfanew); base = nt->OptionalHeader.ImageBase;
    if (n != 394752 || base != 0x400000 || nt->OptionalHeader.AddressOfEntryPoint + base != g_entry) { free(d); return 0; }
    LOG("game data from %s%s", path, exact ? "" : ", which has changed since this program was built");
    VirtualAlloc(MEM(base), nt->OptionalHeader.SizeOfImage, MEM_COMMIT, PAGE_READWRITE);
    memcpy(MEM(base), d, 0x400); s = IMAGE_FIRST_SECTION(nt);
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++) if (s[i].PointerToRawData) memcpy(MEM(base + s[i].VirtualAddress), d + s[i].PointerToRawData, s[i].SizeOfRawData);
    g_t0 = base + s[0].VirtualAddress; g_t1 = g_t0 + s[0].SizeOfRawData; free(d);
    g_code = calloc(g_t1 - g_t0, sizeof *g_code);
    for (i = 0; i < g_nfuncs; i++) g_code[g_funcs[i].addr - g_t0] = g_funcs[i].fn;
    for (i = 0; i < g_nimports; i++) {
        const HostEntry *h = find_host(g_imports[i].name);
        M32(g_imports[i].slot) = host_fn(g_imports[i].name, h ? h->nargs : 0, h ? h->fn : NULL);
    }
    return 1;
}

/* the copy kept when the game was built, or LED.exe: a patch may have changed that one since */
static int load_game(void) { return load_image("ledwars-original.dat", 1) || load_image("LED.exe", 1) || load_image("LED.exe", 0); }
/* The game is looked for in the current folder, next to this program, and in the folder chosen in the launcher */
static int find_game(const char *exedir) {
    char p[MAX_PATH + 40], l[1100]; wchar_t w[1024]; FILE *f; int ok = 0; const char *u = getenv("LEDWARS_USERDIR");
    if (load_game()) return 1;
    _snprintf(p, sizeof p - 1, "%s%s\\launcher.ini", u ? u : exedir, u ? "" : "\\userdata"); p[sizeof p - 1] = 0; f = fopen(p, "r");
    if (!_chdir(exedir) && load_game()) { if (f) fclose(f); return 1; }
    if (!f) return 0;
    while (!ok && fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; if (!strncmp(l, "game=", 5) && l[5] && MultiByteToWideChar(CP_UTF8, 0, l + 5, -1, w, 1024) && !_wchdir(w)) ok = load_game(); }
    fclose(f); return ok;
}
static void no_game(const char *exedir) {
    char l[MAX_PATH + 40]; STARTUPINFOA si = {sizeof si}; PROCESS_INFORMATION pi; int have; _snprintf(l, sizeof l - 1, "%s\\ledwars-launcher.exe", exedir); l[sizeof l - 1] = 0; have = GetFileAttributesA(l) != INVALID_FILE_ATTRIBUTES;
    LOG("LED.exe v1.15b not found"); if (g_test) return;
    if (MessageBoxA(NULL, have ? "The original game was not found.\n\nL.E.D. Wars needs your own copy of the game, version 1.15b (LED.exe, 394,752 bytes).\n\nOpen the launcher to choose its folder?"
        : "The original game was not found.\n\nPut this program in your L.E.D. Wars folder, next to the original LED.exe, version 1.15b (394,752 bytes).", "L.E.D. Wars", have ? MB_YESNO | MB_ICONINFORMATION : MB_ICONERROR) == IDYES
        && CreateProcessA(l, NULL, NULL, NULL, FALSE, 0, NULL, exedir, &si, &pi)) { AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    const char *dir = getenv("LEDWARS_DIR"), *script = getenv("LEDWARS_SCRIPT"); char log[MAX_PATH], self[MAX_PATH], *p;
    GetModuleFileNameA(NULL, self, MAX_PATH); strcpy(log, self); p = strrchr(log, '\\'); strcpy(p ? p + 1 : log, "ledwars.log"); g_log = fopen(getenv("LEDWARS_LOG") ? getenv("LEDWARS_LOG") : log, "w");
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    InitializeCriticalSection(&g_hl); timeBeginPeriod(1); crash_init();
    if (script) { g_test = 1; script_load(script); }
    if (dir) _chdir(dir);
    g_mem = VirtualAlloc(NULL, 0x100000000ull, MEM_RESERVE, PAGE_NOACCESS);
    p = strrchr(self, '\\'); if (p) *p = 0;
    if (!g_mem || !find_game(self)) { no_game(self); return 1; }
    files_init(self); crash_tidy();
    settings_init(strstr(cmd, "--reset-pc-settings") != NULL || (!g_test && GetAsyncKeyState(VK_SHIFT) < 0)); preset_start(); settings_booted(); hds_start();
    M32(0x458844) = g_set[S_SCROLL]; M32(0x4588f8) = g_set[S_SFX];
    t_cpu = new_cpu(0x200000);
    LOG("starting game code at %08x", g_entry);
    { Cpu *c = t_cpu; PUSH(RETURN_MAGIC); call_ind(c, g_entry); }
    return 0;
}
