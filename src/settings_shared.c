/* The shared tables and the pc_settings.ini format, built into the game and the launcher. */
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#define PAD_NAMES
#include "settings_table.h"
#include <stdlib.h>
#include <string.h>
int g_set[S_COUNT]; int g_hdr_no;
const Setting g_defs[S_COUNT] = {
    {"fullscreen", 0, 0, 1}, {"monitor", 0, 0, 15}, {"window_size", 0, 0, 8}, {"picture_shape", 0, 0, 2}, {"vsync", 0, 0, 1},
    {"scaling", 3, 0, 4}, {"scanlines", 0, 0, 100}, {"brightness", 100, 50, 150}, {"contrast", 100, 50, 150}, {"colour", 100, 0, 200}, {"graphics_device", 0, 0, 17},
    {"frame_rate", 0, 0, 7}, {"show_frame_rate", 0, 0, 1}, {"pause_in_background", 1, 0, 1},
    {"master_volume", 100, 0, 100}, {"effects_volume", 100, 0, 100}, {"video_volume", 100, 0, 100}, {"music_volume", 100, 0, 100}, {"music", 1, 0, 1}, {"mute_in_background", 0, 0, 1},
    {"scroll_speed", 32, 4, 96}, {"edge_scrolling", 1, 0, 1}, {"keep_pointer_in_window", 1, 0, 1},
    {"controller", 1, 0, 1}, {"controller_pointer_speed", 50, 10, 100}, {"controller_dead_zone", 20, 5, 60}, {"button_prompts", 0, 0, 2}, {"skip_intro", 0, 0, 1}, {"widescreen", 1, 0, 1}, {"enhanced_sound", 1, 0, 1}, {"smooth_movement", 1, 0, 1}, {"modern_mouse", 1, 0, 1}, {"controls_version", 2, 0, 9}, {"graphics_preset", 0, 0, 5}, {"smarter_enemy", 0, 0, 1}, {"unit_colour", 0, 0, 10}, {"original_to_modern", 100, 0, 100}, {"paint_vehicles", 0, 0, 15}, {"paint_buildings", 0, 0, 15}, {"paint_soldiers", 0, 0, 15}, {"weapon_colours", 0, 0, 2}, {"sharpening", 0, 0, 100}, {"hdr", 0, 0, 1}, {"hdr_brightness", 200, 80, 480}, {"hdr_highlights", 1000, 400, 2000}};
