/* The "Build the game" page's work: what this PC can run, which renderer to recommend, where the source is, and starting
   tools/build_game.py. Everything about the PC is read here and stays here; nothing is sent anywhere. */
#include "launcher.h"
#define COBJMACROS
#include <dxgi.h>
#include <d3d11.h>
#include <d3d12.h>
#include <GL/gl.h>
#define VK_NO_PROTOTYPES
#include "../third_party/vulkan/vulkan_core.h"

const wchar_t *const g_rname[R_COUNT] = {L"Direct3D 11", L"Direct3D 12", L"Vulkan 1.1", L"OpenGL 4.3"};
const wchar_t *const g_rarg[R_COUNT] = {L"d3d11", L"d3d12", L"vulkan", L"opengl"};

/* ---- Windows and the graphics cards ---- */
static void check_windows(Pc *p) {
    typedef LONG(WINAPI *Get)(OSVERSIONINFOW *); HMODULE n = GetModuleHandleW(L"ntdll.dll"); Get get = n ? (Get)(void *)GetProcAddress(n, "RtlGetVersion") : NULL; OSVERSIONINFOW v = {sizeof v};
    if (get && !get(&v)) { p->win_major = (int)v.dwMajorVersion; p->win_minor = (int)v.dwMinorVersion; p->win_build = (int)v.dwBuildNumber; }
}
static int level(PFN_D3D11_CREATE_DEVICE create, IDXGIAdapter *a, D3D_DRIVER_TYPE type) {
    static const D3D_FEATURE_LEVEL want[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0, D3D_FEATURE_LEVEL_9_3, D3D_FEATURE_LEVEL_9_2, D3D_FEATURE_LEVEL_9_1};
    ID3D11Device *d = NULL; D3D_FEATURE_LEVEL got = 0; HRESULT h = create(a, type, NULL, 0, want, 7, D3D11_SDK_VERSION, &d, &got, NULL);
    if (h == E_INVALIDARG) h = create(a, type, NULL, 0, want + 1, 6, D3D11_SDK_VERSION, &d, &got, NULL);     /* Windows 7 does not know 11_1 */
    if (FAILED(h)) return 0; if (d) ID3D11Device_Release(d); return (int)got;
}
static void check_d3d(Pc *p) {
    HMODULE m = LoadLibraryExW(L"d3d11.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32); PFN_D3D11_CREATE_DEVICE create = m ? (PFN_D3D11_CREATE_DEVICE)(void *)GetProcAddress(m, "D3D11CreateDevice") : NULL;
    HMODULE m12 = LoadLibraryExW(L"d3d12.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32); PFN_D3D12_CREATE_DEVICE create12 = m12 ? (PFN_D3D12_CREATE_DEVICE)(void *)GetProcAddress(m12, "D3D12CreateDevice") : NULL;
    IDXGIFactory1 *f = NULL; IDXGIAdapter1 *a; int i, l;
    if (SUCCEEDED(CreateDXGIFactory1(&IID_IDXGIFactory1, (void **)&f))) {
        for (i = 0; p->ngpu < MAXGPU && SUCCEEDED(IDXGIFactory1_EnumAdapters1(f, i, &a)); i++) {
            DXGI_ADAPTER_DESC1 d;
            if (SUCCEEDED(IDXGIAdapter1_GetDesc1(a, &d)) && !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) && !(d.VendorId == 0x1414 && d.DeviceId == 0x8c)) {     /* not Microsoft's software one */
                Gpu *g = &p->gpu[p->ngpu++]; wcsncpy(g->name, d.Description, 127); g->vram = d.DedicatedVideoMemory; g->shared = d.SharedSystemMemory;
                if (create && (l = level(create, (IDXGIAdapter *)a, D3D_DRIVER_TYPE_UNKNOWN)) > p->d3d_hw) p->d3d_hw = l;
                if (create12 && !p->d3d12) { ID3D12Device *dev = NULL; if (SUCCEEDED(create12((IUnknown *)a, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&dev)) && dev) { p->d3d12 = 1; ID3D12Device_Release(dev); } }
            }
            IDXGIAdapter1_Release(a);
        }
        IDXGIFactory1_Release(f);
    }
    if (create) p->d3d_sw = level(create, NULL, D3D_DRIVER_TYPE_WARP);
}

/* ---- OpenGL: a window that is never shown, and a context on it ---- */
typedef HGLRC(WINAPI *CreateContext)(HDC); typedef BOOL(WINAPI *DeleteContext)(HGLRC); typedef BOOL(WINAPI *MakeCurrent)(HDC, HGLRC); typedef PROC(WINAPI *Proc)(LPCSTR);
typedef const GLubyte *(APIENTRY *GetString)(GLenum); typedef void(APIENTRY *GetIntegerv)(GLenum, GLint *);
typedef HGLRC(WINAPI *CreateAttribs)(HDC, HGLRC, const int *); typedef const GLubyte *(APIENTRY *GetStringi)(GLenum, GLuint);
static void check_gl(Pc *p) {
    static const wchar_t *const cls = L"LedwarsPcCheck"; static const int core43[] = {0x2091, 4, 0x2092, 3, 0x9126, 1, 0};     /* major, minor, core profile */
    HMODULE m = LoadLibraryExW(L"opengl32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32); CreateContext create; DeleteContext del; MakeCurrent current; Proc proc; GetString str; GetIntegerv integer;
    WNDCLASSW wc = {0}; HWND w; HDC dc; HGLRC rc = NULL, rc43 = NULL; PIXELFORMATDESCRIPTOR f = {sizeof f, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32}; int format;
    if (!m) return;
    create = (CreateContext)(void *)GetProcAddress(m, "wglCreateContext"); del = (DeleteContext)(void *)GetProcAddress(m, "wglDeleteContext"); current = (MakeCurrent)(void *)GetProcAddress(m, "wglMakeCurrent");
    proc = (Proc)(void *)GetProcAddress(m, "wglGetProcAddress"); str = (GetString)(void *)GetProcAddress(m, "glGetString"); integer = (GetIntegerv)(void *)GetProcAddress(m, "glGetIntegerv");
    if (!create || !del || !current || !proc || !str || !integer) return;
    wc.style = CS_OWNDC; wc.lpfnWndProc = DefWindowProcW; wc.hInstance = GetModuleHandleW(NULL); wc.lpszClassName = cls; RegisterClassW(&wc);
    w = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, cls, L"", WS_POPUP, 0, 0, 8, 8, NULL, NULL, wc.hInstance, NULL); if (!w) return;
    dc = GetDC(w);
    if (dc && (format = ChoosePixelFormat(dc, &f)) != 0 && SetPixelFormat(dc, format, &f) && (rc = create(dc)) != NULL && current(dc, rc)) {
        CreateAttribs attribs = (CreateAttribs)(void *)proc("wglCreateContextAttribsARB"); const char *s; int major = 0, minor = 0;
        if ((s = (const char *)str(GL_VERSION)) != NULL) sscanf(s, "%d.%d", &p->gl_major, &p->gl_minor);     /* the plain context may name more than the 4.3 that is asked for below, or less */
        if (attribs && (rc43 = attribs(dc, NULL, core43)) != NULL && !current(dc, rc43)) { del(rc43); rc43 = NULL; current(dc, rc); }
        if ((s = (const char *)str(GL_VERSION)) != NULL && sscanf(s, "%d.%d", &major, &minor) == 2 && (major > p->gl_major || (major == p->gl_major && minor > p->gl_minor))) { p->gl_major = major; p->gl_minor = minor; }
        if ((s = (const char *)str(GL_RENDERER)) != NULL) { strncpy(p->gl_name, s, sizeof p->gl_name - 1); p->gl_name[sizeof p->gl_name - 1] = 0; }
        if (p->gl_major >= 3) {
            GetStringi at = (GetStringi)(void *)proc("glGetStringi"); GLint i, n = 0; integer(0x821D, &n);     /* GL_NUM_EXTENSIONS */
            for (i = 0; at && i < n; i++) { s = (const char *)at(GL_EXTENSIONS, (GLuint)i); if (s && !strcmp(s, "GL_EXT_texture_compression_s3tc")) p->gl_s3tc = 1; }
        } else if ((s = (const char *)str(GL_EXTENSIONS)) != NULL) p->gl_s3tc = strstr(s, "GL_EXT_texture_compression_s3tc") != NULL;
        current(NULL, NULL);
    }
    if (rc43) del(rc43); if (rc) del(rc); if (dc) ReleaseDC(w, dc); DestroyWindow(w); UnregisterClassW(cls, wc.hInstance);
}

/* ---- Vulkan: the same questions as in src/video_vulkan.c, without a window ---- */
static void check_vk(Pc *p) {
    HMODULE m = LoadLibraryExW(L"vulkan-1.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32); PFN_vkGetInstanceProcAddr get = m ? (PFN_vkGetInstanceProcAddr)(void *)GetProcAddress(m, "vkGetInstanceProcAddr") : NULL; PFN_vkCreateInstance create; PFN_vkEnumerateInstanceVersion version; PFN_vkDestroyInstance destroy; PFN_vkEnumeratePhysicalDevices list; PFN_vkGetPhysicalDeviceProperties props; PFN_vkGetPhysicalDeviceFeatures features;
    VkApplicationInfo app = {VK_STRUCTURE_TYPE_APPLICATION_INFO}; VkInstanceCreateInfo ic = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; VkInstance v = NULL; VkPhysicalDevice d[16]; uint32_t n = 16, i, api = VK_API_VERSION_1_0;
    if (!get || !(create = (PFN_vkCreateInstance)get(NULL, "vkCreateInstance"))) return; version = (PFN_vkEnumerateInstanceVersion)get(NULL, "vkEnumerateInstanceVersion"); if (version) version(&api);
    app.apiVersion = api >= VK_API_VERSION_1_1 ? VK_API_VERSION_1_1 : VK_API_VERSION_1_0; ic.pApplicationInfo = &app; if (create(&ic, NULL, &v)) return;
    destroy = (PFN_vkDestroyInstance)get(v, "vkDestroyInstance"); list = (PFN_vkEnumeratePhysicalDevices)get(v, "vkEnumeratePhysicalDevices"); props = (PFN_vkGetPhysicalDeviceProperties)get(v, "vkGetPhysicalDeviceProperties"); features = (PFN_vkGetPhysicalDeviceFeatures)get(v, "vkGetPhysicalDeviceFeatures");
    if (list && props && features && list(v, &n, d) >= 0) for (i = 0; i < n; i++) {
        VkPhysicalDeviceProperties q; VkPhysicalDeviceFeatures f; int major, minor, ok; props(d[i], &q); features(d[i], &f); major = VK_API_VERSION_MAJOR(q.apiVersion); minor = VK_API_VERSION_MINOR(q.apiVersion);
        ok = api >= VK_API_VERSION_1_1 && q.apiVersion >= VK_API_VERSION_1_1 && f.dualSrcBlend && f.textureCompressionBC && q.deviceType != VK_PHYSICAL_DEVICE_TYPE_CPU;
        if (ok > p->vk_ok || (ok == p->vk_ok && (major > p->vk_major || (major == p->vk_major && minor > p->vk_minor)))) { p->vk_ok = ok; p->vk_major = major; p->vk_minor = minor; strncpy(p->vk_name, q.deviceName, sizeof p->vk_name - 1); }
    }
    if (destroy) destroy(v, NULL);
}
void pc_check(Pc *p) { memset(p, 0, sizeof *p); check_windows(p); check_d3d(p); check_gl(p); check_vk(p); }

static Pc g_pc; static volatile LONG g_pcdone; static HWND g_pcwnd;
static DWORD WINAPI pc_work(void *arg) { (void)arg; pc_check(&g_pc); InterlockedExchange(&g_pcdone, 1); PostMessageW(g_pcwnd, WM_HD, 0, 0); return 0; }
void pc_check_start(HWND w) {
    static int started; HANDLE t; if (started) return; started = 1; g_pcwnd = w;
    t = CreateThread(NULL, 0, pc_work, NULL, 0, NULL); if (t) CloseHandle(t); else InterlockedExchange(&g_pcdone, 1);     /* nothing known: the player chooses */
}
int pc_get(Pc *out) { if (!InterlockedCompareExchange(&g_pcdone, 0, 0)) return 0; *out = g_pc; return 1; }

/* ---- what can run, and what to recommend ---- */
static int d3d_card(const Pc *p) { return p->d3d_hw >= 0xb000; }
static int d3d12_ok(const Pc *p) { return p->d3d12; }
static int vk_ok(const Pc *p) { return p->vk_ok; }
static int gl_ok(const Pc *p) { return (p->gl_major > 4 || (p->gl_major == 4 && p->gl_minor >= 3)) && p->gl_s3tc && strcmp(p->gl_name, "GDI Generic"); }
static int always(const Pc *p) { (void)p; return 1; }
/* the rules: the first that holds is the recommendation */
static const struct { int (*when)(const Pc *); int renderer, software; const wchar_t *why; } g_rules[] = {
    {d3d_card, R_D3D11, 0, L"Your graphics card runs Direct3D 11, the remaster's main renderer."},
    {d3d12_ok, R_D3D12, 0, L"Your graphics card cannot run Direct3D 11 here, but it can run Direct3D 12."},
    {vk_ok, R_VULKAN, 0, L"Neither Direct3D can run on your graphics card, but Vulkan can."},
    {gl_ok, R_OPENGL, 0, L"Neither Direct3D nor Vulkan can run on your graphics card, but OpenGL 4.3 can."},
    {always, R_D3D11, 1, L"No graphics card here can run any of them, so Direct3D 11 in software is the choice; it is slower."},
};
Rec recommend(const Pc *p) {
    int i = 0; Rec r; while (!g_rules[i].when(p)) i++;
    r.renderer = g_rules[i].renderer; r.software = g_rules[i].software; r.why = g_rules[i].why; return r;
}
/* 1: cannot be chosen, and why */
int renderer_blocked(const Pc *p, int r, wchar_t *why, int room) {
    why[0] = 0;
    if (r == R_D3D11) {
        if (d3d_card(p) || (recommend(p).software && p->d3d_sw >= 0xb000)) return 0;     /* in software it still runs when nothing else does */
        if (p->d3d_hw) _snwprintf(why, room - 1, L"Needs Direct3D feature level 11_0. This PC's graphics card has %d_%d.", p->d3d_hw >> 12, p->d3d_hw >> 8 & 15);
        else _snwprintf(why, room - 1, L"Needs Direct3D feature level 11_0. No graphics card with Direct3D was found.");
    } else if (r == R_D3D12) {
        if (d3d12_ok(p)) return 0;
        if (p->win_major && p->win_major < 10) _snwprintf(why, room - 1, L"Needs Windows 10 or newer.");
        else _snwprintf(why, room - 1, L"The graphics card or its driver has no Direct3D 12 at feature level 11_0.");
    } else if (r == R_VULKAN) {
        if (vk_ok(p)) return 0;
        if (!p->vk_major) _snwprintf(why, room - 1, L"Needs Vulkan 1.1. No Vulkan was found; it comes with the graphics card's driver.");
        else if (p->vk_major == 1 && p->vk_minor < 1) _snwprintf(why, room - 1, L"Needs Vulkan 1.1. This PC has %d.%d.", p->vk_major, p->vk_minor);
        else _snwprintf(why, room - 1, L"The graphics card's Vulkan lacks a function the game needs (dualSrcBlend or textureCompressionBC).");
    } else {
        if (gl_ok(p)) return 0;
        if (!p->gl_major) _snwprintf(why, room - 1, L"Needs OpenGL 4.3. No OpenGL was found.");
        else if (!strcmp(p->gl_name, "GDI Generic")) _snwprintf(why, room - 1, L"Only Microsoft's basic OpenGL (GDI Generic) is here. The graphics card's own driver is needed.");
        else if (p->gl_major < 4 || (p->gl_major == 4 && p->gl_minor < 3)) _snwprintf(why, room - 1, L"Needs OpenGL 4.3. This PC has %d.%d.", p->gl_major, p->gl_minor);
        else _snwprintf(why, room - 1, L"Needs GL_EXT_texture_compression_s3tc, which this graphics driver does not have.");
    }
    why[room - 1] = 0; return 1;
}

/* ---- what a built ledwars.exe holds: the RCDATA resource RENDERERS; none means an older build with Direct3D 11 ---- */
int renderers_in(const wchar_t *exe) {
    HMODULE m; HRSRC r; HGLOBAL g; char s[128]; DWORD n; const char *d; int bits = 0;
    if (!file_exists(exe)) return 0;
    m = LoadLibraryExW(exe, NULL, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE); if (!m) return 0;
    r = FindResourceW(m, L"RENDERERS", MAKEINTRESOURCEW(10));     /* RT_RCDATA */
    if (r && (g = LoadResource(m, r)) != NULL && (d = LockResource(g)) != NULL) {
        n = SizeofResource(m, r); if (n > sizeof s - 1) n = sizeof s - 1; memcpy(s, d, n); s[n] = 0;
        if (strstr(s, "d3d11")) bits |= 1 << R_D3D11; if (strstr(s, "d3d12")) bits |= 1 << R_D3D12; if (strstr(s, "vulkan")) bits |= 1 << R_VULKAN; if (strstr(s, "opengl")) bits |= 1 << R_OPENGL; if (strstr(s, "attrition")) bits |= HAS_ATTRITION;
    }
    FreeLibrary(m); return bits ? bits : 1 << R_D3D11;
}

/* ---- where the source is: what the player chose, "source" next to the launcher, or the launcher's folder and those above it ---- */
int source_valid(const wchar_t *dir) {
    static const wchar_t *const need[] = {L"CMakeLists.txt", L"tools\\recomp\\recomp.py", L"tools\\build_game.py"}; wchar_t p[PATHN]; int i;
    if (!*dir) return 0; for (i = 0; i < 3; i++) { join(p, dir, need[i]); if (!file_exists(p)) return 0; } return 1;
}
int source_find(wchar_t *out) {
    wchar_t p[PATHN], *s; int up;
    if (source_valid(g_source)) { wcscpy(out, g_source); return 1; }
    join(p, g_base, L"source"); if (source_valid(p)) { wcscpy(out, p); return 1; }
    wcscpy(p, g_base);
    for (up = 0; up < 5; up++) {
        if (source_valid(p)) { wcscpy(out, p); return 1; }
        s = wcsrchr(p, L'\\'); if (!s || s - p < 2) break; *s = 0;
    }
    return 0;
}

/* ---- Python and the build ---- */
static int has_capstone(const wchar_t *python) {
    wchar_t p[PATHN], *s; wcsncpy(p, python, PATHN - 1); p[PATHN - 1] = 0; s = wcsrchr(p, L'\\'); if (!s || (size_t)(s - p) > PATHN - 40) return 0;
    wcscpy(s, L"\\Lib\\site-packages\\capstone"); if (dir_exists(p)) return 1;
    *s = 0; s = wcsrchr(p, L'\\'); if (!s || _wcsicmp(s, L"\\Scripts")) return 0; wcscpy(s, L"\\Lib\\site-packages\\capstone"); return dir_exists(p);     /* a venv */
}
/* of the Pythons here, one that already has the package the translator needs, if any does */
int build_python(wchar_t *out) {
    static wchar_t py[8][PATHN]; int i, n;
    if (GetEnvironmentVariableW(L"LEDWARS_PYTHON", out, PATHN)) return file_exists(out);
    n = find_pythons(py, 8); if (!n) return 0;
    for (i = 0; i < n && !has_capstone(py[i]); i++) ;
    wcscpy(out, py[i < n ? i : 0]); return 1;
}
/* --name "value"; a backslash at the end would swallow the closing quote */
static void arg(wchar_t *cmd, int room, const wchar_t *name, const wchar_t *value) {
    size_t n = wcslen(cmd), v = wcslen(value); _snwprintf(cmd + n, room - 1 - n, L" %s \"%s%s\"", name, value, v && value[v - 1] == L'\\' ? L"." : L""); cmd[room - 1] = 0;
}
void build_command(wchar_t *cmd, int room, const wchar_t *python, const wchar_t *source, int renderer, int attrition, int jobs, int dry) {
    wchar_t script[PATHN], num[16], text[300];
    join(script, source, L"tools\\build_game.py");
    _snwprintf(cmd, room - 1, L"\"%s\" -u -B \"%s\"", python, script); cmd[room - 1] = 0;
    arg(cmd, room, L"--game", g_gamedir); arg(cmd, room, L"--source", source); arg(cmd, room, L"--renderer", g_rarg[renderer]); arg(cmd, room, L"--attrition", attrition ? L"yes" : L"no");
    _snwprintf(num, 15, L"%d", jobs); num[15] = 0; arg(cmd, room, L"--jobs", num);
    _snwprintf(text, 299, L"%hs", LEDWARS_VERSION); text[299] = 0; arg(cmd, room, L"--version", text);
    _snwprintf(text, 299, L"%hs", LEDWARS_REPO); text[299] = 0; arg(cmd, room, L"--repo", text);
    if (dry) wcsncat(cmd, L" --dry-run", room - 1 - wcslen(cmd));
}
/* dry: only look whether everything needed is there */
int build_start(int renderer, int attrition, int dry) {
    static wchar_t cmd[PATHN * 6]; wchar_t py[PATHN], src[PATHN]; SYSTEM_INFO si;
    if (!g_gameok || !source_find(src) || !build_python(py)) return 0;
    GetSystemInfo(&si);          /* half of the processors, so that the PC stays usable */
    build_command(cmd, PATHN * 6, py, src, renderer, attrition, (int)(si.dwNumberOfProcessors + 1) / 2, dry);
    return job_tool(HD_BUILD, cmd);
}
