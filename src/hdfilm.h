/* HD films made by tools/hdart/make_films.py (docs/hdfilm_format.md). */
#ifndef HDFILM_H
#define HDFILM_H
#include "host.h"
typedef struct HdFilm HdFilm;
HdFilm *hdfilm_open(const char *smk_path);          /* game path of the .smk; NULL if there is no matching HD film */
/* RGBA, R in the low byte; NULL if the frame cannot be read. Valid until the next call or close. */
const u32 *hdfilm_frame(HdFilm *, int index, int *w, int *h);
void hdfilm_close(HdFilm *);
/* provided by the video code: the film frame now shown in this rectangle of the 640x480 picture */
void video_film(int x, int y, int w, int h, const u32 *rgba, int fw, int fh);
#endif
