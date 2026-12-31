/* HD art, the graphics card's half in Direct3D 11: keeps the pictures of the pack in texture pages and draws the noted calls into a canvas HX times the size of the frame. */
#define COBJMACROS
#include "video_d3d11.h"
#include <d3dcompiler.h>
#define DROP(T, x) do { if (x) T##_Release(x); x = NULL; } while (0)
static ID3D11Device *D; static ID3D11DeviceContext *X;
static ID3D11Texture2D *t_page[3]; static ID3D11ShaderResourceView *s_page[3], *s_inst, *s_cell, *s_mask, *s_fog, *s_canvas, *s_film[HD_FILMS + 1]; static ID3D11Texture2D *t_mask, *t_fog, *t_film[HD_FILMS + 1];
static ID3D11Buffer *b_inst, *b_cell, *b_c; static ID3D11RenderTargetView *r_canvas; static ID3D11VertexShader *v_art, *v_cell; static ID3D11PixelShader *p_art, *p_film, *p_over, *p_mod; static ID3D11VertexShader *v_full; static ID3D11ShaderResourceView *s_lit; static ID3D11RenderTargetView *r_lit; static ID3D11BlendState *bl_dual, *bl_over; static ID3D11SamplerState *smp;
static int g_pages, g_failed, g_cw; static ID3D11Query *g_q[4][3]; static int g_qi, g_qn; static double g_ms;

#include "hlsl_art.h"
static int bad(const char *w, HRESULT h) { LOG("hd art: %s failed (%08lx), using the HD filter", w, h); g_failed = 1; return 0; }
static ID3DBlob *comp(const char *n, const char *t) { ID3DBlob *b = NULL, *e = NULL; HRESULT h = D3DCompile(code, sizeof code - 1, NULL, NULL, NULL, n, t, 0, 0, &b, &e); if (FAILED(h)) { bad(e ? ID3D10Blob_GetBufferPointer(e) : n, h); b = NULL; } if (e) ID3D10Blob_Release(e); return b; }
static ID3D11VertexShader *vtx(const char *n) { ID3D11VertexShader *s = NULL; ID3DBlob *b = comp(n, "vs_5_0"); if (b) { ID3D11Device_CreateVertexShader(D, ID3D10Blob_GetBufferPointer(b), ID3D10Blob_GetBufferSize(b), NULL, &s); ID3D10Blob_Release(b); } return s; }
static ID3D11PixelShader *pix(const char *n) { ID3D11PixelShader *s = NULL; ID3DBlob *b = comp(n, "ps_5_0"); if (b) { ID3D11Device_CreatePixelShader(D, ID3D10Blob_GetBufferPointer(b), ID3D10Blob_GetBufferSize(b), NULL, &s); ID3D10Blob_Release(b); } return s; }
static int listbuf(int n, int size, ID3D11Buffer **b, ID3D11ShaderResourceView **s) { D3D11_BUFFER_DESC d = {0}; HRESULT h; d.ByteWidth = n * size; d.Usage = D3D11_USAGE_DYNAMIC; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE; d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED; d.StructureByteStride = size; if (FAILED(h = ID3D11Device_CreateBuffer(D, &d, NULL, b)) || FAILED(h = ID3D11Device_CreateShaderResourceView(D, (ID3D11Resource *)*b, NULL, s))) return bad("list", h); return 1; }
static int setup(ID3D11Device *dev, ID3D11DeviceContext *ctx) {
    D3D11_BLEND_DESC b = {0}; D3D11_SAMPLER_DESC s = {0}; D3D11_BUFFER_DESC c = {32, D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER}; int i; double t = now_ms(); if (D) return !g_failed; D = dev; X = ctx;
    if (!(v_art = vtx("vs_art")) || !(v_cell = vtx("vs_cell")) || !(p_art = pix("ps_art")) || !(p_film = pix("ps_film")) || !(p_over = pix("ps_over")) || !(p_mod = pix("ps_modern")) || !(v_full = vtx("vs_full"))) { g_failed = 1; return 0; }
    if (!listbuf(HD_MAXOP + 1 + HD_LIGHTS, sizeof(HdInst), &b_inst, &s_inst) || !listbuf(GWMAX * GH / HD_CELL / HD_CELL, 4, &b_cell, &s_cell)) return 0; ID3D11Device_CreateBuffer(D, &c, NULL, &b_c);
    b.RenderTarget[0].BlendEnable = TRUE; b.RenderTarget[0].SrcBlend = b.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE; b.RenderTarget[0].DestBlend = D3D11_BLEND_SRC1_COLOR; b.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_SRC1_ALPHA; b.RenderTarget[0].BlendOp = b.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD; b.RenderTarget[0].RenderTargetWriteMask = 15; ID3D11Device_CreateBlendState(D, &b, &bl_dual);
    b.RenderTarget[0].DestBlend = b.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA; ID3D11Device_CreateBlendState(D, &b, &bl_over);
    s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; s.ComparisonFunc = D3D11_COMPARISON_NEVER; s.MaxLOD = D3D11_FLOAT32_MAX; ID3D11Device_CreateSamplerState(D, &s, &smp);
    if (!bl_dual || !bl_over || !smp || !b_c) return bad("state", 0);
    if (g_test) for (i = 0; i < 4; i++) { D3D11_QUERY_DESC q = {D3D11_QUERY_TIMESTAMP}; ID3D11Device_CreateQuery(D, &q, &g_q[i][0]); ID3D11Device_CreateQuery(D, &q, &g_q[i][1]); q.Query = D3D11_QUERY_TIMESTAMP_DISJOINT; ID3D11Device_CreateQuery(D, &q, &g_q[i][2]); }
    LOG("hd art: graphics ready in %.0f ms", now_ms() - t); return 1;
}

