/* Direct3D 12 output, the same picture as video_d3d11.c and hdart_d3d11.c with the same shaders. Up to three frames are on their way at once; each
   has its own list of commands and its own memory for what goes to the graphics card, used again once the card is done with that frame. */
#define COBJMACROS
#define INITGUID
#include "cards_dxgi.h"
#include "hdart.h"
#include <d3d12.h>
#include <d3d12sdklayers.h>
#include <d3dcompiler.h>
#include "hlsl_frame.h"
#include "hlsl_art.h"
#define HD 3                                         /* HD picture is this many times the original */
#define SLOTS 3
#define BACKS 3
#define TABLES 512                                   /* places for pictures that the shaders of one frame can name */
#define DROP(T, x) do { if (x) T##_Release(x); x = NULL; } while (0)
typedef struct { ID3D12Resource *r; D3D12_RESOURCE_STATES state; DXGI_FORMAT f; int w, h, n; } Tex;
typedef struct { ID3D12Resource *r; u8 *p; UINT64 size, used; } Block;
typedef struct { ID3D12CommandAllocator *mem; UINT64 fence; Block b[64]; int nb; ID3D12Resource *trash[64]; int ntrash; } Slot;
static ID3D12Device *D; static ID3D12CommandQueue *queue; static ID3D12GraphicsCommandList *L; static IDXGISwapChain3 *sc; static ID3D12Fence *fence; static HANDLE done; static UINT64 g_fence; static HWND win;
static ID3D12DescriptorHeap *rtvs, *srvs; static UINT rtv_step, srv_step; static Slot g_slot[SLOTS]; static int g_s, g_open, g_tab, g_ready, cw, ch, g_width; static char g_now[80] = "-";
static ID3D12RootSignature *sig_frame, *sig_art; static ID3D12PipelineState *p_pal, *p_hd, *p_out, *p_out10, *p_art, *p_film, *p_over, *p_mod;
static int g_hdr; static DXGI_FORMAT g_pf = DXGI_FORMAT_R8G8B8A8_UNORM;     /* the window shows HDR now; what the next pipeline draws into */
static Tex t_back[BACKS], t_img, t_pal, t_src, t_hd; enum { V_SRC = BACKS, V_HD, V_ART, V_LIT, V_SHOT, V_N };     /* places among the render targets */
static Tex a_page[3], a_canvas, a_mask, a_fog, a_film[HD_FILMS + 1]; static Tex a_lit; static int g_pages, g_failed, g_artw, g_full;
static int bad(const char *w, HRESULT h) { LOG("video: Direct3D 12: %s failed (%08lx)", w, h); return 0; }