const char *const g_title[NPAGE] = {"PC Settings", "Display", "Graphics", "Performance", "Audio", "Controls", "Buttons and keys", "System"};
#define RESET {BUTTON, B_PAGE, "Reset this page", "Puts every setting on this page back to its default."}
const Row g_rows[NPAGE][20] = {{{HDR}},
    {{HDR, 0, "Screen"}, {PICK, S_FULLSCREEN, "Display mode", "Fullscreen covers the whole monitor without changing its mode. Alt+Enter does the same."},
     {PICK, S_MONITOR, "Monitor", "The monitor the game is shown on."}, {PICK, S_WINSIZE, "Window size", "Size of the picture in window mode. You can also drag the window's edge."},
     {PICK, S_WIDE, "Widescreen", "Fills a wide screen: more of the map in missions, and wider menus and briefings."}, {PICK, S_SHAPE, "Picture shape", "Original keeps the shape. Exact multiples keeps every pixel the same size."},
     {HDR, 0, "HDR"}, {PICK, S_HDR, "HDR", "For HDR screens: blasts, beams, fire and highlights of the modern light shine brighter than white."}, {SLIDE, S_HDRWHITE, "HDR white, nits", "How bright the normal picture is. Like the SDR brightness slider in Windows."}, {SLIDE, S_HDRPEAK, "HDR peak, nits", "How bright the brightest blasts may get. Set it to what your screen can show."}, {HDR, 0, ""}, RESET, {-1}},
    {{HDR, 0, "Preset"}, {PICK, S_PRESET, "Graphics preset", ""},     /* its help comes from preset.c */
     {HDR, 0, "Picture"}, {PICK, S_FILTER, "Art style", "AI HD art is made on the launcher's AI upscaling page. Without it you see upscaled pixel art."}, {SLIDE, S_LOOK, "Original to modern", "Left: the picture of 1997. Middle: AI HD art. Right: modern light, shadows and metal. Anything between is a blend."}, {PICK, S_WEAPON, "Weapon colours", "Random: each shot and its explosion share a colour of their own. By army: a colour for each side in War of Attrition. By unit: the colour of who fires, everywhere."}, {SLIDE, S_SHARP, "Sharpening", "Crisper edges and details. 0 is off."}, {SLIDE, S_SCANLINES, "Scanlines", "Dark lines between the rows, like an old monitor."},
     {HDR, 0, "Colour"}, {SLIDE, S_BRIGHTNESS, "Brightness", "100 is the original picture."}, {SLIDE, S_CONTRAST, "Contrast", "100 is the original picture."}, {SLIDE, S_COLOUR, "Colour strength", "100 is the original picture, 0 is black and white."},
     {HDR, 0, "Hardware"}, {PICK, S_DEVICE, "Graphics card", "Which graphics card draws the picture."}, {HDR, 0, ""}, RESET, {-1}},
    {{HDR, 0, "Frame rate"}, {PICK, S_FPS, "Frame rate limit", "Higher is smoother. Steady max finds the highest rate your PC keeps in battle. Unlimited warms the PC. The game speed never changes."}, {PICK, S_SMOOTH, "Smooth movement", "Glides units between game steps. Off moves them as in 1997. The rules stay the same."}, {PICK, S_VSYNC, "Vertical sync", "Stops tearing. May add a little delay to the pointer."},
     {PICK, S_SHOWFPS, "Show frame rate", "Shows the frames per second in the corner."}, {HDR, 0, "Background"}, {PICK, S_PAUSE, "Pause in background", "Stops the mission while another program is in front."}, {HDR, 0, ""}, RESET, {-1}},
    {{HDR, 0, "Volume"}, {SLIDE, S_MASTER, "Master volume", "Volume of everything."}, {SLIDE, S_SFX, "Effects volume", "The same as SFX Volume on the Options screen."}, {SLIDE, S_VIDEOVOL, "Video volume", "Volume of the films."}, {SLIDE, S_MUSICVOL, "Music volume", "Volume of the music files. A real disc has its own volume."},
     {HDR, 0, "Sound"}, {PICK, S_MUSIC, "Music", "Turning music on starts it with the next mission."}, {PICK, S_MUTEBG, "Mute in background", "Silent while another program is in front."}, 
     {PICK, S_HDSOUND, "Enhanced sound", "Plays the restored sounds made on your PC. Off plays the originals."}, {HDR, 0, ""}, RESET, {-1}},
    {{HDR, 0, "Map"}, {SLIDE, S_SCROLL, "Scroll speed", "The same as Scroll Speed on the Options screen."}, {PICK, S_EDGE, "Scroll at screen edge", "Moves the map when the pointer touches the edge."},
     {HDR, 0, "Mouse"}, {PICK, S_MODERN, "Mouse buttons", "Modern: left selects, right gives orders. Original: left does both, right cancels."}, {PICK, S_CLIP, "Keep pointer in window", "The pointer stays on the picture in a mission. Options and pause free it."}, {HDR, 0, "Controller"}, {PICK, S_PAD, "Controller", "Left stick moves the pointer, right stick moves the map."},
     {SLIDE, S_PADSPEED, "Pointer speed", "How fast the left stick moves the pointer."}, {SLIDE, S_DEADZONE, "Stick dead zone", "Raise this if the pointer drifts by itself."}, {PICK, S_PROMPTS, "Button prompts", "Which names the hints at the bottom use."}, {HDR, 0, ""}, RESET, {-1}},
    {{-1}},
    {{HDR, 0, "Start"}, {PICK, S_SKIPINTRO, "Skip intro films", "Goes straight to the title screen."}, {HDR, 0, "Battle"}, {PICK, S_SMART, "Smarter campaign enemy", "Enemies attack together, defend, retreat and raid. Off is the original enemy."}, {PICK, S_UNITCOL, "Your unit colour", "Automatic is teal in War of Attrition and blue in the campaign. Not in network games."}, {PICK, S_PAINTV, "Paint of your vehicles", "Paints the whole vehicle. Glass, tracks and guns stay as they are. Not with original art."}, {PICK, S_PAINTB, "Paint of your buildings", "Paints the whole building. Not with original art."}, {PICK, S_PAINTS, "Cloth of your soldiers", "Colours the whole uniform. Not with original art."}, {HDR, 0, "Files"}, {BUTTON, B_FOLDER, "Open settings folder", "Your settings and saved games are kept there."},
     {HDR, 0, "Reset"}, {BUTTON, B_ALL, "Reset all PC settings", "Your saved games are not touched. Starting with Shift held does the same."}, {HDR, 0, "About"}, {INFO, I_GPU, "Drawn by"}, {INFO, I_FILE, "Settings file"}, {-1}}};
