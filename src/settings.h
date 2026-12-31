/* PC settings: values, storage and the page inside the game's Options menu. */
#ifndef SETTINGS_H
#define SETTINGS_H
#include "host.h"
#include "settings_table.h"                         /* ids, ranges, texts, actions, file format */
void settings_init(int reset);                      /* load, or go back to the defaults */
void settings_save(void);
void settings_changed(int id);                      /* apply right away */
extern int g_was_reset;

/* movable keys and the controller */
int input_mouse(int b, int down); int drag_active(void);
int input_key(UINT m, WPARAM w, LPARAM l);          /* 1: handled here, do not pass on */
void pad_poll(void); extern int g_padok; extern u32 g_fakepad; extern int g_fakestick[4];
extern int g_device;                                /* last used: 0 mouse, 1 keyboard, 2 controller */
void rts_key(int k); int rts_double(void); void rts_mouse(void);     /* src/rts.c */
int input_scroll(int edgex, int edgey, int *dx, int *dy);

/* the page */
enum { NAV_UP = 1, NAV_DOWN, NAV_LEFT, NAV_RIGHT, NAV_OK, NAV_BACK, NAV_RESET, NAV_PGUP, NAV_PGDN };
/* the title screen's menu */
int title_idle(void); void title_frame(void); void title_paint(void); void title_nav(int nav); int title_message(UINT m, WPARAM w, LPARAM l);
void net_lobby(int how);                            /* what the lobby does when it opens: 1 host, 2 look on the local network, 3 join by address */
int settings_open(void); void settings_leave(void); void settings_open_title(void); void settings_open_mission(void);
int settings_message(UINT m, WPARAM w, LPARAM l); void settings_nav(int nav); int settings_capture(int col, int code); int settings_capturing(void);
void settings_flush(int now); void settings_booted(void); void preset_start(void); void notice(const char *s);
void overlay(u8 *out);                                /* frame counter and notices, drawn over the finished frame */

/* provided by the other files */
int video_hdr_not(void); void window_apply(void); int monitor_count(void); int window_sizes(void); void clip_apply(void);
void guest_message(UINT m, WPARAM w, LPARAM l); void game_post_mouse(UINT m); void pointer_move(int dx, int dy);
void sound_apply(void); void music_volume(void); void music_stop(void);
int video_adapters(void); const char *video_adapter(int i); const char *video_current(void);
void video_shot(const char *path, const u8 *px, const u32 *pal, int w, int h);
void video_film(int x, int y, int w, int h, const u32 *rgba, int fw, int fh); int hd_mark(void); void hd_unmark(int mark); void hd_frame(void); void hd_cover(int x, int y, int w, int h);     /* HD art, src/hdart.c */
extern double g_fpsnow; extern int g_beat;
int playing(void); int wide_width(void); void wide_update(void);        /* width of the picture */
int page_off(void);                                 /* where a page of 640x480 stands in it, while one is being drawn */
void film_view(int on);
double now_ms(void); void pace(void); void frame(void); void frame_wait(void); void frame_shown(void); int vsync_on(void); extern u32 g_frames;
#endif
