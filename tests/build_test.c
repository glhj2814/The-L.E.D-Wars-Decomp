/* launcher/build.c: the PC check runs, the recommendation and its reasons for made-up PCs, and where the source is looked for.
   Needs no game and no graphics card: build_test FOLDER (which it may fill). */
#include "../launcher/launcher.h"
static int g_fail;
#define CHECK(name, x) do { int ok_ = (x) != 0; printf("%s %s\n", ok_ ? "ok  " : "FAIL", name); g_fail += !ok_; } while (0)
#define GL46 4, 6, 1, "A card"
#define NOGL 0, 0, 0, ""
static const struct { const char *name; int hw, sw, major, minor, s3tc; const char *gl; int want, software, d3d_off, gl_off, d3d12, vk; } g_pcs[] = {
    {"a new card", 0xc100, 0xc100, GL46, R_D3D11, 0, 0, 0, 1},
    {"exactly what is needed", 0xb000, 0xb000, 4, 3, 1, "A card", R_D3D11, 0, 0, 0, 1},
    {"no Direct3D 12", 0xb000, 0xb000, GL46, R_D3D11, 0, 0, 0, 0},
    {"OpenGL too old", 0xb000, 0xb000, 4, 2, 1, "A card", R_D3D11, 0, 0, 1, 1},
    {"no S3TC", 0xc000, 0xb000, 4, 6, 0, "A card", R_D3D11, 0, 0, 1, 1},
    {"Microsoft's basic OpenGL", 0xb000, 0xb000, 4, 6, 1, "GDI Generic", R_D3D11, 0, 0, 1, 0},
    {"Direct3D 12 but no Direct3D 11", 0xa100, 0xb000, GL46, R_D3D12, 0, 1, 0, 1},
    {"a Direct3D 10 card with OpenGL 4.3", 0xa100, 0xb000, GL46, R_OPENGL, 0, 1, 0, 0},
    {"a Direct3D 10 card with Vulkan and OpenGL", 0xa100, 0xb000, GL46, R_VULKAN, 0, 1, 0, 0, 1},
    {"a new card with Vulkan too", 0xc100, 0xc100, GL46, R_D3D11, 0, 0, 0, 1, 1},
    {"a Direct3D 10 card", 0xa100, 0xb000, 3, 3, 1, "A card", R_D3D11, 1, 0, 1, 0},
    {"no card at all", 0, 0xc100, NOGL, R_D3D11, 1, 0, 1, 0},
};
static void rules(void) {
    int i; wchar_t why[300]; char name[120];
    for (i = 0; i < (int)(sizeof g_pcs / sizeof *g_pcs); i++) {
        Pc p; Rec r; memset(&p, 0, sizeof p); p.d3d_hw = g_pcs[i].hw; p.d3d_sw = g_pcs[i].sw; p.d3d12 = g_pcs[i].d3d12; p.win_major = 10; p.vk_ok = g_pcs[i].vk; p.vk_major = 1; p.vk_minor = i & 1; p.gl_major = g_pcs[i].major; p.gl_minor = g_pcs[i].minor; p.gl_s3tc = g_pcs[i].s3tc; strcpy(p.gl_name, g_pcs[i].gl);
        r = recommend(&p);
        sprintf(name, "%s: recommendation", g_pcs[i].name); CHECK(name, r.renderer == g_pcs[i].want && r.software == g_pcs[i].software && *r.why);
        sprintf(name, "%s: Direct3D 11 choice and reason", g_pcs[i].name); CHECK(name, renderer_blocked(&p, R_D3D11, why, 300) == g_pcs[i].d3d_off && (*why != 0) == g_pcs[i].d3d_off);
        sprintf(name, "%s: Direct3D 12 choice and reason", g_pcs[i].name); CHECK(name, renderer_blocked(&p, R_D3D12, why, 300) == !g_pcs[i].d3d12 && (*why != 0) == !g_pcs[i].d3d12);
        sprintf(name, "%s: Vulkan choice and reason", g_pcs[i].name); CHECK(name, renderer_blocked(&p, R_VULKAN, why, 300) == !g_pcs[i].vk && (*why != 0) == !g_pcs[i].vk);
        sprintf(name, "%s: OpenGL choice and reason", g_pcs[i].name); CHECK(name, renderer_blocked(&p, R_OPENGL, why, 300) == g_pcs[i].gl_off && (*why != 0) == g_pcs[i].gl_off);
        sprintf(name, "%s: the recommended one can be chosen", g_pcs[i].name); CHECK(name, !renderer_blocked(&p, r.renderer, why, 300));
    }
}
static void old_windows(void) {
    Pc p; wchar_t why[300]; memset(&p, 0, sizeof p); p.win_major = 6; p.d3d_hw = p.d3d_sw = 0xb000;
    CHECK("Windows before 10 is the reason against Direct3D 12", renderer_blocked(&p, R_D3D12, why, 300) && wcsstr(why, L"Windows 10"));
}
static void put(const wchar_t *dir, const wchar_t *file) { wchar_t p[PATHN]; FILE *f; join(p, dir, file); f = _wfopen(p, L"w"); if (f) fclose(f); }
static void make_source(const wchar_t *dir) {
    wchar_t p[PATHN]; CreateDirectoryW(dir, NULL); put(dir, L"CMakeLists.txt"); join(p, dir, L"tools"); CreateDirectoryW(p, NULL); put(p, L"build_game.py");
    join(p, dir, L"tools\\recomp"); CreateDirectoryW(p, NULL); put(p, L"recomp.py");
}
static void sources(const wchar_t *root) {
    wchar_t tree[PATHN], app[PATHN], next[PATHN], own[PATHN], found[PATHN], p[PATHN];
    /* a fresh folder each time, so that an earlier run leaves nothing to be found */
    _snwprintf(tree, PATHN - 1, L"%s\\run %lu %llu", root, GetCurrentProcessId(), GetTickCount64()); CreateDirectoryW(root, NULL); CreateDirectoryW(tree, NULL);
    join(app, tree, L"the launcher"); CreateDirectoryW(app, NULL); wcscpy(g_base, app); g_source[0] = 0;
    join(own, tree, L"chosen by the player"); make_source(own); join(next, app, L"source");
    /* the test's own folder may be inside the real source: that one is allowed where nothing nearer is */
    CHECK("an empty folder is no source", !source_valid(app) && !source_valid(L""));
    make_source(next); CHECK("source next to the launcher", source_find(found) && !_wcsicmp(found, next));
    wcscpy(g_source, own); CHECK("the player's choice comes first", source_find(found) && !_wcsicmp(found, own));
    wcscpy(g_source, L"Z:\\nowhere"); CHECK("a choice that is gone is passed over", source_find(found) && !_wcsicmp(found, next));
    g_source[0] = 0; join(p, next, L"CMakeLists.txt"); DeleteFileW(p); make_source(tree); CHECK("a folder above the launcher", source_find(found) && !_wcsicmp(found, tree));
    join(g_userdir, tree, L"user data"); SetEnvironmentVariableW(L"LEDWARS_USERDIR", g_userdir); SetEnvironmentVariableW(L"LEDWARS_DIR", app); wcscpy(g_source, own); config_save(); g_source[0] = 0; paths_init(NULL);
    CHECK("the choice is saved and read again", !_wcsicmp(g_source, own));
}
static void command(void) {
    static wchar_t cmd[PATHN * 6];
    wcscpy(g_gamedir, L"D:\\"); build_command(cmd, PATHN * 6, L"C:\\Py thon\\python.exe", L"C:\\The source", R_OPENGL, 0, 4, 1);
    CHECK("the command: quoted paths", wcsstr(cmd, L"\"C:\\Py thon\\python.exe\" -u -B \"C:\\The source\\tools\\build_game.py\"") != NULL);
    CHECK("the command: a drive's backslash", wcsstr(cmd, L"--game \"D:\\.\" ") != NULL);
    CHECK("the command: renderer, jobs, dry run", wcsstr(cmd, L"--renderer \"opengl\"") && wcsstr(cmd, L"--jobs \"4\"") && wcsstr(cmd, L"--attrition \"no\"") && wcsstr(cmd, L"--dry-run"));
}
int wmain(int argc, wchar_t **argv) {
    Pc p; wchar_t self[PATHN], why[300]; int i;
    pc_check(&p);
    printf("this PC: Windows %d.%d build %d, %d graphics cards, Direct3D %x (software %x), Direct3D 12 %d, OpenGL %d.%d %s, S3TC %d, Vulkan %d.%d %s, enough %d\n", p.win_major, p.win_minor, p.win_build, p.ngpu, p.d3d_hw, p.d3d_sw, p.d3d12, p.gl_major, p.gl_minor, p.gl_name, p.gl_s3tc, p.vk_major, p.vk_minor, p.vk_name, p.vk_ok);
    for (i = 0; i < p.ngpu; i++) printf("  %ls, %llu MB own, %llu MB shared\n", p.gpu[i].name, p.gpu[i].vram >> 20, p.gpu[i].shared >> 20);
    for (i = 0; i < R_COUNT; i++) if (renderer_blocked(&p, i, why, 300)) printf("  %ls: %ls\n", g_rname[i], why);
    printf("  recommended: %ls. %ls\n", g_rname[recommend(&p).renderer], recommend(&p).why);
    CHECK("the PC check reads the Windows version", p.win_major >= 6 && p.win_build > 0);
    rules(); old_windows(); command();
    GetModuleFileNameW(NULL, self, PATHN);
    CHECK("a program without the resource counts as Direct3D 11", renderers_in(self) == 1 << R_D3D11);
    CHECK("no program, no renderer", renderers_in(L"Z:\\nowhere\\ledwars.exe") == 0);
    if (argc > 1) sources(argv[1]);
    printf("failures %d\n", g_fail); return g_fail;
}
