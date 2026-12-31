/* DirectDraw, DirectSound, WAV loading, Smacker video and the scripted-input test driver. */
#include "settings.h"
#include "tutorial.h"
#include <dsound.h>
#include "smk.h"
#include "hdfilm.h"
#include "hdsound.h"
#include "warsound.h"
#define H(n) static u32 n(Cpu *c, u32 *a)

u32 g_frame, g_pal[256]; u8 g_keys[256];
static u32 obj(int n, const HostFn *f, const u8 *args, const char *name, u32 extra) {   /* a COM object in guest memory */
    u32 vt = galloc(4 * n), o = galloc(16 + extra); int i;
    for (i = 0; i < n; i++) M32(vt + 4 * i) = host_fn(name, args[i], f[i]);
    M32(o) = vt; return o;
}
static u32 clone(u32 o, u32 extra) { u32 n = galloc(16 + extra); M32(n) = M32(o); return n; }
H(m_addref) { return ++M32(a[0] + 4); }
H(m_ok) { return 0; }

/* ---- DirectDraw ---- */
static u32 o_dd, o_surf, o_pal, g_curpal;
static u8 g_out[GWMAX * GH];
int g_hold;                                         /* the title screen is being redrawn: its first step clears the picture, which must not show */
static int blind(void) { static int v = -1; if (v < 0) v = getenv("LEDWARS_SCRIPT") && getenv("LEDWARS_BLIND"); return v && playing(); }     /* test wars that nobody watches */
void present(void) {
    if (blind()) return;
    if (!g_frame || !g_hwnd || (g_hold && !film_open())) return;
    if (!video_init(g_hwnd)) return;
    memcpy(g_out, MEM(g_frame), g_w * GH); { int m = hd_mark(); overlay(g_out); video_draw(g_out, g_pal); hd_unmark(m); }
}
static void load_pal(u32 p) { int i; for (i = 0; i < 256; i++) g_pal[i] = (M32(p + 16 + 4 * i) & 0xffffff) | 0xff000000u; uniform_palette(g_pal); }
H(dd_CreatePalette) { u32 p = clone(o_pal, 1024); if (a[2]) memcpy(MEM(p + 16), MEM(a[2]), 1024); M32(a[3]) = p; return 0; }
H(dd_CreateSurface) { u32 caps = M32(a[1] + 104); if (!(caps & 0x200)) { LOG("CreateSurface caps %x refused", caps); return 0x80004001u; } if (!g_frame) g_frame = galloc(GWMAX * GH); M32(a[2]) = o_surf; return 0; }
H(dd_SetDisplayMode) { LOG("game asked for %ux%ux%u", a[1], a[2], a[3]); return 0; }
H(sf_Lock) { u32 d = a[2], off = 0; if (a[1]) off = M32(a[1] + 4) * g_w + M32(a[1]); M32(d + 4) = 0x80f; M32(d + 8) = GH; M32(d + 12) = g_w; M32(d + 16) = g_w; M32(d + 36) = g_frame + off; return 0; }
/* The game draws as fast as it can, and scrolling and palette effects move per frame: hold it to a steady rate. */
double now_ms(void) { static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return t.QuadPart * 1000.0 / f.QuadPart; }
u32 g_frames; double g_fpsnow; int g_beat = 1;           /* g_beat: this frame is also one of the 60 per second that per-frame effects count on */
static void nap(double until) {                       /* sleep until just before: the finer timer of Windows 10 leaves less to wait for in a loop */
    static HANDLE h; static int first = 1; double d; if (first) { first = 0; h = CreateWaitableTimerExW(NULL, NULL, 2 /* high resolution */, TIMER_ALL_ACCESS); }
    if (h) { while ((d = until - now_ms() - .6) > .1) { LARGE_INTEGER t; t.QuadPart = -(LONGLONG)(d * 10000); if (!SetWaitableTimer(h, &t, 0, NULL, NULL, FALSE)) break; WaitForSingleObject(h, 100); } }
    else while (until - now_ms() > 1.5) Sleep(1);
}
/* test aid, script line "times FILE": the first starts noting every frame, the second writes them: when it was shown, how long its work took */
static struct { double shown, work; } *g_ft; static u32 g_nft; static double g_shown, g_work; static int g_inframe;    /* only frames count, not the extra pictures for a new palette or a film */
void frame_shown(void) { g_shown = now_ms(); if (g_ft && g_inframe && g_nft < 200000) { g_ft[g_nft].shown = g_shown; g_ft[g_nft++].work = g_work; } }
static void times(const char *path) {
    u32 i; FILE *f; if (!g_ft) { g_ft = calloc(200000, sizeof *g_ft); g_nft = 0; return; }
    if ((f = fopen(path, "w")) != NULL) { for (i = 0; i < g_nft; i++) fprintf(f, "%.4f %.4f\n", g_ft[i].shown, g_ft[i].work); fclose(f); } free(g_ft); g_ft = NULL;
}
int vsync_on(void) { static int real = -1; if (real < 0) real = !g_test || getenv("LEDWARS_VSYNC") != NULL; return g_set[S_VSYNC] && real; }
/* A number that jumps between 300 and 600 looks worse than an even one. While a mission runs, the highest rate up to the chosen one (Steady max: that of the monitor) at which hardly any picture comes late.
   Down after two bad seconds, up after eight good ones, and later each time that turns out to be too much */
static int steady(double now, int hz) {
    static const int rung[] = {60, 75, 90, 120, 144, 165, 180, 200, 240, 300, 360, 480}; static int at = -1, n, late, good, bad, wait = 8; static double from, was; int top = 0; while (top < 11 && rung[top] < hz - 2) top++; if (at < 0 || at > top) at = top; if (!playing()) { at = -1; wait = 8; was = 0; n = late = good = bad = 0; from = now; return hz; }
    if (was > 0) { n++; late += g_shown - was > 1500. / rung[at]; } was = g_shown; if (now - from < 1000) return rung[at]; from = now;
    if (n > 20 && late * 100 > 2 * n) { good = 0; if (++bad > 1 && at) { at--; bad = 0; wait = min(wait * 2, 120); LOG("steady frame rate: %d", rung[at]); } } else { bad = 0; if (++good >= wait && at < top) { at++; good = 0; LOG("steady frame rate: %d", rung[at]); } } n = late = 0; return rung[at];
}
void pace(void) {
    static double next, beat, from; static u32 cnt; static int env = -2, hz; static const int fps[] = {60, 120, 144, 240, 0, 165, 360, -1}; double t = now_ms(), step; int lim, away = IsIconic(g_hwnd); g_work = t - g_shown;
    if (env == -2) { const char *e = getenv("LEDWARS_FPS"); env = e ? atoi(e) : -1; } lim = env >= 0 ? env : fps[g_set[S_FPS]];  if (away && (lim <= 0 || lim > 60)) lim = 60;     /* minimised: nobody sees it, and vertical sync does not wait */
    if (t - from > 500) { DEVMODEA d = {0}; MONITORINFOEXA mi; g_fpsnow = (g_frames - cnt) * 1000.0 / (t - from); cnt = g_frames; from = t; mi.cbSize = sizeof mi; d.dmSize = sizeof d; hz = GetMonitorInfoA(MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY), (MONITORINFO *)&mi) && EnumDisplaySettingsA(mi.szDevice, ENUM_CURRENT_SETTINGS, &d) ? d.dmDisplayFrequency : 60; }
    if (lim >= 0 && (env < 0 || !lim)) { int k = steady(t, lim > 0 ? lim : hz); lim = min(k, lim > 0 ? lim : max(hz, 60)); } g_beat = lim == 60; if (!g_beat && t >= beat) { g_beat = 1; beat += 1000.0 / 60; if (beat < t - 50) beat = t; }
    if (lim <= 0 || (!away && vsync_on() && hz <= lim + 1 && hz > 20)) return; step = 1000.0 / lim;      /* vertical sync already waits */
    if (next < t - step) next = t; nap(next); while (now_ms() < next) YieldProcessor(); next += step;
}
/* The picture is made first and then waits for its moment, so that an expensive one is not shown late. video_draw calls frame_wait just before showing it. */
static int g_towait; void frame_wait(void) { if (g_towait) { g_towait = 0; pace(); } }
void frame(void) { g_frames++; g_towait = g_inframe = 1; present(); frame_wait(); g_inframe = 0; }
H(sf_Unlock) { frame(); return 0; }
H(sf_SetPalette) { g_curpal = a[1]; if (g_curpal) load_pal(g_curpal); return 0; }
H(sf_GetDC) { M32(a[1]) = 0x1dc; return 0; }
H(pl_SetEntries) { if (a[2] + a[3] > 256) return 0x80070057u; memcpy(MEM(a[0] + 16 + 4 * a[2]), MEM(a[4]), 4 * a[3]); if (a[0] == g_curpal) { load_pal(g_curpal); present(); } return 0; }
H(h_DirectDrawCreate) {
    static const u8 da[23] = {3,1,1,1,4,5,4,3,5,5,1,3,2,3,2,2,2,2,2,1,3,4,3}, sa[36] = {3,1,1,2,2,6,4,6,3,3,4,3,3,2,2,2,3,2,2,3,2,2,2,3,1,5,2,1,2,3,3,2,2,6,2,3}, pa[7] = {3,1,1,2,5,3,5};
    static HostFn d[23], s[36], p[7];
    if (!o_dd) {
        d[1] = m_addref; d[2] = m_ok; d[5] = dd_CreatePalette; d[6] = dd_CreateSurface; d[20] = m_ok; d[21] = dd_SetDisplayMode; d[19] = m_ok;
        s[1] = m_addref; s[2] = m_ok; s[17] = sf_GetDC; s[24] = m_ok; s[25] = sf_Lock; s[26] = m_ok; s[27] = m_ok; s[31] = sf_SetPalette; s[32] = sf_Unlock;
        p[1] = m_addref; p[2] = m_ok; p[6] = pl_SetEntries;
        o_dd = obj(23, d, da, "IDirectDraw", 0); o_surf = obj(36, s, sa, "IDirectDrawSurface", 0); o_pal = obj(7, p, pa, "IDirectDrawPalette", 1024);
    }
    M32(a[1]) = o_dd; return 0;
}

