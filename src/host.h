/* Shared declarations of the native layer that replaces Windows 95 and DirectX for the game. */
#ifndef HOST_H
#define HOST_H
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include "cpu.h"

typedef u32 (*HostFn)(Cpu *c, u32 *a);              /* a[0] is the first stack argument */
typedef struct { const char *name; int nargs; HostFn fn; } HostEntry;
extern const HostEntry g_host_win[], g_host_media[], g_host_smack[];

#define HOST_BASE 0xF0000000u                       /* guest addresses that stand for host functions */
#define RETURN_MAGIC 0xFFFFFFF0u
u32 host_fn(const char *name, int nargs, HostFn fn);  /* register a host function, returns its guest address */
u32 guest_call(u32 addr, int nargs, ...);           /* call game code from a host callback */
u32 galloc(u32 size); void gfree(u32 p); u32 gsize(u32 p);
u32 gpages(u32 size);                               /* page-aligned, never recycled */
Cpu *cur_cpu(void);
void logf_(const char *fmt, ...);
#define LOG logf_
#define HND(x) ((void *)(intptr_t)(s32)(x))
#define GP(x) ((x) ? (void *)MEM(x) : NULL)

/* display */
#define GW 640
#define GH 480
#define GWMAX 1728                                     /* 32:9 and a little more */
extern int g_w;                                     /* width of the picture now: 640, or more during a mission */
extern HWND g_hwnd; extern u32 g_frame;             /* guest address of the 8-bit frame */
void uniform_palette(u32 *pal);                       /* src/uniform.c */
extern u32 g_pal[256];                              /* 0x00BBGGRR */
extern int g_test;                                  /* scripted run: no focus, no cursor capture */
void present(void); int game_paused(void); int film_open(void); int title_idle(void); extern int g_hold; void smooth_schedule(double due, double len);
int video_init(HWND w); void video_draw(const u8 *px, const u32 *pal);
void to_virtual(int *x, int *y); void to_client(int *x, int *y);
extern int g_vmx, g_vmy;                            /* scripted cursor position */
/* files and music */
int save_ok(const char *map);                       /* 0: the counts in a map or saved game do not fit its size */
void files_init(const char *exe_dir); const char *user_dir(void), *game_dir(void), *hd_dir(void), *file_path(const char *in, int mode, char *out);
FILE *file_open(const char *in); int file_delete(const char *in); void file_alias(char *path, size_t room);
u32 music_command(u32 dev, u32 msg, u32 flags, u32 p); u32 music_string(const char *s);
extern char g_dlgfile[MAX_PATH];                    /* scripted answer for the next file dialog */
void script_poll(void); void script_load(const char *path);
#endif
