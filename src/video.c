/* Picks the renderer. */
#include "video.h"
static const Video *const all[] = {
#ifdef LEDWARS_D3D11
    &video_d3d11,
#endif
#ifdef LEDWARS_D3D12
    &video_d3d12,
#endif
#ifdef LEDWARS_VULKAN
    &video_vulkan,
#endif
#ifdef LEDWARS_OPENGL
    &video_opengl,
#endif
};
static const Video *v(void) {
    static const Video *p; const char *e; int i; if (p) return p; p = all[0];
    if ((e = getenv("LEDWARS_RENDERER"))) for (i = 0; i < (int)(sizeof all / sizeof *all); i++) if (!_stricmp(all[i]->name, e)) p = all[i]; return p;
}
int video_init(HWND w) { static int state; if (!state) state = v()->init(w) ? 1 : -1; return state > 0; }
void video_draw(const u8 *px, const u32 *pal) { v()->draw(px, pal); }
void video_shot(const char *path, const u8 *px, const u32 *pal, int w, int h) { v()->shot(path, px, pal, w, h); }
int video_adapters(void) { return v()->adapters(); }
const char *video_adapter(int i) { return i >= 0 && i < video_adapters() ? v()->adapter(i) : "-"; }
const char *video_current(void) { return v()->current(); }
void shot_write(const char *path, const u8 *rgba, int pitch, int w, int h) {
    BITMAPFILEHEADER bf = {0x4d42}; BITMAPINFOHEADER bi = {40, w, -h, 1, 32}; int i, j; FILE *f = fopen(path, "wb"); if (!f) return;
    bf.bfOffBits = 54; bf.bfSize = 54 + w * h * 4; fwrite(&bf, 14, 1, f); fwrite(&bi, 40, 1, f);
    for (j = 0; j < h; j++) for (i = 0; i < w; i++) { u32 c = ((const u32 *)(rgba + (size_t)j * pitch))[i]; c = (c & 0xff00) | (c & 255) << 16 | (c >> 16 & 255); fwrite(&c, 4, 1, f); } fclose(f);
}
