/* Checks for src/hdsound.c, silent (volume at minimum). LEDWARS_HDDIR names the made files.
     hdsound_test GAMEDIR        matching, buffers, positions and film sound
     hdsound_test GAMEDIR bad    the files in LEDWARS_HDDIR are damaged: nothing may be replaced */
#include "../src/settings.h"
#include "../src/hdsound.h"
#include "../src/smk.h"
#include <math.h>
#include <stdarg.h>

int g_set[S_COUNT];
static int g_fail, g_quiet; static volatile int g_read;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); g_fail++; } } while (0)
void logf_(const char *fmt, ...) { va_list a; if (!strncmp(fmt, "enhanced sounds:", 16)) g_read = 1; if (g_quiet) return; va_start(a, fmt); vprintf(fmt, a); va_end(a); puts(""); }
const char *hd_dir(void) { return getenv("LEDWARS_HDDIR"); }

static u8 *load(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb"); u8 *p; long s; if (!f) return 0; fseek(f, 0, SEEK_END); s = ftell(f); rewind(f); p = malloc(s + 1); *n = fread(p, 1, s, f); fclose(f); return p;
}
static const u8 *chunk(const u8 *d, size_t size, const char *id, u32 *n) {
    size_t p; for (p = 12; p + 8 <= size; p += 8 + *n + (*n & 1)) { *n = *(u32 *)(d + p + 4); if (!memcmp(d + p, id, 4)) return d + p + 8; } *n = 0; return 0;
}
static IDirectSound *g_ds;
static IDirectSoundBuffer *make(const u8 *mem, u32 size) {
    WAVEFORMATEX w = {WAVE_FORMAT_PCM, 1, 11025, 11025, 1, 8}; DSBUFFERDESC1 d = {sizeof d}; IDirectSoundBuffer *b = 0; void *p; DWORD n;
    d.dwFlags = DSBCAPS_GLOBALFOCUS | DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPAN | DSBCAPS_CTRLFREQUENCY; d.dwBufferBytes = size; d.lpwfxFormat = &w;
    if (FAILED(IDirectSound_CreateSoundBuffer(g_ds, (LPCDSBUFFERDESC)&d, &b, NULL))) return 0;
    if (SUCCEEDED(IDirectSoundBuffer_Lock(b, 0, size, &p, &n, NULL, NULL, 0))) { memcpy(p, mem, n); IDirectSoundBuffer_Unlock(b, p, n, NULL, 0); }
    IDirectSoundBuffer_SetVolume(b, DSBVOLUME_MIN); return b;
}

