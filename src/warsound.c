/* The player's own sounds for War of Attrition, from the folder woa_sounds next to the game: defeat.* (or the clip with "fah" in its name) is heard when an enemy
   surrenders or is destroyed, all others in place of the original cry when a soldier falls. Without files the original sounds are heard. The clips are read by Windows itself (Media Foundation: mp3, wav, m4a, wma), loaded only
   when they are needed, because some editions of Windows come without it. Nothing of this touches the game's own files, and the campaign never comes here. */
#define COBJMACROS
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#include "warsound.h"
#include <mmsystem.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#define CLIPS 17     /* 0: defeat, the others: fallen */
#define MOST (12 * 176400)     /* twelve seconds */
typedef struct { u8 *pcm; u32 n; IDirectSoundBuffer *b; } Clip;
static Clip g_clip[CLIPS]; static int g_fallen, g_last = -1; static volatile LONG g_state; static double g_next;     /* g_state 0: not read, 1: being read, 2: ready */

static int decode(const char *path, Clip *k) {     /* to 16 bits, stereo, 44100 */
    typedef HRESULT (WINAPI *Start)(ULONG, DWORD); typedef HRESULT (WINAPI *Type)(IMFMediaType **); typedef HRESULT (WINAPI *Open)(LPCWSTR, IMFAttributes *, IMFSourceReader **);
    static Open open_; static Type type_; WCHAR w[MAX_PATH]; IMFSourceReader *r = NULL; IMFMediaType *t = NULL; u8 *p = NULL; u32 n = 0; HRESULT h;
    if (!open_) { HMODULE a = LoadLibraryExA("mfplat.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32), b = LoadLibraryExA("mfreadwrite.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32); Start s = a ? (Start)(void *)GetProcAddress(a, "MFStartup") : NULL;
        type_ = a ? (Type)(void *)GetProcAddress(a, "MFCreateMediaType") : NULL; if (!s || !type_ || !b || FAILED(s(MF_VERSION, MFSTARTUP_LITE))) { LOG("own sounds: this Windows has no Media Foundation"); return 0; } open_ = (Open)(void *)GetProcAddress(b, "MFCreateSourceReaderFromURL"); if (!open_) return 0; }
    if (!MultiByteToWideChar(CP_ACP, 0, path, -1, w, MAX_PATH) || FAILED(h = open_(w, NULL, &r))) { LOG("own sounds: cannot read %s", path); return 0; }
    if (SUCCEEDED(h = type_(&t))) {
        IMFMediaType_SetGUID(t, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio); IMFMediaType_SetGUID(t, &MF_MT_SUBTYPE, &MFAudioFormat_PCM); IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
        IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_NUM_CHANNELS, 2); IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_SAMPLES_PER_SECOND, 44100); IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_BLOCK_ALIGNMENT, 4); IMFMediaType_SetUINT32(t, &MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 176400);
        h = IMFSourceReader_SetCurrentMediaType(r, (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, NULL, t); IMFMediaType_Release(t); }
    if (SUCCEEDED(h)) p = malloc(MOST);
    while (p && n < MOST) { DWORD f = 0, c = 0; IMFSample *s = NULL; IMFMediaBuffer *b = NULL; BYTE *d; h = IMFSourceReader_ReadSample(r, (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, NULL, &f, NULL, &s);
        if (s && SUCCEEDED(IMFSample_ConvertToContiguousBuffer(s, &b))) { if (SUCCEEDED(IMFMediaBuffer_Lock(b, &d, NULL, &c))) { c = min(c, MOST - n); memcpy(p + n, d, c); n += c; IMFMediaBuffer_Unlock(b); } IMFMediaBuffer_Release(b); }
        if (s) IMFSample_Release(s); if (FAILED(h) || f & (MF_SOURCE_READERF_ENDOFSTREAM | MF_SOURCE_READERF_ERROR)) break; }
    IMFSourceReader_Release(r); n &= ~3u; if (!p || n < 400) { free(p); LOG("own sounds: no sound in %s", path); return 0; }
    k->pcm = p; k->n = n; LOG("own sounds: %s, %.1f seconds", path, n / 176400.0); return 1;
}
static int find(int defeat, char *out, int skip) {     /* the skip-th file by name. For a defeat: "defeat", else one with "fah" in its name; for the fallen everything but "defeat" */
    char m[MAX_PATH], l[MAX_PATH]; const char *e; WIN32_FIND_DATAA d; HANDLE h; int n = 0; snprintf(m, sizeof m, "%s\\woa_sounds\\*.*", game_dir()); if ((h = FindFirstFileA(m, &d)) == INVALID_HANDLE_VALUE) return 0;
    do { strcpy(l, d.cFileName); _strlwr(l); e = strrchr(l, '.'); if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY || !e || (strcmp(e, ".mp3") && strcmp(e, ".wav") && strcmp(e, ".m4a") && strcmp(e, ".wma"))) continue;
        if (defeat == 1 ? strncmp(l, "defeat", 6) != 0 : defeat ? !strstr(l, "fah") : !strncmp(l, "defeat", 6)) continue;
        if (n++ == skip) { snprintf(out, MAX_PATH, "%s\\woa_sounds\\%s", game_dir(), d.cFileName); FindClose(h); return 1; } } while (FindNextFileA(h, &d)); FindClose(h); return 0;
}
static DWORD WINAPI reader(void *q) {     /* beside the game, so that nothing waits for it */
    char f[MAX_PATH]; int i, n = 0; (void)q; CoInitializeEx(NULL, COINIT_MULTITHREADED); if (find(1, f, 0) || find(2, f, 0)) decode(f, &g_clip[0]);
    for (i = 0; n < CLIPS - 1 && find(0, f, i); i++) n += decode(f, &g_clip[n + 1]); g_fallen = n; InterlockedExchange(&g_state, 2); return 0;
}
static int ready(void) { if (!g_state) { HANDLE t; g_state = 1; t = CreateThread(NULL, 0, reader, NULL, 0, NULL); if (t) CloseHandle(t); else g_state = 2; } return g_state == 2; }
void warsound_frame(void) { ready(); }
static int busy(Clip *k) { DWORD s = 0; return k->b && SUCCEEDED(IDirectSoundBuffer_GetStatus(k->b, &s)) && s & DSBSTATUS_PLAYING; }
static int play(int i, int vol, int pan) {
    Clip *k = &g_clip[i]; IDirectSound *ds = sound_device(); if (!k->pcm || !ds) return 0;
    if (!k->b) { WAVEFORMATEX w = {WAVE_FORMAT_PCM, 2, 44100, 176400, 4, 16, 0}; DSBUFFERDESC1 d = {sizeof d}; void *p, *q; DWORD a, b; d.dwFlags = DSBCAPS_GLOBALFOCUS | DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPAN; d.dwBufferBytes = k->n; d.lpwfxFormat = &w;
        if (FAILED(IDirectSound_CreateSoundBuffer(ds, (LPCDSBUFFERDESC)&d, &k->b, NULL))) { k->b = NULL; return 0; }
        if (SUCCEEDED(IDirectSoundBuffer_Lock(k->b, 0, k->n, &p, &a, &q, &b, 0))) { memcpy(p, k->pcm, a); if (q) memcpy(q, k->pcm + a, b); IDirectSoundBuffer_Unlock(k->b, p, a, q, b); } }
    IDirectSoundBuffer_SetVolume(k->b, sound_volume(vol)); IDirectSoundBuffer_SetPan(k->b, pan); IDirectSoundBuffer_SetCurrentPosition(k->b, 0); IDirectSoundBuffer_Play(k->b, 0, 0, 0); return 1;
}
static int effects(void) { return (s32)M32(0x4588f8) >= 5 && M32(0x458824) && M32(0x458820); }     /* as the original asks */
void warsound_defeat(void) { int i = (int)M32(0x4588f8) / 12 - 1; if (war_elsewhere() || !large_on() || !effects() || i < 1 || !ready()) return; if (play(0, (s32)M32(0x457ef8 + i * 4), 0)) LOG("own sounds: an enemy is defeated"); }
static int fallen(int vol, int pan) {     /* never twice the same in a row, and in a large battle not all at once */
    int i, n = 0, k; double now = now_ms(); if (!ready() || !g_fallen) return 0; for (i = 1; i <= g_fallen; i++) n += busy(&g_clip[i]); if (now < g_next || n >= 3) return 1;
    k = rand() % g_fallen; if (k == g_last) k = (k + 1) % g_fallen; for (i = 0; i < g_fallen && busy(&g_clip[1 + k]); i++) k = (k + 1) % g_fallen; if (i == g_fallen) return 1;
    if (!play(1 + k, vol, pan)) return 0; g_last = k; g_next = now + 350; LOG("own sounds: fallen %d, volume %d, pan %d", k + 1, vol, pan); return 1;
}
void orig_00410D34(Cpu *c); void hook_00410D34(Cpu *c) {     /* play a sound file; EAX: its name, EDX: volume, EBX: pan */
    if (large_on() && EAX && !_stricmp((const char *)MEM(EAX), "sound\\cry.wav") && effects() && fallen((s32)EDX, (s32)EBX)) { EAX = 0xffffffff; RET(0); return; } orig_00410D34(c);
}
