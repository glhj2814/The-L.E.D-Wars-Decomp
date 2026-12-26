/* Better sounds made by tools/hdaudio/make_sound.py, played in place of the originals. The game sees only the original buffers. */
#ifndef HDSOUND_H
#define HDSOUND_H
#include "host.h"
#include <dsound.h>

void hds_start(void);                                 /* once, when the folders are known */
/* Effects and voices. id is the host's buffer number, o the buffer holding the original sound. */
IDirectSoundBuffer *hds_pick(int id, IDirectSound *ds, IDirectSoundBuffer *o, const u8 *mem, u32 size);   /* before Play: the buffer to play */
IDirectSoundBuffer *hds_active(int id, IDirectSoundBuffer *o);                /* for Stop and GetStatus */
HRESULT hds_position(int id, IDirectSoundBuffer *o, DWORD *play, DWORD *write);  /* in bytes of the original */
HRESULT hds_seek(int id, IDirectSoundBuffer *o, DWORD pos);
void hds_sync(int id, IDirectSoundBuffer *o);                                 /* after volume, pan or frequency changed */
void hds_unlock(int id, IDirectSoundBuffer *o);                               /* after the game rewrote the sound */
void hds_release(int id);

/* Film sound */
typedef struct HdTrack HdTrack;
HdTrack *hds_film_open(const char *name, const void *smk, size_t n, int track, WAVEFORMATEX *w);   /* NULL: use the original; else w is changed */
const void *hds_film_chunk(HdTrack *h, int frame, const void *p, unsigned *n);  /* the sound that replaces frame's chunk p */
void hds_film_close(HdTrack *h);
#endif
