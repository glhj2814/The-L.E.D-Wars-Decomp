/* Reads HD films (docs/hdfilm_format.md): one JPEG per frame, decoded by Windows Imaging Component on a worker thread that keeps
   one frame ahead. The files are not trusted: every number is checked before it is used. */
#include "hdfilm.h"
#define COBJMACROS
#include <objbase.h>
#include <wincodec.h>
#include <stdint.h>
#include <string.h>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "uuid.lib")

enum { HEAD = 64, MAX_SIDE = 1024, MAX_HD = 8192, MAX_FRAMES = 100000 };
#pragma pack(push, 4)
typedef struct { u32 ow, oh, hw, hh, frames; u32 spare[2]; uint64_t src_size, src_hash, zero; } Head;    /* after magic and version: 52 bytes */
#pragma pack(pop)
typedef struct { uint64_t off; u32 size, zero; } Entry;
struct HdFilm {
    FILE *f; Entry *idx; u8 *jpg; u32 jpgmax; int w, h, frames;
    u32 *px[2]; int has[2], cur, job, slot, quit, bad;
    HANDLE thread, go, done;
    char name[64];
};

static int decode(HdFilm *m, IWICImagingFactory *wic, int n, u32 *out) {
    const Entry *e = &m->idx[n]; IWICStream *s = NULL; IWICBitmapDecoder *d = NULL; IWICBitmapFrameDecode *fr = NULL; IWICFormatConverter *cv = NULL; UINT w = 0, h = 0; int ok = 0;
    if (!wic || _fseeki64(m->f, (__int64)e->off, SEEK_SET) || fread(m->jpg, 1, e->size, m->f) != e->size) return 0;
    if (SUCCEEDED(IWICImagingFactory_CreateStream(wic, &s)) && SUCCEEDED(IWICStream_InitializeFromMemory(s, m->jpg, e->size))
        && SUCCEEDED(CoCreateInstance(&CLSID_WICJpegDecoder, NULL, CLSCTX_INPROC_SERVER, &IID_IWICBitmapDecoder, (void **)&d))
        && SUCCEEDED(IWICBitmapDecoder_Initialize(d, (IStream *)s, WICDecodeMetadataCacheOnDemand)) && SUCCEEDED(IWICBitmapDecoder_GetFrame(d, 0, &fr))
        && SUCCEEDED(IWICBitmapFrameDecode_GetSize(fr, &w, &h)) && (int)w == m->w && (int)h == m->h
        && SUCCEEDED(IWICImagingFactory_CreateFormatConverter(wic, &cv))
        && SUCCEEDED(IWICFormatConverter_Initialize(cv, (IWICBitmapSource *)fr, &GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom)))
        ok = SUCCEEDED(IWICFormatConverter_CopyPixels(cv, NULL, w * 4, w * h * 4, (BYTE *)out));
    if (cv) IWICFormatConverter_Release(cv); if (fr) IWICBitmapFrameDecode_Release(fr); if (d) IWICBitmapDecoder_Release(d); if (s) IWICStream_Release(s);
    return ok;
}
static DWORD WINAPI worker(void *p) {
    HdFilm *m = p; IWICImagingFactory *wic = NULL; int com = SUCCEEDED(CoInitializeEx(NULL, COINIT_MULTITHREADED));
    if (FAILED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&wic))) wic = NULL;
    for (;;) {
        WaitForSingleObject(m->go, INFINITE); if (m->quit) break;
        m->has[m->slot] = decode(m, wic, m->job, m->px[m->slot]) ? m->job : -1; SetEvent(m->done);
    }
    if (wic) IWICImagingFactory_Release(wic); if (com) CoUninitialize(); return 0;
}
static void post(HdFilm *m, int frame, int slot) { m->job = frame; m->slot = slot; m->has[slot] = -1; ResetEvent(m->done); SetEvent(m->go); }

/* size, frame count and FNV-1a hash of the player's original film */
static int original(const char *path, uint64_t *size, uint64_t *hash, u32 *w, u32 *h, u32 *frames) {
    static u8 b[65536]; u8 head[16]; size_t n, i; uint64_t k = 0xcbf29ce484222325ull, total = 0; FILE *f = file_open(path); if (!f) return 0;
    if (fread(head, 1, 16, f) != 16 || memcmp(head, "SMK", 3)) { fclose(f); return 0; }
    memcpy(w, head + 4, 4); memcpy(h, head + 8, 4); memcpy(frames, head + 12, 4); rewind(f);
    while ((n = fread(b, 1, sizeof b, f)) > 0) { for (i = 0; i < n; i++) k = (k ^ b[i]) * 0x100000001b3ull; total += n; }
    fclose(f); *size = total; *hash = k; return 1;
}