/* ---- DirectSound: guest objects hold an index into real buffers; locked memory is a guest-side copy ---- */
typedef struct { IDirectSoundBuffer *b; u32 mem, size; int vol; } Snd;
static Snd g_snd[1024]; static IDirectSound *g_ds; static u32 o_ds, o_buf;
#define SND(o) (&g_snd[M32((o) + 8)])
#define SB(o) (SND(o)->b)
#define ID(o) ((int)M32((o) + 8))
static int g_mute;                                   /* scripted runs are silent unless LEDWARS_SOUND is set */
static long volume(int vol, int pct) {                /* DirectSound counts in hundredths of a decibel */
    double v; if (g_mute || pct <= 0 || (g_set[S_MUTEBG] && !g_test && GetForegroundWindow() != g_hwnd)) return DSBVOLUME_MIN; v = vol + 2000 * log10(pct / 100.0); return v < DSBVOLUME_MIN ? DSBVOLUME_MIN : v > 0 ? 0 : (long)v;
}
IDirectSound *sound_device(void) { return g_ds; } long sound_volume(int vol) { return volume(vol, g_set[S_MASTER]); }     /* for warsound.c */
static u32 new_snd(IDirectSoundBuffer *b, u32 mem, u32 size) {
    int i; u32 o; for (i = 1; i < 1024 && g_snd[i].b; i++); if (i == 1024) { LOG("out of sound buffers"); IDirectSoundBuffer_Release(b); return 0; }
    g_snd[i].b = b; g_snd[i].mem = mem; g_snd[i].size = size; g_snd[i].vol = 0; o = clone(o_buf, 0); M32(o + 8) = i; return o;
}
H(ds_CreateSoundBuffer) {
    DSBUFFERDESC1 d = {sizeof d}; IDirectSoundBuffer *b; HRESULT r; u32 g = a[1], o; d.dwFlags = M32(g + 4); d.dwBufferBytes = M32(g + 8); d.lpwfxFormat = GP(M32(g + 16));
    if (!(d.dwFlags & DSBCAPS_PRIMARYBUFFER)) d.dwFlags |= DSBCAPS_GLOBALFOCUS | DSBCAPS_CTRLVOLUME;
    r = IDirectSound_CreateSoundBuffer(g_ds, (LPCDSBUFFERDESC)&d, &b, NULL); if (FAILED(r)) { LOG("CreateSoundBuffer flags %x size %u failed %08lx", M32(g + 4), M32(g + 8), r); return r; }
    o = new_snd(b, d.dwBufferBytes ? galloc(d.dwBufferBytes) : 0, d.dwBufferBytes); M32(a[2]) = o; return o ? 0 : 0x8007000eu;
}
H(ds_DuplicateSoundBuffer) { IDirectSoundBuffer *b; u32 o; HRESULT r = IDirectSound_DuplicateSoundBuffer(g_ds, SB(a[1]), &b); if (FAILED(r)) return r; o = new_snd(b, SND(a[1])->mem, SND(a[1])->size); M32(a[2]) = o; return o ? 0 : 0x8007000eu; }
H(ds_SetCooperativeLevel) { return IDirectSound_SetCooperativeLevel(g_ds, g_hwnd, DSSCL_PRIORITY); }
H(ds_Release) { return 0; }                           /* the device is kept: the game re-creates it around every video */
H(sb_Release) { Snd *s = SND(a[0]); hds_release(ID(a[0])); if (s->b) IDirectSoundBuffer_Release(s->b); s->b = NULL; return 0; }
H(sb_GetCurrentPosition) { DWORD p = 0, w = 0; HRESULT r = hds_position(ID(a[0]), SB(a[0]), &p, &w); if (a[1]) M32(a[1]) = p; if (a[2]) M32(a[2]) = w; return r; }
H(sb_GetStatus) { DWORD s = 0; HRESULT r = IDirectSoundBuffer_GetStatus(hds_active(ID(a[0]), SB(a[0])), &s); M32(a[1]) = s; return r; }
H(sb_Lock) { Snd *s = SND(a[0]); u32 n = a[7] & 2 ? s->size : a[2], o = a[1] % (s->size ? s->size : 1), k = n; if (!s->mem) return 0x80070057u; if (o + n > s->size) k = s->size - o; M32(a[3]) = s->mem + o; M32(a[4]) = k; if (a[5]) M32(a[5]) = n > k ? s->mem : 0; if (a[6]) M32(a[6]) = n - k; return 0; }
H(sb_Unlock) {
    Snd *s = SND(a[0]); int i; for (i = 0; i < 2; i++) { u32 g = a[1 + 2 * i], n = a[2 + 2 * i]; void *p, *q; DWORD pn, qn; if (!g || !n) continue;
        if (SUCCEEDED(IDirectSoundBuffer_Lock(s->b, g - s->mem, n, &p, &pn, &q, &qn, 0))) { memcpy(p, MEM(g), pn); if (q) memcpy(q, MEM(g + pn), qn); IDirectSoundBuffer_Unlock(s->b, p, pn, q, qn); } } hds_unlock(ID(a[0]), s->b); return 0; }
H(sb_Play) { Snd *s = SND(a[0]); if (g_test) LOG("play %d, %u bytes, volume %d", ID(a[0]), s->size, s->vol); IDirectSoundBuffer_SetVolume(s->b, volume(s->vol, g_set[S_MASTER])); return IDirectSoundBuffer_Play(hds_pick(ID(a[0]), g_ds, s->b, s->mem ? MEM(s->mem) : NULL, s->size), 0, 0, a[3]); }
H(sb_SetCurrentPosition) { return hds_seek(ID(a[0]), SB(a[0]), a[1]); }
H(sb_SetFormat) { return IDirectSoundBuffer_SetFormat(SB(a[0]), GP(a[1])); }
H(sb_SetVolume) { HRESULT r; SND(a[0])->vol = (s32)a[1]; r = IDirectSoundBuffer_SetVolume(SB(a[0]), volume((s32)a[1], g_set[S_MASTER])); hds_sync(ID(a[0]), SB(a[0])); return r; }
H(sb_SetPan) { HRESULT r = IDirectSoundBuffer_SetPan(SB(a[0]), (s32)a[1]); hds_sync(ID(a[0]), SB(a[0])); return r; }
H(sb_SetFrequency) { HRESULT r = IDirectSoundBuffer_SetFrequency(SB(a[0]), a[1]); hds_sync(ID(a[0]), SB(a[0])); return r; }
H(sb_Stop) { return IDirectSoundBuffer_Stop(hds_active(ID(a[0]), SB(a[0]))); }
H(sb_Restore) { return IDirectSoundBuffer_Restore(SB(a[0])); }
H(h_DirectSoundCreate) {
    static const u8 da[11] = {3,1,1,4,2,3,3,1,2,2,2}, ba[21] = {3,1,1,2,3,4,2,2,2,2,3,8,4,2,2,2,2,2,1,5,1}; static HostFn d[11], b[21]; HRESULT r;
    if (!g_ds && FAILED(r = DirectSoundCreate(NULL, &g_ds, NULL))) { LOG("DirectSound unavailable %08lx", r); return r; }
    g_mute = g_test && !getenv("LEDWARS_SOUND");
    if (!o_ds) {
        d[1] = m_addref; d[2] = ds_Release; d[3] = ds_CreateSoundBuffer; d[5] = ds_DuplicateSoundBuffer; d[6] = ds_SetCooperativeLevel;
        b[1] = m_addref; b[2] = sb_Release; b[4] = sb_GetCurrentPosition; b[9] = sb_GetStatus; b[11] = sb_Lock; b[12] = sb_Play; b[13] = sb_SetCurrentPosition; b[14] = sb_SetFormat; b[15] = sb_SetVolume; b[16] = sb_SetPan; b[17] = sb_SetFrequency; b[18] = sb_Stop; b[19] = sb_Unlock; b[20] = sb_Restore;
        o_ds = obj(11, d, da, "IDirectSound", 0); o_buf = obj(21, b, ba, "IDirectSoundBuffer", 0);
    }
    M32(a[1]) = o_ds; return 0;
}