/* ---- texture pages: colour, mask, and the 1x layer, all with the same places ---- */
static int pages(int n) {
    static const DXGI_FORMAT f[3] = {DXGI_FORMAT_BC3_UNORM, DXGI_FORMAT_BC5_UNORM, DXGI_FORMAT_R8G8B8A8_UNORM}; ID3D11Texture2D *t[3] = {0}; ID3D11ShaderResourceView *s[3] = {0}; int i, k;
    for (i = 0; i < 3; i++) { D3D11_TEXTURE2D_DESC d = {0}; HRESULT h; d.Width = d.Height = i == 2 ? HD_PAGE : HD_PAGE * HX; d.MipLevels = 1; d.ArraySize = n; d.Format = f[i]; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(h = ID3D11Device_CreateTexture2D(D, &d, NULL, &t[i])) || FAILED(h = ID3D11Device_CreateShaderResourceView(D, (ID3D11Resource *)t[i], NULL, &s[i]))) { for (k = 0; k < 3; k++) { DROP(ID3D11Texture2D, t[k]); DROP(ID3D11ShaderResourceView, s[k]); } LOG("hd art: no memory for %d pages (%08lx)", n, h); return 0; } }
    for (i = 0; i < 3; i++) { for (k = 0; k < g_pages; k++) ID3D11DeviceContext_CopySubresourceRegion(X, (ID3D11Resource *)t[i], k, 0, 0, 0, (ID3D11Resource *)t_page[i], k, NULL); DROP(ID3D11Texture2D, t_page[i]); DROP(ID3D11ShaderResourceView, s_page[i]); t_page[i] = t[i]; s_page[i] = s[i]; }
    g_pages = n; return 1;
}
static int load(int i) {
    HdImg *g = &hd_img[i]; HdEnt *e = &hd_ent[i]; D3D11_BOX b = {0}; if (g->page >= 0) return 1; if (!hd_place(g, e->w, e->h, g_pages, pages)) { g->page = -1; return 0; }
    b.left = g->x * HX; b.top = g->y * HX; b.right = b.left + HD_BC(e->w); b.bottom = b.top + HD_BC(e->h); b.back = 1;
    ID3D11DeviceContext_UpdateSubresource(X, (ID3D11Resource *)t_page[0], g->page, &b, hd_file + e->col, HD_BC(e->w) * 4, 0); if (e->mask) ID3D11DeviceContext_UpdateSubresource(X, (ID3D11Resource *)t_page[1], g->page, &b, hd_file + e->mask, HD_BC(e->w) * 4, 0);
    if (g->has) { b.left = g->x; b.top = g->y; b.right = b.left + e->w; b.bottom = b.top + e->h; ID3D11DeviceContext_UpdateSubresource(X, (ID3D11Resource *)t_page[2], g->page, &b, g->aux, e->w * 4, 0); } return 1;
}
static void film_load(int i) {
    HdFilm *f = &hd_film[i]; D3D11_TEXTURE2D_DESC d = {0}; if (!f->used || (!f->upload && s_film[i])) return; if (t_film[i]) { ID3D11Texture2D_GetDesc(t_film[i], &d); if ((int)d.Width != f->fw || (int)d.Height != f->fh) { DROP(ID3D11Texture2D, t_film[i]); DROP(ID3D11ShaderResourceView, s_film[i]); } }
    if (!t_film[i]) { memset(&d, 0, sizeof d); d.Width = f->fw; d.Height = f->fh; d.MipLevels = d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; if (FAILED(ID3D11Device_CreateTexture2D(D, &d, NULL, &t_film[i]))) return; ID3D11Device_CreateShaderResourceView(D, (ID3D11Resource *)t_film[i], NULL, &s_film[i]); }
    ID3D11DeviceContext_UpdateSubresource(X, (ID3D11Resource *)t_film[i], 0, NULL, f->rgba, f->fw * 4, 0); f->upload = 0;
}