#define K(n, id, ch, vk, pad) {n, id, 0, ch, vk, pad, -1}
Action g_act[] = {{"Orders", "", 4}, K("Attack or stop", "stance", 's', 'S', LB), K("Return fire mode", "stance2", 'x', 'X', RB), {"Find constructor", "constructor", 0, 'c', 'C', X, SIDE1}, {"Go to last attack", "last_attack", 0, 'h', 'H', LS, SIDE2}, K("Ally or war", "ally", 'a', 'A', -1),
    {"Selection", "", 4}, {"All of the same type", "same_type", 6, 1, 'T', -1, -1}, {"All fighting units", "army", 6, 2, 'F', -1, -1}, {"All units in view", "in_view", 6, 3, 'E', -1, -1}, {"Next idle worker", "idle_worker", 6, 4, 'I', -1, -1}, {"Go to selection", "go_to", 6, 5, 'G', -1, -1}, {"Find your leader", "leader", 6, 6, 'L', -1, -1},
    {"Pointer", "", 4}, {"Select or order", "click", 3, 0, 0, A, -1}, {"Cancel", "cancel", 3, 1, 0, B, -1},
    {"Map", "", 4}, {"Drag the map", "drag_map", 5, 0, 0, -1, MIDDLE}, {"Scroll up", "scroll_up", 2, 0, VK_UP, UP, WUP}, {"Scroll down", "scroll_down", 2, 1, VK_DOWN, DOWN, WDOWN}, {"Scroll left", "scroll_left", 2, 2, VK_LEFT, LEFT, WLEFT}, {"Scroll right", "scroll_right", 2, 3, VK_RIGHT, RIGHT, WRIGHT},
    {"Game", "", 4}, K("Options", "options", 'o', 'O', START), K("Pause", "pause", 'p', 'P', BACK), K("Leave finished mission", "continue", ' ', VK_SPACE, Y), K("Save a picture", "picture", '?', VK_F12, -1),
#define V(n, id, code, key, pad) {n, id, 1, code, key, pad, -1}     /* numbers for groups, as in later strategy games; the original had them the other way round */
    {"Groups. Ctrl sets, twice goes there", "", 4}, V("Group 1", "group1", VK_F1, '1', LT), V("Group 2", "group2", VK_F2, '2', RT), V("Group 3", "group3", VK_F3, '3', RS), V("Group 4", "group4", VK_F4, '4', -1), V("Group 5", "group5", VK_F5, '5', -1), V("Group 6", "group6", VK_F6, '6', -1), V("Group 7", "group7", VK_F7, '7', -1), V("Group 8", "group8", VK_F8, '8', -1),
    {"Bookmarks. Hold Ctrl to set", "", 4}, V("Bookmark 1", "mark1", '1', VK_F1, -1), V("Bookmark 2", "mark2", '2', VK_F2, -1), V("Bookmark 3", "mark3", '3', VK_F3, -1), V("Bookmark 4", "mark4", '4', VK_F4, -1), V("Bookmark 5", "mark5", '5', VK_F5, -1), V("Bookmark 6", "mark6", '6', VK_F6, -1), V("Bookmark 7", "mark7", '7', VK_F7, -1), V("Bookmark 8", "mark8", '8', VK_F8, -1), V("Bookmark 9", "mark9", '9', VK_F9, -1)};
