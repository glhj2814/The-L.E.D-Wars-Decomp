/* Enhanced sound. hd_dir()\sound\*.WAV and hd_dir()\films\NAME.wav carry a 'ledo' chunk with the length and CRC of the original they were
   made from, so a sound is replaced only when the game's own bytes are exactly that original (mods and other versions play unchanged).
   For effects the original buffer stays as it was; a second, finer buffer is played in its place. */
#include "settings.h"
#include "hdsound.h"
#include "smk.h"

typedef struct { u32 bytes, crc, rate; int ch, bits, k; u8 *file; const u8 *pcm; u32 n; char name[32]; } Hd;   /* pcm: 16-bit, k times the rate */

static u32 crc_more(u32 c, const u8 *p, size_t n) {     /* the usual CRC-32; start with ~0, invert the result */
    static u32 t[256]; if (!t[1]) { u32 i, k, v; for (i = 0; i < 256; i++) { for (v = i, k = 0; k < 8; k++) v = v & 1 ? v >> 1 ^ 0xedb88320u : v >> 1; t[i] = v; } }
    while (n--) c = c >> 8 ^ t[(c ^ *p++) & 255]; return c;
}
static u32 le32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static u32 le16(const u8 *p) { return p[0] | p[1] << 8; }

/* The file is untrusted: every chunk is checked, and the sizes must agree exactly with the original they claim. */
static int hd_load(const char *path, Hd *h) {
    FILE *f = fopen(path, "rb"); long size; u8 *d; u32 p, n; const u8 *fmt = 0, *ledo = 0, *pcm = 0; u32 pn = 0;
    if (!f) return 0; fseek(f, 0, SEEK_END); size = ftell(f); rewind(f);
    if (size < 44 || size > 64 << 20 || !(d = malloc(size))) { fclose(f); return 0; }
    if (fread(d, 1, size, f) != (size_t)size || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) goto bad;
    for (p = 12; p + 8 <= (u32)size; p += 8 + n + (n & 1)) {
        n = le32(d + p + 4); if (n > (u32)size - p - 8) goto bad;
        if (!memcmp(d + p, "fmt ", 4) && n >= 16) fmt = d + p + 8; else if (!memcmp(d + p, "ledo", 4) && n >= 20) ledo = d + p + 8; else if (!memcmp(d + p, "data", 4)) { pcm = d + p + 8; pn = n; }
    }
    if (!fmt || !ledo || !pcm || le32(ledo) != 1) goto bad;
    h->bytes = le32(ledo + 4); h->crc = le32(ledo + 8); h->rate = le32(ledo + 12); h->ch = le16(ledo + 16); h->bits = le16(ledo + 18);
    if ((h->ch != 1 && h->ch != 2) || (h->bits != 8 && h->bits != 16) || h->rate < 4000 || h->rate > 48000 || !h->bytes || h->bytes > 16u << 20) goto bad;
    h->k = le32(fmt + 4) / h->rate;
    if (le16(fmt) != 1 || le16(fmt + 2) != (u32)h->ch || le16(fmt + 14) != 16 || h->k < 1 || h->k > 8 || le32(fmt + 4) != h->rate * h->k) goto bad;
    if (h->bytes % (h->ch * h->bits / 8) || pn != (unsigned long long)h->bytes / (h->bits / 8) * 2 * h->k) goto bad;
    h->file = d; h->pcm = pcm; h->n = pn; fclose(f); return 1;
bad:
    LOG("enhanced sound not usable: %s", path); free(d); fclose(f); return 0;
}

