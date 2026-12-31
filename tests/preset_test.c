/* What Automatic picks on made-up PCs, and when a preset turns into Custom. */
#define _CRT_SECURE_NO_WARNINGS
#include "../src/settings_table.h"
#include <stdlib.h>
#include <string.h>
int preset_hd(void) { return 0; }
static int bad;
static void check(const char *what, int ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
static void on(const char *pc, int art, int fps, int smooth) { char b[400]; _putenv_s("LEDWARS_PRESET_PC", pc); settings_defaults(); preset_changed(S_PRESET); preset_why(b, sizeof b); printf("     %s\n", b); check(pc, g_set[S_PRESET] == P_AUTO && g_set[S_FILTER] == art && g_set[S_FPS] == fps && g_set[S_SMOOTH] == smooth); }
int main(void) {
    const char *s = pc_specs(); printf("%s", s); check("the PC's specs", !strncmp(s, "Processor: ", 11) && !strstr(s, "unknown") && strstr(s, "Graphics card: "));
    on("NVIDIA GeForce RTX 3080|10053|2560|1440|239|1", 4, 3, 1); on("NVIDIA GeForce RTX 3080|10053|3840|2160|60|1", 4, 0, 1); on("NVIDIA GeForce RTX 3080|10053|2560|1440|165|0", 3, 2, 1);
    on("Intel(R) UHD Graphics 630|128|1920|1080|144|1", 3, 0, 1); on("NVIDIA GeForce GTX 1050|2010|1920|1080|144|1", 4, 1, 1); on("AMD Radeon RX 580|4060|3840|2160|144|1", 4, 1, 1); on("AMD Radeon RX 580|4060|1920|1080|75|1", 4, 0, 1);
    on(" |0|1024|768|60|1", 3, 0, 1);
    _putenv_s("LEDWARS_PRESET_PC", "Card|8000|2560|1440|240|1"); settings_defaults(); g_set[S_PRESET] = P_LOW; preset_changed(S_PRESET); check("Low", g_set[S_FILTER] == 0 && g_set[S_FPS] == 0 && !g_set[S_SMOOTH]);
    g_set[S_FPS] = 4; preset_changed(S_FPS); check("own choice makes it Custom", g_set[S_PRESET] == P_CUSTOM && g_set[S_FPS] == 4 && g_set[S_FILTER] == 0);
    g_set[S_MONITOR] = 0; preset_changed(S_MONITOR); check("Custom is left alone", g_set[S_FPS] == 4);
    g_set[S_PRESET] = P_HIGH; preset_changed(S_PRESET); g_set[S_BRIGHTNESS] = 120; preset_changed(S_BRIGHTNESS); check("taste does not end a preset", g_set[S_PRESET] == P_HIGH);
    settings_defaults(); settings_parse("[settings]\nframe_rate=4\nscaling=4\n"); preset_changed(S_PRESET); check("an older file stays as it was", g_set[S_PRESET] == P_CUSTOM && g_set[S_FPS] == 4 && g_set[S_FILTER] == 4);
    settings_defaults(); settings_parse(NULL); check("a new player gets Automatic", g_set[S_PRESET] == P_AUTO);
    settings_defaults(); settings_parse("[settings]\ngraphics_preset=2\n"); check("a saved preset comes back", g_set[S_PRESET] == P_MEDIUM);
    printf("%d failed\n", bad); return bad != 0;
}
