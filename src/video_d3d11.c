/* Direct3D 11 output. The GPU looks up the palette, optionally redraws the picture at three times its size (HD), and scales it to the window. */
#define COBJMACROS
#define INITGUID
#include "video_d3d11.h"
#include "cards_dxgi.h"
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#define HD 3                                         /* HD picture is this many times the original */
static ID3D11Device *dev; static ID3D11DeviceContext *ctx; static IDXGISwapChain *sc; static ID3D11RenderTargetView *rtv, *crtv, *hrtv;
static ID3D11Texture2D *tex, *ptex; static ID3D11ShaderResourceView *isrv[2], *csrv, *hsrv; static ID3D11VertexShader *vs; static ID3D11PixelShader *ps_pal, *ps_hd, *ps_out; static ID3D11Buffer *cb;
static int cw, ch, g_hdr; static float g_k[12]; static HWND win;     /* g_hdr: the window shows HDR now */
static char g_now[80] = "-";
static const char *current(void) { return g_now; }

#include "hlsl_frame.h"
static int fail(const char *w, HRESULT h) { LOG("video: %s failed (%08lx)", w, h); return 0; }
static void target(void) {
    ID3D11Texture2D *bb; RECT r; GetClientRect(win, &r); if (r.right < 1) r.right = 1; if (r.bottom < 1) r.bottom = 1;
    if (rtv && r.right == cw && r.bottom == ch && g_hdr == hdr_wanted()) return;
    cw = r.right; ch = r.bottom;
    ID3D11DeviceContext_OMSetRenderTargets(ctx, 0, NULL, NULL); if (rtv) ID3D11RenderTargetView_Release(rtv); rtv = NULL;
    if (g_hdr != hdr_wanted()) { IDXGISwapChain3 *c; g_hdr = hdr_wanted(); IDXGISwapChain_ResizeBuffers(sc, 0, cw, ch, g_hdr ? DXGI_FORMAT_R10G10B10A2_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM, 0); LOG("video: HDR %s", g_hdr ? "on" : "off");
        if (SUCCEEDED(IDXGISwapChain_QueryInterface(sc, &IID_IDXGISwapChain3, (void **)&c))) { HRESULT h = IDXGISwapChain3_SetColorSpace1(c, g_hdr ? DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020 : DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709); if (FAILED(h)) fail("HDR", h); IDXGISwapChain3_Release(c); } }
    else IDXGISwapChain_ResizeBuffers(sc, 0, cw, ch, DXGI_FORMAT_UNKNOWN, 0);
    if (SUCCEEDED(IDXGISwapChain_GetBuffer(sc, 0, &IID_ID3D11Texture2D, (void **)&bb))) { ID3D11Device_CreateRenderTargetView(dev, (ID3D11Resource *)bb, NULL, &rtv); ID3D11Texture2D_Release(bb); }
}
static HRESULT canvas(int w, int h, ID3D11RenderTargetView **r, ID3D11ShaderResourceView **s, ID3D11Texture2D **keep) {
    D3D11_TEXTURE2D_DESC t = {0}; ID3D11Texture2D *x; HRESULT e; t.Width = w; t.Height = h; t.MipLevels = t.ArraySize = 1; t.Format = DXGI_FORMAT_R8G8B8A8_UNORM; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    if (FAILED(e = ID3D11Device_CreateTexture2D(dev, &t, NULL, &x))) return e; ID3D11Device_CreateRenderTargetView(dev, (ID3D11Resource *)x, NULL, r); if (s) ID3D11Device_CreateShaderResourceView(dev, (ID3D11Resource *)x, NULL, s); if (keep) *keep = x; else ID3D11Texture2D_Release(x); return S_OK;
}
static ID3D11PixelShader *pixel(const char *n) {
    ID3DBlob *b = NULL, *e = NULL; ID3D11PixelShader *p = NULL; HRESULT h = D3DCompile(shader, sizeof shader - 1, NULL, NULL, NULL, n, "ps_5_0", 0, 0, &b, &e);
    if (FAILED(h)) { fail(e ? ID3D10Blob_GetBufferPointer(e) : n, h); return NULL; } ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(b), ID3D10Blob_GetBufferSize(b), NULL, &p); ID3D10Blob_Release(b); return p;
}
#define DROP(T, x) do { if (x) T##_Release(x); x = NULL; } while (0)
static int sized(void) {                             /* everything that depends on the width of the picture */
    static int have; D3D11_TEXTURE2D_DESC t = {0}; HRESULT h; if (have == g_w) return 1; have = g_w; DROP(ID3D11Texture2D, tex); DROP(ID3D11ShaderResourceView, isrv[0]); DROP(ID3D11ShaderResourceView, csrv); DROP(ID3D11ShaderResourceView, hsrv); DROP(ID3D11RenderTargetView, crtv); DROP(ID3D11RenderTargetView, hrtv);
    t.Width = g_w; t.Height = GH; t.MipLevels = t.ArraySize = 1; t.Format = DXGI_FORMAT_R8_UINT; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(h = ID3D11Device_CreateTexture2D(dev, &t, NULL, &tex)) || FAILED(h = canvas(g_w, GH, &crtv, &csrv, NULL)) || FAILED(h = canvas(g_w * HD, GH * HD, &hrtv, &hsrv, NULL))) { have = 0; return fail("canvas", h); }
    ID3D11Device_CreateShaderResourceView(dev, (ID3D11Resource *)tex, NULL, &isrv[0]); return 1;
}
static int init(HWND w) {
    DXGI_SWAP_CHAIN_DESC d = {0}; D3D11_TEXTURE2D_DESC t = {0}; ID3DBlob *b = NULL, *e = NULL; HRESULT h; IDXGIFactory *fac; D3D11_BUFFER_DESC q = {48, D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER};
    if (dev) return 1;
    win = w; d.BufferCount = 2; d.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.OutputWindow = w; d.SampleDesc.Count = 1; d.Windowed = TRUE; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    { int k = g_set[S_DEVICE], n = cards(); IDXGIAdapter *a = k && k <= n ? card_open(k - 1) : NULL; h = E_FAIL;
      if (a) { h = D3D11CreateDeviceAndSwapChain(a, D3D_DRIVER_TYPE_UNKNOWN, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &d, &sc, &dev, NULL, &ctx); IDXGIAdapter_Release(a); }
      if (k > n) h = D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_WARP, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &d, &sc, &dev, NULL, &ctx); }
    if (FAILED(h)) h = D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &d, &sc, &dev, NULL, &ctx);
    if (FAILED(h)) h = D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_WARP, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &d, &sc, &dev, NULL, &ctx);
    if (FAILED(h)) return fail("device", h);
    { IDXGIDevice *x; IDXGIAdapter *a; if (SUCCEEDED(ID3D11Device_QueryInterface(dev, &IID_IDXGIDevice, (void **)&x))) { if (SUCCEEDED(IDXGIDevice_GetAdapter(x, &a))) { card_name(a, g_now, NULL); IDXGIAdapter_Release(a); } IDXGIDevice_Release(x); } }
    if (SUCCEEDED(IDXGISwapChain_GetParent(sc, &IID_IDXGIFactory, (void **)&fac))) { IDXGIFactory_MakeWindowAssociation(fac, w, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER); IDXGIFactory_Release(fac); }
    ID3D11Device_CreateBuffer(dev, &q, NULL, &cb);
    t.MipLevels = t.ArraySize = 1; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    t.Width = 256; t.Height = 1; t.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    if (FAILED(h = ID3D11Device_CreateTexture2D(dev, &t, NULL, &ptex))) return fail("palette texture", h);
    ID3D11Device_CreateShaderResourceView(dev, (ID3D11Resource *)ptex, NULL, &isrv[1]);
    if (FAILED(h = D3DCompile(shader, sizeof shader - 1, NULL, NULL, NULL, "vs", "vs_5_0", 0, 0, &b, &e))) return fail(e ? ID3D10Blob_GetBufferPointer(e) : "vs", h);
    ID3D11Device_CreateVertexShader(dev, ID3D10Blob_GetBufferPointer(b), ID3D10Blob_GetBufferSize(b), NULL, &vs); ID3D10Blob_Release(b);
    if (!(ps_pal = pixel("ps_pal")) || !(ps_out = pixel("ps_out")) || !(ps_hd = pixel("ps_hd"))) return 0;
    LOG("video: Direct3D 11 ready on %s", g_now); return 1;
}
static void pass(ID3D11RenderTargetView *to, ID3D11PixelShader *ps, ID3D11ShaderResourceView *from, float x, float y, float w, float h) {
    D3D11_VIEWPORT v = {0}; ID3D11ShaderResourceView *none = NULL; v.TopLeftX = x; v.TopLeftY = y; v.Width = w; v.Height = h; v.MaxDepth = 1;
    ID3D11DeviceContext_PSSetShaderResources(ctx, 2, 1, &none); ID3D11DeviceContext_OMSetRenderTargets(ctx, 1, &to, NULL); ID3D11DeviceContext_PSSetShaderResources(ctx, 2, 1, &from); ID3D11DeviceContext_RSSetViewports(ctx, 1, &v); ID3D11DeviceContext_PSSetShader(ctx, ps, NULL, 0); ID3D11DeviceContext_Draw(ctx, 3, 0);
}
static void last(ID3D11RenderTargetView *to, ID3D11ShaderResourceView *p, float x, float y, float w, float h) { frame_extra(g_k, hdgpu_lit(p)); ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)cb, 0, NULL, g_k, 0, 0); pass(to, ps_out, p, x, y, w, h); }     /* into the window */
static ID3D11ShaderResourceView *g_art;              /* the HD art picture in the window, if the last one was */
static ID3D11ShaderResourceView *picture(const u8 *px, const u32 *pal, int again) {     /* the finished frame in full colour, enlarged when HD is on */
    int hd = g_set[S_FILTER] >= 3; float *k = g_k, q[8] = {g_set[S_BRIGHTNESS] / 100.f, g_set[S_CONTRAST] / 100.f, g_set[S_COLOUR] / 100.f, g_set[S_SCANLINES] / 100.f * .7f, (float)g_set[S_FILTER], (float)g_w, GH, (float)HX}; memcpy(k, q, sizeof q);
    ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)tex, 0, NULL, px, g_w, 0); ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)ptex, 0, NULL, pal, 1024, 0); ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)cb, 0, NULL, k, 0, 0);
    ID3D11DeviceContext_IASetPrimitiveTopology(ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ID3D11DeviceContext_VSSetShader(ctx, vs, NULL, 0); ID3D11DeviceContext_PSSetConstantBuffers(ctx, 0, 1, &cb); ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 2, isrv);
    if (again && g_set[S_FILTER] == 4 && g_art) return g_art;     /* a script may run in the middle of the next frame, whose notes are no longer those of this picture */
    pass(crtv, ps_pal, NULL, 0, 0, (float)g_w, GH);
    if (g_set[S_FILTER] == 4) { ID3D11ShaderResourceView *a = hd_compose(px, pal) ? hdgpu_draw(dev, ctx, csrv, isrv[1]) : NULL; ID3D11DeviceContext_VSSetShader(ctx, vs, NULL, 0); if (a) return a; k[4] = 3; ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)cb, 0, NULL, k, 0, 0); }     /* HD art, or the filter where there is none */
    if (hd) pass(hrtv, ps_hd, csrv, 0, 0, (float)g_w * HD, GH * HD); return hd ? hsrv : csrv;
}
static void draw(const u8 *px, const u32 *pal) {
    float black[4] = {0, 0, 0, 1}; int x0 = 0, y0 = 0, x1 = g_w, y1 = GH; ID3D11ShaderResourceView *p; if (!dev || !ps_hd) return;
    target(); if (!rtv || !sized()) return; p = picture(px, pal, 0); g_art = p != csrv && p != hsrv ? p : NULL; to_client(&x0, &y0); to_client(&x1, &y1);
    ID3D11DeviceContext_ClearRenderTargetView(ctx, rtv, black); last(rtv, p, (float)x0, (float)y0, (float)(x1 - x0), (float)(y1 - y0)); ID3D11DeviceContext_Flush(ctx); frame_wait(); IDXGISwapChain_Present(sc, vsync_on(), 0); frame_shown();
}
static void shot(const char *path, const u8 *px, const u32 *pal, int w, int h) {
    ID3D11RenderTargetView *r = NULL; ID3D11Texture2D *x = NULL, *s = NULL; D3D11_TEXTURE2D_DESC t; D3D11_MAPPED_SUBRESOURCE q;
    if (!dev || !sized() || FAILED(canvas(w, h, &r, NULL, &x))) return; last(r, picture(px, pal, 1), 0, 0, (float)w, (float)h);
    ID3D11Texture2D_GetDesc(x, &t); t.Usage = D3D11_USAGE_STAGING; t.BindFlags = 0; t.CPUAccessFlags = D3D11_CPU_ACCESS_READ; ID3D11Device_CreateTexture2D(dev, &t, NULL, &s); ID3D11DeviceContext_CopyResource(ctx, (ID3D11Resource *)s, (ID3D11Resource *)x);
    if (SUCCEEDED(ID3D11DeviceContext_Map(ctx, (ID3D11Resource *)s, 0, D3D11_MAP_READ, 0, &q))) { shot_write(path, q.pData, q.RowPitch, w, h); ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)s, 0); }
    if (g_set[S_FILTER] == 4) LOG("hd art: %s: %d calls, %.1f%% of the picture from the pack, %.2f ms processor, %.2f ms graphics, %d pages", path, hd_n, hd_n ? 100 - 100. * hd_left / (g_w * GH) : 0, hd_cpu, hdgpu_ms(), hdgpu_pages());
    ID3D11Texture2D_Release(s); ID3D11RenderTargetView_Release(r); ID3D11Texture2D_Release(x);
}
const Video video_d3d11 = {"d3d11", init, draw, shot, cards, card, current};