/* ---- effects and voices ---- */
static Hd g_hd[256]; static int g_nhd = -1;
static int by_size(const void *a, const void *b) { u32 x = ((const Hd *)a)->bytes, y = ((const Hd *)b)->bytes; return x < y ? -1 : x > y; }
static void hd_index(void) {
    char p[MAX_PATH]; WIN32_FIND_DATAA f; HANDLE h; g_nhd = 0;
    _snprintf(p, MAX_PATH - 1, "%s\\sound\\*.wav", hd_dir()); p[MAX_PATH - 1] = 0; h = FindFirstFileA(p, &f); if (h == INVALID_HANDLE_VALUE) return;
    do { _snprintf(p, MAX_PATH - 1, "%s\\sound\\%s", hd_dir(), f.cFileName); if (g_nhd < 256 && hd_load(p, &g_hd[g_nhd])) { strncpy(g_hd[g_nhd].name, f.cFileName, 31); g_nhd++; } } while (FindNextFileA(h, &f));
    FindClose(h); qsort(g_hd, g_nhd, sizeof *g_hd, by_size); LOG("enhanced sounds: %d", g_nhd);
}
/* Reading all of them takes up to a tenth of a second, so it happens beside the game from the start. Until then the originals play. */
static volatile LONG g_ready;
static DWORD WINAPI hd_reader(void *p) { (void)p; hd_index(); InterlockedExchange(&g_ready, 1); return 0; }
void hds_start(void) { HANDLE t; crc_more(~0u, (const u8 *)"", 1); hd_dir(); t = CreateThread(NULL, 0, hd_reader, NULL, 0, NULL); if (t) CloseHandle(t); else hd_reader(NULL); }     /* the first two lines fill tables both threads read */

typedef struct { IDirectSoundBuffer *b; u32 crc, size; int on, k, oalign, halign; const Hd *hd; } Shadow;   /* on: b stands in for the original */
static Shadow g_sh[1024];
static DWORD to_hd(const Shadow *s, DWORD p) { return p / s->oalign * s->k * s->halign; }
static DWORD to_orig(const Shadow *s, DWORD p) { return p / (s->k * s->halign) * s->oalign; }

IDirectSoundBuffer *hds_active(int id, IDirectSoundBuffer *o) { Shadow *s = &g_sh[id & 1023]; return s->on ? s->b : o; }
HRESULT hds_position(int id, IDirectSoundBuffer *o, DWORD *play, DWORD *write) {
    Shadow *s = &g_sh[id & 1023]; DWORD p = 0, w = 0; HRESULT r;
    if (!s->on) return IDirectSoundBuffer_GetCurrentPosition(o, play, write);
    r = IDirectSoundBuffer_GetCurrentPosition(s->b, &p, &w); *play = to_orig(s, p); *write = to_orig(s, w); return r;
}
HRESULT hds_seek(int id, IDirectSoundBuffer *o, DWORD pos) {
    Shadow *s = &g_sh[id & 1023]; if (s->on) IDirectSoundBuffer_SetCurrentPosition(s->b, to_hd(s, pos));
    return IDirectSoundBuffer_SetCurrentPosition(o, pos);
}
void hds_sync(int id, IDirectSoundBuffer *o) {
    Shadow *s = &g_sh[id & 1023]; LONG v; DWORD f; if (!s->b) return;
    if (SUCCEEDED(IDirectSoundBuffer_GetVolume(o, &v))) IDirectSoundBuffer_SetVolume(s->b, v);
    if (SUCCEEDED(IDirectSoundBuffer_GetPan(o, &v))) IDirectSoundBuffer_SetPan(s->b, v);
    if (SUCCEEDED(IDirectSoundBuffer_GetFrequency(o, &f))) { f *= s->k; if (f > 100000) f = 100000; IDirectSoundBuffer_SetFrequency(s->b, f); }
}
static void back(Shadow *s, IDirectSoundBuffer *o) {    /* the original takes over at the same place */
    DWORD p = 0, st = 0; if (!s->on) return;
    IDirectSoundBuffer_GetCurrentPosition(s->b, &p, NULL); IDirectSoundBuffer_GetStatus(s->b, &st); IDirectSoundBuffer_Stop(s->b);
    IDirectSoundBuffer_SetCurrentPosition(o, to_orig(s, p)); s->on = 0;
    if (st & DSBSTATUS_PLAYING) IDirectSoundBuffer_Play(o, 0, 0, st & DSBSTATUS_LOOPING ? DSBPLAY_LOOPING : 0);
}
void hds_unlock(int id, IDirectSoundBuffer *o) { Shadow *s = &g_sh[id & 1023]; DWORD st = 0; if (s->on && SUCCEEDED(IDirectSoundBuffer_GetStatus(s->b, &st)) && st & DSBSTATUS_PLAYING) back(s, o); }
void hds_release(int id) { Shadow *s = &g_sh[id & 1023]; if (s->b) IDirectSoundBuffer_Release(s->b); memset(s, 0, sizeof *s); }