/* ---- the frame ---- */
static int g_full = 1;                                /* the mask on the graphics card is not all zero */
static int sized(void) {
    D3D11_TEXTURE2D_DESC d = {0}; ID3D11Texture2D *t; HRESULT h; if (g_cw == g_w) return 1; g_cw = 0; DROP(ID3D11RenderTargetView, r_lit); DROP(ID3D11ShaderResourceView, s_lit); DROP(ID3D11RenderTargetView, r_canvas); DROP(ID3D11ShaderResourceView, s_canvas); DROP(ID3D11Texture2D, t_fog); DROP(ID3D11ShaderResourceView, s_fog); DROP(ID3D11Texture2D, t_mask); DROP(ID3D11ShaderResourceView, s_mask);
    d.Width = g_w * HX; d.Height = GH * HX; d.MipLevels = d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    if (FAILED(h = ID3D11Device_CreateTexture2D(D, &d, NULL, &t))) return bad("canvas", h); ID3D11Device_CreateRenderTargetView(D, (ID3D11Resource *)t, NULL, &r_canvas); ID3D11Device_CreateShaderResourceView(D, (ID3D11Resource *)t, NULL, &s_canvas); ID3D11Texture2D_Release(t);
    if (FAILED(h = ID3D11Device_CreateTexture2D(D, &d, NULL, &t))) return bad("canvas", h); ID3D11Device_CreateRenderTargetView(D, (ID3D11Resource *)t, NULL, &r_lit); ID3D11Device_CreateShaderResourceView(D, (ID3D11Resource *)t, NULL, &s_lit); ID3D11Texture2D_Release(t);
    d.Width = g_w; d.Height = GH; d.Format = DXGI_FORMAT_R8_UINT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE; if (FAILED(h = ID3D11Device_CreateTexture2D(D, &d, NULL, &t_mask))) return bad("mask", h); ID3D11Device_CreateShaderResourceView(D, (ID3D11Resource *)t_mask, NULL, &s_mask);
    d.Format = DXGI_FORMAT_R8_UNORM; if (FAILED(h = ID3D11Device_CreateTexture2D(D, &d, NULL, &t_fog))) return bad("fog", h); ID3D11Device_CreateShaderResourceView(D, (ID3D11Resource *)t_fog, NULL, &s_fog); g_cw = g_w; g_full = 1; return 1;
}
static void timing(int end) {
    ID3D11Query **q = g_q[g_qi]; UINT64 a, b; D3D11_QUERY_DATA_TIMESTAMP_DISJOINT j; static u32 k; static int on; if (!end) on = !(k++ & 15); if (!q[2] || !on) return;     /* one frame in 16: asking costs time too */
    if (!end) { if (g_qn >= 4 && ID3D11DeviceContext_GetData(X, (ID3D11Asynchronous *)q[2], &j, sizeof j, 0) == S_OK && ID3D11DeviceContext_GetData(X, (ID3D11Asynchronous *)q[0], &a, 8, 0) == S_OK && ID3D11DeviceContext_GetData(X, (ID3D11Asynchronous *)q[1], &b, 8, 0) == S_OK && !j.Disjoint) g_ms = g_ms * .9 + (b - a) * 100.0 / j.Frequency; ID3D11DeviceContext_Begin(X, (ID3D11Asynchronous *)q[2]); ID3D11DeviceContext_End(X, (ID3D11Asynchronous *)q[0]); }
    else { ID3D11DeviceContext_End(X, (ID3D11Asynchronous *)q[1]); ID3D11DeviceContext_End(X, (ID3D11Asynchronous *)q[2]); g_qi = (g_qi + 1) & 3; g_qn++; }
}
int hdgpu_lit(ID3D11ShaderResourceView *p) { return p && p == s_lit; }     /* a picture with the modern light: its fourth channel says what shines */
double hdgpu_ms(void) { return g_ms; } int hdgpu_pages(void) { return g_pages; }
static void base(int n) { struct { float w, h; u32 base, pad; float gain[4]; } k = {(float)g_w, GH, n, hd_n | HX << 24, {hd_gain[0], hd_gain[1], hd_gain[2], HD_LOOK}}; ID3D11DeviceContext_UpdateSubresource(X, (ID3D11Resource *)b_c, 0, NULL, &k, 0, 0); }
ID3D11ShaderResourceView *hdgpu_draw(ID3D11Device *dev, ID3D11DeviceContext *ctx, ID3D11ShaderResourceView *frame, ID3D11ShaderResourceView *pal) {
    D3D11_MAPPED_SUBRESOURCE q; D3D11_VIEWPORT v = {0, 0, (float)g_w * HX, GH * HX, 0, 1}; ID3D11ShaderResourceView *r[7], *none[7] = {0}; float black[4] = {0, 0, 0, 1}; int i, a, n = 0;
    if (g_failed || !setup(dev, ctx) || !sized() || !hd_load_all(load)) return NULL; if (!g_pages && !pages(1)) { g_failed = 1; return NULL; } for (i = 0; i <= HD_FILMS; i++) film_load(i);
    if (FAILED(ID3D11DeviceContext_Map(X, (ID3D11Resource *)b_inst, 0, D3D11_MAP_WRITE_DISCARD, 0, &q))) return NULL; hd_instances(q.pData);
    ID3D11DeviceContext_Unmap(X, (ID3D11Resource *)b_inst, 0); if (hd_left || g_full) ID3D11DeviceContext_UpdateSubresource(X, (ID3D11Resource *)t_mask, 0, NULL, hd_mask, g_w, 0); g_full = hd_left > 0; for (i = 0; i < hd_n && hd_op[i].mode != O_FOG; i++); if (i < hd_n) ID3D11DeviceContext_UpdateSubresource(X, (ID3D11Resource *)t_fog, 0, NULL, hd_fog, g_w, 0);
    if ((hd_left || HD_LOOK < 0) && SUCCEEDED(ID3D11DeviceContext_Map(X, (ID3D11Resource *)b_cell, 0, D3D11_MAP_WRITE_DISCARD, 0, &q))) { n = hd_cells(q.pData); ID3D11DeviceContext_Unmap(X, (ID3D11Resource *)b_cell, 0); }
    timing(0); ID3D11DeviceContext_PSSetShaderResources(X, 2, 7, none); ID3D11DeviceContext_OMSetRenderTargets(X, 1, &r_canvas, NULL); ID3D11DeviceContext_ClearRenderTargetView(X, r_canvas, black); ID3D11DeviceContext_RSSetViewports(X, 1, &v);
    ID3D11DeviceContext_VSSetShader(X, v_art, NULL, 0); ID3D11DeviceContext_VSSetShaderResources(X, 0, 1, &s_inst); ID3D11DeviceContext_VSSetShaderResources(X, 1, 1, &s_cell); ID3D11DeviceContext_VSSetConstantBuffers(X, 1, 1, &b_c); ID3D11DeviceContext_PSSetConstantBuffers(X, 1, 1, &b_c); ID3D11DeviceContext_PSSetSamplers(X, 0, 1, &smp);
    r[0] = s_inst; ID3D11DeviceContext_PSSetShaderResources(X, 0, 1, r); r[0] = s_page[0]; r[1] = s_page[1]; r[2] = s_page[2]; r[3] = pal; r[4] = frame; r[5] = s_mask; ID3D11DeviceContext_PSSetShaderResources(X, 2, 6, r); ID3D11DeviceContext_PSSetShaderResources(X, 9, 1, &s_fog); ID3D11DeviceContext_OMSetBlendState(X, bl_dual, NULL, ~0u);
    for (a = 0; a < hd_n; a = i) { int f = (hd_op[a].mode & 15) == O_FILM; for (i = a + 1; i < hd_n && !f && (hd_op[i].mode & 15) != O_FILM; i++); if (f && !s_film[hd_op[a].img]) continue; base(a); if (f) ID3D11DeviceContext_PSSetShaderResources(X, 8, 1, &s_film[hd_op[a].img]); ID3D11DeviceContext_PSSetShader(X, f ? p_film : p_art, NULL, 0); ID3D11DeviceContext_DrawInstanced(X, 6, i - a, 0, 0); }
    if (n) { base(0); ID3D11DeviceContext_OMSetBlendState(X, bl_over, NULL, ~0u); ID3D11DeviceContext_VSSetShader(X, v_cell, NULL, 0); ID3D11DeviceContext_PSSetShader(X, p_over, NULL, 0); ID3D11DeviceContext_DrawInstanced(X, 6, n, 0, 0); }
    ID3D11DeviceContext_OMSetBlendState(X, NULL, NULL, ~0u); ID3D11DeviceContext_PSSetShaderResources(X, 2, 7, none); if (HD_LOOK <= 0 || !playing()) { timing(1); return s_canvas; }
    base(0); ID3D11DeviceContext_OMSetRenderTargets(X, 1, &r_lit, NULL); ID3D11DeviceContext_PSSetShaderResources(X, 8, 1, &s_canvas); ID3D11DeviceContext_VSSetShader(X, v_full, NULL, 0); ID3D11DeviceContext_PSSetShader(X, p_mod, NULL, 0); ID3D11DeviceContext_Draw(X, 3, 0); ID3D11DeviceContext_PSSetShaderResources(X, 2, 7, none); timing(1); return s_lit;
}
