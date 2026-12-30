/* HD art: the game's own drawing calls are noted in order and repeated on the graphics card with the larger pictures of art.pack. */
#ifndef HDART_H
#define HDART_H
#include "settings.h"
extern int hd_x;                                      /* pack pictures and the HD canvas are this many times the original: 4, or 5 for a 4K screen; art.pack says it */
#define HX hd_x
#define HD_BC(n) (((n) * HX + 3) & ~3)                /* a side of a picture as it is stored: whole blocks of 4 pixels */
#define HD_SIZE(e) ((u64)HD_BC((e)->w) * HD_BC((e)->h))     /* bytes of its colours, and of its mask */
#define HD_MAXOP 16384
#define HD_PAGE 1024                                  /* a texture page in original pixels; HX times as large */
#define HD_MAXPAGE 16
#define HD_CELL 16
enum { O_COPY, O_RAW, O_UNIT, O_BLEND, O_TINT, O_FILL, O_DIM, O_FILM, O_FOG, O_SOLID, O_GLYPH, O_INK, O_FX,     /* whole rectangle, see-through, team + shadow, effect colours, brightened, one colour, darkened, film, unexplored black, any colour, letter with its rim, a blast or shot of fx.c, letter in one colour (may change from top to bottom) */
       M_FLIP = 16, M_MASK = 32, M_AUX = 64, M_BLINK = 128, M_FLIPY = 256, M_METAL = 512 /* times 0 to 3: how far a vehicle is improved, or a building fortified */, M_PLATE = 2048 /* a building: plates with seams and rivets; with O_SOLID the badge of a rank */, M_RANK = 4096 /* times 0 to 3 */, M_MERC = 16384, M_LIT = 65536 /* the modern look may light it */, M_ROLE = 32768 /* with the badge: what an agent does */ };
#define HAS_IMG(m) (((m) & 15) < O_FILL || ((m) & 15) == O_GLYPH || ((m) & 15) == O_INK)                           /* added to the mode */
typedef struct { u16 kind, id, w, h; u32 flags, zero; u64 col, mask; } HdEnt;     /* as in the file, docs/hdart_format.md */
typedef struct { u32 hash; u8 *aux, *tone /* with art that is not 4x: the mean colour and cover of every original pixel */; s16 page, x, y; u8 ok, bad, has; int holes; } HdImg;      /* aux: 1x RGBA: darken, lighten, where, animated colour */
typedef struct { s16 x, y, w, h, u, v; s32 img; u32 mode; float p[3], q[3]; u32 paint; } HdOp;
typedef struct { int x, y, w, h, fw, fh, used, fresh, direct; u8 *want; u8 *rgba; int upload; } HdFilm;     /* a film picture and the 8-bit pixels it stands for */
#define HD_SIGNS HD_FILMS                              /* one more picture behind the films: the signs of the armies, sign.c */
#define HD_FILMS 5                                    /* the last one is the minimap */
extern HdOp hd_op[HD_MAXOP]; extern int hd_n; extern HdFilm hd_film[HD_FILMS + 1]; extern HdImg *hd_img; extern HdEnt *hd_ent; extern const u8 *hd_file;
extern u8 hd_mask[GWMAX * GH]; extern u8 hd_fog[GWMAX * GH]; extern float hd_gain[3]; extern int hd_left; extern double hd_cpu;
int hd_compose(const u8 *px, const u32 *pal);         /* 1: draw the list; hd_mask says which pixels it does not cover */
void hd_frame(void);                                  /* something else than the game's drawing calls fills the frame now */
void hd_forget(void);                                 /* the graphics card lost the pictures */
int hd_films_only(void);
/* for our own settings pages; x, y on the 8-bit frame. They return the forecast when the pixels are explained, else NULL */
u8 *hd_picture(int slot, int x, int y, int w, int h, const u8 *rgba, int fw, int fh);     /* a picture of our own in full colour, slot 0 or 1; rgba NULL: it is gone. It must stay where it is while it is shown */
u8 *hd_solid(int x, int y, int w, int h, u32 rgb); u8 *hd_role(int x, int y, int role); u8 *hd_wall(int x, int y, int level); u8 *hd_tech(int x, int y, int level); u8 *hd_flame(int x, int y, int lit); u8 *hd_badge(int x, int y, int rank, int merc); u8 *hd_letter(u32 glyph, int x, int y, const u32 *rgb, int n); u8 *hd_piece(u32 pixels, int x, int y, int w, int h, int flip); u8 *hd_shadow(int x, int y);
extern int hd_trust; void hd_begin(void); void hd_keep(void); void hd_back(const u8 *back); void hd_drop(void); int hd_mark(void); void hd_unmark(int mark);
/* hdart_list.c: for the renderers */
typedef struct { float x, y, w, h, u, v, ax, ay, iw, ih; u32 page, mode; float p[4], q[4]; } HdInst;     /* 80 bytes, read by the shaders */
#define HD_LIGHTS 16
#define HD_LOOK ((g_set[S_LOOK] - 50) / 50.f)            /* -1 the original pixels, 0 HD art, 1 the modern look */
void hd_fx(int x, int y, int w, int h, int flip, int kind, int margin, const float *rgb, const float *how);     /* fx.c */
int hd_wreck(int id, int x, int y, int flip, float k);
void hd_sign(int x, int y, int h, int cell, int cells, float turn); void hd_dots(int x, int y, const u8 *px, int w, int h);
extern int hd_hue; extern float hd_hue_rgb[3];           /* what is drawn now glows in this colour */
#define M_SWAY (1 << 22)     /* a tree: its top moves in the wind by q[0] HD pixels */
#define M_HUE (1 << 21)
#define M_FADE (1 << 23)       /* times 0 to 31: how faint, while the slider goes from the HD art to the modern art */
#define M_PAINT (1u << 28)      /* the whole unit in the colour paint, as the player likes it */
#define M_NEW (1u << 29)        /* a picture of modern.pack: where it is solid its shadow mask tells what is paint */
#define E_MODERN 2            /* HdEnt.flags: from modern.pack */
int hd_made(int id);                                  /* what a tile is made of: 0 ground and the like, 1 soldier, 2 vehicle, 3 wood, 4 rock, 5 concrete, 6 steel building */
int hd_scene(HdInst *o);                              /* the number of entries behind the notes: the time, and what gives light */
int hd_place(HdImg *g, int w, int h, int pages, int (*grow)(int n)); int hd_load_all(int (*load)(int i));
int hd_instances(HdInst *o); int hd_cells(u32 *c);
#endif