/* ---- memory and order ---- */
static ID3D12Resource *buffer(UINT64 size, D3D12_HEAP_TYPE kind) {
    D3D12_HEAP_PROPERTIES hp = {kind}; D3D12_RESOURCE_DESC d = {0}; ID3D12Resource *r = NULL; HRESULT h; d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; d.Width = size; d.Height = d.DepthOrArraySize = d.MipLevels = 1; d.SampleDesc.Count = 1; d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(h = ID3D12Device_CreateCommittedResource(D, &hp, D3D12_HEAP_FLAG_NONE, &d, kind == D3D12_HEAP_TYPE_READBACK ? D3D12_RESOURCE_STATE_COPY_DEST : D3D12_RESOURCE_STATE_GENERIC_READ, NULL, &IID_ID3D12Resource, (void **)&r))) { bad("buffer", h); return NULL; } return r;
}
static u8 *room(UINT64 size, UINT64 align, ID3D12Resource **r, UINT64 *at) {      /* memory of this frame that the graphics card can read */
    Slot *s = &g_slot[g_s]; Block *b = s->nb ? &s->b[s->nb - 1] : NULL; D3D12_RANGE none = {0}; UINT64 o = b ? (b->used + align - 1) & ~(align - 1) : 0;
    if (!b || o + size > b->size) { if (s->nb == 64) return NULL; b = &s->b[s->nb]; b->size = max(size, s->nb ? 32u << 20 : 8u << 20); if (!(b->r = buffer(b->size, D3D12_HEAP_TYPE_UPLOAD))) return NULL; if (FAILED(ID3D12Resource_Map(b->r, 0, &none, (void **)&b->p))) { DROP(ID3D12Resource, b->r); return NULL; } s->nb++; o = 0; }
    b->used = o + size; *r = b->r; *at = o; return b->p + o;
}
static void wait_for(UINT64 v) { if (ID3D12Fence_GetCompletedValue(fence) < v && SUCCEEDED(ID3D12Fence_SetEventOnCompletion(fence, v, done))) WaitForSingleObject(done, INFINITE); }
static void begin(void) {
    Slot *s = &g_slot[g_s]; ID3D12DescriptorHeap *h[1] = {srvs}; if (g_open) return; wait_for(s->fence); while (s->nb > 1) { s->nb--; DROP(ID3D12Resource, s->b[s->nb].r); } if (s->nb) s->b[0].used = 0; while (s->ntrash) { s->ntrash--; DROP(ID3D12Resource, s->trash[s->ntrash]); }
    ID3D12CommandAllocator_Reset(s->mem); ID3D12GraphicsCommandList_Reset(L, s->mem, NULL); ID3D12GraphicsCommandList_SetDescriptorHeaps(L, 1, h); ID3D12GraphicsCommandList_IASetPrimitiveTopology(L, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST); g_tab = 0; g_open = 1;
}
static void submit(void) { ID3D12CommandList *l = (ID3D12CommandList *)L; ID3D12GraphicsCommandList_Close(L); ID3D12CommandQueue_ExecuteCommandLists(queue, 1, &l); g_open = 0; }
static void mark(void) { ID3D12CommandQueue_Signal(queue, fence, ++g_fence); g_slot[g_s].fence = g_fence; g_s = (g_s + 1) % SLOTS; }
static void idle(void) { ID3D12CommandQueue_Signal(queue, fence, ++g_fence); wait_for(g_fence); }
static void bin(Tex *t) {                             /* let go of a picture once no frame needs it */
    int i, k; if (!t->r) return; if (g_slot[g_s].ntrash == 64) { if (g_open) { submit(); idle(); g_slot[g_s].fence = g_fence; begin(); } else idle(); for (i = 0; i < SLOTS; i++) for (k = g_slot[i].ntrash; k--; g_slot[i].ntrash--) ID3D12Resource_Release(g_slot[i].trash[k]); } 
    g_slot[g_s].trash[g_slot[g_s].ntrash++] = t->r; memset(t, 0, sizeof *t);
}
static void state(Tex *t, D3D12_RESOURCE_STATES s) {
    D3D12_RESOURCE_BARRIER b = {0}; if (t->state == s) return; b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION; b.Transition.pResource = t->r; b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES; b.Transition.StateBefore = t->state; b.Transition.StateAfter = s; ID3D12GraphicsCommandList_ResourceBarrier(L, 1, &b); t->state = s;
}
static int texture(Tex *t, int w, int h, int n, DXGI_FORMAT f, int target) {
    D3D12_HEAP_PROPERTIES hp = {D3D12_HEAP_TYPE_DEFAULT}; D3D12_RESOURCE_DESC d = {0}; D3D12_CLEAR_VALUE c = {f, {{0, 0, 0, 1}}}; HRESULT e; d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; d.Width = w; d.Height = h; d.DepthOrArraySize = (UINT16)n; d.MipLevels = 1; d.Format = f; d.SampleDesc.Count = 1; if (target) d.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    t->r = NULL; t->state = D3D12_RESOURCE_STATE_COPY_DEST; t->f = f; t->w = w; t->h = h; t->n = n; if (FAILED(e = ID3D12Device_CreateCommittedResource(D, &hp, D3D12_HEAP_FLAG_NONE, &d, t->state, target ? &c : NULL, &IID_ID3D12Resource, (void **)&t->r))) { t->r = NULL; return bad("texture", e); } return 1;
}
static D3D12_CPU_DESCRIPTOR_HANDLE rtv(int i) { D3D12_CPU_DESCRIPTOR_HANDLE h; ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(rtvs, &h); h.ptr += (SIZE_T)i * rtv_step; return h; }
static int target(Tex *t, int w, int h, int at) { if (!texture(t, w, h, 1, DXGI_FORMAT_R8G8B8A8_UNORM, 1)) return 0; ID3D12Device_CreateRenderTargetView(D, t->r, NULL, rtv(at)); return 1; }
/* copy a picture into a texture; unit: bytes of one pixel, or of a block of 4 x 4 pixels */
static void put(Tex *t, int slice, int x, int y, int w, int h, int unit, int block, const u8 *px) {
    D3D12_TEXTURE_COPY_LOCATION to = {t->r, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}, from = {NULL, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}; int row = w / block * unit, rows = h / block, pitch = (row + 255) & ~255, i; UINT64 at; u8 *o = room((UINT64)pitch * rows, 512, &from.pResource, &at); if (!o) return;
    for (i = 0; i < rows; i++) memcpy(o + (size_t)i * pitch, px + (size_t)i * row, row); to.SubresourceIndex = slice; from.PlacedFootprint.Offset = at; from.PlacedFootprint.Footprint.Format = t->f; from.PlacedFootprint.Footprint.Width = w; from.PlacedFootprint.Footprint.Height = h; from.PlacedFootprint.Footprint.Depth = 1; from.PlacedFootprint.Footprint.RowPitch = pitch;
    state(t, D3D12_RESOURCE_STATE_COPY_DEST); ID3D12GraphicsCommandList_CopyTextureRegion(L, &to, x, y, 0, &from, NULL);
}
typedef struct { Tex *t; DXGI_FORMAT f; int list; } Seen;                /* f and list also describe a place where nothing is */
static void table(int param, const Seen *v, int n) {
    D3D12_CPU_DESCRIPTOR_HANDLE c; D3D12_GPU_DESCRIPTOR_HANDLE g; int i, at; if (g_tab + n > TABLES) g_tab = 0; at = g_s * TABLES + g_tab; g_tab += n; ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(srvs, &c); ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(srvs, &g); c.ptr += (SIZE_T)at * srv_step; g.ptr += (UINT64)at * srv_step;
    for (i = 0; i < n; i++, c.ptr += srv_step) { D3D12_SHADER_RESOURCE_VIEW_DESC d = {v[i].f}; ID3D12Resource *r = v[i].t ? v[i].t->r : NULL; d.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING; if (v[i].list) { d.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY; d.Texture2DArray.MipLevels = 1; d.Texture2DArray.ArraySize = r ? v[i].t->n : 1; } else { d.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D; d.Texture2D.MipLevels = 1; } ID3D12Device_CreateShaderResourceView(D, r, &d, c); }
    ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(L, param, g);
}
static void show(Tex *t) { if (t->r) state(t, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE); }