const int g_nact = sizeof g_act / sizeof *g_act;
int g_key[64], g_btn[64], g_mouse[64];

void settings_range(int id, int *lo, int *hi) { *lo = g_defs[id].lo; *hi = g_defs[id].hi; }
/* The next choice of a setting, d steps on. The frame rates are listed by size, but those that came later have later numbers, so that old settings files keep their meaning */
int settings_next(int id, int v, int d, int top, int wrap) {
    static const signed char rate[] = {0, 1, 2, 5, 3, 6, 4, 7}; int i = v; if (id == S_FPS) for (i = 0; i < 7 && rate[i] != v; i++);
    i += d; if (top == 1 || wrap) i = i < 0 ? top : i > top ? 0 : i; return id == S_FPS ? rate[i < 0 ? 0 : i > 7 ? 7 : i] : i;
}
void settings_default(int id) { g_set[id] = g_defs[id].def; }
const char *settings_why_not(int id, int monitors) {
    if (id == S_MONITOR && monitors < 2) return "Only one monitor is connected."; if ((id == S_LOOK || (id >= S_PAINTV && id <= S_WEAPON)) && g_set[S_FILTER] != 4) return "Only with the art style AI HD art."; if (id == S_WINSIZE && g_set[S_FULLSCREEN]) return "Only for window mode.";
    if (id == S_MUSICVOL && !g_set[S_MUSIC]) return "Music is off."; if ((id == S_PADSPEED || id == S_DEADZONE) && !g_set[S_PAD]) return "The controller is off.";
    if (id == S_SHARP && g_set[S_FILTER] < 3) return "Only with upscaled pixel art or AI HD art."; if (id >= S_HDR && id <= S_HDRPEAK && g_hdr_no) return g_hdr_no == 1 ? "Not with OpenGL. Direct3D 11, Direct3D 12 and Vulkan can show HDR." : "This screen has no HDR, or HDR is off in the display settings of Windows."; if ((id == S_HDRWHITE || id == S_HDRPEAK) && !g_set[S_HDR]) return "HDR is off."; return NULL;
}
void settings_value(int id, char *o) {
    static const char *sh[] = {"Original", "Exact multiples", "Stretched"}, *fi[] = {"Original, sharp", "Original, smooth", "Original, blocky", "Upscaled pixel art", "AI HD art"}, *pr[] = {"Automatic", "Keyboard and mouse", "Controller"}, *fp[] = {"60", "120", "144", "240", "Steady max", "165", "360", "Unlimited"}; int v = g_set[id];
    switch (id) {
    case S_FULLSCREEN: strcpy(o, v ? "Fullscreen" : "Window"); break; case S_WINSIZE: if (v) sprintf(o, "%d x %d", GW * v, GH * v); else strcpy(o, "Largest that fits"); break;
    case S_SHAPE: strcpy(o, sh[v]); break; case S_FILTER: strcpy(o, fi[v]); break; case S_PROMPTS: strcpy(o, pr[v]); break; case S_FPS: strcpy(o, fp[v]); break;
    case S_PRESET: { static const char *ps[] = {"Automatic", "Low", "Medium", "High", "Ultra", "Custom"}; strcpy(o, ps[v]); break; }
    case S_DEVICE: if (!v) strcpy(o, "Automatic"); else strcpy(o, "Software"); break;
    case S_HDRWHITE: case S_HDRPEAK: sprintf(o, "%d", v); break;
    case S_SHARP: case S_SCROLL: case S_BRIGHTNESS: case S_CONTRAST: case S_COLOUR: sprintf(o, "%d", v); break;
    case S_MASTER: case S_SFX: case S_VIDEOVOL: case S_MUSICVOL: case S_SCANLINES: case S_PADSPEED: case S_DEADZONE: sprintf(o, "%d%%", v); break;
    case S_LOOK: if (v == 0) strcpy(o, "Original"); else if (v == 50) strcpy(o, "AI HD"); else if (v == 100) strcpy(o, "Modern"); else if (v < 50) sprintf(o, "HD %d%%", v * 2); else sprintf(o, "Mod. %d%%", v * 2 - 100); break;
    case S_WEAPON: strcpy(o, v == 2 ? "By unit" : v ? "By army" : "Random"); break;
    case S_MODERN: strcpy(o, v ? "Modern" : "Original"); break;
    case S_PAINTV: case S_PAINTB: case S_PAINTS: { static const char *pc[] = {"Army stripes", "Unit colour", "Teal", "Blue", "Red", "Green", "Grey", "Purple", "Gold", "Orange", "Black", "White", "Sand", "Olive", "Navy", "Pink"}; strcpy(o, pc[v]); break; }
    case S_UNITCOL: { static const char *uc[] = {"Automatic", "Teal", "Blue", "Red", "Green", "Grey", "Purple", "Gold", "Orange", "Black", "White"}; strcpy(o, uc[v]); break; }
    default: strcpy(o, v ? "On" : "Off");
    }
}
void binds_default(void) { int i; for (i = 0; i < g_nact; i++) { g_key[i] = g_act[i].key; g_btn[i] = g_act[i].kind == 4 ? -1 : g_act[i].pad; g_mouse[i] = g_act[i].kind == 4 ? -1 : g_act[i].mouse; } }
static int *list(int col) { return col == 0 ? g_key : col == 1 ? g_mouse : g_btn; }
void bind_set(int a, int col, int code) {            /* one that is taken changes places */
    int i, *t = list(col), none = col ? -1 : 0; if (code != none) for (i = 0; i < g_nact; i++) if (i != a && g_act[i].kind != 4 && t[i] == code) t[i] = t[a]; t[a] = code;
}
void bind_default(int a, int col) { bind_set(a, col, col == 0 ? g_act[a].key : col == 1 ? g_act[a].mouse : g_act[a].pad); }
int key_allowed(int vk) { return vk > 7 && vk < 255 && vk != VK_ESCAPE && vk != VK_RETURN && vk != VK_F10 && vk != VK_SHIFT && vk != VK_CONTROL && vk != VK_MENU && vk != VK_LWIN && vk != VK_RWIN && vk != VK_APPS && vk != VK_SNAPSHOT && !(vk >= VK_LSHIFT && vk <= VK_RMENU) && vk != VK_PROCESSKEY && vk != VK_PACKET; }
const char *key_name(int vk) {
    static const struct { int vk; const char *n; } t[] = {{VK_SPACE, "Space"}, {VK_UP, "Up arrow"}, {VK_DOWN, "Down arrow"}, {VK_LEFT, "Left arrow"}, {VK_RIGHT, "Right arrow"}, {VK_TAB, "Tab"}, {VK_BACK, "Backspace"}, {VK_CAPITAL, "Caps lock"}, {VK_PRIOR, "Page up"}, {VK_NEXT, "Page down"}, {VK_HOME, "Home"}, {VK_END, "End"},
        {VK_INSERT, "Insert"}, {VK_DELETE, "Delete"}, {VK_PAUSE, "Pause key"}, {VK_SCROLL, "Scroll lock"}, {VK_NUMLOCK, "Num lock"}, {VK_MULTIPLY, "Num *"}, {VK_ADD, "Num +"}, {VK_SUBTRACT, "Num -"}, {VK_DECIMAL, "Num ."}, {VK_DIVIDE, "Num /"}, {VK_CLEAR, "Clear"}};
    static char b[32]; int i, ch; if (!vk) return "-";
    for (i = 0; i < (int)(sizeof t / sizeof *t); i++) if (t[i].vk == vk) return t[i].n;
    if (vk >= VK_F1 && vk <= VK_F24) { sprintf(b, "F%d", vk - VK_F1 + 1); return b; } if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) { sprintf(b, "Num %d", vk - VK_NUMPAD0); return b; }
    ch = MapVirtualKeyA(vk, MAPVK_VK_TO_CHAR) & 0x8000ffff;
    if ((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z')) { sprintf(b, "%c", ch); return b; }
    if (ch > ' ' && ch < 127 && strchr(",./;'-=\\<>*+!:_\"%", ch)) { sprintf(b, "Key %c", ch); return b; }      /* the game's font has no other signs */
    sprintf(b, "Key no. %d", vk); return b;
}
const char *btn_name(int b) { static const char *n[] = {"Pad up", "Pad down", "Pad left", "Pad right", "Start", "Back", "Left stick", "Right stick", "LB", "RB", "LT", "RT", "A", "B", "X", "Y"}; return b < 0 || b > 15 ? "-" : n[b]; }

const char *mouse_name(int b) { static const char *n[] = {"Middle", "Side 1", "Side 2", "Wheel up", "Wheel dn", "Tilt left", "Tilt right"}; return b < 0 || b > 6 ? "-" : n[b]; }

/* ---- the file ---- */
char *settings_read(FILE *f) {
    char *t; size_t n = 0, room = 4096, k; if (!f) return NULL; t = malloc(room);
    while (t && (k = fread(t + n, 1, room - n - 1, f)) > 0) { n += k; if (room - n < 2) { char *m = room < 1 << 20 ? realloc(t, room *= 2) : NULL; if (!m) break; t = m; } }
    fclose(f); if (t) t[n] = 0; return t;
}
void settings_defaults(void) { int i; for (i = 0; i < S_COUNT; i++) settings_default(i); binds_default(); }

enum { SEC_TOP, SEC_SET, SEC_KEYS, SEC_MODS, SEC_OTHER };
/* next line into l, without the end of line; 0 at the end. sec follows the [section] headers */
static int next_line(const char **t, char *l, int room, int *sec) {
    const char *p = *t, *e; int n; if (!p || !*p) return 0; if (!strncmp(p, "\xef\xbb\xbf", 3)) p += 3;
    e = strchr(p, '\n'); n = e ? (int)(e - p) : (int)strlen(p); *t = p + n + (e != NULL);
    if (n && p[n - 1] == '\r') n--; if (n > room - 1) n = room - 1; memcpy(l, p, n); l[n] = 0;
    if (l[0] == '[') *sec = !_stricmp(l, "[settings]") ? SEC_SET : !_stricmp(l, "[keys]") ? SEC_KEYS : !_stricmp(l, "[mods]") ? SEC_MODS : SEC_OTHER;
    return 1;
}
static int find_setting(const char *l) { const char *e = strchr(l, '='); int i; if (e) for (i = 0; i < S_COUNT; i++) if (!strncmp(l, g_defs[i].name, e - l) && !g_defs[i].name[e - l]) return i; return -1; }
static int find_action(const char *l) { const char *e = strchr(l, '='); int i; if (e) for (i = 0; i < g_nact; i++) if (g_act[i].kind != 4 && !strncmp(l, g_act[i].id, e - l) && !g_act[i].id[e - l]) return i; return -1; }
/* A file from before groups moved to the numbers: move them, unless the player had chosen other keys. */
static void old_keys(void) {
    int i, g = -1, m = -1, n; for (i = 0; i < g_nact; i++) { if (!strcmp(g_act[i].id, "group1")) g = i; if (!strcmp(g_act[i].id, "mark1")) m = i; }
    for (n = 0; n < 9; n++) if ((n < 8 && g_key[g + n] != VK_F1 + n) || g_key[m + n] != '1' + n) return;
    for (n = 0; n < 9; n++) { if (n < 8) g_key[g + n] = '1' + n; g_key[m + n] = VK_F1 + n; }
}
void settings_parse(const char *text) {
    char l[600]; int sec = SEC_TOP, i, a, b, d, n, keys = 0; const char *t = text;
    while (next_line(&text, l, sizeof l, &sec)) {
        if ((sec == SEC_TOP || sec == SEC_SET) && (i = find_setting(l)) >= 0) { if (sscanf(strchr(l, '=') + 1, "%d", &a) == 1) g_set[i] = a < g_defs[i].lo ? g_defs[i].lo : a > g_defs[i].hi ? g_defs[i].hi : a; }
        else if (sec == SEC_KEYS && (i = find_action(l)) >= 0) { n = sscanf(strchr(l, '=') + 1, "%d,%d,%d", &a, &b, &d); if (n < 2) continue; if (!a || key_allowed(a)) g_key[i] = a; if (b >= -1 && b < 16) g_btn[i] = b; if (n == 3 && d >= -1 && d < 7) g_mouse[i] = d; keys = 1; }
    }
    if (keys && !strstr(t, "controls_version")) old_keys();
    if (t && *t && !strstr(t, "graphics_preset")) g_set[S_PRESET] = 5;     /* a file from before the presets: Custom, the player chose those settings */
}
/* lines of one section of old that we do not write ourselves */
static void keep(FILE *f, const char *old, int want) {
    char l[600]; int sec = SEC_TOP;
    while (next_line(&old, l, sizeof l, &sec)) {
        if (sec != want || !l[0] || l[0] == '[' || !strncmp(l, "# L.E.D. Wars PC settings.", 26)) continue;
        if ((want == SEC_TOP || want == SEC_SET) && find_setting(l) >= 0) continue;
        if (want == SEC_KEYS && find_action(l) >= 0) continue;
        fprintf(f, "%s\n", l);
    }
}
void settings_write(FILE *f, const char *old) {
    char l[600]; int i, sec = SEC_TOP;
    fprintf(f, "# L.E.D. Wars PC settings. Start with --reset-pc-settings, or hold Shift, to go back to the defaults.\n"); keep(f, old, SEC_TOP);
    fprintf(f, "[settings]\n"); for (i = 0; i < S_COUNT; i++) fprintf(f, "%s=%d\n", g_defs[i].name, g_set[i]);
    keep(f, old, SEC_SET);
    fprintf(f, "[keys]\n"); for (i = 0; i < g_nact; i++) if (g_act[i].kind != 4) fprintf(f, "%s=%d,%d,%d\n", g_act[i].id, g_key[i], g_btn[i], g_mouse[i]);
    keep(f, old, SEC_KEYS);
    while (next_line(&old, l, sizeof l, &sec)) if ((sec == SEC_MODS || sec == SEC_OTHER) && l[0]) fprintf(f, "%s\n", l);     /* other sections as they were */
}
int settings_mod_off(const char *text, const char *name) {
    char l[600], *e; int sec = SEC_TOP, off = 0;
    while (next_line(&text, l, sizeof l, &sec)) if (sec == SEC_MODS && (e = strrchr(l, '=')) != NULL) { *e = 0; if (!_stricmp(l, name)) off = atoi(e + 1) == 0; }
    return off;
}
