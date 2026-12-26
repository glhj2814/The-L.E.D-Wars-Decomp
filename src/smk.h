/* Smacker video (.smk, SMK2 and SMK4) decoder working on a file held in memory. */
#ifndef SMK_H
#define SMK_H
#include <stddef.h>

typedef struct Smk Smk;

typedef struct {
    int width, height, frames;
    double ms_per_frame;
    int y_scale;                    /* 2 if rows are meant to be shown doubled or interlaced, else 1 */
    struct { int present, rate, bits, channels, compressed; unsigned unpacked_size; } audio[7];
                                    /* unpacked_size: largest PCM chunk any frame carries */
} SmkInfo;

Smk *smk_open_memory(const void *data, size_t size);    /* copies data; NULL on a bad file */
void smk_close(Smk *);
void smk_info(const Smk *, SmkInfo *);

/* Decode frame 0..frames-1; 0 on success. Going backwards restarts from frame 0. If the file has a
   ring frame, index == frames is also accepted: it turns the last frame back into the first one.
   A damaged frame returns nonzero but playback can carry on with the next one. */
int smk_decode_frame(Smk *, int index);

/* These describe the last decoded frame and stay valid until the next smk_decode_frame/smk_close. */
const unsigned char *smk_pixels(const Smk *);                   /* width*height, 8-bit, top-down */
const unsigned char *smk_palette(const Smk *, int *changed);    /* 256*3 RGB; changed may be NULL */
const void *smk_audio(const Smk *, int track, unsigned *bytes); /* 8-bit unsigned or 16-bit signed PCM; NULL if none */
#endif
