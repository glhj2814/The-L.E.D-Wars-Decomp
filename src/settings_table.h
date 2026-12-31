/* What the game and the launcher share: the settings, their ranges and texts, the actions that can be rebound, and the
   pc_settings.ini format. Plain C on top of windows.h, nothing from the running game. */
#ifndef SETTINGS_TABLE_H
#define SETTINGS_TABLE_H
#include <windows.h>
#include <stdio.h>
enum { S_FULLSCREEN, S_MONITOR, S_WINSIZE, S_SHAPE, S_VSYNC, S_FILTER, S_SCANLINES, S_BRIGHTNESS, S_CONTRAST, S_COLOUR, S_DEVICE,
       S_FPS, S_SHOWFPS, S_PAUSE, S_MASTER, S_SFX, S_VIDEOVOL, S_MUSICVOL, S_MUSIC, S_MUTEBG, S_SCROLL, S_EDGE, S_CLIP,
       S_PAD, S_PADSPEED, S_DEADZONE, S_PROMPTS, S_SKIPINTRO, S_WIDE, S_HDSOUND, S_SMOOTH, S_MODERN, S_CTLVER, S_PRESET, S_SMART, S_UNITCOL, S_LOOK, S_PAINTV, S_PAINTB, S_PAINTS, S_WEAPON, S_SHARP, S_HDR, S_HDRWHITE, S_HDRPEAK, S_COUNT };
extern int g_set[S_COUNT];
extern int g_hdr_no;                                 /* why HDR cannot be had: 0 it can, 1 this renderer has none, 2 this screen has none or it is off in Windows */
#ifndef GW
#define GW 640                                        /* the original picture */
#define GH 480
#endif
typedef struct { const char *name; int def, lo, hi; } Setting;
extern const Setting g_defs[S_COUNT];
void settings_range(int id, int *lo, int *hi); int settings_next(int id, int v, int d, int top, int wrap); void settings_default(int id);
const char *settings_why_not(int id, int monitors);               /* why a setting is greyed out, or NULL */
void settings_value(int id, char *out);                           /* text of the value; not for monitor and graphics card */

/* the pages and their rows */
enum { HDR, PICK, SLIDE, BUTTON, BIND, INFO };
enum { B_PAGE = 100, B_ALL, B_KEYS, B_FOLDER, I_GPU, I_FILE, I_VER };
typedef struct { int type, id; const char *label, *help; } Row;
#define NPAGE 8
extern const char *const g_title[NPAGE];                          /* 0 is the list of pages, 6 is built from g_act */
extern const Row g_rows[NPAGE][20];                               /* each page ends with type -1 */

/* actions that can be moved to another key or button */
typedef struct { const char *name, *id; int kind, code, key, pad, mouse; } Action;     /* kind: 0 character, 1 key release, 2 scroll, 3 mouse, 4 section header, 5 drag the map, 6 src/rts.c */
extern Action g_act[]; extern const int g_nact; extern int g_key[], g_btn[];
extern int g_mouse[];                               /* extra mouse buttons and the wheel */
void bind_set(int a, int col, int code); void bind_default(int a, int col); void binds_default(void);     /* col: 0 key, 1 mouse, 2 controller */
const char *mouse_name(int b); const char *key_name(int vk); const char *btn_name(int b); int key_allowed(int vk);
#ifdef PAD_NAMES
enum { UP, DOWN, LEFT, RIGHT, START, BACK, LS, RS, LB, RB, LT, RT, A, B, X, Y };
enum { MIDDLE, SIDE1, SIDE2, WUP, WDOWN, WLEFT, WRIGHT };
#endif

/* pc_settings.ini. Lines and sections that are not known here are kept. [mods] name=0 turns a folder in mods\ off. */
char *settings_read(FILE *f);                       /* the whole file, which is closed; NULL if f is NULL. free() it */
void settings_defaults(void);                       /* every value and binding */
void settings_parse(const char *text);              /* text may be NULL */
void settings_write(FILE *f, const char *old);      /* current values, then whatever else old had */
int settings_mod_off(const char *text, const char *name);
#include "preset.h"
#endif
