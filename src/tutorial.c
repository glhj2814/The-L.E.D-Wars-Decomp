/* The tutorial: a small map of our own and lessons that end when the player has done what they ask for. It stands in for the printed manual.
   The map is an ordinary .MAP and .DAT in the user folder, opened the way Open Map does it, so the campaign does not notice. Only the ground comes
   from us (tutorial_map.h, tile numbers); units and buildings are placed by the game's own routines from the player's own files. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#include "tutorial_map.h"
#define FOE 1
enum { U_TANK = 0, U_SEEDER = 4, U_HARVESTER, U_TRANSPORT = 7, U_CHOPPER = 10, U_SABOTEUR = 12, U_INFANTRY = 16, U_ROCKETS = 19, U_CONSTRUCTOR = 20, U_TOWER = 22 };
enum { B_POWER = 1, B_STORAGE, B_RADAR, B_REFINERY, B_BARRACKS, B_VEHICLES, B_ADVANCED, B_SEEDS = 10, B_AIRPORT = 14, B_DRILL, B_TURRET, B_REPAIR = 18 };
enum { L_LOOK, L_SELECT, L_BOX, L_MOVE, L_ATTACK, L_POWER, L_OIL, L_BARRACKS, L_TRAIN, L_REFINERY, L_HARVEST, L_STORAGE, L_POWER2, L_SOW, L_VEHICLES, L_RADAR, L_GROUPS, L_STANCE, L_TURRET, L_ROCKETS, L_BOARD, L_UNLOAD, L_ADVANCED, L_REPAIR, L_AIR, L_SABOTAGE, L_PANEL, L_FURTHER, L_LAST };
typedef struct { const char *name, *text; int x, y, size; } Lesson;     /* the spot in cells; size 0: nothing to show */
/* "~" becomes the button that gives orders, "<id>" the key of an action */
static const Lesson g_lesson[] = {
    {"Looking around", "Move the map: push the pointer against an edge of the screen, drag with the mouse wheel held down, or use the arrow keys.", 0},
    {"Selecting", "Click one of your soldiers. The bars below show health and the state of the weapon.", 21, 49, 5},
    {"Several at once", "Hold the left button and drag a box around all your soldiers. Shift and click adds one more.", 21, 49, 5},
    {"Moving", "~ the marked spot to send your soldiers there.", 24, 40, 2},
    {"Attacking", "An enemy scout stands north of here. Select your soldiers and ~ him. They also fire by themselves when an enemy comes close.", 27, 32, 1},
    {"Power", "Click the Constructor, your big vehicle. On the right, choose the Quantum plant, then click a free spot. It gives power to all other buildings.", 0},
    {"Oil", "Machines cost oil. Let the Constructor build an Oil drill on the marked spring.", 12, 46, 2},
    {"Barracks", "Build Barracks. Every new kind of building opens the way to others.", 0},
    {"Training", "Click the Barracks and choose Infantry on the right. Train three soldiers.", 0},
    {"Refinery", "LED is your money. It grows on dark ground. Build a Refinery near the marked field.", 30, 43, 7},
    {"Harvesting", "Click the Refinery and build a Harvester, then ~ the LED field with it. From then on it works alone. Wait for its first load.", 30, 43, 7},
    {"Storage", "A Refinery only holds so much LED. Build a Storage facility to keep more. It holds seeds and oil too.", 0},
    {"More power", "Every building takes power. The line at the top shows what is used and what you have. Without enough power the work stops. Build two more Quantum plants.", 0},
    {"Sowing", "New fields have to be sown. Build a Seed Factory and a Seeder there, then ~ the bare dark ground with it.", 15, 28, 7},
    {"Vehicles", "Build a Vehicule factory and let it make three Light tanks.", 0},
    {"Radar", "Build a Radar. It shows the whole map in a corner. Click on it to look somewhere else.", 0},
    {"Groups", "Press <army> to select your whole army. Hold Ctrl and press <group1> to make it group 1. From now on <group1> alone calls it back. Try it.", 0},
    {"Stance", "Your army is ready. <stance> lets it attack or stop, <stance2> sets when it returns fire. Esc opens the Options, where you save the game. Save now or press Next.", 0},
    {"Defence", "Your base needs protection. Build a Cannon Turret beside it. It needs no power and also hits aircraft.", 0},
    {"Against aircraft", "Infantry and tanks cannot hit aircraft. Rocket troopers can, from far away. The Radar allowed them: train two in the Barracks.", 0},
    {"Boarding", "Let the Vehicule factory make a Transport. Then select some infantry and ~ the Transport. Six soldiers fit in and travel fast.", 0},
    {"Getting out", "Select the Transport, send it where you want and then ~ the Transport itself. Everyone gets out.", 0},
    {"Better buildings", "Buildings open the way to better ones. Your factory allows the Advanced one, for Heavy tanks, Rocket launchers and new Constructors. Build two more Quantum plants, then the Advanced vehicule factory.", 0},
    {"Repairs", "One of your tanks is badly damaged. Build a Repair centre, select the tank and ~ the centre. Repairs cost less than a new tank.", 0},
    {"Aircraft", "Aircraft cross water and everything else, but need fuel and fly home for it. Build an Airport, with two more Quantum plants, and a Chopper in it.", 0},
    {"Sabotage", "A saboteur has joined you. ~ the marked enemy building with him. He blows it up or takes it over for you. Either way he is gone.", 48, 43, 2},
    {"Changing your mind", "Click a building and look at the panel on the right. There you can cancel what it is making, or sell it for two thirds of its price.", 0},
    {"Further on", "In the campaign the Advanced barracks lead to the Research centre, and that to Rocket towers and Led Men. On the coast a Ship Yard makes ships. <last_attack> shows where you were attacked last.", 0},
    {"The last battle", "Select your army and ~ the marked enemy base. Destroy everything there to win. If you lose too many, wait for new tanks before you go on.", 51, 7, 8}};
