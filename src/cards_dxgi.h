#ifndef CARDS_DXGI_H
#define CARDS_DXGI_H
#include "video.h"
#include <dxgi1_4.h>
int cards(void); const char *card(int i); IDXGIAdapter *card_open(int i); void card_name(IDXGIAdapter *a, char *o, UINT *vendor);
#endif