/* ---- codecs, music, time (network play: src/net.c) ---- */
#include "net.h"
#include "crash.h"
H(h_acmMetrics) { if (a[1] != 50 || !a[2]) return 11; M32(a[2]) = 50; return 0; }   /* largest sound format: without an answer the game turns its effects off */
H(h_mciSendCommandA) { return music_command(a[0], a[1], a[2], a[3]); }
H(h_mciSendStringA) { if (a[1]) M8(a[1]) = 0; return music_string(GP(a[0])); }
/* The simulation steps when "now - last > interval". Checked once per drawn frame, that test rounds each step up to a whole frame and slows
   the game down, so at that one place we answer from a schedule of our own: one step every interval + 1 ms, as on an unlimited frame rate. */
static int turbo(void) { const char *s = getenv("LEDWARS_SCRIPT") ? getenv("LEDWARS_TURBO") : NULL; return s ? min(max(atoi(s), 1), 50) : 1; }     /* test wars run that much faster; every step of the game is still made */
H(h_timeGetTime) {
    static int g_turbo; if (!g_turbo) g_turbo = turbo();
    static double due; double t, step; u32 last;
    if (M32(ESP) != 0x4179e1) return timeGetTime();
    last = M32(0x462358); step = (s32)M32(0x458714) + 1.0; t = now_ms(); if (due < t - 2 * step || due > t + step) due = t;
    if (t < due || game_paused() || pact_paused()) return last; smooth_schedule(due, step); due += step / (g_turbo * film_speed()); return last + (u32)step;
}

/* ---- RIFF reading (mmio): whole file in guest memory ---- */
typedef struct { u32 mem, size, pos; } Mm; static Mm g_mm[32];
H(h_mmioOpenA) {
    int i; FILE *f; for (i = 1; i < 32 && g_mm[i].mem; i++); if (i == 32) return 0;
    f = file_open(GP(a[0])); if (!f) { LOG("sound file missing: %s", (char *)GP(a[0])); return 0; }
    fseek(f, 0, SEEK_END); g_mm[i].size = ftell(f); rewind(f); g_mm[i].mem = galloc(g_mm[i].size + 16); g_mm[i].pos = 0; g_mm[i].size = (u32)fread(MEM(g_mm[i].mem), 1, g_mm[i].size, f); fclose(f); return i;
}
H(h_mmioClose) { Mm *m = &g_mm[a[0] & 31]; gfree(m->mem); m->mem = 0; return 0; }
H(h_mmioRead) { Mm *m = &g_mm[a[0] & 31]; u32 n = a[2]; if (n > m->size - m->pos) n = m->size - m->pos; memcpy(MEM(a[1]), MEM(m->mem + m->pos), n); m->pos += n; return n; }
H(h_mmioSeek) { Mm *m = &g_mm[a[0] & 31]; s64 p = (s32)a[1] + (a[2] == 1 ? (s64)m->pos : a[2] == 2 ? (s64)m->size : 0); if (p < 0 || p > m->size) return ~0u; m->pos = (u32)p; return m->pos; }
H(h_mmioDescend) {                                    /* MMCKINFO: id, size, form type, data offset, flags */
    Mm *m = &g_mm[a[0] & 31]; u32 k = a[1], end = a[2] ? M32(a[2] + 12) + M32(a[2] + 4) : m->size, want = M32(k), type = M32(k + 8); if (end > m->size) end = m->size;
    while (m->pos + 8 <= end) {
        u32 p = m->mem + m->pos, id = M32(p), n = M32(p + 4), d = m->pos + 8, list = id == 0x46464952 || id == 0x5453494c;
        int ok = a[3] == 0x10 ? id == want : a[3] == 0x20 ? id == 0x46464952 && M32(p + 8) == type : a[3] == 0x40 ? id == 0x5453494c && M32(p + 8) == type : 1;
        if (ok) { M32(k) = id; M32(k + 4) = n; M32(k + 8) = list ? M32(p + 8) : 0; M32(k + 12) = d; M32(k + 16) = 0; m->pos = d + (list ? 4 : 0); return 0; }
        if (n > m->size) break; m->pos = d + n + (n & 1);
    }
    return 265;
}
H(h_mmioAscend) { Mm *m = &g_mm[a[0] & 31]; u32 n = M32(a[1] + 4); m->pos = M32(a[1] + 12) + n + (n & 1); if (m->pos > m->size) m->pos = m->size; return 0; }
H(h_mmioGetInfo) { Mm *m = &g_mm[a[0] & 31]; u32 i = a[1]; memset(MEM(i), 0, 72); M32(i + 20) = m->size; M32(i + 24) = m->mem; M32(i + 28) = m->mem + m->pos; M32(i + 32) = m->mem + m->size; M32(i + 36) = M32(i + 32); return 0; }
H(h_mmioAdvance) { Mm *m = &g_mm[a[0] & 31]; if (a[1]) m->pos = M32(a[1] + 28) - m->mem; return 0; }
H(h_mmioSetInfo) { Mm *m = &g_mm[a[0] & 31]; m->pos = M32(a[1] + 28) - m->mem; return 0; }

#define E(n, k) {#n, k, h_##n}
const HostEntry g_host_media[] = {E(DirectDrawCreate, 3), E(DirectSoundCreate, 3), {"#1", 3, net_dplay_create}, {"#2", 2, net_dplay_enumerate}, E(acmMetrics, 3), E(mciSendCommandA, 4), E(mciSendStringA, 4), E(timeGetTime, 0),
    E(mmioOpenA, 3), E(mmioClose, 2), E(mmioRead, 3), E(mmioSeek, 3), E(mmioDescend, 4), E(mmioAscend, 3), E(mmioGetInfo, 3), E(mmioAdvance, 3), E(mmioSetInfo, 3), {NULL}};

