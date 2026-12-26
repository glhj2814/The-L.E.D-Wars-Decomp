/* The player's own sounds for War of Attrition: warsound.c. The two at the end are in host_media.c. */
#ifndef WARSOUND_H
#define WARSOUND_H
#include <dsound.h>
void warsound_frame(void); void warsound_defeat(void);
IDirectSound *sound_device(void); long sound_volume(int vol);     /* with the master volume, and silent where the game is silent */
#endif