/* Fill the shadow: the enhanced sound, then whatever else the game's buffer holds (silence, after a shorter sound reused it). */
static int fill(Shadow *s, const u8 *mem, u32 size, int bits, u32 bytes) {
    void *p; DWORD n; u32 i, wide = bits / 8, count = (size / s->oalign * s->oalign - s->hd->bytes) / wide; int k; short *o;
    if (FAILED(IDirectSoundBuffer_Lock(s->b, 0, bytes, &p, &n, NULL, NULL, 0))) return 0;
    if (n == bytes) {
        memcpy(p, s->hd->pcm, s->hd->n); o = (short *)((u8 *)p + s->hd->n); mem += s->hd->bytes;
        for (i = 0; i < count; i += s->hd->ch) for (k = 0; k < s->k; k++) { int c; for (c = 0; c < s->hd->ch && i + c < count; c++) *o++ = bits == 8 ? (short)((mem[i + c] - 128) * 256) : (short)le16(mem + 2 * (i + c)); }
    }
    IDirectSoundBuffer_Unlock(s->b, p, n, NULL, 0); return n == bytes;
}

IDirectSoundBuffer *hds_pick(int id, IDirectSound *ds, IDirectSoundBuffer *o, const u8 *mem, u32 size) {
    Shadow *s = &g_sh[id & 1023]; WAVEFORMATEX w = {0}; const Hd *m = 0; u32 c = ~0u, at = 0, st = 0, p = 0; int i; DWORD ost = 0;
    if (!g_set[S_HDSOUND] || !mem || !ds) { back(s, o); return o; }
    if (!g_ready || g_nhd < 1 || size > 16u << 20 || FAILED(IDirectSoundBuffer_GetFormat(o, &w, sizeof w, NULL)) || w.wFormatTag != WAVE_FORMAT_PCM) { back(s, o); return o; }
    for (i = 0; i < g_nhd && g_hd[i].bytes <= size; i++) {   /* one pass over the buffer: the longest known sound it starts with */
        const Hd *h = &g_hd[i]; c = crc_more(c, mem + at, h->bytes - at); at = h->bytes;
        if (~c == h->crc && h->rate == w.nSamplesPerSec && h->ch == w.nChannels && h->bits == w.wBitsPerSample) m = h;
    }
    c = ~crc_more(c, mem + at, size - at);
    if (!m) { back(s, o); return o; }
    if (s->b && SUCCEEDED(IDirectSoundBuffer_GetStatus(s->b, &ost)) && ost & DSBSTATUS_BUFFERLOST) { IDirectSoundBuffer_Restore(s->b); s->hd = 0; }
    if (!s->b || s->hd != m || s->crc != c || s->size != size) {
        WAVEFORMATEX hw = {WAVE_FORMAT_PCM}; DSBUFFERDESC1 d = {sizeof d}; DSBCAPS caps = {sizeof caps}; u32 bytes; int was = s->on;
        if (was) back(s, o); if (s->b) IDirectSoundBuffer_Release(s->b); memset(s, 0, sizeof *s);
        s->hd = m; s->k = m->k; s->crc = c; s->size = size; s->oalign = w.nBlockAlign; s->halign = 2 * m->ch;
        hw.nChannels = (WORD)m->ch; hw.nSamplesPerSec = m->rate * m->k; hw.wBitsPerSample = 16; hw.nBlockAlign = (WORD)s->halign; hw.nAvgBytesPerSec = hw.nSamplesPerSec * s->halign;
        bytes = to_hd(s, size); if (bytes < s->hd->n) return o;
        if (FAILED(IDirectSoundBuffer_GetCaps(o, &caps))) return o;
        d.dwFlags = DSBCAPS_GLOBALFOCUS | (caps.dwFlags & (DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPAN | DSBCAPS_CTRLFREQUENCY | DSBCAPS_GETCURRENTPOSITION2));
        d.dwBufferBytes = bytes; d.lpwfxFormat = &hw;
        if (FAILED(IDirectSound_CreateSoundBuffer(ds, (LPCDSBUFFERDESC)&d, &s->b, NULL))) { s->b = NULL; return o; }
        if (!fill(s, mem, size, w.wBitsPerSample, bytes)) { IDirectSoundBuffer_Release(s->b); s->b = NULL; return o; }
        LOG("enhanced sound %s in buffer %d (%u bytes)", m->name, id, size);
    }
    hds_sync(id, o);
    if (!s->on) {                                       /* take over from the original at its position */
        if (SUCCEEDED(IDirectSoundBuffer_GetStatus(o, &st)) && st & DSBSTATUS_PLAYING) IDirectSoundBuffer_Stop(o);
        IDirectSoundBuffer_GetCurrentPosition(o, &p, NULL); IDirectSoundBuffer_SetCurrentPosition(s->b, to_hd(s, p)); s->on = 1;
    }
    return s->b;
}