enum { N = sizeof g_lesson / sizeof *g_lesson };
static int g_on, g_step, g_wait, g_base, g_recall, g_look, g_press, g_cx, g_cy; static double g_done, g_begun; static char g_file[MAX_PATH];

int tutorial_on(void) { return g_on && playing() && !M32(0x4587d4); }
void tutorial_group(void) { g_recall = 1; }

/* ---- the files ---- */
static int put32(FILE *f, u32 v) { return fwrite(&v, 4, 1, f) == 1; }
static int soil(int t) { return (t >= 447 && t <= 449) || (t >= 457 && t <= 459) || (t >= 467 && t <= 469) || (t >= 477 && t <= 479); }     /* the twelve tiles LED grows on */
int tutorial_begin(void) {                            /* writes the map and makes the next "Open Map" take it */
    static const u8 tree[][2] = {{5, 40}, {6, 42}, {7, 39}, {15, 58}, {17, 59}, {9, 55}, {40, 36}, {42, 37}, {41, 39}, {46, 40}, {43, 55}, {44, 57}, {33, 32}, {24, 24}, {22, 22}, {25, 21}, {8, 20}, {10, 21}, {20, 14}, {22, 12}, {43, 14}, {44, 16}, {42, 11}, {60, 20}, {61, 22}, {59, 40}, {60, 42}};
    char p[MAX_PATH]; FILE *f; int i, n = sizeof tree / sizeof *tree; _snprintf(p, MAX_PATH - 1, "%s\\tutorial", user_dir()); p[MAX_PATH - 1] = 0; CreateDirectoryA(p, NULL);
    _snprintf(g_file, MAX_PATH - 1, "%s\\TUTORIAL.DAT", p); g_file[MAX_PATH - 1] = 0; if (!(f = fopen(g_file, "wb"))) goto bad;
    fputs("player0 plays\r\nplayer1 plays\r\nplayer0.led=40000\r\nplayer0.oil=8000\r\nplayer0.seeds=200\r\nplayer1.led=0\r\nplayer1.oil=0\r\nplayer1.seeds=0\r\n", f);
    { static const u8 no[] = {0, 8, 9, 11, 12, 17}; for (i = 0; i < (int)sizeof no; i++) fprintf(f, "player0.building_limit=%d\r\n", no[i]); }     /* a short list to choose from */
    fputs("(description)\r\nTutorial: #\r\nLearn how to play. #\r\n", f); fclose(f);
    _snprintf(g_file, MAX_PATH - 1, "%s\\TUTORIAL.MAP", p); g_file[MAX_PATH - 1] = 0; if (!(f = fopen(g_file, "wb"))) goto bad;
    put32(f, TUT_W); put32(f, TUT_H);
    for (i = 0; i < TUT_W * TUT_H; i++) { int x = i % TUT_W, y = i / TUT_W; u8 r[4] = {0}; if (soil(g_ground[i]) && y > 36) r[0] = (u8)(60 + (x * 37 + y * 61) % 90); if (x == 12 && y == 46) r[3] = 255; put32(f, g_ground[i]); fwrite(r, 1, 4, f); }
    put32(f, 0); put32(f, 0); put32(f, n); put32(f, 0xabcdef00u);
    for (i = 0; i < n; i++) { s16 o[4]; int c = tree[i][1] * TUT_W + tree[i][0]; o[0] = (s16)(tree[i][0] * 32 - 20); o[1] = (s16)(tree[i][1] * 32 - 90); o[2] = (s16)c; o[3] = (s16)(c - TUT_W); fwrite(o, 2, 4, f); put32(f, 0); put32(f, i % 4); }
    i = ferror(f); if (fclose(f) || i) goto bad; return 1;
bad: LOG("tutorial: cannot write %s", g_file); *g_file = 0; notice("The tutorial map cannot be written to the user folder"); return 0;
}
void tutorial_open(const char *map) { strncpy(g_file, map, MAX_PATH - 1); PostMessageA(g_hwnd, WM_COMMAND, 102, 0); }
int tutorial_file(char *path, int room) { if (!*g_file) return 0; strncpy(path, g_file, room - 1); path[room - 1] = 0; *g_file = 0; return 1; }     /* the answer of the file dialog */