int main(int argc, char **argv) {
    char q[MAX_PATH]; WIN32_FIND_DATAA f; HANDLE h; int bad = argc > 2, sounds = 0, matched = 0, films = 0; g_set[S_HDSOUND] = 1;
    if (argc < 2 || !hd_dir()) return 2;
    CHECK(SUCCEEDED(DirectSoundCreate(NULL, &g_ds, NULL))); CHECK(SUCCEEDED(IDirectSound_SetCooperativeLevel(g_ds, GetDesktopWindow(), DSSCL_PRIORITY))); if (g_fail) return 1;
    hds_start(); { int i; for (i = 0; i < 500 && !g_read; i++) Sleep(10); CHECK(g_read); Sleep(100); }     /* the sounds are read by a thread */
    sprintf(q, "%s\\SOUND\\*.WAV", argv[1]); h = FindFirstFileA(q, &f); CHECK(h != INVALID_HANDLE_VALUE);
    do {
        size_t fs, hs = 0; u8 *o, *e, *mem; const u8 *data, *hd = 0; u32 n, hn = 0, size, i; IDirectSoundBuffer *a, *b;
        sprintf(q, "%s\\SOUND\\%s", argv[1], f.cFileName); o = load(q, &fs); data = chunk(o, fs, "data", &n); CHECK(data);
        sprintf(q, "%s\\sound\\%s", hd_dir(), f.cFileName); e = load(q, &hs); if (e) hd = chunk(e, hs, "data", &hn);
        size = n + 5000; mem = malloc(size); memcpy(mem, data, n); memset(mem + n, 0x80, size - n);        /* a reused channel: sound then silence */
        sounds++; g_quiet = sounds > 2;
        for (i = 0; i < 2; i++) {
            u32 sz = i ? size : n; a = make(mem, sz); b = hds_pick(1, g_ds, a, mem, sz);
            if (bad) CHECK(a == b);
            else if (a != b) {
                WAVEFORMATEX w; DSBCAPS c = {sizeof c}; void *p; DWORD pn, play, wr, st; u32 k; matched++;
                CHECK(SUCCEEDED(IDirectSoundBuffer_GetFormat(b, &w, sizeof w, NULL)) && w.nSamplesPerSec == 44100 && w.wBitsPerSample == 16 && w.nChannels == 1);
                CHECK(SUCCEEDED(IDirectSoundBuffer_GetCaps(b, &c)) && c.dwBufferBytes == sz * 8);
                if (SUCCEEDED(IDirectSoundBuffer_Lock(b, 0, sz * 8, &p, &pn, NULL, NULL, 0))) {
                    CHECK(pn == sz * 8); CHECK(hd && !memcmp(p, hd, hn) || f.cFileName[0] == 'P' /* PL2 and PL3 are the same sound */);
                    for (k = n * 8; k < pn; k++) if (((u8 *)p)[k]) break; CHECK(k >= pn); IDirectSoundBuffer_Unlock(b, p, pn, NULL, 0);
                } else CHECK(0);
                CHECK(hds_active(1, a) == b);
                CHECK(SUCCEEDED(hds_seek(1, a, 1000))); hds_position(1, a, &play, &wr); CHECK(play == 1000);
                IDirectSoundBuffer_SetFrequency(a, 22050); hds_sync(1, a); IDirectSoundBuffer_GetFrequency(b, &st); CHECK(st == 88200);
                IDirectSoundBuffer_SetFrequency(a, 11025); IDirectSoundBuffer_SetPan(a, -500); hds_sync(1, a); { LONG pan = 0; IDirectSoundBuffer_GetPan(b, &pan); CHECK(pan == -500); }
                if (sounds == 1 && !i) {                          /* real time: 200 ms is 2205 samples of the original */
                    hds_seek(1, a, 0); IDirectSoundBuffer_Play(b, 0, 0, 0); Sleep(200); hds_position(1, a, &play, &wr); printf("played 200 ms: position %lu (about 2205)\n", play); CHECK(play > 1500 && play < 3200);
                    IDirectSoundBuffer_GetStatus(hds_active(1, a), &st); CHECK(st & DSBSTATUS_PLAYING);
                    g_set[S_HDSOUND] = 0; CHECK(hds_pick(1, g_ds, a, mem, sz) == a); IDirectSoundBuffer_GetStatus(b, &st); CHECK(!(st & DSBSTATUS_PLAYING));
                    IDirectSoundBuffer_GetCurrentPosition(a, &play, &wr); CHECK(play > 1500); IDirectSoundBuffer_Stop(a);
                    CHECK(hds_pick(2, g_ds, a, mem, sz) == a); g_set[S_HDSOUND] = 1;                          /* setting off: untouched */
                }
                mem[100] ^= 1; CHECK(hds_pick(1, g_ds, a, mem, sz) == a); CHECK(hds_active(1, a) == a); mem[100] ^= 1;   /* not that sound any more */
            } else CHECK(!"no enhanced sound for this file");
            hds_release(1); IDirectSoundBuffer_Release(a);
        }
        free(mem); free(o); free(e);
    } while (FindNextFileA(h, &f));
    FindClose(h); g_quiet = 0;
    sprintf(q, "%s\\GFX\\*.SMK", argv[1]); h = FindFirstFileA(q, &f);
    do {
        size_t fs; u8 *d; Smk *s; SmkInfo i; HdTrack *hf; WAVEFORMATEX w = {WAVE_FORMAT_PCM}; int t, fr; u32 total = 0, hdtotal = 0; DWORD t0;
        sprintf(q, "%s\\GFX\\%s", argv[1], f.cFileName); d = load(q, &fs); s = smk_open_memory(d, fs); CHECK(s); if (!s) continue; smk_info(s, &i);
        for (t = 0; t < 7 && !i.audio[t].present; t++); if (t == 7) { smk_close(s); free(d); continue; }
        w.nChannels = (WORD)i.audio[t].channels; w.nSamplesPerSec = i.audio[t].rate; w.wBitsPerSample = (WORD)i.audio[t].bits; w.nBlockAlign = w.nChannels * w.wBitsPerSample / 8;
        t0 = GetTickCount(); hf = hds_film_open(q, d, fs, t, &w); printf("%s opened in %lu ms\n", f.cFileName, GetTickCount() - t0);
        if (bad) CHECK(!hf && w.wBitsPerSample == (WORD)i.audio[t].bits);
        else if (hf) {
            films++; CHECK(w.nSamplesPerSec == 44100 && w.wBitsPerSample == 16 && w.nChannels == 2);
            for (fr = 0; fr < i.frames; fr++) { unsigned n = 0, m; const void *p; smk_decode_frame(s, fr); p = smk_audio(s, t, &n); m = n; hds_film_chunk(hf, fr, p, &m); CHECK(m == n * 8 || !p); total += n; if (p) hdtotal += m; if (g_fail > 20) return 1; }
            printf("  %u bytes of original sound, %u enhanced\n", total, hdtotal); CHECK(hdtotal == total * 8);
            { u8 *d2; size_t n2; char other[MAX_PATH]; WAVEFORMATEX w2 = w; sprintf(other, "%s\\GFX\\%s", argv[1], strcmp(f.cFileName, "MIS01.SMK") ? "MIS01.SMK" : "MIS02.SMK"); d2 = load(other, &n2);
              w2.wBitsPerSample = 8; w2.nSamplesPerSec = 11025; w2.nBlockAlign = 2; CHECK(!hds_film_open(q, d2, n2, t, &w2)); CHECK(w2.wBitsPerSample == 8); free(d2); }   /* wrong film: refused */
            g_set[S_HDSOUND] = 0; CHECK(!hds_film_open(q, d, fs, t, &w)); g_set[S_HDSOUND] = 1;
        } else CHECK(!"no enhanced film sound");
        hds_film_close(hf); smk_close(s); free(d);
    } while (FindNextFileA(h, &f));
    printf("%d sounds, %d buffers replaced, %d films; %s\n", sounds, matched, films, g_fail ? "FAILED" : "ok"); return g_fail != 0;
}