void hdfilm_close(HdFilm *m) {
    if (!m) return;
    if (m->thread) { WaitForSingleObject(m->done, INFINITE); m->quit = 1; SetEvent(m->go); WaitForSingleObject(m->thread, INFINITE); CloseHandle(m->thread); }
    if (m->go) CloseHandle(m->go); if (m->done) CloseHandle(m->done);
    if (m->f) fclose(m->f); free(m->idx); free(m->jpg); free(m->px[0]); free(m->px[1]); free(m);
}

HdFilm *hdfilm_open(const char *smk_path) {
    char path[MAX_PATH], name[64], *dot; const char *base = smk_path, *p; HdFilm *m; u8 mv[12]; Head hd; uint64_t size, hash, fsize, first; u32 w, h, frames, i;
    for (p = smk_path; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') base = p + 1;
    _snprintf(name, sizeof name - 1, "%s", base); name[sizeof name - 1] = 0; if ((dot = strrchr(name, '.')) != NULL) *dot = 0; CharUpperA(name);
    _snprintf(path, sizeof path - 1, "%s\\films\\%s.hdv", hd_dir(), name); path[sizeof path - 1] = 0;
    if (!(m = calloc(1, sizeof *m))) return NULL;
    strcpy(m->name, name); m->has[0] = m->has[1] = -1;
    if (!(m->f = fopen(path, "rb"))) { LOG("no HD film for %s", name); goto fail; }
    if (!original(smk_path, &size, &hash, &w, &h, &frames)) { LOG("HD film %s: the original cannot be read", name); goto fail; }
    if (fread(mv, 1, 12, m->f) != 12 || memcmp(mv, "LEDHDFLM\1\0\0\0", 12) || fread(&hd, 1, sizeof hd, m->f) != sizeof hd) goto damaged;
    if (hd.ow != w || hd.oh != h || hd.frames != frames || hd.src_size != size || hd.src_hash != hash) { LOG("HD film %s was made from another original", name); goto fail; }
    if (!w || !h || w > MAX_SIDE || h > MAX_SIDE || !frames || frames > MAX_FRAMES || hd.hw % w || hd.hw / w < 4 || hd.hw / w > 12 || hd.hh != hd.hw / w * h || hd.hw > MAX_HD || hd.hh > MAX_HD) goto damaged;
    if (_fseeki64(m->f, 0, SEEK_END)) goto damaged; fsize = (uint64_t)_ftelli64(m->f); first = HEAD + (uint64_t)frames * sizeof(Entry);
    if (fsize < first || _fseeki64(m->f, HEAD, SEEK_SET)) goto damaged;
    m->w = hd.hw; m->h = hd.hh; m->frames = frames;
    if (!(m->idx = malloc(frames * sizeof(Entry))) || fread(m->idx, sizeof(Entry), frames, m->f) != frames) goto damaged;
    for (i = 0; i < frames; i++) { const Entry *e = &m->idx[i];
        if (!e->size || e->size > (u32)m->w * m->h * 4 + 65536 || e->off < first || e->off > fsize || e->size > fsize - e->off) goto damaged;
        if (e->size > m->jpgmax) m->jpgmax = e->size; }
    if (!(m->jpg = malloc(m->jpgmax)) || !(m->px[0] = malloc((size_t)m->w * m->h * 4)) || !(m->px[1] = malloc((size_t)m->w * m->h * 4))) goto fail;
    if (!(m->go = CreateEventA(NULL, FALSE, FALSE, NULL)) || !(m->done = CreateEventA(NULL, TRUE, TRUE, NULL)) || !(m->thread = CreateThread(NULL, 0, worker, m, 0, NULL))) goto fail;
    post(m, 0, 1);                                   /* have the first frame ready */
    return m;
damaged: LOG("HD film %s is damaged", name);
fail: hdfilm_close(m); return NULL;
}

const u32 *hdfilm_frame(HdFilm *m, int index, int *w, int *h) {
    int s, next;
    if (!m || m->bad || index < 0 || index >= m->frames) return NULL;
    WaitForSingleObject(m->done, INFINITE);
    s = m->has[0] == index ? 0 : m->has[1] == index ? 1 : -1;
    if (s < 0) { s = m->cur ^ 1; post(m, index, s); WaitForSingleObject(m->done, INFINITE); }
    if (m->has[s] != index) { m->bad = 1; LOG("HD film %s is damaged at frame %d", m->name, index); return NULL; }
    m->cur = s; next = (index + 1) % m->frames;
    if (next != index && m->has[s ^ 1] != next) post(m, next, s ^ 1);
    if (w) *w = m->w; if (h) *h = m->h; return m->px[s];
}