/* ---- the map ---- */
u32 game(u32 fn, u32 a, u32 d, u32 b, u32 x) { Cpu *c = cur_cpu(); Reg sv[8]; u32 r; int t = war_out(); memcpy(sv, c->r, sizeof sv); EAX = a; EDX = d; EBX = b; ECX = x; r = guest_call(fn, 0); war_back(t); memcpy(c->r, sv, sizeof sv); return r; }
int unit_home(int type) { return type == U_HARVESTER ? B_REFINERY : type == U_SEEDER ? B_SEEDS : 0; }     /* the kind of building it brings its load to or fetches seeds from. The factory tells it to a unit that is made there; without it a harvester stands in the field for ever, full */
void place_unit(int type, int player, int x, int y) {
    u32 t = M32(0x4585f0) + type * 0x266; if (type >= (int)M32(0x4585f4)) return;
    M16(t + 0x212) = (u16)player; M16(t + 0x232) = 0xffff; M16(M32(t + 0x1c) + 6) = M16(M32(t + 0x1c) + 8) = 0; if (unit_home(type)) { M16(M32(t + 0x1c) + 6) = 0xffff; M16(M32(t + 0x1c) + 8) = (u16)unit_home(type); if (type == U_SEEDER) M16(M32(t + 0x1c)) = 50; else M16(M32(t + 0x1c) + 2) = 0; } if (!game(0x437e7c, x * 32, y * 32, t, 0)) LOG("tutorial: no room for unit %d at %d,%d", type, x, y);
}
void unit_homes(void) {                               /* for wars that were begun or saved before this was put right */
    int i, n = 0; for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266, e = M32(u + 0x1c); int h = unit_home((s16)M16(u + 0x264)); if (!h || M8(u + 0x21c) & 2 || M16(e + 8) == h) continue; M16(e + 6) = 0xffff; M16(e + 8) = (u16)h; n++; } if (n) LOG("homes: %d harvesters and seeders learn where they belong", n);
}
void place_house(int type, int player, int x, int y) { u32 t = M32(0x4586b0) + type * 0x114; if (type < 0 || type >= (int)M32(0x4586b4) || x < 2 || y < 2 || x > (int)M32(0x4585d4) - 2 || y > (int)M32(0x4585d8) - 2) return; static const s8 near_[9][2] = {{0, 0}, {1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}}; int i;
    for (i = 0; i < 9 && !game(0x40a79c, x + near_[i][0], y + near_[i][1], t, 0xffffffff); i++); if (i == 9) { LOG("tutorial: no room for building %d at %d,%d", type, x, y); return; }
    M16(t + 0x92) = (u16)player; game(0x406cbc, (x + near_[i][0]) * 32, (y + near_[i][1]) * 32, t, 0); }
