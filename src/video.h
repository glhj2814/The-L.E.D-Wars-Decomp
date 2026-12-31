/* A renderer shows the finished 8-bit frame in the window, with the HD art drawn from the notes in hdart.h. ledwars.exe holds the one chosen when
   it was built (LEDWARS_RENDERERS in CMakeLists.txt); a developer's build may hold several, then LEDWARS_RENDERER=name picks one. */
#ifndef VIDEO_H
#define VIDEO_H
#include "settings.h"
typedef struct {
    const char *name;
    int (*init)(HWND w);
    void (*draw)(const u8 *px, const u32 *pal);
    void (*shot)(const char *path, const u8 *px, const u32 *pal, int w, int h);     /* test aid: what the GPU would show in a window of w x h */
    int (*adapters)(void); const char *(*adapter)(int i);                          /* graphics cards to choose from; -1: it cannot choose */
    const char *(*current)(void);
} Video;
extern const Video video_d3d11, video_d3d12, video_vulkan, video_opengl;
int hdr_wanted(void);                               /* HDR is on, and renderer and screen can */
void frame_extra(float *k, int lit);                 /* the last four constants of the frame: sharpening, white and peak in nits (0: no HDR), whether the fourth channel says what shines */
void shot_write(const char *path, const u8 *rgba, int pitch, int w, int h);
#endif