/* ---- Smacker ---- */
typedef struct { Smk *s; SmkInfo i; u32 g; int cur, shown; double start; u32 buf, pitch, left, top; IDirectSoundBuffer *snd; u32 sndsize, sndpos; int track; u8 remap[256]; int remapped; HdTrack *hd; char name[64]; HdFilm *pic; int pictried, picshown, px, py; } Vid;
static Vid g_vid[8];
static Vid *vid(u32 g) { int i; for (i = 0; i < 8; i++) if (g_vid[i].s && g_vid[i].g == g) return &g_vid[i]; return NULL; }
static void snd_write(Vid *v, const u8 *p, u32 n) {
    void *x, *y; DWORD xn, yn; if (!v->snd || !n || n > v->sndsize) return;
    if (SUCCEEDED(IDirectSoundBuffer_Lock(v->snd, v->sndpos, n, &x, &xn, &y, &yn, 0))) { memcpy(x, p, xn); if (y) memcpy(y, p + xn, yn); IDirectSoundBuffer_Unlock(v->snd, x, xn, y, yn); v->sndpos = (v->sndpos + n) % v->sndsize; }
}
static void pic_open(Vid *v) { if (g_set[S_FILTER] == 4 && !v->pictried) { v->pictried = 1; v->pic = hdfilm_open(v->name); } }
static void pic_end(Vid *v) { if (v->picshown) video_film(v->px, v->py, 0, 0, NULL, 0, 0); v->picshown = 0; }
static void pic_show(Vid *v, int x, int y, int w, int h) {   /* HD films: hand the shown frame to the video code */
    const u32 *p = NULL; int fw, fh; if (v->picshown && (v->px != x || v->py != y)) pic_end(v);
    if (g_set[S_FILTER] == 4) { pic_open(v); if (v->pic) p = hdfilm_frame(v->pic, v->cur, &fw, &fh); }     /* the art style may change while the film runs */
    if (!p) { pic_end(v); return; }
    video_film(x, y, w, h, p, fw, fh); v->picshown = 1; v->px = x; v->py = y;
}
static void decode(Vid *v, int f) {                   /* decode frame f and publish its palette and sound */
    int ch, i; const u8 *p; unsigned n; if (smk_decode_frame(v->s, f)) LOG("video frame %d did not decode", f);
    p = smk_palette(v->s, &ch); M32(v->g + 0x68) = ch || f == 0; if (ch || f == 0) { memcpy(MEM(v->g + 0x6c), p, 768); }
    M32(v->g + 0x374) = f; (void)i;
    if (v->track >= 0 && v->snd) { const void *q = smk_audio(v->s, v->track, &n); if (v->hd) q = hds_film_chunk(v->hd, f, q, &n); snd_write(v, q, n); }
}
H(h_SmackOpen) {
    FILE *f = NULL; long n; void *d; int i, k; Vid *v; const char *name = a[0] ? (char *)GP(a[0]) : ""; extern int g_titled;
    if (g_set[S_SKIPINTRO] && !g_titled) { LOG("skipped %s", name); return 0; }
    for (i = 0; i < 8 && g_vid[i].s; i++); if (i == 8) { LOG("too many videos open"); return 0; }
    f = file_open(name); if (!f) { LOG("video not present: %s", name); return 0; }
    v = &g_vid[i]; memset(v, 0, sizeof *v); fseek(f, 0, SEEK_END); n = ftell(f); rewind(f); d = malloc(n + 1); n = (long)fread(d, 1, n, f); fclose(f);
    v->s = smk_open_memory(d, n); if (!v->s) { free(d); LOG("bad video %s", name); return 0; }
    smk_info(v->s, &v->i); v->g = galloc(0x400); v->track = -1; _snprintf(v->name, sizeof v->name - 1, "%s", name);
    M32(v->g + 4) = v->i.width; M32(v->g + 8) = v->i.height; M32(v->g + 12) = v->i.frames; M32(v->g + 16) = (u32)v->i.ms_per_frame;
    for (k = 0; k < 256; k++) v->remap[k] = (u8)k;
    if (a[1] & 0xfe000) for (k = 0; k < 7; k++) if (v->i.audio[k].present) { v->track = k; break; }
    if (v->track >= 0) {
        WAVEFORMATEX w = {WAVE_FORMAT_PCM}; DSBUFFERDESC1 b = {sizeof b}; w.nChannels = (WORD)v->i.audio[k].channels; w.nSamplesPerSec = v->i.audio[k].rate; w.wBitsPerSample = (WORD)v->i.audio[k].bits; w.nBlockAlign = w.nChannels * w.wBitsPerSample / 8; w.nAvgBytesPerSec = w.nSamplesPerSec * w.nBlockAlign;
        v->hd = hds_film_open(name, d, n, k, &w);
        b.dwFlags = DSBCAPS_GLOBALFOCUS | DSBCAPS_CTRLVOLUME | DSBCAPS_GETCURRENTPOSITION2; b.dwBufferBytes = v->sndsize = w.nAvgBytesPerSec * 4 / w.nBlockAlign * w.nBlockAlign; b.lpwfxFormat = &w;
        if (!g_ds && SUCCEEDED(DirectSoundCreate(NULL, &g_ds, NULL))) IDirectSound_SetCooperativeLevel(g_ds, g_hwnd, DSSCL_PRIORITY);
        if (!g_ds || FAILED(IDirectSound_CreateSoundBuffer(g_ds, (LPCDSBUFFERDESC)&b, &v->snd, NULL))) { v->snd = NULL; LOG("no sound for %s", name); }
        else { void *x; DWORD xn; if (SUCCEEDED(IDirectSoundBuffer_Lock(v->snd, 0, 0, &x, &xn, NULL, NULL, DSBLOCK_ENTIREBUFFER))) { memset(x, w.wBitsPerSample == 8 ? 128 : 0, xn); IDirectSoundBuffer_Unlock(v->snd, x, xn, NULL, 0); } }
    }
    LOG("video %s %dx%d, %d frames, %.1f ms/frame, sound %s", name, v->i.width, v->i.height, v->i.frames, v->i.ms_per_frame, v->snd ? "yes" : "no");
    pic_open(v); decode(v, 0); v->start = -1; return v->g;
}
int film_open(void) { int i; for (i = 0; i < (int)(sizeof g_vid / sizeof *g_vid); i++) if (g_vid[i].g) return 1; return 0; }
H(h_SmackClose) { Vid *v = vid(a[0]); if (!v) return 0; if (v->snd) { IDirectSoundBuffer_Stop(v->snd); IDirectSoundBuffer_Release(v->snd); } hds_film_close(v->hd); pic_end(v); film_view(0); hdfilm_close(v->pic); smk_close(v->s); gfree(v->g); memset(v, 0, sizeof *v); return 0; }
H(h_SmackToBuffer) { Vid *v = vid(a[0]); if (!v) return 0; v->left = a[1]; v->top = a[2]; v->pitch = a[3]; v->buf = a[5]; return 0; }
H(h_SmackDoFrame) {
    Vid *v = vid(a[0]); int x, y; const u8 *p; if (!v) return 0;
    if (v->start < 0) { v->start = now_ms() - v->cur * v->i.ms_per_frame; g_mute = g_test && !getenv("LEDWARS_SOUND"); if (v->snd) IDirectSoundBuffer_SetVolume(v->snd, volume(0, g_set[S_MASTER] * g_set[S_VIDEOVOL] / 100)); if (v->snd) IDirectSoundBuffer_Play(v->snd, 0, 0, DSBPLAY_LOOPING); }
    p = smk_pixels(v->s); if (v->buf) for (y = 0; y < v->i.height; y++) { u8 *o = MEM(v->buf + (v->top + y) * v->pitch + v->left); for (x = 0; x < v->i.width; x++) o[x] = v->remap[p[y * v->i.width + x]]; }
    if (v->i.width == 96 && v->i.height == 72) pic_show(v, page_off() + 96, 296, 96, 72);       /* briefing head and TV strip: the game copies them */
    else if (v->i.width == 640 && v->i.height == 68) pic_show(v, page_off(), 0, 640, 68);   /* from its own buffer to these places */
    v->shown = 0; return 0;
}
H(h_SmackNextFrame) { Vid *v = vid(a[0]); if (!v) return 0; if (++v->cur >= v->i.frames) { v->cur = 0; v->start = now_ms() + v->i.ms_per_frame; } decode(v, v->cur); return 0; }
H(h_SmackGoto) { Vid *v = vid(a[0]); int f = (int)a[1]; if (!v) return 0; if (f >= v->i.frames) f = v->i.frames - 1; if (f < 0) f = 0; v->cur = f; decode(v, f); v->start = now_ms() - f * v->i.ms_per_frame; return 0; }
H(h_SmackWait) { Vid *v = vid(a[0]); MSG m; script_poll(); pad_poll(); if (v && v->start >= 0 && v->start + v->cur * v->i.ms_per_frame - now_ms() > 3 * v->i.ms_per_frame) v->start = now_ms() - v->cur * v->i.ms_per_frame;     /* hurried ahead with Esc: go on from there, or the page would stand still until the clock is there too */
    if (!v || v->start < 0 || now_ms() >= v->start + v->cur * v->i.ms_per_frame) return 0; PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE); Sleep(1); return 1; }