/* ---- start ---- */
static ID3DBlob *comp(const char *src, size_t n, const char *name, const char *kind) { ID3DBlob *b = NULL, *e = NULL; HRESULT h = D3DCompile(src, n, NULL, NULL, NULL, name, kind, 0, 0, &b, &e); if (FAILED(h)) { bad(e ? ID3D10Blob_GetBufferPointer(e) : name, h); b = NULL; } if (e) ID3D10Blob_Release(e); return b; }
static ID3D12PipelineState *pipe_(ID3D12RootSignature *sig, const char *src, size_t n, const char *vs, const char *ps, int blend) {     /* blend: 0 none, 1 screen = c + screen * k, 2 on top */
    D3D12_GRAPHICS_PIPELINE_STATE_DESC d = {0}; ID3D12PipelineState *p = NULL; HRESULT h; D3D12_RENDER_TARGET_BLEND_DESC *b = d.BlendState.RenderTarget; ID3DBlob *v = comp(src, n, vs, "vs_5_0"), *q = comp(src, n, ps, "ps_5_0");
    if (v && q) { d.pRootSignature = sig; d.VS.pShaderBytecode = ID3D10Blob_GetBufferPointer(v); d.VS.BytecodeLength = ID3D10Blob_GetBufferSize(v); d.PS.pShaderBytecode = ID3D10Blob_GetBufferPointer(q); d.PS.BytecodeLength = ID3D10Blob_GetBufferSize(q); d.SampleMask = ~0u; d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID; d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE; d.RasterizerState.DepthClipEnable = TRUE;
        d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; d.NumRenderTargets = 1; d.RTVFormats[0] = g_pf; d.SampleDesc.Count = 1; b->RenderTargetWriteMask = 15; b->LogicOp = D3D12_LOGIC_OP_NOOP; b->BlendEnable = blend != 0; b->SrcBlend = b->SrcBlendAlpha = D3D12_BLEND_ONE; b->BlendOp = b->BlendOpAlpha = D3D12_BLEND_OP_ADD;
        b->DestBlend = blend == 1 ? D3D12_BLEND_SRC1_COLOR : blend ? D3D12_BLEND_INV_SRC_ALPHA : D3D12_BLEND_ZERO; b->DestBlendAlpha = blend == 1 ? D3D12_BLEND_SRC1_ALPHA : blend ? D3D12_BLEND_INV_SRC_ALPHA : D3D12_BLEND_ZERO; if (FAILED(h = ID3D12Device_CreateGraphicsPipelineState(D, &d, &IID_ID3D12PipelineState, (void **)&p))) { bad(ps, h); p = NULL; } }
    if (v) ID3D10Blob_Release(v); if (q) ID3D10Blob_Release(q); return p;
}
static ID3D12RootSignature *signature(int art) {      /* frame: constants b0, pictures t0-t2; art: constants b1, lists t0 and t1, pictures t2-t9 */
    D3D12_DESCRIPTOR_RANGE r = {D3D12_DESCRIPTOR_RANGE_TYPE_SRV, art ? 8 : 3, art ? 2 : 0, 0, 0}; D3D12_ROOT_PARAMETER p[4] = {0}; D3D12_STATIC_SAMPLER_DESC s = {D3D12_FILTER_MIN_MAG_MIP_LINEAR, D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP}; D3D12_ROOT_SIGNATURE_DESC d = {art ? 4 : 2, p, 1, &s}; ID3DBlob *b = NULL, *e = NULL; ID3D12RootSignature *o = NULL; HRESULT h;
    s.MaxLOD = D3D12_FLOAT32_MAX; s.MaxAnisotropy = 1; s.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER; s.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL; p[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS; p[0].Constants.ShaderRegister = art; p[0].Constants.Num32BitValues = art ? 8 : 12;
    p[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; p[1].DescriptorTable.NumDescriptorRanges = 1; p[1].DescriptorTable.pDescriptorRanges = &r; p[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL; p[2].ParameterType = p[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV; p[3].Descriptor.ShaderRegister = 1;
    if (FAILED(h = D3D12SerializeRootSignature(&d, D3D_ROOT_SIGNATURE_VERSION_1, &b, &e)) || FAILED(h = ID3D12Device_CreateRootSignature(D, 0, ID3D10Blob_GetBufferPointer(b), ID3D10Blob_GetBufferSize(b), &IID_ID3D12RootSignature, (void **)&o))) { bad(e ? ID3D10Blob_GetBufferPointer(e) : "root signature", h); o = NULL; } if (b) ID3D10Blob_Release(b); if (e) ID3D10Blob_Release(e); return o;
}
#define PIPE(sig, src, vs, ps, blend) pipe_(sig, src, sizeof src - 1, vs, ps, blend)
static int backs(void) { int i; HRESULT h; for (i = 0; i < BACKS; i++) { if (FAILED(h = IDXGISwapChain3_GetBuffer(sc, i, &IID_ID3D12Resource, (void **)&t_back[i].r))) return bad("back buffer", h); t_back[i].state = D3D12_RESOURCE_STATE_PRESENT; ID3D12Device_CreateRenderTargetView(D, t_back[i].r, NULL, rtv(i)); } return 1; }
static const char *start(void) {                     /* NULL, or why not */
    DXGI_SWAP_CHAIN_DESC1 d = {0}; D3D12_COMMAND_QUEUE_DESC q = {0}; D3D12_DESCRIPTOR_HEAP_DESC hd = {D3D12_DESCRIPTOR_HEAP_TYPE_RTV, V_N}; IDXGIFactory4 *f; IDXGISwapChain1 *s; IDXGIAdapter *a = NULL; HRESULT h; int i, k = g_set[S_DEVICE], n = cards(); RECT r;
    if (g_test && getenv("LEDWARS_D3D_DEBUG")) { ID3D12Debug *x; if (SUCCEEDED(D3D12GetDebugInterface(&IID_ID3D12Debug, (void **)&x))) { ID3D12Debug_EnableDebugLayer(x); ID3D12Debug_Release(x); LOG("video: Direct3D 12 checks are on"); } }
    if (FAILED(CreateDXGIFactory1(&IID_IDXGIFactory4, (void **)&f))) return "Windows is too old"; if (k > n) IDXGIFactory4_EnumWarpAdapter(f, &IID_IDXGIAdapter, (void **)&a); else a = card_open(k ? k - 1 : 0);
    if (!a || FAILED(D3D12CreateDevice((IUnknown *)a, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&D))) { if (a) IDXGIAdapter_Release(a); if (FAILED(IDXGIFactory4_EnumWarpAdapter(f, &IID_IDXGIAdapter, (void **)&a)) || FAILED(D3D12CreateDevice((IUnknown *)a, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&D))) return "the graphics card or its driver has no Direct3D 12"; }
    card_name(a, g_now, NULL); IDXGIAdapter_Release(a); GetClientRect(win, &r); cw = max(r.right, 1); ch = max(r.bottom, 1);
    if (FAILED(h = ID3D12Device_CreateCommandQueue(D, &q, &IID_ID3D12CommandQueue, (void **)&queue)) || FAILED(h = ID3D12Device_CreateFence(D, 0, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence, (void **)&fence)) || !(done = CreateEventA(NULL, FALSE, FALSE, NULL))) { bad("queue", h); return "Direct3D 12 did not start"; }
    d.Width = cw; d.Height = ch; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = BACKS; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD; d.Scaling = DXGI_SCALING_STRETCH;
    if (FAILED(h = IDXGIFactory4_CreateSwapChainForHwnd(f, (IUnknown *)queue, win, &d, NULL, NULL, &s)) || FAILED(h = IDXGISwapChain1_QueryInterface(s, &IID_IDXGISwapChain3, (void **)&sc))) { bad("swap chain", h); return "Direct3D 12 cannot draw in this window"; } IDXGISwapChain1_Release(s); IDXGIFactory4_MakeWindowAssociation(f, win, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER); IDXGIFactory4_Release(f);
    if (FAILED(h = ID3D12Device_CreateDescriptorHeap(D, &hd, &IID_ID3D12DescriptorHeap, (void **)&rtvs))) { bad("heap", h); return "Direct3D 12 did not start"; } hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV; hd.NumDescriptors = SLOTS * TABLES; hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE; if (FAILED(h = ID3D12Device_CreateDescriptorHeap(D, &hd, &IID_ID3D12DescriptorHeap, (void **)&srvs))) { bad("heap", h); return "Direct3D 12 did not start"; }
    rtv_step = ID3D12Device_GetDescriptorHandleIncrementSize(D, D3D12_DESCRIPTOR_HEAP_TYPE_RTV); srv_step = ID3D12Device_GetDescriptorHandleIncrementSize(D, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    for (i = 0; i < SLOTS; i++) if (FAILED(h = ID3D12Device_CreateCommandAllocator(D, D3D12_COMMAND_LIST_TYPE_DIRECT, &IID_ID3D12CommandAllocator, (void **)&g_slot[i].mem))) { bad("commands", h); return "Direct3D 12 did not start"; }
    if (FAILED(h = ID3D12Device_CreateCommandList(D, 0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_slot[0].mem, NULL, &IID_ID3D12GraphicsCommandList, (void **)&L))) { bad("commands", h); return "Direct3D 12 did not start"; } ID3D12GraphicsCommandList_Close(L);
    if (!backs() || !texture(&t_pal, 256, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, 0) || !(sig_frame = signature(0)) || !(sig_art = signature(1))) return "Direct3D 12 did not start";
    if (!(p_pal = PIPE(sig_frame, shader, "vs", "ps_pal", 0)) || !(p_hd = PIPE(sig_frame, shader, "vs", "ps_hd", 0)) || !(p_out = PIPE(sig_frame, shader, "vs", "ps_out", 0))) return "a shader failed, see ledwars.log"; g_pf = DXGI_FORMAT_R10G10B10A2_UNORM; p_out10 = PIPE(sig_frame, shader, "vs", "ps_out", 0); g_pf = DXGI_FORMAT_R8G8B8A8_UNORM; return NULL;
}
static int init(HWND w) {
    const char *why; win = w; if (!(why = start())) { g_ready = 1; LOG("video: Direct3D 12 ready on %s", g_now); return 1; } bad(why, 0);
    if (!g_test) { char s[400]; sprintf(s, "This copy of the game draws with Direct3D 12, and that does not work on this PC: %s.\n\nUpdate the graphics driver, or open the launcher and build the game with Direct3D 11.", why); MessageBoxA(w, s, "L.E.D. Wars", MB_ICONERROR); } return 0;
}
static void messages(void) {                          /* test aid: what Windows' own checks say about our use of Direct3D 12 */
    static int off; static int said; ID3D12InfoQueue *q; UINT64 i, n; if (off || !g_test) return; if (FAILED(ID3D12Device_QueryInterface(D, &IID_ID3D12InfoQueue, (void **)&q))) { off = 1; return; } n = ID3D12InfoQueue_GetNumStoredMessages(q);
    for (i = 0; i < n && said < 40; i++) { SIZE_T z = 0; D3D12_MESSAGE *m; ID3D12InfoQueue_GetMessage(q, i, NULL, &z); if (!(m = malloc(z))) break; if (SUCCEEDED(ID3D12InfoQueue_GetMessage(q, i, m, &z)) && m->Severity <= D3D12_MESSAGE_SEVERITY_WARNING) { LOG("video: Direct3D 12 check: %s", m->pDescription); said++; } free(m); } ID3D12InfoQueue_ClearStoredMessages(q); ID3D12InfoQueue_Release(q);
}

/* ---- HD art ---- */
static int pages(int n) {                             /* colour, mask, and the 1x layer, all with the same places */
    static const DXGI_FORMAT f[3] = {DXGI_FORMAT_BC3_UNORM, DXGI_FORMAT_BC5_UNORM, DXGI_FORMAT_R8G8B8A8_UNORM}; Tex t[3] = {0}; int i, k;
    for (i = 0; i < 3; i++) { int z = i == 2 ? HD_PAGE : HD_PAGE * HX; if (!texture(&t[i], z, z, n, f[i], 0)) { for (k = 0; k < 3; k++) DROP(ID3D12Resource, t[k].r); LOG("hd art: no memory for %d pages", n); return 0; } }
    for (i = 0; i < 3; i++) { if (g_pages) { state(&a_page[i], D3D12_RESOURCE_STATE_COPY_SOURCE); for (k = 0; k < g_pages; k++) { D3D12_TEXTURE_COPY_LOCATION to = {t[i].r, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}, from = {a_page[i].r, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}; to.SubresourceIndex = from.SubresourceIndex = k; ID3D12GraphicsCommandList_CopyTextureRegion(L, &to, 0, 0, 0, &from, NULL); } } bin(&a_page[i]); a_page[i] = t[i]; }
    g_pages = n; return 1;
}
static int load(int i) {
    HdImg *g = &hd_img[i]; HdEnt *e = &hd_ent[i]; int w = HD_BC(e->w), h = HD_BC(e->h); if (g->page >= 0) return 1; if (!hd_place(g, e->w, e->h, g_pages, pages)) { g->page = -1; return 0; }
    put(&a_page[0], g->page, g->x * HX, g->y * HX, w, h, 16, 4, hd_file + e->col); if (e->mask) put(&a_page[1], g->page, g->x * HX, g->y * HX, w, h, 16, 4, hd_file + e->mask); if (g->has) put(&a_page[2], g->page, g->x, g->y, e->w, e->h, 4, 1, g->aux); return 1;
}
static void film_load(int i) {
    HdFilm *f = &hd_film[i]; Tex *t = &a_film[i]; if (!f->used || (!f->upload && t->r)) return; if (t->r && (t->w != f->fw || t->h != f->fh)) bin(t); if (!t->r && !texture(t, f->fw, f->fh, 1, DXGI_FORMAT_R8G8B8A8_UNORM, 0)) return; put(t, 0, 0, 0, f->fw, f->fh, 4, 1, f->rgba); f->upload = 0;
}
static int art_ready(void) {
    double t = now_ms(); if (g_failed) return 0;
    if (!p_art) { if (!(p_art = PIPE(sig_art, code, "vs_art", "ps_art", 1)) || !(p_film = PIPE(sig_art, code, "vs_art", "ps_film", 1)) || !(p_over = PIPE(sig_art, code, "vs_cell", "ps_over", 2)) || !(p_mod = PIPE(sig_art, code, "vs_full", "ps_modern", 0))) { g_failed = 1; return 0; } LOG("hd art: graphics ready in %.0f ms", now_ms() - t); }
    if (g_artw != g_w) { g_artw = 0; bin(&a_canvas); bin(&a_lit); bin(&a_mask); bin(&a_fog); if (!target(&a_canvas, g_w * HX, GH * HX, V_ART) || !target(&a_lit, g_w * HX, GH * HX, V_LIT) || !texture(&a_mask, g_w, GH, 1, DXGI_FORMAT_R8_UINT, 0) || !texture(&a_fog, g_w, GH, 1, DXGI_FORMAT_R8_UNORM, 0)) { g_failed = 1; return 0; } g_artw = g_w; g_full = 1; } return 1;
}
static void area(Tex *t, int at, int x, int y, int w, int h) { D3D12_VIEWPORT v = {(float)x, (float)y, (float)w, (float)h, 0, 1}; D3D12_RECT r = {x, y, x + w, y + h}; D3D12_CPU_DESCRIPTOR_HANDLE c = rtv(at); state(t, D3D12_RESOURCE_STATE_RENDER_TARGET); ID3D12GraphicsCommandList_OMSetRenderTargets(L, 1, &c, FALSE, NULL); ID3D12GraphicsCommandList_RSSetViewports(L, 1, &v); ID3D12GraphicsCommandList_RSSetScissorRects(L, 1, &r); }
static void clear(int at) { static const float black[4] = {0, 0, 0, 1}; ID3D12GraphicsCommandList_ClearRenderTargetView(L, rtv(at), black, 0, NULL); }
static void base(int n) { struct { float w, h; u32 base, pad; float gain[4]; } k = {(float)g_w, GH, n, hd_n | HX << 24, {hd_gain[0], hd_gain[1], hd_gain[2], HD_LOOK}}; ID3D12GraphicsCommandList_SetGraphicsRoot32BitConstants(L, 0, 8, &k, 0); }
static Tex *art(void) {
    Seen v[8] = {{&a_page[0], DXGI_FORMAT_BC3_UNORM, 1}, {&a_page[1], DXGI_FORMAT_BC5_UNORM, 1}, {&a_page[2], DXGI_FORMAT_R8G8B8A8_UNORM, 1}, {&t_pal, DXGI_FORMAT_R8G8B8A8_UNORM}, {&t_src, DXGI_FORMAT_R8G8B8A8_UNORM}, {&a_mask, DXGI_FORMAT_R8_UINT}, {NULL, DXGI_FORMAT_R8G8B8A8_UNORM}, {&a_fog, DXGI_FORMAT_R8_UNORM}};
    ID3D12Resource *r; UINT64 at, inst, cell = 0; u8 *p; int i, a, n = 0; if (!art_ready() || !hd_load_all(load)) return NULL; if (!g_pages && !pages(1)) { g_failed = 1; return NULL; } for (i = 0; i <= HD_FILMS; i++) film_load(i);
    if (!(p = room((UINT64)(hd_n + 1 + HD_LIGHTS) * sizeof(HdInst), 256, &r, &at))) return NULL; { static HdInst t[HD_MAXOP + 1 + HD_LIGHTS]; memcpy(p, t, hd_instances(t) * sizeof *t); } inst = ID3D12Resource_GetGPUVirtualAddress(r) + at;
    if (hd_left || g_full) put(&a_mask, 0, 0, 0, g_w, GH, 1, 1, hd_mask); g_full = hd_left > 0; for (i = 0; i < hd_n && hd_op[i].mode != O_FOG; i++); if (i < hd_n) put(&a_fog, 0, 0, 0, g_w, GH, 1, 1, hd_fog);
    if (hd_left || HD_LOOK < 0) { static u32 c[GWMAX * GH / HD_CELL / HD_CELL]; n = hd_cells(c); if (n && (p = room(n * 4, 256, &r, &at))) { memcpy(p, c, n * 4); cell = ID3D12Resource_GetGPUVirtualAddress(r) + at; } else n = 0; }
    for (i = 0; i < 3; i++) show(&a_page[i]); show(&t_pal); show(&t_src); show(&a_mask); show(&a_fog); for (i = 0; i <= HD_FILMS; i++) show(&a_film[i]);
    area(&a_canvas, V_ART, 0, 0, g_w * HX, GH * HX); clear(V_ART); ID3D12GraphicsCommandList_SetGraphicsRootSignature(L, sig_art); ID3D12GraphicsCommandList_SetGraphicsRootShaderResourceView(L, 2, inst); ID3D12GraphicsCommandList_SetGraphicsRootShaderResourceView(L, 3, cell ? cell : inst); table(1, v, 8);
    for (a = 0; a < hd_n; a = i) { int f = (hd_op[a].mode & 15) == O_FILM; for (i = a + 1; i < hd_n && !f && (hd_op[i].mode & 15) != O_FILM; i++); if (f) { if (!a_film[hd_op[a].img].r) continue; if (v[6].t != &a_film[hd_op[a].img]) { v[6].t = &a_film[hd_op[a].img]; table(1, v, 8); } } base(a); ID3D12GraphicsCommandList_SetPipelineState(L, f ? p_film : p_art); ID3D12GraphicsCommandList_DrawInstanced(L, 6, i - a, 0, 0); }
    if (n) { base(0); ID3D12GraphicsCommandList_SetPipelineState(L, p_over); ID3D12GraphicsCommandList_DrawInstanced(L, 6, n, 0, 0); } if (HD_LOOK <= 0 || !playing()) return &a_canvas;
    show(&a_canvas); v[6].t = &a_canvas; area(&a_lit, V_LIT, 0, 0, g_w * HX, GH * HX); table(1, v, 8); base(0); ID3D12GraphicsCommandList_SetPipelineState(L, p_mod); ID3D12GraphicsCommandList_DrawInstanced(L, 3, 1, 0, 0); return &a_lit;
}

/* ---- the frame ---- */
static int sized(void) {                             /* everything that depends on the width of the picture */
    if (g_width == g_w) return 1; g_width = 0; bin(&t_img); bin(&t_src); bin(&t_hd); if (!texture(&t_img, g_w, GH, 1, DXGI_FORMAT_R8_UINT, 0) || !target(&t_src, g_w, GH, V_SRC) || !target(&t_hd, g_w * HD, GH * HD, V_HD)) return 0; g_width = g_w; return 1;
}
static void pass(Tex *to, int at, ID3D12PipelineState *ps, Tex *from, int x, int y, int w, int h, const float *k) {
    Seen v[3] = {{&t_img, DXGI_FORMAT_R8_UINT}, {&t_pal, DXGI_FORMAT_R8G8B8A8_UNORM}, {from, DXGI_FORMAT_R8G8B8A8_UNORM}}; show(&t_img); show(&t_pal); if (from) show(from);
    area(to, at, x, y, w, h); ID3D12GraphicsCommandList_SetGraphicsRootSignature(L, sig_frame); ID3D12GraphicsCommandList_SetGraphicsRoot32BitConstants(L, 0, 12, k, 0); table(1, v, 3); ID3D12GraphicsCommandList_SetPipelineState(L, ps); ID3D12GraphicsCommandList_DrawInstanced(L, 3, 1, 0, 0);
}
static Tex *g_art;                                   /* the last picture in the window was HD art */
static Tex *picture(const u8 *px, const u32 *pal, int again, float *k) {     /* the finished frame in full colour, enlarged when HD is on */
    int f = g_set[S_FILTER]; float q[8] = {g_set[S_BRIGHTNESS] / 100.f, g_set[S_CONTRAST] / 100.f, g_set[S_COLOUR] / 100.f, g_set[S_SCANLINES] / 100.f * .7f, (float)f, (float)g_w, GH, (float)HX}; Tex *a; memcpy(k, q, sizeof q); frame_extra(k, 0);
    put(&t_img, 0, 0, 0, g_w, GH, 1, 1, px); put(&t_pal, 0, 0, 0, 256, 1, 4, 1, (const u8 *)pal); if (again && f == 4 && g_art) return g_art;
    pass(&t_src, V_SRC, p_pal, NULL, 0, 0, g_w, GH, k); if (f == 4) { if (hd_compose(px, pal) && (a = art())) return a; k[4] = 3; }     /* HD art, or the filter where there is none */
    if (f < 3) return &t_src; pass(&t_hd, V_HD, p_hd, &t_src, 0, 0, g_w * HD, GH * HD, k); return &t_hd;
}
static void draw(const u8 *px, const u32 *pal) {
    float k[12]; int x0 = 0, y0 = 0, x1 = g_w, y1 = GH, b, hdr = hdr_wanted() && p_out10; RECT r; Tex *p; HRESULT h; static int lost; if (!g_ready) return;
    GetClientRect(win, &r); r.right = max(r.right, 1); r.bottom = max(r.bottom, 1); if (r.right != cw || r.bottom != ch || hdr != g_hdr) { idle(); for (b = 0; b < BACKS; b++) DROP(ID3D12Resource, t_back[b].r); cw = r.right; ch = r.bottom; if (FAILED(h = IDXGISwapChain3_ResizeBuffers(sc, 0, cw, ch, hdr ? DXGI_FORMAT_R10G10B10A2_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM, 0)) || !backs()) { bad("new window size", h); g_ready = 0; return; }
        if (hdr != g_hdr) { g_hdr = hdr; LOG("video: HDR %s", hdr ? "on" : "off"); if (FAILED(h = IDXGISwapChain3_SetColorSpace1(sc, hdr ? DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020 : DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709))) bad("HDR", h); } }
    begin(); if (!sized()) return; p = picture(px, pal, 0, k); g_art = p == &a_canvas || p == &a_lit ? p : NULL; to_client(&x0, &y0); to_client(&x1, &y1); b = IDXGISwapChain3_GetCurrentBackBufferIndex(sc); area(&t_back[b], b, 0, 0, cw, ch); clear(b); frame_extra(k, p == &a_lit); pass(&t_back[b], b, hdr ? p_out10 : p_out, p, x0, y0, x1 - x0, y1 - y0, k);
    state(&t_back[b], D3D12_RESOURCE_STATE_PRESENT); submit(); frame_wait(); h = IDXGISwapChain3_Present(sc, vsync_on(), 0); frame_shown(); mark(); if (FAILED(h) && !lost) { lost = 1; bad("showing the picture", h); } messages();
}
static void shot(const char *path, const u8 *px, const u32 *pal, int w, int h) {
    float k[12]; Tex x = {0}, *p; ID3D12Resource *b; int pitch = (w * 4 + 255) & ~255; u8 *q; D3D12_RANGE none = {0}; D3D12_TEXTURE_COPY_LOCATION to = {NULL, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}, from = {NULL, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}; if (!g_ready) return; begin(); if (!sized()) return;
    p = picture(px, pal, 1, k); if (!target(&x, w, h, V_SHOT)) return; if (!(b = buffer((UINT64)pitch * h, D3D12_HEAP_TYPE_READBACK))) { bin(&x); return; } frame_extra(k, p == &a_lit); pass(&x, V_SHOT, p_out, p, 0, 0, w, h, k); state(&x, D3D12_RESOURCE_STATE_COPY_SOURCE);
    to.pResource = b; to.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM; to.PlacedFootprint.Footprint.Width = w; to.PlacedFootprint.Footprint.Height = h; to.PlacedFootprint.Footprint.Depth = 1; to.PlacedFootprint.Footprint.RowPitch = pitch; from.pResource = x.r; ID3D12GraphicsCommandList_CopyTextureRegion(L, &to, 0, 0, 0, &from, NULL);
    submit(); mark(); idle(); if (SUCCEEDED(ID3D12Resource_Map(b, 0, NULL, (void **)&q))) { shot_write(path, q, pitch, w, h); ID3D12Resource_Unmap(b, 0, &none); } ID3D12Resource_Release(b); ID3D12Resource_Release(x.r); messages();
    if (g_set[S_FILTER] == 4) LOG("hd art: %s: %d calls, %.1f%% of the picture from the pack, %.2f ms processor, %d pages", path, hd_n, hd_n ? 100 - 100. * hd_left / (g_w * GH) : 0, hd_cpu, g_pages);
}
static const char *current(void) { return g_now; }
const Video video_d3d12 = {"d3d12", init, draw, shot, cards, card, current};