void orig_004121AC(Cpu *c); void hook_004121AC(Cpu *c) {
    { const char *n = (const char *)MEM(EAX), *b = strrchr(n, '\\'); g_netwar = large_net(b ? b + 1 : n); war_people_new(); war_seats_new(); }     /* EAX: the file name */ way_new_map();     /* every map and saved game comes through here */
    int i; u32 m; orig_004121AC(c); g_on = 0; ruin_new_map(); large_loaded(); if (M32(0x4587d4) || M32(0x4585d4) != TUT_W || M32(0x4585d8) != TUT_H || !(m = M32(0x4585dc))) return;
    for (i = 0; i < TUT_W * TUT_H; i++) if (!same_tile((int)M32(m + 8 * i), g_ground[i])) return;
    g_on = 1; g_step = g_wait = g_recall = g_look = 0; g_done = 0; g_begun = now_ms(); g_base = -1;
    if ((int)M32(0x4585fc) > 0 || (int)M32(0x4586bc) > 0) { g_step = L_POWER; LOG("tutorial: a saved game"); return; }     /* lessons that are done pass by at once */
    place_unit(U_CONSTRUCTOR, 0, 18, 53); for (i = 0; i < 4; i++) place_unit(U_INFANTRY, 0, 22 + i % 2 * 2, 50 + i / 2 * 2);
    place_unit(U_INFANTRY, FOE, 27, 32);
    place_house(B_BARRACKS, FOE, 52, 8); place_house(B_POWER, FOE, 57, 8); place_house(2, FOE, 53, 5); place_unit(U_TOWER, FOE, 53, 14); for (i = 0; i < 2; i++) place_unit(U_INFANTRY, FOE, 51 + 4 * i, 13);
    game(0x40a0e0, 0, 0, 0, 0);                       /* uncover the ground around the new units */
    g_look = 1; LOG("tutorial: %d units and %d buildings placed", M32(0x4585fc), M32(0x4586bc));
}
void orig_0042D38C(Cpu *c); void hook_0042D38C(Cpu *c) { war_rules(1); orig_0042D38C(c); }     /* the first thing of every step */
void orig_00436120(Cpu *c); void hook_00436120(Cpu *c) { ruin_tick(); trial_tick(); if ((!g_on || M32(0x4587d4)) && !war_lesson()) { large_ai(); orig_00436120(c); } else RET(0); war_rules(0); }     /* the enemy leaves beginners alone; its soldiers still defend themselves */