H(h_SmackToBufferRect) { Vid *v = vid(a[0]); if (!v || v->shown) return 0; v->shown = 1; M32(v->g + 0x380) = 0; M32(v->g + 0x384) = 0; M32(v->g + 0x388) = v->i.width; M32(v->g + 0x38c) = v->i.height; return 1; }
H(h_SmackSoundUseDirectSound) { return 1; }
/* SmackBuffer: an off-screen frame plus the palette the game installs, which keeps 20 Windows colours fixed */
/* Skipping a film that fills the screen: Esc, or B on a controller, at once, as in the original; the left mouse button when it is held for half a second. What
   was already down when the film began does not count, so one press ends one film. down: the game's question whether Esc is down, as GetAsyncKeyState answers it */
static int g_big, g_free, g_after; static double g_press;
u32 film_skip(u32 esc, int mouse) {
    int down = (esc & 0x8000) != 0; if (!g_big) { if (g_after && down) return 0; g_after = 0; return esc; }     /* the briefing hurries while Esc is down: not with the press that ended the film */ if (g_test && g_keys[VK_ESCAPE] == 1) return esc;     /* test scripts hold Esc down for all the films at the start; 3 is a finger on the key */
    if (!g_free) { g_free = !down && !mouse; g_press = 0; return 0; } if (esc & 0xffff) { LOG("film skipped"); return 0x8001; }
    if (!mouse) g_press = 0; else if (!g_press) g_press = now_ms(); else if (now_ms() - g_press > 500) { LOG("film skipped by mouse"); return 0x8001; } return 0;
}
H(h_SmackBufferOpen) { g_big = 1; g_free = 0; u32 g = galloc(0x480), w = a[2], h = a[3]; M32(g + 0x10) = w; M32(g + 0x14) = h; M32(g + 0x18) = w; M32(g + 0x20) = a[4]; M32(g + 0x24) = a[5]; M32(g + 0x2c) = 256; M32(g + 0x43c) = 0; M32(g + 0x448) = galloc(w * h); return g; }
H(h_SmackBufferClose) { MSG m; g_big = 0; g_after = 1; while (PeekMessageA(&m, g_hwnd, WM_LBUTTONDOWN, WM_RBUTTONDBLCLK, PM_REMOVE));     /* clicks on the film are not for the page after it */ if (a[0]) { gfree(M32(a[0] + 0x448)); gfree(a[0]); } return 0; }
H(h_SmackBufferFocused) { return 1; }
H(h_SmackBufferNewPalette) { int i; for (i = 0; i < 256; i++) { M8(a[0] + 0x3c + 4 * i) = M8(a[1] + 3 * i + 2); M8(a[0] + 0x3d + 4 * i) = M8(a[1] + 3 * i + 1); M8(a[0] + 0x3e + 4 * i) = M8(a[1] + 3 * i); } return 0; }
H(h_SmackColorRemap) {                                /* colours 0-9 and 246-255 are taken by the game: use the nearest free one */
    Vid *v = vid(a[0]); int i, k; if (!v) return 0; v->remapped = 1;
    for (i = 0; i < 256; i++) { u8 *p = MEM(a[1] + 4 * i); int best = 1 << 30, bk = i; if (i >= 10 && i < 246) { v->remap[i] = (u8)i; continue; }
        for (k = 10; k < 246; k++) { u8 *q = MEM(a[1] + 4 * k); int d = (p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2]); if (d < best) { best = d; bk = k; } } v->remap[i] = (u8)bk; }
    return 0;
}
H(h_SmackBufferBlit) {                                /* the game's windowed player shows films at double size, centred */
    u32 g = a[0], w = M32(g + 0x10), h = M32(g + 0x14), zx = M32(g + 0x20) / (w ? w : 1), zy = M32(g + 0x24) / (h ? h : 1), x, y, s = M32(g + 0x448); s32 x0 = (s16)a[2], y0 = (s16)a[3];
    if (!zx) zx = 1; if (!zy) zy = 1; if (w * zx == 640 && h * zy == 360) { x0 = (g_w - 640) / 2; y0 = 60; film_view(1); for (y = 0; y < GH; y++) if (y < 60 || y >= 420) memset(MEM(g_frame + y * g_w), 0, g_w); else { memset(MEM(g_frame + y * g_w), 0, x0); memset(MEM(g_frame + y * g_w + x0 + 640), 0, g_w - 640 - x0); } } else x0 += (g_w - GW) / 2;
    for (y = 0; y < h * zy; y++) { s32 ty = y0 + y; if (ty < 0 || ty >= GH) continue; for (x = 0; x < w * zx; x++) { s32 tx = x0 + x; if (tx >= 0 && tx < g_w) M8(g_frame + ty * g_w + tx) = M8(s + y / zy * w + x / zx); } }
    hd_frame(); for (x = 0; x < 8; x++) if (g_vid[x].s && g_vid[x].buf == s) { pic_show(&g_vid[x], x0, y0, w * zx, h * zy); break; }
    present(); return 1;
}
#define S(n, k) {"_" #n "@" #k, k / 4, h_##n}
const HostEntry g_host_smack[] = {S(SmackOpen, 12), S(SmackClose, 4), S(SmackToBuffer, 28), S(SmackDoFrame, 4), S(SmackNextFrame, 4), S(SmackGoto, 8), S(SmackWait, 4), S(SmackToBufferRect, 8), S(SmackSoundUseDirectSound, 4),
    S(SmackBufferOpen, 24), S(SmackBufferClose, 4), S(SmackBufferFocused, 4), S(SmackBufferNewPalette, 12), S(SmackColorRemap, 16), S(SmackBufferBlit, 32), {NULL}};

void sound_apply(void) {
    int i; for (i = 1; i < 1024; i++) if (g_snd[i].b) { IDirectSoundBuffer_SetVolume(g_snd[i].b, volume(g_snd[i].vol, g_set[S_MASTER])); hds_sync(i, g_snd[i].b); }
    for (i = 0; i < 8; i++) if (g_vid[i].s && g_vid[i].snd) IDirectSoundBuffer_SetVolume(g_vid[i].snd, volume(0, g_set[S_MASTER] * g_set[S_VIDEOVOL] / 100));
}

