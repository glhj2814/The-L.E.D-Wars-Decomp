/* Repairing and fortifying buildings. Repairs go on bit by bit and are paid the same way; each of three levels of fortification adds half of the first strength.
   For one player only: computers in a network game must do exactly the same, and the original has no order for this. In campaigns only the player does it, in War of Attrition everybody.
   What is going on stands in bytes of the building that the game does not use, so saved games keep it. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#define LEVELS 3
#define EACH 10                                       /* ticks between two steps */
#define WORK 20                                       /* steps to fortify: ten seconds */
#define STEPS_TO_FULL 40                              /* a ruin is as new after twenty seconds */
static struct { s16 x, y; } g_mark[128]; static int g_marks; static u32 g_tick;
static int me(void) { return (int)M32(0x4585b4); } static int houses(void) { return (int)M32(0x4586bc); } static u32 B(int i) { return M32(0x4586b8) + i * 0x114; }
static int owner(u32 b) { return (s16)M16(b + 0x92); } static int kind(u32 b) { return (s16)M16(b + 0xde); } static u32 model(u32 b) { return M32(0x4586b0) + kind(b) * 0x114; }
static int hp(u32 b) { return (s16)M16(b + 0x64); } static int full(u32 b) { return (s16)M16(b + 0x66); }
static int stands(u32 b) { return !(M8(b + 0xc8) & 2) && (s16)M16(b + 0xf8) < 1 && hp(b) > 0 && full(b) > 0; }     /* and is not under construction */
int fort_best(void) { int i, n = 0; for (i = 0; i < (int)M32(0x4586bc); i++) { u32 b = M32(0x4586b8) + i * 0x114; if ((s16)M16(b + 0x92) == (int)M32(0x4585b4) && !(M8(b + 0xc8) & 2) && (M16(b + 0x50) & 0xff00) == 0x4600) n = max(n, M8(b + 0x50)); } return n; }     /* the player's best fortified building */
static int level(u32 b) { u16 v = M16(b + 0x50); return (v & 0xff00) == 0x4600 ? min(v & 255, LEVELS) : 0; }
static int work(u32 b) { u16 v = M16(b + 0x52); return (v & 0xff00) == 0x5700 ? v & 255 : 0; } static int mending(u32 b) { return M16(b + 0x54) == 0x5250; }
static int worth(u32 b) { return max((s16)M16(model(b) + 0x6c), 400); }
static int bill(u32 b, int have) { return worth(b) * 2 / 5 * max(full(b) - have, 0) / full(b); }     /* what is left to pay */
static int price(u32 b) { return worth(b) * (level(b) + 2) / 4; }
static int fits(u32 b) { return level(b) < LEVELS && !work(b); }
static void look(u32 b) {                            /* the picture that goes with the damage */
    int s = (s16)M16(b + 0xca), m = (s16)M16(b + 0x60); game(0x406ebc, b, 0, 0, 0); if ((s16)M16(b + 0xca) != s && (m < 0 || m > 3 || M16(b + 0x24 + 8 * m + 2 * (s16)M16(b + 0xca)) == 0xffff)) game(0x406c4c, b, 0, 0, 0);     /* the work it does has no picture for that: the one at rest, else the damaged one stays */
}
void fort_set(u32 b, int l) { int first = (s16)M16(model(b) + 0x66); M16(b + 0x50) = (u16)(0x4600 | l); M16(b + 0x66) = M16(b + 0x64) = (u16)min(first * (2 + l) / 2, 30000); look(b); }     /* an outpost that was fortified before the war */
static int mend(u32 b, int on) { if (on && (!stands(b) || hp(b) >= full(b))) return 0; M16(b + 0x54) = on ? 0x5250 : 0; return 1; }
static int fortify(u32 b, int p) { int c = price(b); if (!stands(b) || !fits(b) || !pact_pay(p, c)) return 0; M16(b + 0x52) = 0x5700 | WORK; LOG("fort: army %d fortifies building type %d, level %d, for %d LED", p, kind(b), level(b) + 1, c); return c; }
static void step(u32 b) {
    int p = owner(b), k = work(b); char t[120], n[33]; memcpy(n, MEM(b), 32); n[32] = 0;
    if (k == 1) { int l = level(b) + 1, was = full(b), first = (s16)M16(model(b) + 0x66), now = max(min(first * (2 + l) / 2, 30000), was); M16(b + 0x50) = (u16)(0x4600 | l); M16(b + 0x52) = 0; M16(b + 0x66) = (u16)now; M16(b + 0x64) = (u16)(hp(b) + now - was); look(b);
        LOG("fort: building type %d of army %d has level %d, strength %d of %d", kind(b), p, l, hp(b), full(b)); if (p == me()) { sprintf(t, "%s: fortification %d of %d is ready", n, l, LEVELS); notice(t); } }
    else if (k) M16(b + 0x52) = (u16)(0x5700 | (k - 1));
    if (mending(b)) { int had = hp(b), now = min(had + max(full(b) / STEPS_TO_FULL, 1), full(b));
        if (!pact_pay(p, bill(b, had) - bill(b, now))) { mend(b, 0); if (p == me()) { sprintf(t, "Not enough LED to go on repairing: %s", n); notice(t); } return; }
        M16(b + 0x64) = (u16)now; look(b); if (now >= full(b)) { mend(b, 0); LOG("fort: building type %d of army %d is repaired", kind(b), p); if (p == me()) { sprintf(t, "%s is repaired", n); notice(t); } } }
}
static void computer(int p, u32 tick) {               /* repairs what is badly hit; the rich also fortify, towers and factories first */
    static const u8 first[28] = {2, 4, 1, 3, 3, 5, 5, 5, 3, 5, 1, 3, 6, 1, 3, 1, 6, 2, 2}; int i, v, top = 0; u32 best = 0;
    for (i = 0; i < houses(); i++) { u32 b = B(i); if (!stands(b) || owner(b) != p) continue; if (!mending(b) && hp(b) * 4 < full(b) * 3 && pact_stock(p, 0) > 1500) mend(b, 1); v = (kind(b) < 28 ? first[kind(b)] : 1) * 4 - level(b) * 6 + war_any(6); if (fits(b) && v > top) { top = v; best = b; } }
    if (tick % 400 < 160 && best && pact_stock(p, 0) > 7000 + price(best)) fortify(best, p);
}
static int single(void) { return g_netwar ? large_on() : playing() && !M32(0x4587d4) && !M32(0x458840) && !M32(0x45847c); }
void fort_frame(void) {
    u32 tick = M32(0x4585cc); int i, p; if (!single() || tick == g_tick) return; g_tick = tick;
    tower_frame(); if (tick % EACH == 4) for (i = 0; i < houses(); i++) if (stands(B(i)) && (work(B(i)) || mending(B(i)))) step(B(i));
    if (large_on() && tick > 200 && tick % 40 == 31) { p = (int)(tick / 40 % 4); if (war_cpu(p)) computer(p, tick); }
}
static u32 chosen(void) { int i = (int)M32(0x4586c4); u32 b; if (i < 0 || i >= houses() || (int)M32(0x458608) >= 0) return 0; b = B(i); return stands(b) && owner(b) == me() ? b : 0; }
static int all(int go) { int i, sum = 0; for (i = 0; i < houses(); i++) if (stands(B(i)) && owner(B(i)) == me() && hp(B(i)) < full(B(i)) && !mending(B(i))) { sum += max(bill(B(i), hp(B(i))), 1); if (go) mend(B(i), 1); } return sum + tower_mend(go); }
void fort_do(int what) {                              /* 0 repair or stop, 1 fortify, 2 repair everything */
    u32 b = chosen(); if (war_send(TO_FORT, what, 0)) return; if (what > 9) { fort_shop(what - 9); return; } if (what == 5 || what == 6) { int id; if (!b) return; id = (int)((b - M32(0x4586b8)) / 0x114); if (what == 6) field_out(id, 0); else if (field_garrison(id, 1)) notice("They shoot from the windows, and the building takes less damage"); return; } if (what == 2) { if (all(1)) notice("Repairs have begun everywhere"); return; } if (!b) return;
    if (what == 0) mend(b, !mending(b)); else if (fits(b) && !fortify(b, me())) { char t[80]; sprintf(t, "You need %d LED to fortify this, and have %d", price(b), pact_stock(me(), 0)); notice(t); }
}
static struct { s16 x, y; int level; } g_badge[128]; static int g_badges;
static int shown(int p) { return p == me() || (large_on() && p >= 0 && p < 4 && pact_side(p) == 1); }     /* mine and my allies' */
static void badge(int x, int y, int l) { if (l && g_badges < 128 && x > -12 && y > 0 && x < g_w && y < GH - 14) { g_badge[g_badges].x = (s16)x; g_badge[g_badges].y = (s16)y; g_badge[g_badges++].level = l; } }
void fort_badges(void) { int i; for (i = 0; i < g_badges; i++) ui_wall(g_badge[i].x, g_badge[i].y, g_badge[i].level); }     /* on the upper right corner of a building, on the left of a turret */
void fort_note(void) {                                /* where the buildings with work on them are drawn in this frame */
    int i; fort_houses = 0; g_marks = g_badges = 0; if (!single()) return;
    for (i = 0; i < houses(); i++) { u32 b = B(i); int s = (s16)M16(b + 0x20) * 32, X = (s16)M16(b + 0xc4) - (int)M32(0x458484), Y = (s16)M16(b + 0xc6) - (int)M32(0x458488); if (stands(b) && shown(owner(b)) && X + s > 16 && Y + s > 20) badge(X < g_w - 16 ? min(X + s - 14, g_w - 14) : g_w, max(Y + 2, 4), level(b)); }     /* cut off by the edge of the screen it stays in sight */
    for (i = 0; i < (int)M32(0x4585fc); i++) { u32 u = M32(0x4585f8) + i * 0x266; if (tower_level(u, 0) && shown((s16)M16(u + 0x212))) badge((s16)M16(u + 0x222) - 16 - (int)M32(0x458484), (s16)M16(u + 0x224) - 14 - (int)M32(0x458488), tower_level(u, 0)); }
    for (i = 0; i < houses() && g_marks < 128; i++) { u32 b = B(i); int m = (s16)M16(b + 0x20) * 16, X = (s16)M16(b + 0xc4) + m - (int)M32(0x458484), Y = (s16)M16(b + 0xc6) + m - (int)M32(0x458488); if (owner(b) != me() || !stands(b) || !(mending(b) || work(b)) || X < 8 || Y < 8 || X > g_w - 8 || Y > GH - 8) continue; g_mark[g_marks].x = (s16)X; g_mark[g_marks++].y = (s16)Y; }
    for (i = 0; i < (int)M32(0x4585fc) && g_marks < 128; i++) { u32 u = M32(0x4585f8) + i * 0x266; int X = (s16)M16(u + 0x222) - (int)M32(0x458484), Y = (s16)M16(u + 0x224) - (int)M32(0x458488); if (!tower_busy(u) || (s16)M16(u + 0x212) != me() || X < 8 || Y < 8 || X > g_w - 8 || Y > GH - 8) continue; g_mark[g_marks].x = (s16)X; g_mark[g_marks++].y = (s16)Y; }
}
static struct { int x, y, size, level, i; } g_plate[128]; static int g_plates, g_cx, g_cy; int fort_houses;     /* between the ground and the units: the buildings are being drawn */
int fort_ground(int x, int y) {                       /* the ground is about to be drawn from this point: which fortified buildings are in view */
    int i; fort_houses = g_plates = 0; g_cx = x; g_cy = y; if (!playing() || war_away()) return 0;
    for (i = 0; i < houses() && g_plates < 128; i++) { u32 b = B(i); int l = level(b), s = (s16)M16(b + 0x20), X = (s16)M16(b + 0xc4), Y = (s16)M16(b + 0xc6); if (!l || !stands(b) || X + s * 32 <= x || Y + s * 32 <= y || X >= x + g_w || Y >= y + GH) continue; g_plate[g_plates].x = X / 32; g_plate[g_plates].y = Y / 32; g_plate[g_plates].size = s; g_plate[g_plates].i = i; g_plate[g_plates++].level = l; }
    return fort_houses = g_plates;
}
int fort_tile(int x, int y, int *at, int body) {                /* the tile at this place of the picture: level of its building, and in at[] where in the building it is and how many tiles that has */
    int i, X = (x + g_cx + 16) / 32, Y = (y + g_cy + 16) / 32, of = -1; if (!g_plates) return 0;
    if (body && X >= 0 && Y >= 0 && X < (int)M32(0x4585d4) && Y < (int)M32(0x4585d8)) { u32 a = M32(0x4585e8) + 26 * (Y * M32(0x4585d4) + X); if (!(M8(a) & 0x20)) of = (s16)M16(a + 2); }     /* the building that stands on this cell: squares of neighbours overlap */
    for (i = 0; i < g_plates; i++) if ((of < 0 || of == g_plate[i].i) && X >= g_plate[i].x && Y >= g_plate[i].y && X < g_plate[i].x + g_plate[i].size && Y < g_plate[i].y + g_plate[i].size) { at[0] = X - g_plate[i].x; at[1] = Y - g_plate[i].y; at[2] = g_plate[i].size; return g_plate[i].level; } return 0;
}
void fort_shop(int do_) { u32 b = chosen(); int n, led[2]; char s[80]; if (!b) return; n = rnd_shop(b, do_, led); if (n) sprintf(s, "%d upgraded for %d LED", n, led[0]); else strcpy(s, "Not enough LED, or no vehicle beside it"); notice(s); }     /* at once and dear */
void fort_panel(void) { tower_panel();                               /* a cross where people work, and the panel while an own building is selected */
    static int was, began; u32 b; int held = M32(0x48823c) & 1, w = 440, x = (g_w - w) / 2, y = 30, h = 92, over, hit = -1, sum, shop, led[2] = {0, 0}; char s[120], n[33]; int i, room, in, id; if (!single()) return; if (!large_on()) fort_badges();
    for (i = 0; i < g_marks; i++) if ((u32)now_ms() % 1000 < 600) ui_cross(g_mark[i].x, g_mark[i].y);
    if (tutorial_on() || !(b = chosen())) { was = held; return; }     /* under the panel of the Research centre */
    id = (int)((b - M32(0x4586b8)) / 0x114); room = field_garrison(id, 0); in = field_inside(id); if (room + in) h += 26; shop = rnd_shop(b, 0, led); if (shop) { h += 26; w = 480; x = (g_w - w) / 2; } y = ui_mid(h); if (large_on() && kind(b) == 8) y = ui_mid(142 + h) + 142; over = ui_begin(x, y, w, h); if (!was) began = held ? over : 1; was = held; memcpy(n, MEM(b), 32); n[32] = 0; ui_text(x + 28, y + 12, 1, n); sprintf(s, "Strength %d of %d", hp(b), full(b)); ui_text(x + w - 28 - ui_width(s), y + 12, hp(b) * 2 < full(b) ? 1 : 2, s);
    if (mending(b)) strcpy(s, "Stop repair"); else if (hp(b) < full(b)) sprintf(s, "Repair: %d LED", max(bill(b, hp(b)), 1)); else strcpy(s, "No damage"); if (ui_button(x + 28, y + 36, ui_width(s) + 20, s)) hit = 0;
    if ((sum = all(0)) != 0) { sprintf(s, "Repair all: %d LED", sum); if (ui_button(x + w - 48 - ui_width(s), y + 36, ui_width(s) + 20, s)) hit = 2; }
    if (work(b)) sprintf(s, "Fortifying: %d s", (work(b) * EACH * 10 + 195) / 196); else if (level(b) >= LEVELS) strcpy(s, "Fully fortified"); else sprintf(s, pact_stock(me(), 0) < price(b) ? "Fortify: %d LED, you have %d" : "Fortify: %d LED", price(b), pact_stock(me(), 0)); if (ui_button(x + 28, y + 62, ui_width(s) + 20, s)) hit = 1;
    sprintf(s, "Level %d of %d", level(b), LEVELS); ui_text(x + w - 28 - ui_width(s), y + 63, 3, s);
    if (shop) { sprintf(s, "Upgrade a vehicle: %d LED", led[1]); if (ui_button(x + 28, y + 88, ui_width(s) + 20, s)) hit = 10; if (shop > 1) { sprintf(s, "All %d here: %d LED", shop, led[0]); if (ui_button(x + w - 48 - ui_width(s), y + 88, ui_width(s) + 20, s)) hit = 11; } }
    if (room + in) { int Y = y + 88 + 26 * !!shop; if (room) { sprintf(s, "Garrison: %d go in", room); if (ui_button(x + 28, Y, ui_width(s) + 20, s)) hit = 5; } if (in) { sprintf(s, "%d inside: send them out", in); if (ui_button(x + w - 48 - ui_width(s), Y, ui_width(s) + 20, s)) hit = 6; } }
    ui_end(); if (M32(0x48822c) && over) { if (M32(0x48822c) == 1 && began && hit >= 0) { fort_do(hit); } M32(0x48822c) = 0; }
}
void fort_harm(int percent) { int i; for (i = 0; i < houses(); i++) if (stands(B(i))) { M16(B(i) + 0x64) = (u16)max(full(B(i)) * percent / 100, 1); look(B(i)); } }     /* for the tests */
void fort_tell(void) { int i; for (i = 0; i < houses(); i++) if (stands(B(i)) && owner(B(i)) == me()) LOG("fort: mine: type %d strength %d of %d level %d stage %d repair %d worth %d", kind(B(i)), hp(B(i)), full(B(i)), level(B(i)), (s16)M16(B(i) + 0xca), mending(B(i)), worth(B(i))); }
