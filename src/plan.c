/* Attacks planned with the allies of the player: he picks an enemy and, if he likes, a place; his allies gather at one meeting point, say when they are ready, and set out together when he
   says so. They can also be asked to guard his base. An ally who is about to change sides does not listen. The page is a part of the panel of alliances; the armies follow in ai.c.
   A plan is not kept in a saved game. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
enum { NOTHING, GATHER, GO, GUARD };
#define MANY 60                                       /* per cent of the attackers at the meeting point */
static int g_kind, g_foe = -1, g_page, g_tx, g_ty, g_mx, g_my, g_told, g_in, g_place, g_out; static u32 g_since, g_tick; static char g_word[160];
static int me(void) { return (int)M32(0x4585b4); } static int houses(void) { return (int)M32(0x4586bc); } static u32 B(int i) { return M32(0x4586b8) + i * 0x114; }
static int plays(int p) { return p >= 0 && p < 4 && M16(0x477288 + p * 0x8e + 0x8c) && pact_size(p) > 0; } static int ally(int p) { return p != me() && plays(p) && pact_side(p) == 1; } static int foe(int p) { return p != me() && plays(p) && pact_side(p) != 1; }
void plan_new_map(void) { g_kind = g_page = g_told = g_in = g_place = g_out = 0; g_foe = -1; g_word[0] = 0; }
int plan_allies(void) { int p, n = 0; for (p = 0; p < 4; p++) n += ally(p); return n; }
int plan_on(void) { return g_kind; } int plan_page(void) { return g_page; } int plan_height(void) { return 236 + 18 * plan_allies() + (plan_allies() > 2 ? 0 : 0); }
static void say(const char *s) { snprintf(g_word, sizeof g_word, "%s", s); LOG("plan: %s", s); if (!g_page) notice(s); }
static int home(int *x, int *y) { int i; for (i = 0; i < houses(); i++) if (!(M8(B(i) + 0xc8) & 2) && (s16)M16(B(i) + 0x92) == me()) { *x = (s16)M16(B(i) + 0xc4) / 32; *y = (s16)M16(B(i) + 0xc6) / 32; return 1; } return band_camp(me(), x, y); }
/* what army p has to do: 0 what it wants, else the enemy, the target and the meeting point */
static int plan_for_(int p, int *q, int *tx, int *ty, int *mx, int *my) { if (!g_kind || !ally(p) || !(g_in >> p & 1)) return 0; *q = g_foe; *tx = g_tx; *ty = g_ty; *mx = g_mx; *my = g_my; return g_kind; }
int plan_for(int p, int *q, int *tx, int *ty, int *mx, int *my) { int m, k, r; if (!g_netwar) return plan_for_(p, q, tx, ty, mx, my); for (m = 0; m < 4; m++) if (m != p && war_man(m) && OF(m, g_kind)) { k = war_as(m); r = plan_for_(p, q, tx, ty, mx, my); war_as(k); if (r) return r; } return 0; }
void plan_mine(void) { plan_new_map(); g_tx = g_ty = g_mx = g_my = 0; g_since = g_tick = 0; MINE(g_kind); MINE(g_foe); MINE(g_tx); MINE(g_ty); MINE(g_mx); MINE(g_my); MINE(g_told); MINE(g_in); MINE(g_place); MINE(g_out); MINE(g_since); MINE(g_tick); VIEW(g_page); VIEW(g_word); }
static int target(void) {                             /* the building of the enemy that is worth most, or the place the player looks at */
    int x, y; if (!home(&x, &y)) { x = (int)M32(0x4585d4) / 2; y = (int)M32(0x4585d8) / 2; } if (g_place) { if (!war_view(&g_tx, &g_ty)) { g_tx = ((int)M32(0x458484) + (int)M32(0x45859c) / 2) / 32; g_ty = ((int)M32(0x458488) + (int)M32(0x4585a0) / 2) / 32; } }
    else if (!ai_target(me(), g_foe, x, y, &g_tx, &g_ty)) return 0; g_mx = x + (g_tx - x) * 2 / 5; g_my = y + (g_ty - y) * 2 / 5; ai_ground(&g_mx, &g_my); return 1;
}
static void call(int kind) {                          /* who comes along */
    int p, n = 0; char b[160]; g_in = g_out = 0; for (p = 0; p < 4; p++) if (ally(p)) { if (pact_shaky(p)) { sprintf(b, "%s does not follow your plans any more", pact_name(p)); say(b); g_out |= 1 << p; continue; } g_in |= 1 << p; n++; } if (!n) { g_kind = NOTHING; return; }
    g_kind = kind; g_since = M32(0x4585cc); g_told = 0; for (p = 0; p < 4; p++) if (g_in >> p & 1) ai_obey(p);
    if (kind == GATHER) sprintf(b, "Your allies gather for an attack on %s", pact_name(g_foe)); else if (kind == GO) sprintf(b, "To the attack on %s, all together", pact_name(g_foe)); else strcpy(b, "Your allies come to guard your base"); say(b); LOG("plan: %d for armies %x, target %d,%d, meeting at %d,%d", kind, g_in, g_tx, g_ty, g_mx, g_my);
}
static void end(const char *s) { g_kind = NOTHING; g_in = 0; say(s); }
void plan_do(int what, int q) {                       /* 1 open or close the page, 2 the enemy, 3 the place in view or his weak spot, 4 gather, 5 attack, 6 guard, 7 as they like */
    int x, y; if (what != 1 && war_send(TO_PLAN, what, q)) return; switch (what) {
    case 1: g_page = !g_page; g_word[0] = 0; if (g_netwar) { if (g_page && !foe(g_foe)) for (x = 0; x < 4; x++) if (foe(x)) { war_send(TO_PLAN, 2, x); break; } return; } if (!foe(g_foe)) for (g_foe = 0; g_foe < 4 && !foe(g_foe); g_foe++); return;
    case 2: if (foe(q)) { g_foe = q; if (g_kind == GATHER) { target(); call(GATHER); } } return;
    case 3: g_place = !g_place; if (g_kind == GATHER && foe(g_foe)) { target(); call(GATHER); } return;
    case 4: case 5: if (!plan_allies()) { say("You have no allies"); return; } if (!foe(g_foe)) { say("Choose an enemy first"); return; } if ((what == 4 || g_kind != GATHER) && !target()) { say("That enemy has no base left"); return; } call(what == 4 ? GATHER : GO); return;
    case 6: if (!plan_allies()) { say("You have no allies"); return; } if (!home(&x, &y)) { say("You have no base to guard"); return; } g_mx = g_tx = x; g_my = g_ty = y; ai_ground(&g_mx, &g_my); call(GUARD); return;
    case 7: if (g_kind) end("Your allies fight as they see fit again"); return; }
}
void plan_frame(void) {
    u32 t = M32(0x4585cc); int p, near_, all, n = 0, ready = 0, sum = 0; char b[160]; if (t == g_tick) return; g_tick = t; if (!g_kind || t % 20 != 13) return;
    for (p = 0; p < 4; p++) if (g_in >> p & 1) { if (!ally(p)) { g_in &= ~(1 << p); sprintf(b, "%s no longer takes part in the plan", pact_name(p)); say(b); continue; } ai_count(p, &near_, &all); n++; sum += all; ready += near_ * 100 >= all * MANY; }
    if (!g_in) { end("The plan is off: nobody is left to follow it"); return; } if (g_kind != GUARD && !foe(g_foe)) { end("The enemy of your plan is no enemy any more"); return; }
    if (g_kind == GATHER && !g_told && (ready == n || t - g_since > 1800)) { g_told = 1; sprintf(b, "Your allies are ready: %d attackers. Press %s, then Plan with allies, and give the word", sum, "A"); say(b); }
    if (g_kind == GATHER && t - g_since > 6000) end("Your allies are tired of waiting. The plan is off");
    if (g_kind == GO && (t - g_since > 3600 || (t - g_since > 200 && !g_place && ai_gone(g_tx, g_ty, g_foe)))) { if (t - g_since <= 3600 && ai_target(me(), g_foe, g_tx, g_ty, &g_tx, &g_ty)) { LOG("plan: next target %d,%d", g_tx, g_ty); g_since = t; for (p = 0; p < 4; p++) if (g_in >> p & 1) ai_obey(p); } else end("The planned attack is over"); }
    if (g_kind == GUARD && t - g_since > 3600) end("Your allies go back to their own war");
}
static void lost(int p) { char b[160]; if (g_kind != GO || !(g_in >> p & 1)) return; g_in &= ~(1 << p); sprintf(b, "%s is beaten back and leaves the attack", pact_name(p)); say(b); }
void plan_lost(int p) { int m, k; if (!g_netwar) { lost(p); return; } for (m = 0; m < 4; m++) if (war_man(m)) { k = war_as(m); lost(p); war_as(k); } }
void plan_mark(void) { if (g_kind == GATHER || g_kind == GUARD) lesson_mark(g_mx * 32 - 48, g_my * 32 - 48, 128); else if (g_kind == GO && (g_place || intel_knows(g_foe))) lesson_mark(g_tx * 32 - 16, g_ty * 32 - 16, 96); }
void plan_draw(int x, int y, int w, int click) {
    int p, at = x + 28, Y = y + 42, near_, all; char b[200]; const char *s; ui_text(x + 28, y + 16, 1, "Plan with allies"); s = g_kind == GATHER ? "They gather" : g_kind == GO ? "They attack" : g_kind == GUARD ? "They guard your base" : "No plan"; ui_text(x + w - 28 - ui_width(s), y + 16, g_kind ? 2 : 4, s);
    #define BUTTON(X, T, WHAT, Q) (ui_button(X, Y, ui_width(T) + 20, T) && click ? plan_do(WHAT, Q) : (void)0)
    ui_text(at, Y + 1, 3, "Enemy:"); at += ui_width("Enemy:") + 10; for (p = 0; p < 4; p++) if (foe(p)) { s = pact_name(p); if (p == g_foe) sprintf(b, "* %s", s); else strcpy(b, s); BUTTON(at, b, 2, p); at += ui_width(b) + 28; } Y += 28;
    ui_text(x + 28, Y + 1, 3, "Target:"); s = g_place ? "The place you look at" : "His most valuable building"; BUTTON(x + 38 + ui_width("Target:"), s, 3, 0); Y += 32;
    for (p = 0; p < 4; p++) if (ally(p)) { ui_text(x + 28, Y, 3, pact_name(p)); ai_count(p, &near_, &all); if (g_kind && g_in >> p & 1) sprintf(b, g_kind == GO ? "%d on the attack" : g_kind == GUARD ? "%d of %d beside you" : "%d of %d at the meeting point", g_kind == GO ? all : near_, all); else if (pact_shaky(p)) strcpy(b, "Does not trust you enough"); else sprintf(b, "%d attackers", all); ui_text(x + w - 28 - ui_width(b), Y, 4, b); Y += 18; } Y += 8;
    at = x + 28; BUTTON(at, "Gather", 4, 0); at += ui_width("Gather") + 28; BUTTON(at, "Attack now", 5, 0); at += ui_width("Attack now") + 28; BUTTON(at, "Guard my base", 6, 0); at += ui_width("Guard my base") + 28; if (g_kind) BUTTON(at, "Cancel", 7, 0); Y += 30;
    if (g_word[0]) ui_flow(x + 28, Y, w - 56, g_word); else ui_flow(x + 28, Y, w - 56, "Gather them first and attack together: bring your own troops to the marked place, then give the word."); Y += 42;
    s = pact_sharing() ? "Share LED and oil: On" : "Share LED and oil: Off"; if (ui_button(x + 28, Y, ui_width(s) + 20, s) && click) pact_do(7, 0); BUTTON(x + w - 48 - ui_width("Back"), "Back", 1, 0);
}