/* ---- the lessons ---- */
static u32 at(int i) { return M32(0x4585f8) + i * 0x266; }
static int alive(int i, int player, int type) { u32 u = at(i); return !(M8(u + 0x21c) & 2) && (s16)M16(u + 0x212) == player && (type < 0 || (s16)M16(u + 0x264) == type); }
static int units(int player, int type, int x, int y, int r) {     /* how many, near a cell if r is not 0 */
    int i, n = 0; for (i = 0; i < (int)M32(0x4585fc); i++) if (alive(i, player, type) && (!r || (abs((s16)M16(at(i) + 0x222) / 32 - x) <= r && abs((s16)M16(at(i) + 0x224) / 32 - y) <= r))) n++; return n;
}
static int houses(int type) { int i, n = 0; for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if (!(M8(b + 0xc8) & 2) && M8(b + 0xc8) & 1 && (s16)M16(b + 0x92) == (int)M32(0x4585b4) && (s16)M16(b + 0xde) == type) n++; } return n; }
static int selected(void) { int i, n = 0, me = (int)M32(0x4585b4); if (M32(0x458604) != 2) { i = (s32)M32(0x458608); return i >= 0 && i < (int)M32(0x4585fc) && alive(i, me, U_INFANTRY); } for (i = 0; i < (int)M32(0x4585fc); i++) if (alive(i, me, U_INFANTRY) && M16(at(i) + 0x236) >> me & 1) n++; return n; }
static int sown(void) { int x, y; for (y = 24; y < 38; y++) for (x = 10; x < 26; x++) if (M8(M32(0x4585dc) + 8 * (y * TUT_W + x) + 4)) return 1; return 0; }
static int aboard(void) { int i, n = 0; for (i = 0; i < (int)M32(0x4585fc); i++) if (alive(i, (int)M32(0x4585b4), U_TRANSPORT)) n += (s16)M16(M32(at(i) + 0x1c) + 0xa); return n; }
static int hurt(int me) { int i, n = 0; for (i = 0; i < (int)M32(0x4585fc); i++) if (alive(i, me, U_TANK) && (s16)M16(at(i) + 0x1e6) * 2 < (s16)M16(at(i) + 0x1e8)) n++; return n; }
static int target(void) { int i; for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if (!(M8(b + 0xc8) & 2) && (s16)M16(b + 0x92) == FOE && abs((s16)M16(b + 0xc4) / 32 - 48) < 3 && abs((s16)M16(b + 0xc6) / 32 - 43) < 3) return 1; } return 0; }
static void begin(void) {                             /* what a lesson brings with it */
    int i, me = (int)M32(0x4585b4);
    if (g_step == L_REPAIR && !hurt(me)) { place_unit(U_TANK, me, 22, 55); for (i = (int)M32(0x4585fc); i-- > 0;) if (alive(i, me, U_TANK) && abs((s16)M16(at(i) + 0x222) / 32 - 22) < 9 && abs((s16)M16(at(i) + 0x224) / 32 - 55) < 9) { M16(at(i) + 0x1e6) = 8; break; } }
    if (g_step == L_SABOTAGE) { if (!units(me, U_SABOTEUR, 0, 0, 0)) place_unit(U_SABOTEUR, me, 24, 55); if (!target()) place_house(B_STORAGE, FOE, 48, 43); for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if (!(M8(b + 0xc8) & 2) && abs((s16)M16(b + 0xc4) / 32 - 48) < 3 && abs((s16)M16(b + 0xc6) / 32 - 43) < 3) game(0x406790, b, 0, 0, 0); } }     /* out of the fog: only what is seen can be a target */
}
static int finished(void) {
    int me = (int)M32(0x4585b4), x = (int)M32(0x458484), y = (int)M32(0x458488), k = 0;
    switch (g_step) {
    case L_LOOK: if (g_base < 0) { if (g_look || now_ms() - g_begun < 800) return 0; g_base = 0; g_cx = x; g_cy = y; } return abs(x - g_cx) + abs(y - g_cy) > 120;
    case L_SELECT: return selected() > 0;
    case L_BOX: return selected() > 2 || (selected() > 1 && units(me, U_INFANTRY, 0, 0, 0) < 4);
    case L_MOVE: return units(me, U_INFANTRY, 24, 40, 3) > 0;
    case L_ATTACK: return !units(FOE, U_INFANTRY, 27, 32, 9);
    case L_POWER: return houses(B_POWER) > 0;
    case L_OIL: return houses(B_DRILL) > 0;
    case L_BARRACKS: return houses(B_BARRACKS) > 0;
    case L_TRAIN: k = units(me, U_INFANTRY, 0, 0, 0); if (g_base < 0 || k < g_base) g_base = k; return k >= g_base + 3 || k >= 7;
    case L_REFINERY: return houses(B_REFINERY) > 0;
    case L_HARVEST: return M16(0x477288 + me * 0x8e + 0x80) != 0;
    case L_POWER2: return houses(B_POWER) > 2;
    case L_SOW: return sown();
    case L_VEHICLES: return units(me, U_TANK, 0, 0, 0) > 2;
    case L_RADAR: return houses(B_RADAR) > 0;
    case L_GROUPS: if (g_base < 0) { g_base = 0; g_recall = 0; } return g_recall;
    case L_STORAGE: return houses(B_STORAGE) > 0;
    case L_TURRET: return houses(B_TURRET) > 0 || units(me, U_TOWER, 0, 0, 0) > 0;
    case L_ROCKETS: return units(me, U_ROCKETS, 0, 0, 0) > 1;
    case L_BOARD: return aboard() > 0;
    case L_UNLOAD: return !aboard();
    case L_ADVANCED: return houses(B_ADVANCED) > 0;
    case L_REPAIR: return houses(B_REPAIR) > 0 && !hurt(me);
    case L_AIR: return units(me, U_CHOPPER, 0, 0, 0) > 0;
    case L_SABOTAGE: return !target();
    }
    return 0;
}
static void words(char *o, int room, const char *s) {
    char *e = o + room - 24, id[24]; const char *q; int i;
    while (*s && o < e) {
        if (*s == '~') { const char *w = g_set[S_MODERN] ? "right click" : "click"; strcpy(o, w); o += strlen(o); s++; continue; }
        if (*s == '<' && (q = strchr(s, '>')) != NULL && q - s < 24) { memcpy(id, s + 1, q - s - 1); id[q - s - 1] = 0; for (i = 0; i < g_nact && strcmp(g_act[i].id, id); i++); { const char *k = i < g_nact && g_key[i] > 0 ? key_name(g_key[i]) : NULL; _snprintf(o, 23, "%s", k ? k : "its key"); o[23] = 0; o += strlen(o); } s = q + 1; continue; }
        *o++ = *s++;
    }
    *o = 0;
}
static void next(void) { LOG("tutorial: lesson %d (%s) over", g_step + 1, g_lesson[g_step].name); if (g_step < N - 1) { g_step++; begin(); } g_done = 0; g_begun = now_ms(); g_base = -1; }
void tutorial_jump(int n) { war_lesson_jump(n); if (g_on && n > 0 && n <= N) { g_step = n - 2; if (g_step < 0) g_step = 0; next(); } }
void tutorial_frame(void) {                           /* in the picture of a mission, before the clicks on the map */
    const Lesson *l = &g_lesson[g_step]; char head[80], body[1000]; int over, held = M32(0x48823c) & 1; war_lesson_frame(); film_frame(); if (!tutorial_on() || M32(0x458840)) return;
    if (M32(0x45847c)) { if (M32(0x458568) == 0x20) M32(0x458568) = 0x51; if (M32(0x45847c) != 2) return; lesson_panel("Well done", "You know all you need for the campaign. Press Space to go back to the title screen and choose New Game.", "", 1); return; }     /* leave as Shift and Q does, not into the campaign */
    if (g_look) { int x = 20 * 32 - (int)M32(0x45859c) / 2, y = 50 * 32 - (int)M32(0x4585a0) / 2; M32(0x45872c) = max(x, 0); M32(0x458730) = max(y, 0); M32(0x45873c) = 1; g_look = 0; }
    if (M32(0x45871c)) return;
    if (!g_done && finished()) g_done = now_ms(); if (g_done && now_ms() - g_done > 1500) { next(); l = &g_lesson[g_step]; }
    sprintf(head, "%d of %d: %s", g_step + 1, N, l->name); words(body, sizeof body, l->text); if (*body >= 'a' && *body <= 'z') *body -= 32;
    if (l->size && !g_done) lesson_mark(l->x * 32, l->y * 32, l->size * 32);
    over = lesson_panel(head, body, g_done ? "Done" : g_step < N - 1 ? "Next" : "", g_done != 0);
    if (held && !g_press) g_wait = over; g_press = held;     /* a click that began and ended on the panel is not for the map */
    if (M32(0x48822c) && over) { if (M32(0x48822c) == 1 && over == 2 && g_wait == 2 && !g_done && g_step < N - 1) next(); M32(0x48822c) = 0; }
}
