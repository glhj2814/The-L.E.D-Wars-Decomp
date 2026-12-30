/* The banners of the armies in War of Attrition, for the menu where the player chooses whom to lead. tools/emblems/make_emblems.py draws them, from curves of our own; nothing of the original game is
   in them. Here they are unpacked and hung on a dark wall. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "banner.h"
#include "banners.h"
#define W (BANNER_W * BANNER_S)
#define H (BANNER_H * BANNER_S)
#define ONE (1024 + W * H)                            /* a palette, colours already times alpha, then a byte for each pixel */
int unpack_raw(const unsigned char *in, unsigned nin, unsigned char *out, unsigned nout);
void banner_draw(int which, unsigned char *rgba) {    /* W by H pixels */
    static unsigned char *all; static int tried; const unsigned char *b, *p; int i, k; if (!tried) { tried = 1; if ((all = malloc(BANNERS * ONE)) != NULL && !unpack_raw(g_banners, sizeof g_banners, all, BANNERS * ONE)) { free(all); all = NULL; } }
    b = all ? all + (unsigned)which % BANNERS * ONE : NULL;
    for (i = 0; i < W * H; i++) { static const float tone[3] = {1.15f, .75f, .6f}; float r = hypotf(i % W / (float)W - .5f, i / W / (float)H - .45f), l = 1 - 1.25f * r, wall = 26 * (l > 0 ? l : 0) + 5; p = b ? b + 4 * b[1024 + i] : NULL;
        for (k = 0; k < 3; k++) { int v = (int)(wall * tone[k] * (p ? (255 - p[3]) / 255.f : 1) + (p ? p[k] : 0) + .5f); rgba[4 * i + k] = (unsigned char)(v > 255 ? 255 : v); } rgba[4 * i + 3] = 255; }
}