/* ---- scripted runs. Lines: <ms> move x y | down | up | rdown | rup | key vk | hold vk 0/1 | shot file.bmp | cmd menu-id | peek hexaddr | quit ---- */
static struct { DWORD t; char cmd[16], s[200]; int x, y; } g_sc[2048]; static int g_nsc, g_isc; static DWORD g_t0ms;
void script_load(const char *path) {
    FILE *f = fopen(path, "r"); char l[256]; if (!f) return;
    while (g_nsc < 2048 && fgets(l, sizeof l, f)) { int i = g_nsc; g_sc[i].x = g_sc[i].y = 0; g_sc[i].s[0] = 0; if (sscanf(l, "%lu %15s %199s", &g_sc[i].t, g_sc[i].cmd, g_sc[i].s) < 2) continue; { unsigned long t; char q[16]; sscanf(l, "%lu %15s %d %d", &t, q, &g_sc[i].x, &g_sc[i].y); if (!strcmp(q, "poke") || !strcmp(q, "until") || !strcmp(q, "atleast")) sscanf(l, "%*u %*s %*s %d", &g_sc[i].y); } g_nsc++; }
    fclose(f);
}
static void shot(const char *path) {
    FILE *f; BITMAPFILEHEADER h = {0x4d42}; BITMAPINFOHEADER b = {40, g_w, -GH, 1, 8}; int i; if (!g_frame || !(f = fopen(path, "wb"))) return;
    h.bfOffBits = 14 + 40 + 1024; h.bfSize = h.bfOffBits + g_w * GH; fwrite(&h, 14, 1, f); fwrite(&b, 40, 1, f);
    for (i = 0; i < 256; i++) { u32 p = g_pal[i], q = (p & 0xff) << 16 | (p & 0xff00) | (p >> 16 & 0xff); fwrite(&q, 4, 1, f); } fwrite(g_out, g_w * GH, 1, f); fclose(f);
}
static void places(int player) { int cx = (int)M32(0x458484) / 32 + 1, cy = (int)M32(0x458488) / 32 + 1;            /* test aid: ask the game where in view each building type may stand */
    Cpu *c = cur_cpu(); int t, x, y, w = M32(0x4585d4), h = M32(0x4585d8); Reg sv[8]; memcpy(sv, c->r, sizeof sv);
    for (t = 0; t < (int)M32(0x4586b4); t++) { u32 b = M32(0x4586b0) + t * 0x114; int n = 0; char l[600], *p = l;
        for (y = 1; y < h - 6; y++) for (x = 1; x < w - 6; x++) { EAX = x; EDX = y; EBX = b; ECX = player; if (guest_call(0x40a79c, 0)) { if (x >= cx && x < cx + 16 && y >= cy && y < cy + 12) if (n++ < 60) p += sprintf(p, " %d,%d", x, y); } memcpy(c->r, sv, sizeof sv); }
        LOG("type %d %.28s: %d places%s", t, (char *)MEM(b), n, n ? l : ""); }
}
/* test aid: two armies of n units each, side by side where the first call looked; every call fills them up again */
static int g_vx, g_vy;                                 /* the cell "view x,y" went to */
static void parade(void) {                            /* test aid: one unit of every type in rows on the emptiest piece of plain ground, for pictures */
    extern void place_unit(int type, int player, int x, int y); int W = (int)M32(0x4585d4), H = (int)M32(0x4585d8), VW = g_w / 32, VH = GH / 32, x, y, i, j, best = -1, bx = 0, by = 0, n = (int)M32(0x4585f4), per = (VW - 5) / 3; u32 m = M32(0x4585dc); static int count[8192]; int plain = 0; if (!M32(0x45856c) || !W) return;
    memset(count, 0, sizeof count); for (i = 0; i < W * H; i++) { int t = (int)M32(m + 8 * i); if (t >= 0 && t < 8192 && ++count[t] > count[plain]) plain = t; }
    for (y = 4; y < H - VH - 4; y += 3) for (x = 4; x < W - VW - 4; x += 3) { int s = 0; for (j = 0; j < VH; j++) for (i = 0; i < VW; i++) { int t = (int)M32(m + 8 * ((y + j) * W + x + i)); if (t == plain || (t >= 0 && t < 8192 && count[t] * 12 > count[plain])) s++; }
        if (s <= best) continue; for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; int X = (s16)M16(u + 0x222) / 32 - x, Y = (s16)M16(u + 0x224) / 32 - y; if (X > -4 && Y > -4 && X < VW + 4 && Y < VH + 4) break; } if (i < (int)M32(0x4585fc)) continue;
        for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; int X = (s16)M16(b + 0xc4) / 32 - x, Y = (s16)M16(b + 0xc6) / 32 - y; if (X > -8 && Y > -8 && X < VW + 4 && Y < VH + 4) break; } if (i < (int)M32(0x4586bc)) continue; best = s; bx = x; by = y; }
    M32(0x45872c) = bx * 32; M32(0x458730) = by * 32; M32(0x45873c) = 1; g_vx = bx + VW / 2; g_vy = by + VH / 2; for (i = 0; i < n; i++) place_unit(i, (int)M32(0x4585b4), bx + 5 + i % per * 3, by + 1 + i / per * 3); LOG("parade: %d types from %d,%d, %d a row, ground %d of %d", n, bx, by, per, best, VW * VH);
    for (i = max((int)M32(0x4585fc) - n, 0); i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; LOG("parade: %s at %d,%d size %d", (char *)MEM(u), (s16)M16(u + 0x222) - bx * 32, (s16)M16(u + 0x224) - by * 32, (s16)M16(u + 0x20)); }
}
static void battle(int n) {
    static int cx, cy; Cpu *c = cur_cpu(); Reg sv[8]; int me = (int)M32(0x4585b4), foe = -1, p, i, k, side, w = (int)M32(0x4585d4), h = (int)M32(0x4585d8), have[8] = {0}, live[2] = {0}, made = 0; if (!M32(0x45856c) || !w) return;
    if (!cx) { cx = (int)M32(0x458484) / 32 + g_w / 64; cy = (int)M32(0x458488) / 32 + 7; }
    for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; if (!(M8(u + 0x21c) & 2) && (u16)M16(u + 0x212) < 8) have[M16(u + 0x212)]++; }
    for (p = 0; p < 8; p++) if (p != me && have[p] && (foe < 0 || have[p] > have[foe])) foe = p; if (foe < 0) foe = me ? 0 : 1;
    for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; int x = (s16)M16(u + 0x222) / 32, y = (s16)M16(u + 0x224) / 32; if (!(M8(u + 0x21c) & 2) && abs(x - cx) < 14 && abs(y - cy) < 8) { p = M16(u + 0x212); if (p == me) live[0]++; else if (p == foe) live[1]++; } }
    memcpy(sv, c->r, sizeof sv);
    for (side = 0; side < 2; side++) for (k = i = 0; live[side] + k < n && i < n * 8; i++) {
        u32 t = M32(0x4585f0) + (i * 7 + side) % M32(0x4585f4) * 0x266, q; if (!(s16)M16(t + 0x1ea) || !(s16)M16(t + 0x1f6)) continue;       /* only those that can shoot */
        ESP -= 16; q = ESP; M32(q) = cx + (side ? 3 : -3) + i % 5 - 2; M32(q + 4) = cy + i / 5 % 9 - 4; if ((int)M32(q) < 1) M32(q) = 1; if ((int)M32(q + 4) < 1) M32(q + 4) = 1; if ((int)M32(q) > w - 2) M32(q) = w - 2; if ((int)M32(q + 4) > h - 2) M32(q + 4) = h - 2;
        M16(t + 0x232) = 0xffff; M16(t + 0x212) = (u16)(side ? foe : me); EAX = q; EDX = q + 4; EBX = t;
        if (guest_call(0x40b0e4, 0)) { int x = (int)M32(q), y = (int)M32(q + 4); EAX = x * 32; EDX = y * 32; EBX = t; if (guest_call(0x437e7c, 0)) { M16(0x477300 + (side ? foe : me) * 0x8e)++; k++; made++; } }
        memcpy(c->r, sv, sizeof sv);
    }
    LOG("battle at %d,%d: players %d and %d had %d and %d units, %d added", cx, cy, me, foe, live[0], live[1], made);
}
static volatile int g_flood;                         /* test aid: a mouse that reports x times per second */
static DWORD WINAPI flood(void *p) { double t = now_ms(); int i = 0; (void)p; while (g_flood) { while (t < now_ms() && g_flood) { PostMessageA(g_hwnd, WM_MOUSEMOVE, 0, MAKELPARAM(300 + (i++ & 31), 240)); t += 1000.0 / g_flood; } YieldProcessor(); } return 0; }
/* test aid: "wipe P" takes everything from player P (-1: from all others) with the game's own damage routines, as if shot by the first unit of
   the other side, so that the game itself finds the mission won or lost. "status" writes what each player has. "pick TYPE" points at the first own unit of a type. */