/* ---- film sound: the whole track, cut at the same places as the film's own chunks ---- */
struct HdTrack { Hd hd; int frames, ratio_k, oalign; u32 *at; };
void hds_film_close(HdTrack *h) { if (h) { free(h->hd.file); free(h->at); free(h); } }
HdTrack *hds_film_open(const char *name, const void *smk, size_t n, int track, WAVEFORMATEX *w) {
    char p[MAX_PATH]; const char *b = name, *q; HdTrack *h; Smk *s; SmkInfo i; u32 c = ~0u, total = 0; int f, len;
    if (!g_set[S_HDSOUND]) return NULL;
    for (q = name; *q; q++) if (*q == '\\' || *q == '/' || *q == ':') b = q + 1;
    q = strrchr(b, '.'); len = q ? (int)(q - b) : (int)strlen(b);
    _snprintf(p, MAX_PATH - 1, "%s\\films\\%.*s.wav", hd_dir(), len, b); p[MAX_PATH - 1] = 0;
    if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES || !(h = calloc(1, sizeof *h))) return NULL;
    if (!hd_load(p, &h->hd) || h->hd.rate != w->nSamplesPerSec || h->hd.ch != w->nChannels || h->hd.bits != w->wBitsPerSample) goto bad;
    if (!(s = smk_open_memory(smk, n))) goto bad;       /* a second reader finds where each frame's sound starts, and checks it all */
    smk_info(s, &i); h->frames = i.frames; h->at = malloc(((size_t)i.frames + 1) * sizeof *h->at);
    for (f = 0; h->at && f < i.frames; f++) {
        const void *a; unsigned m = 0; smk_decode_frame(s, f); a = smk_audio(s, track, &m); h->at[f] = total;
        if (m > h->hd.bytes - total) break; if (a) c = crc_more(c, a, m); total += m;
    }
    smk_close(s);
    if (!h->at || f < h->frames || total != h->hd.bytes || ~c != h->hd.crc) goto bad;
    h->at[f] = total; h->oalign = w->nBlockAlign;
    w->nSamplesPerSec = h->hd.rate * h->hd.k; w->wBitsPerSample = 16; w->nBlockAlign = (WORD)(2 * h->hd.ch); w->nAvgBytesPerSec = w->nSamplesPerSec * w->nBlockAlign;
    LOG("enhanced film sound %s", p); return h;
bad:
    LOG("film sound %s does not match this film, using the original", p); hds_film_close(h); return NULL;
}
const void *hds_film_chunk(HdTrack *h, int frame, const void *p, unsigned *n) {
    u32 a, z; if (!p || frame < 0 || frame >= h->frames) { *n = 0; return NULL; }
    a = h->at[frame] / h->oalign * h->hd.k * 2 * h->hd.ch; z = h->at[frame + 1] / h->oalign * h->hd.k * 2 * h->hd.ch;
    if (z > h->hd.n || a > z) { *n = 0; return NULL; }
    *n = z - a; return h->hd.pcm + a;
}
