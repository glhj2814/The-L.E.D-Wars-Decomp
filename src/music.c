/* CD music. The game plays disc tracks through MCI; we play music\trackNN.wav/.mp3/.flac/.wma if present, else the real disc. */
#include "settings.h"
#define DEV 1u
static int g_open, g_real; static MCIDEVICEID g_cd;
static int find_track(u32 t, char *out) {
    static const char *e[] = {"wav", "mp3", "flac", "wma"}; int i; char n[64];
    for (i = 0; i < 4; i++) { FILE *f; sprintf(n, "music\\track%02u.%s", t & 0xff, e[i]); file_path(n, 0, out); if ((f = fopen(out, "rb"))) { fclose(f); return 1; } } return 0;
}
static void stop(void) { mciSendStringA("close ledmusic", NULL, 0, NULL); if (g_cd) { mciSendCommandA(g_cd, MCI_CLOSE, 0, 0); g_cd = 0; } }
void music_stop(void) { stop(); }
void music_volume(void) { char b[64]; int bg = g_set[S_MUTEBG] && GetForegroundWindow() != g_hwnd; sprintf(b, "setaudio ledmusic volume to %d", g_test || bg ? 0 : g_set[S_MASTER] * g_set[S_MUSICVOL] / 10); mciSendStringA(b, NULL, 0, NULL); }
u32 music_command(u32 dev, u32 msg, u32 flags, u32 p) {
    (void)dev;
    switch (msg) {
    case MCI_OPEN: g_open = 1; M32(p + 4) = DEV; return 0;
    case MCI_SET: return g_open ? 0 : MCIERR_INVALID_DEVICE_ID;
    case MCI_CLOSE: stop(); g_open = 0; return 0;
    case MCI_PLAY: {
        char f[MAX_PATH], cmd[MAX_PATH + 64]; u32 t = M32(p + 4); MCIERROR r; stop();
        if (find_track(t, f)) {
            sprintf(cmd, "open \"%s\" type mpegvideo alias ledmusic", f); r = mciSendStringA(cmd, NULL, 0, NULL);
            music_volume();
            if (!r) r = mciSendStringA(flags & MCI_NOTIFY ? "play ledmusic notify" : "play ledmusic", NULL, 0, g_hwnd);
            LOG("music track %u: %s (%lu)", t & 0xff, f, r); return r;
        }
        { MCI_OPEN_PARMSA o = {0}; MCI_SET_PARMS s = {0}; MCI_PLAY_PARMS q = {0}; o.lpstrDeviceType = "cdaudio";
          if (g_test || (r = mciSendCommandA(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_SHAREABLE, (DWORD_PTR)&o))) { LOG("music track %u not available (no music file, no disc)", t & 0xff); return MCIERR_CANNOT_LOAD_DRIVER; }
          g_cd = o.wDeviceID; s.dwTimeFormat = MCI_FORMAT_TMSF; mciSendCommandA(g_cd, MCI_SET, MCI_SET_TIME_FORMAT, (DWORD_PTR)&s);
          q.dwCallback = (DWORD_PTR)g_hwnd; q.dwFrom = t; q.dwTo = M32(p + 8); r = mciSendCommandA(g_cd, MCI_PLAY, flags & (MCI_NOTIFY | MCI_FROM | MCI_TO), (DWORD_PTR)&q); LOG("music track %u from disc (%lu)", t & 0xff, r); if (r) stop(); return r; } }
    }
    LOG("mci message %x ignored", msg); return MCIERR_UNSUPPORTED_FUNCTION;
}
u32 music_string(const char *s) { if (strstr(s, "stop") || strstr(s, "close")) { stop(); g_open = 0; return 0; } LOG("mci string ignored: %s", s); return MCIERR_UNRECOGNIZED_COMMAND; }