static int g_wipe = -2, g_some;
static int first_unit(int p, int same, int type) { int i; for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; if (!(M8(u + 0x21c) & 2) && (((s16)M16(u + 0x212) == p) == same) && (type < 0 || (s16)M16(u + 0x264) == type)) return i; } return -1; }
static void status(const char *why) {
    int ns = 0, i, p, nu[8] = {0}, nb[8] = {0}, me = (int)M32(0x4585b4), k = M32(0x45856c) ? first_unit(me, 1, 20) : -1; char l[400], *q = l; u32 u = k < 0 ? 0 : M32(0x4585f8) + k * 0x266;
    for (i = 0; i < (int)M32(0x4585fc); i++) { u32 v = M32(0x4585f8) + i * 0x266; if (!(M8(v + 0x21c) & 2) && (u16)M16(v + 0x212) < 8) nu[M16(v + 0x212)]++; if (!(M8(v + 0x21c) & 2) && (s16)M16(v + 0x212) == me && M16(v + 0x236) >> me & 1) ns++; }
    for (i = 0; i < (int)M32(0x4586bc); i++) { u32 v = M32(0x4586b8) + i * 0x114; if (!(M8(v + 0xc8) & 2) && (u16)M16(v + 0x92) < 8) nb[M16(v + 0x92)]++; }
    *l = 0; for (p = 0; p < 8; p++) if (nu[p] || nb[p] || M16(0x477288 + p * 0x8e + 0x8c)) q += sprintf(q, " p%d%s %du %db alive %d;", p, M16(0x477288 + p * 0x8e + 0x8c) ? "" : "(out)", nu[p], nb[p], M16(0x477288 + p * 0x8e + 0x88));
    LOG("STATUS %s: mission %d, brief %d stats %d credits %d game %d, result %d, tick %u, frames %u, width %d, constructor %d at %d,%d, selected %d |%s", why, M32(0x45881c), M32(0x458778), M32(0x45877c), M32(0x488208), M32(0x45856c), M32(0x45847c), M32(0x4585cc), g_frames, g_w, k, u ? (s16)M16(u + 0x222) : 0, u ? (s16)M16(u + 0x224) : 0, ns, l);
}
void wipe_poll(void) {                                /* between two turns of the message loop, never inside a frame */
    Cpu *c = cur_cpu(); Reg sv[8]; int me = (int)M32(0x4585b4), who = g_wipe, i, o, n = 0, m = 0; u32 a; if (who == -2) return; g_wipe = -2; if (!M32(0x45856c) || M32(0x458778) || M32(0x45877c)) { LOG("wipe: no mission"); return; }
    memcpy(sv, c->r, sizeof sv); status("before wipe"); o = who < 0 ? first_unit(me, 1, -1) : first_unit(who, 0, -1);
#define SHOOTER (a = o < 0 ? 0 : M32(0x4585f8) + o * 0x266, a)
    for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; int p = (s16)M16(u + 0x212); if (g_some && i % 5 == 0) continue; if (M8(u + 0x21c) & 2 || (who < 0 ? p == me : p != who)) continue; EAX = u; EDX = SHOOTER; EBX = 30000; ECX = a ? (s16)M16(a + 0x212) : -1; guest_call(0x43850c, 0); n++; memcpy(c->r, sv, sizeof sv); }
    for (i = 0; i < (g_some ? 0 : (int)M32(0x4586bc)); i++) { u32 b = M32(0x4586b8) + i * 0x114; int p = (s16)M16(b + 0x92); if (M8(b + 0xc8) & 2 || (who < 0 ? p == me : p != who)) continue; EAX = b; EDX = SHOOTER; EBX = 30000; ECX = a ? (s16)M16(a + 0x212) : -1; guest_call(0x406f94, 0); m++; memcpy(c->r, sv, sizeof sv); }
    LOG("wipe %d: %d units, %d buildings", who, n, m); status("after wipe");
}
#ifdef _M_IX86
/* test aid, LEDWARS_WATCHDOG: where the program is when a frame takes longer than an eighth of a second */
static volatile LONG g_pulse; static HANDLE g_pulsed;
static DWORD WINAPI watchdog(void *x) { (void)x; for (;;) { Sleep(20); if (g_pulse && GetTickCount() - (DWORD)g_pulse > 125) { CONTEXT k; DWORD ip, sp[6] = {0}; int i, n = 0; k.ContextFlags = CONTEXT_CONTROL; SuspendThread(g_pulsed); GetThreadContext(g_pulsed, &k); ip = k.Eip; for (i = 0; i < 400 && n < 6; i++) { DWORD v = ((DWORD *)k.Esp)[i]; if (v > 0x10001000 && v < 0x10400000) sp[n++] = v; } ResumeThread(g_pulsed); LOG("busy for %lu ms at %08lx from %08lx %08lx %08lx %08lx %08lx %08lx", GetTickCount() - (DWORD)g_pulse, ip, sp[0], sp[1], sp[2], sp[3], sp[4], sp[5]); } } }
static void beat(void) { static int on = -1; if (on < 0) { on = getenv("LEDWARS_WATCHDOG") != NULL; if (on) { DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_pulsed, 0, FALSE, DUPLICATE_SAME_ACCESS); CreateThread(NULL, 0, watchdog, NULL, 0, NULL); } } if (on) g_pulse = (LONG)GetTickCount(); }
#else
#define beat()
#endif
void script_poll(void) {
    DWORD t; LPARAM lp; beat(); if (!g_nsc || !g_hwnd || GetCurrentThreadId() != GetWindowThreadProcessId(g_hwnd, NULL)) return; { static DWORD last; DWORD n = GetTickCount(); if (!g_t0ms) g_t0ms = n; else if (last && n - last > 60) g_t0ms += n - last - 60; last = n; t = n - g_t0ms; }     /* a test that was paused, or that a busy computer slows down, goes on where it was */
    while (g_isc < g_nsc && g_sc[g_isc].t <= t) {
        if (!strcmp(g_sc[g_isc].cmd, "until") || !strcmp(g_sc[g_isc].cmd, "atleast")) {     /* "until ADDR VALUE": the script's clock stands still until then, for a minute at most */
            static DWORD from; int ge = g_sc[g_isc].cmd[0] == 'a', v = (int)M32(strtoul(g_sc[g_isc].s, 0, 16)), w = g_sc[g_isc].y, ok = ge ? v >= w : v == w; DWORD now = GetTickCount(); if (!from) from = now;
            if (!ok && getenv("LEDWARS_BLIND") && !strcmp(g_sc[g_isc].cmd, "until") && now - from > 20000u) { LOG("the war never began"); ExitProcess(3); }
            if (!ok && now - from < (getenv("LEDWARS_TURBO") ? 600000u : 60000u)) { g_t0ms = now - g_sc[g_isc].t; return; } LOG("%s %s %d after %lu ms%s", g_sc[g_isc].cmd, g_sc[g_isc].s, w, now - from, ok ? "" : " TIMEOUT"); from = 0; g_isc++; continue; }
        int i = g_isc++, x = g_sc[i].x, y = g_sc[i].y; const char *k = g_sc[i].cmd; lp = MAKELPARAM(g_vmx, g_vmy);
        if (!strcmp(k, "pmove")) { x += (g_w - GW) / 2; k = "move"; }     /* a place on a page of 640x480 */
        if (!strcmp(k, "wmove")) { y += g_tops[1] - 64; k = "move"; } if (!strcmp(k, "umove")) { y += g_tops[0] - 30; k = "move"; }     /* on a page or a panel, counted from where they once stood */
        if (!strcmp(k, "move")) { g_vmx = x; g_vmy = y; PostMessageA(g_hwnd, WM_MOUSEMOVE, 0, MAKELPARAM(x, y)); }
        else if (!strcmp(k, "down")) PostMessageA(g_hwnd, WM_LBUTTONDOWN, MK_LBUTTON, lp); else if (!strcmp(k, "up")) PostMessageA(g_hwnd, WM_LBUTTONUP, 0, lp);
        else if (!strcmp(k, "rdown")) PostMessageA(g_hwnd, WM_RBUTTONDOWN, MK_RBUTTON, lp); else if (!strcmp(k, "rup")) PostMessageA(g_hwnd, WM_RBUTTONUP, 0, lp);
        else if (!strcmp(k, "key")) { PostMessageA(g_hwnd, WM_KEYDOWN, x, 1 | MapVirtualKeyA(x, 0) << 16); PostMessageA(g_hwnd, WM_KEYUP, x, 1 | MapVirtualKeyA(x, 0) << 16 | 3 << 30); }
        else if (!strcmp(k, "hold")) g_keys[x & 255] = (u8)y; else if (!strcmp(k, "shot")) shot(g_sc[i].s);
        else if (!strcmp(k, "gshot")) { int z = getenv("LEDWARS_SHOT4K") ? 9 : 6; video_shot(g_sc[i].s, g_out, g_pal, g_w * z / 2, GH * z / 2); } else if (!strcmp(k, "set")) { int id, v; if (sscanf(g_sc[i].s, "%d=%d", &id, &v) == 2) { g_set[id] = v; settings_changed(id); } }
        else if (!strcmp(k, "poke")) { M32(strtoul(g_sc[i].s, 0, 16)) = y; }
        else if (!strcmp(k, "places")) places(x); else if (!strcmp(k, "battle")) battle(x); else if (!strcmp(k, "parade")) parade(); else if (!strcmp(k, "trial")) { void trial_start(int); trial_start(x); } else if (!strcmp(k, "blast")) { void fx_try(int, int); fx_try(x, y); } else if (!strcmp(k, "lesson")) tutorial_jump(x); else if (!strcmp(k, "watch")) { int q = first_unit((int)M32(0x4585b4), 1, x); if (q >= 0) { u32 u = M32(0x4585f8) + q * 0x266; g_vx = (s16)M16(u + 0x222) / 32; g_vy = (s16)M16(u + 0x224) / 32; M32(0x45872c) = max(g_vx * 32 - (int)M32(0x45859c) / 2, 0); M32(0x458730) = max(g_vy * 32 - (int)M32(0x4585a0) / 2, 0); M32(0x45873c) = 1; } } else if (!strcmp(k, "view")) { int a, b; if (sscanf(g_sc[i].s, "%d,%d", &a, &b) == 2) { g_vx = a; g_vy = b; M32(0x45872c) = max(a * 32 - (int)M32(0x45859c) / 2, 0); M32(0x458730) = max(b * 32 - (int)M32(0x4585a0) / 2, 0); M32(0x45873c) = 1; } } else if (!strcmp(k, "pact")) { int a = 0, b = 0; sscanf(g_sc[i].s, "%d,%d", &a, &b); pact_do(a, b); } else if (!strcmp(k, "kills")) { int j; for (j = 0; j < (int)M32(0x4585fc); j++) M16(M32(M32(0x4585f8) + j * 0x266 + 0x1c) + 0x20) = (u16)x; } else if (!strcmp(k, "rnd")) rnd_do(x); else if (!strcmp(k, "fort")) fort_do(x); else if (!strcmp(k, "harm")) fort_harm(x); else if (!strcmp(k, "forts")) fort_tell(); else if (!strcmp(k, "choose")) { int j = 0, m = (int)M32(0x4585b4); while (j < (int)M32(0x4586bc) && (M8(M32(0x4586b8) + j * 0x114 + 0xc8) & 2 || (s16)M16(M32(0x4586b8) + j * 0x114 + 0x92) != m || (s16)M16(M32(0x4586b8) + j * 0x114 + 0xde) != x)) j++; if (j < (int)M32(0x4586bc)) { M32(0x458604) = 1; M32(0x458608) = 0xffffffff; M32(0x4586c4) = j; } } else if (!strcmp(k, "near")) { int j = first_unit(x, 1, 16); if (j >= 0) { u32 v = M32(0x4585f8) + j * 0x266; g_vx = (s16)M16(v + 0x222) / 32 + 2; g_vy = (s16)M16(v + 0x224) / 32 + 2; M32(0x45872c) = max(g_vx * 32 - (int)M32(0x45859c) / 2, 0); M32(0x458730) = max(g_vy * 32 - (int)M32(0x4585a0) / 2, 0); M32(0x45873c) = 1; } } else if (!strcmp(k, "mission")) spy_mission(x); else if (!strcmp(k, "take")) { int j = (int)M32(0x4585fc) - 1, m = (int)M32(0x4585b4); while (j >= 0 && (M8(M32(0x4585f8) + j * 0x266 + 0x21c) & 2 || (s16)M16(M32(0x4585f8) + j * 0x266 + 0x212) != m || (s16)M16(M32(0x4585f8) + j * 0x266 + 0x264) != x)) j--; M32(0x458604) = 0; M32(0x458608) = (u32)j; } else if (!strcmp(k, "hurt") || !strcmp(k, "mend")) { int j; for (j = 0; j < (int)M32(0x4585fc); j++) { u32 u = M32(0x4585f8) + j * 0x266; if (!(M8(u + 0x21c) & 2) && M16(u + 0x212) == M32(0x4585b4)) M16(u + 0x1e6) = (u16)(*k == 104 ? max((s16)M16(u + 0x1e8) * x / 100, 1) : M16(u + 0x1e8)); } } else if (!strcmp(k, "give")) place_unit(x, (int)M32(0x4585b4), g_vx, g_vy); else if (!strcmp(k, "house")) { int j; place_house(x, (int)M32(0x4585b4), g_vx, g_vy); for (j = (int)M32(0x4586bc) - 1; j >= 0 && ((s16)M16(M32(0x4586b8) + j * 0x114 + 0x92) != (int)M32(0x4585b4) || (s16)M16(M32(0x4586b8) + j * 0x114 + 0xde) != x || M8(M32(0x4586b8) + j * 0x114 + 0xc8) & 2); j--); LOG("house: building %d", j); if (j >= 0) { M32(0x458608) = (u32)-1; M32(0x4586c4) = j; } } else if (!strcmp(k, "wipe") || !strcmp(k, "maul")) { g_wipe = x; g_some = *k == 'm'; }     /* maul: four of five units */
         else if (!strcmp(k, "status")) status(g_sc[i].s);
        else if (!strcmp(k, "pick")) { int q = first_unit((int)M32(0x4585b4), 1, x); if (q >= 0) { u32 u = M32(0x4585f8) + q * 0x266; g_vmx = (s16)M16(u + 0x222) - (int)M32(0x458484); g_vmy = (s16)M16(u + 0x224) - (int)M32(0x458488); PostMessageA(g_hwnd, WM_MOUSEMOVE, 0, MAKELPARAM(g_vmx, g_vmy)); LOG("pick unit %d on screen at %d,%d", q, g_vmx, g_vmy); } else LOG("pick: none"); } else if (!strcmp(k, "score")) ai_score(); else if (!strcmp(k, "goto")) { int a = 0, b = 0; sscanf(g_sc[i].s, "%d,%d", &a, &b); rts_goto(b * M32(0x4585d4) + a); }     /* the selected unit goes there */
        else if (!strcmp(k, "where")) { int j, n = 0; for (j = 0; j < (int)M32(0x4585fc) && n < 6; j++) { u32 u = M32(0x4585f8) + j * 0x266; if ((s16)M16(u + 0x212) == (int)M32(0x4585b4) && (s16)M16(u + 0x264) == x && !(M8(u + 0x21c) & 2) && ++n) LOG("where: unit %d at %d,%d, goals %d %d %d", j, (s16)M16(u + 0x222) / 32, (s16)M16(u + 0x224) / 32, cell_get(u, 0x18), cell_get(u, 0x1a), cell_get(u, 0x252)); } }     /* the first six of a type */
        else if (!strcmp(k, "times")) times(g_sc[i].s);
        else if (!strcmp(k, "file")) strcpy(g_dlgfile, g_sc[i].s);
        else if (!strcmp(k, "cmd")) PostMessageA(g_hwnd, WM_COMMAND, x, 0);
        else if (!strcmp(k, "peek")) { u32 p = strtoul(g_sc[i].s, 0, 16); LOG("peek %08x = %08x (frame %u)", p, M32(p), g_frames); }
        else if (!strcmp(k, "vdown") || !strcmp(k, "vup")) PostMessageA(g_hwnd, *(k + 1) == 'd' ? WM_KEYDOWN : WM_KEYUP, x, *(k + 1) == 'd' ? 1 : (LPARAM)0xC0000001);
        else if (!strcmp(k, "wheel")) PostMessageA(g_hwnd, WM_MOUSEWHEEL, MAKEWPARAM(0, x), lp);
        else if (!strcmp(k, "mdown") || !strcmp(k, "mup")) PostMessageA(g_hwnd, *(k + 1) == 'd' ? (x ? WM_XBUTTONDOWN : WM_MBUTTONDOWN) : (x ? WM_XBUTTONUP : WM_MBUTTONUP), MAKEWPARAM(0, x), lp);
        else if (!strcmp(k, "pad")) g_fakepad = x; else if (!strcmp(k, "stick")) { g_fakestick[x > 32767 ? 2 : 0] = x > 32767 ? x - 65536 : x; g_fakestick[x > 32767 ? 3 : 1] = y; }
        else if (!strcmp(k, "flood")) { g_flood = x; if (x) CloseHandle(CreateThread(NULL, 0, flood, NULL, 0, NULL)); }
        else if (!strcmp(k, "ticks")) { extern int smooth_kept; LOG("ticks %u frames %u smoke kept in view %d ms %.0f", M32(0x4585cc), g_frames, smooth_kept, now_ms()); }
        else if (!strcmp(k, "reveal")) { if (M32(0x4585ec) && M32(0x45856c)) memset(MEM(M32(0x4585ec)), 1, M32(0x4585d4) * M32(0x4585d8)); }     /* test aids: no fog; the walkable regions and the units as a file */
        else if (!strcmp(k, "mapdump")) { FILE *q = fopen(g_sc[i].s, "wb"); u32 n = M32(0x4585d4) * M32(0x4585d8), j; if (q) { fwrite(MEM(0x4585d4), 8, 1, q); fwrite(MEM(M32(0x4584d8)), 2, n, q); for (j = 0; j < n; j++) fwrite(MEM(M32(0x4585e8) + 26 * j), 1, 1, q); fwrite(MEM(0x4585fc), 4, 1, q); fwrite(MEM(M32(0x4585f8)), 0x266, M32(0x4585fc), q); fclose(q); } }
        else if (!strcmp(k, "crash")) crash_test(x);
        else if (!strcmp(k, "quit")) { LOG("script finished"); ExitProcess(0); }
        LOG("script %lu %s %s %d", g_sc[i].t, k, g_sc[i].s, y);
    }
}
