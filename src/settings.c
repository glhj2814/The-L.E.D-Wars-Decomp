/* Values and storage. The file is userdata\pc_settings.ini; nothing goes into the game's own saves. */
#include "settings.h"
int g_was_reset;
static char g_file[MAX_PATH];

void settings_save(void) {
    char t[MAX_PATH + 8], *old; FILE *f; int i; _snprintf(t, sizeof t - 1, "%s.new", g_file); old = settings_read(fopen(g_file, "r")); f = fopen(t, "w"); if (!f) { LOG("cannot write %s", t); free(old); return; }
    settings_write(f, old); free(old);
    i = ferror(f); if (fclose(f) || i) { LOG("cannot write %s", t); return; }
    if (!MoveFileExA(t, g_file, MOVEFILE_REPLACE_EXISTING)) LOG("cannot replace %s", g_file);
}
void settings_init(int reset) {
    char *t; _snprintf(g_file, MAX_PATH - 1, "%s\\pc_settings.ini", user_dir());
    settings_defaults();
    if (reset) { char o[MAX_PATH + 8]; _snprintf(o, sizeof o - 1, "%s.old", g_file); MoveFileExA(g_file, o, MOVEFILE_REPLACE_EXISTING); g_was_reset = 1; LOG("PC settings reset"); settings_save(); return; }
    t = settings_read(fopen(g_file, "r")); settings_parse(t); free(t);
}
void settings_changed(int id) {
    switch (id) {
    case S_FULLSCREEN: case S_MONITOR: case S_WINSIZE: case S_SHAPE: case S_WIDE: window_apply(); break;
    case S_CLIP: clip_apply(); break;
    case S_FILTER: case S_LOOK: if (!playing()) InvalidateRect(g_hwnd, NULL, FALSE); break;     /* the title is only drawn when asked for */
    case S_MASTER: case S_VIDEOVOL: case S_MUTEBG: sound_apply(); music_volume(); break;
    case S_MUSICVOL: music_volume(); break;
    case S_SFX: M32(0x4588f8) = g_set[S_SFX]; break;
    case S_SCROLL: M32(0x458844) = g_set[S_SCROLL]; break;
    case S_MUSIC: M32(0x458758) = g_set[S_MUSIC]; if (!g_set[S_MUSIC]) music_stop(); break;
    }
}
