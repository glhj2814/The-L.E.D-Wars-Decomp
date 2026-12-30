/* ledwars-launcher: what its three files share. */
#ifndef LAUNCHER_H
#define LAUNCHER_H
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include "../src/settings_table.h"

#define PATHN 1024
#define GAME_SHA256 "c816c3a9fa713bb6b31e796cecf099f8bc8551702cc08c1215f0a7462f6d1f0d"
#define WM_HD (WM_APP + 1)                          /* a background job has news */

/* game.c */
extern wchar_t g_base[PATHN], g_userdir[PATHN], g_gamedir[PATHN];     /* the launcher's folder, userdata, the game */
extern wchar_t g_gamewhy[600];                      /* what is wrong with the game folder, empty if it is good */
extern int g_gameok, g_close_on_play, g_ai_declined;
extern wchar_t g_source[PATHN];                     /* the source folder the player chose, to build from; may be empty */
void paths_init(const wchar_t *gamearg);
void config_save(void);
int game_check(const wchar_t *dir, wchar_t *why, int room);
void game_set(const wchar_t *dir);
int game_find(wchar_t *out);
int file_exists(const wchar_t *p); int dir_exists(const wchar_t *p);
void join(wchar_t *out, const wchar_t *a, const wchar_t *b);
int game_running(void);
void game_exe(wchar_t *out);                        /* the ledwars.exe that Play starts */
int game_play(wchar_t *err, int room);
int sf_load(void);                                  /* settings file into g_set and the bindings */
int sf_save(wchar_t *err, int room);
unsigned long long sf_stamp(void); int sf_readonly(void); void sf_path(wchar_t *out);
#define MAXMODS 64
typedef struct { wchar_t name[MAX_PATH]; char acp[MAX_PATH]; int off, bad; } Mod;
int mods_list(Mod *m, int max);
int mod_set(const Mod *m, int off, wchar_t *err, int room);
/* look.c: the game's own font, logo, buttons and icon. 0: not there, draw it plain */
unsigned char *look_load(HWND wnd, int dpi, int *w, int *h); HCURSOR look_cursor(void); int look_paint(const wchar_t *path, int w, int h, const wchar_t *kind, const wchar_t *word); int look_width(int cap, const wchar_t *s);
int look_text(HDC dc, const RECT *r, int cap, COLORREF col, int fire, UINT how, const wchar_t *s);
int look_button(HDC dc, const RECT *r, int state); void look_face(const RECT *r, RECT *in); int look_frame(HDC dc, const RECT *r, int thick); int look_gauge(HDC dc, const RECT *r, int at, int off); void look_gauge_in(const RECT *r, int *x, int *w);
int look_plate(HDC dc, const RECT *r, int plus, int state); int look_logo(HDC dc, int x, int y, int h, int *w);
/* crash.c */
typedef struct { wchar_t name[40]; } Crash;
#define MAXCRASH 50
int crash_list(Crash *c, int max); void crash_path(const Crash *c, wchar_t *out); char *crash_text(const Crash *c); void crash_what(const char *text, char *out, int room);
int crash_url(const char *text, wchar_t *out, int room); int crash_page(const wchar_t *url, wchar_t *page); int clip_text(HWND w, const char *s);

unsigned long update_check(wchar_t *text, int room);       /* only with LEDWARS_UPDATES */

/* hd.c */
enum { HD_ART, HD_FILMS, HD_SOUND, HD_KINDS, HD_VOICES = HD_KINDS, HD_SETUP, HD_REMOVE, HD_BUILD };     /* jobs; the first HD_KINDS also have files */
typedef struct { int running, kind, percent, failed, done; unsigned long long since; wchar_t text[300]; } Job;     /* since: GetTickCount64 at the start */
typedef struct { int files, partial; unsigned long long bytes; } HdInfo;       /* partial: how many of the files are half written */
void hd_init(HWND w);
void hd_dirname(wchar_t *out);
HdInfo hd_info(int kind);
int hd_delete(int kind);
void hd_start(int kind); void hd_cancel(void); void hd_job(Job *out);
int job_tool(int kind, const wchar_t *cmd);       /* runs a command as the one background job; 0: another is running */
void job_missing(wchar_t *out, int room);          /* the "missing: " lines of the last build */
int find_pythons(wchar_t out[][PATHN], int max);   /* the player's own Python 3 */
int hd_voices(void);                                /* 0 the sound is without AI voices, 1 they are in, 2 half done */

/* the optional tools in userdata\ai. Nothing is fetched unless ai_setup is called; tools/setup_ai.py does the work */
enum { AI_SOUND, AI_ART, AI_FILMS, AI_VOICES, AI_FEATURES };
#define AI_COMPS 16
typedef struct { char id[32]; unsigned long long down, disk; int state; wchar_t title[120], hosts[160], licence[200]; } Comp;     /* state: 0 to download, 1 installed, 2 already on this PC */
typedef struct { int installed; unsigned comps; wchar_t name[60], what[300]; } Feature;
typedef struct { int state, ncomps; wchar_t python[16], variant[16], error[300]; Comp comp[AI_COMPS]; Feature feat[AI_FEATURES]; } Plan;
enum { PLAN_NONE, PLAN_WORKING, PLAN_READY, PLAN_NOPYTHON, PLAN_FAILED };
void ai_plan_start(int nvidia);                     /* reads the list in the background, no network */
void ai_plan(Plan *out);
void ai_setup(const char *features);
void ai_remove(void);
int ai_installed(int feature); int ai_present(void); unsigned long long ai_bytes(void);
void ai_dir(wchar_t *out);

/* build.c: what this PC can run, and building the game from its source */
enum { R_D3D11, R_D3D12, R_VULKAN, R_OPENGL, R_COUNT };
extern const wchar_t *const g_rname[R_COUNT];       /* as shown */
extern const wchar_t *const g_rarg[R_COUNT];        /* as CMake and ledwars.exe write them */
typedef struct { wchar_t name[128]; unsigned long long vram, shared; } Gpu;
#define MAXGPU 8
typedef struct {
    int win_major, win_minor, win_build, ngpu; Gpu gpu[MAXGPU];
    int d3d_hw, d3d_sw;                             /* highest Direct3D feature level (0xb000 = 11_0) on a card and in software; 0: none */
    int d3d12;                                      /* a card takes a Direct3D 12 device at feature level 11_0 */
    int gl_major, gl_minor, gl_s3tc; char gl_name[128];
    int vk_major, vk_minor, vk_ok; char vk_name[256];   /* the newest Vulkan of any card; ok: a card has 1.1 and all that the game needs */
} Pc;
typedef struct { int renderer, software; const wchar_t *why; } Rec;
void pc_check(Pc *p);                               /* takes a moment: not on the window's thread */
void pc_check_start(HWND w);                        /* once, on a thread of its own; WM_HD when done */
int pc_get(Pc *out);                                /* 0: not done yet */
int renderer_blocked(const Pc *p, int r, wchar_t *why, int room);
Rec recommend(const Pc *p);
enum { HAS_ATTRITION = 256 };                       /* in the bits of renderers_in: War of Attrition is built in */
int renderers_in(const wchar_t *exe);               /* bits 1 << R_...; 0: no such file */
int source_valid(const wchar_t *dir);
int source_find(wchar_t *out);
int build_python(wchar_t *out);
void build_command(wchar_t *cmd, int room, const wchar_t *python, const wchar_t *source, int renderer, int attrition, int jobs, int dry);
int build_start(int renderer, int attrition, int dry);
#endif
