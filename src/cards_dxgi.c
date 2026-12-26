/* The graphics cards of this PC, for Direct3D 11 and 12. */
#define COBJMACROS
#include "cards_dxgi.h"
static char g_ad[16][80]; static int g_nad = -1;
IDXGIAdapter *card_open(int i) { IDXGIFactory *f; IDXGIAdapter *a = NULL; if (FAILED(CreateDXGIFactory(&IID_IDXGIFactory, (void **)&f))) return NULL; if (FAILED(IDXGIFactory_EnumAdapters(f, i, &a))) a = NULL; IDXGIFactory_Release(f); return a; }
void card_name(IDXGIAdapter *a, char *o, UINT *vendor) { DXGI_ADAPTER_DESC d; IDXGIAdapter_GetDesc(a, &d); WideCharToMultiByte(20127, 0, d.Description, -1, o, 79, NULL, NULL); if (vendor) *vendor = d.VendorId; }
int cards(void) {                                     /* the last one is Windows' own software device */
    int i; if (g_nad < 0) for (g_nad = i = 0; i < 16; i++) { UINT v; IDXGIAdapter *a = card_open(i); if (!a) break; card_name(a, g_ad[g_nad], &v); IDXGIAdapter_Release(a); if (v == 0x1414) break; g_nad++; } return g_nad;
}
const char *card(int i) { return g_ad[i]; }
