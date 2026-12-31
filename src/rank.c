/* Ranks in War of Attrition. Who survives and wins fights can be promoted: a quarter tougher and a quarter more damage with each rank, for less than a mercenary costs.
   Soldiers have the ranks of an army. The crews of vehicles, aircraft and ships have their own, and each branch learns something besides (crew): crews on the ground and in turrets
   load 15% faster with each rank, pilots take 10% less harm, ships shoot one cell further. The best crews repair their vehicle themselves while nobody has hit it for ten seconds.
   Hired mercenaries promote themselves, and the better they do the dearer the next ones get. The rank stands in bytes of UnitExtra that the game does not use. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#define MAXU 4096
void sign_flag(int player, int x, int y, int front);              /* sign.c */
#define RANKS 3
static const char *const g_rank[RANKS + 1] = {"Private", "Corporal", "Sergeant", "Captain"}; static const u8 g_need[RANKS] = {2, 5, 10};     /* units destroyed */
enum { FOOT, GROUND, AIR, SEA };
static const char *const g_crew[4][RANKS + 1] = {{0}, {"New crew", "Trained crew", "Veteran crew", "Ace crew"}, {"New pilot", "Wingman", "Flight leader", "Flying ace"}, {"New crew", "Able crew", "Battle crew", "Flagship"}};
static const char *const g_gain[4] = {"Tougher, and hits harder", "Tougher, hits harder, loads faster", "Tougher, hits harder, harder to hit", "Tougher, hits harder, shoots further"};
static struct { s16 x, y; u8 rank, merc, role, tech, zeal, who, front; s8 back; } g_mark[256]; static int g_marks; static u32 g_tick, g_told;
static int me(void) { return (int)M32(0x4585b4); } static int units(void) { return min((int)M32(0x4585fc), MAXU); } static u32 U(int i) { return M32(0x4585f8) + i * 0x266; } static int own(u32 u) { return (s16)M16(u + 0x212); }
static int lives(u32 u) { return !(M8(u + 0x21c) & 2) && !M16(M32(u + 0x1c) + 0x10); }
static int branch(u32 u) { int k = (s16)M16(u + 0x264), f = M8(u + 0x210); return k == 2 || k == 11 || k == 12 || k == 16 || k == 19 ? FOOT : f & 1 ? AIR : f & 2 ? SEA : GROUND; }
int rank_crew(u32 u) { return branch(u) != FOOT; }
const char *rank_name(u32 u, int r) { int b = branch(u); return b ? g_crew[b][r & 3] : g_rank[r & 3]; }
int rank_of(u32 u) { u16 r = M16(M32(u + 0x1c) + 0x40); return (r & 0xff00) == 0x5200 ? r & 3 : 0; }     /* the bits above it: kill.c */
static void crew(u32 u);
void rank_set(u32 u, int r) { int s = rnd_step(u, 0), t = rnd_step(u, 1), d = r - rank_of(u); { u16 o = M16(M32(u + 0x1c) + 0x40); M16(M32(u + 0x1c) + 0x40) = (u16)(0x5200 | r | ((o & 0xff00) == 0x5200 ? o & 0xfc : 0)); } if (d > 0) rnd_raise(u, s + d, t + d);
    for (d = 0; d < 5; d++) M16(u + 0x1dc + 2 * d) = (u16)((s16)M16(M32(0x4585f0) + (s16)M16(u + 0x264) * 0x266 + 0x1dc + 2 * d) * (4 + r) / 4); crew(u); }     /* its own price goes up a quarter: repairs, bribes and its wreck are dearer */
int rank_dodge(u32 u) { return branch(u) == AIR ? 10 * rank_of(u) : 0; }     /* per cent less harm */
static void crew(u32 u) {                             /* always counted from its type, so it can be done again and again */
    u32 t = M32(0x4585f0) + (s16)M16(u + 0x264) * 0x266; int r = rank_of(u), b = branch(u); if (b == GROUND) M16(u + 0x23c) = (u16)max((s16)M16(t + 0x23c) * (20 - 3 * r) / 20, 1); else if (b == SEA) M16(u + 0x1ec) = (u16)((s16)M16(t + 0x1ec) + ((s16)M16(t + 0x1ea) > 0 ? r : 0));
}
static int kills(u32 u) { return (s16)M16(M32(u + 0x1c) + 0x20); }
static int ready(u32 u) { int r = rank_of(u); return lives(u) && !assassin(u) && !lead_kind(u) && (s16)M16(u + 0x1ea) > 0 && r < RANKS && kills(u) >= g_need[r]; }
int rank_ready(u32 u) { return ready(u) && !spy_is_hired(u); }
static int price(u32 u) { return (50 + max((s16)M16(M32(0x4585f0) + (s16)M16(u + 0x264) * 0x266 + 0x1dc), 0) / 10) * (rank_of(u) + 1); }
static int promote(u32 u, int p, int pay) { int c = price(u), r = rank_of(u) + 1; char n[17]; if (pay && !pact_pay(p, c)) return 0; rank_set(u, r); memcpy(n, MEM(u), 16); n[16] = 0; LOG("rank: %s of army %d becomes %s after %d kills%s", n, p, rank_name(u, r), kills(u), pay ? "" : ", a mercenary"); return c; }
static int selected(int i) { u32 u = U(i); if (!lives(u) || own(u) != me()) return 0; return M32(0x458604) == 2 ? M16(u + 0x236) >> me() & 1 : (int)M32(0x458608) == i; }
void rank_do(int everybody) {                         /* the button: those selected, or all */
    int i, n = 0, c = 0, k; char b[120]; if (war_send(TO_RANK, everybody, 0)) return; for (i = 0; i < units(); i++) if (own(U(i)) == me() && ready(U(i)) && !spy_is_hired(U(i)) && (everybody || selected(i)) && (k = promote(U(i), me(), 1)) != 0) { n++; c += k; } if (n) sprintf(b, "%d promoted for %d LED", n, c); else strcpy(b, "Nobody to promote, or not enough LED"); notice(b);
}
int rank_waiting(int p, int *sum) { int i, n = 0; *sum = 0; for (i = 0; i < units(); i++) if (own(U(i)) == p && ready(U(i)) && !spy_is_hired(U(i))) { n++; *sum += price(U(i)); } return n; }
void rank_frame(void) {
    u32 tick = M32(0x4585cc); if (large_on()) assassin_frame(); lead_frame(); duty_frame(); int i, n, c, p; char b[120]; if (tick == g_tick) return; if (tick < g_tick) g_told = 0; g_tick = tick;
    for (i = 0; i < units(); i++) if (M8(U(i) + 0x21c) & 2) { u32 x = M32(U(i) + 0x1c); M32(x + 0x40) = M32(x + 0x44) = M32(x + 0x48) = 0; }     /* the next unit in this place starts as a private */
    if (tick % 20 == 7 && large_on()) { static s16 hp[MAXU]; static u32 hit[MAXU]; unit_homes(); for (i = 0; i < units(); i++) { u32 u = U(i); s16 h = (s16)M16(u + 0x1e6); if (h < hp[i] || hit[i] > tick) hit[i] = tick; if (lives(u) && rank_of(u) && branch(u)) { crew(u); if (rank_of(u) == RANKS && !tower(u) && h > 0 && h < (s16)M16(u + 0x1e8) && tick - hit[i] >= 200 && tick % 80 < 20) M16(u + 0x1e6) = (u16)++h; } hp[i] = h; } }
    if (tick % 20 == 7) for (i = 0; i < units(); i++) if (spy_is_hired(U(i)) && ready(U(i))) promote(U(i), own(U(i)), 0);
    if (tick % 300 == 250) { p = (int)(tick / 300 % 4); if (war_cpu(p)) for (n = i = 0; i < units() && n < 8 && pact_stock(p, 0) > 5000; i++) if (own(U(i)) == p && ready(U(i)) && !spy_is_hired(U(i)) && promote(U(i), p, 1)) n++; }     /* the computer's armies */
    if (tick % 200 == 170 && (!g_told || tick - g_told > 2400) && (n = rank_waiting(me(), &c)) != 0) { g_told = tick; if (n == 1) strcpy(b, "One of your units has earned a promotion. Press A, or select it"); else sprintf(b, "%d of your units have earned a promotion. Press A, or select them", n); notice(b); }
}
void rank_draw(int on) {                              /* where the units are drawn in this frame, for the chevrons */
    int i, r; if (!on) return; fort_note(); g_marks = 0; if (!large_on()) return; for (i = 0; i < units() && g_marks < 256; i++) { u32 u = U(i); int x, y, role, tech = 0, z, foe; if (M8(u + 0x21c) & 2) continue; role = spy_icon(u); if (assassin(u) && lives(u) && (own(u) == me() || M8(M32(0x4585ec) + (s16)M16(u + 0x224) / 32 * (int)M32(0x4585d4) + (s16)M16(u + 0x222) / 32))) role = in_bloodlust(u) ? 7 : 6; if (lead_kind(u) && lives(u) && (own(u) == me() || M8(M32(0x4585ec) + (s16)M16(u + 0x224) / 32 * (int)M32(0x4585d4) + (s16)M16(u + 0x222) / 32))) role = 9; r = rank_of(u); z = hire_zealot(u) ? faith_lost(own(u)) ? 2 : blessed(u) ? 3 : 1 : 0; foe = own(u) != me() && (own(u) > 3 || pact_side(own(u)) != 1); if (foe && z && !M8(M32(0x4585ec) + (s16)M16(u + 0x224) / 32 * (int)M32(0x4585d4) + (s16)M16(u + 0x222) / 32)) z = 0; if (!role && ((foe && !z) || !lives(u) || !(r | (tech = tower(u) ? tower_level(u, 1) : rnd_shine(u)) | z))) continue; if (foe) r = tech = 0;     /* an enemy shows only his zealots */ if (role) r = 0; x = (s16)M16(u + 0x222) - (int)M32(0x458484); y = (s16)M16(u + 0x224) - (int)M32(0x458488) - (s16)M16(u + 0x25e); if (x < -24 || y < 0 || x > g_w - 8 || y > (role == 9 ? 500 : 470)) continue; g_mark[g_marks].who = (u8)own(u); g_mark[g_marks].front = (int)M32(0x458610 + 8 * (M16(u + 0x22a) & 7)) > 0; g_mark[g_marks].back = (s8)(-3 * (int)M32(0x45860c + 8 * (M16(u + 0x22a) & 7)));     /* the flag of a leader stands behind him, wherever he looks */
        g_mark[g_marks].x = (s16)x; g_mark[g_marks].y = (s16)y; g_mark[g_marks].role = (u8)role; g_mark[g_marks].tech = (u8)min(tech, 3); g_mark[g_marks].zeal = (u8)z; g_mark[g_marks].merc = (spy_is_hired(u) || band_elite(u)) | (rank_crew(u) ? 2 : 0); g_mark[g_marks++].rank = (u8)r; }
}
void rank_marks(void) { int i; fort_badges(); for (i = 0; i < g_marks; i++) if (g_mark[i].role == 9) { sign_flag(g_mark[i].who, g_mark[i].x + 15 + g_mark[i].back, g_mark[i].y + 11, g_mark[i].front); if (g_mark[i].y <= 466) ui_role(g_mark[i].x + 21, g_mark[i].y + 1, 9); } else if (g_mark[i].role) ui_role(g_mark[i].x + 21, g_mark[i].y - 4, g_mark[i].role); else { int Y = g_mark[i].y - 4; if (g_mark[i].zeal == 3) { ui_role(g_mark[i].x + 21, Y, 8); Y += 14; } else if (g_mark[i].zeal) { ui_flame(g_mark[i].x + 21, Y, g_mark[i].zeal == 1); Y += 14; } if (g_mark[i].rank) { ui_badge(g_mark[i].x + 21, Y, g_mark[i].rank, g_mark[i].merc); Y += 14; } if (g_mark[i].tech) ui_tech(g_mark[i].x + 21, Y, g_mark[i].tech); } }     /* the badges, before any panel */
void rank_panel(void) {   if (large_on()) assassin_panel();                               /* chevrons, and the button while somebody selected can be promoted */
    static int was, began; int held = M32(0x48823c) & 1, i, n = 0, one = -1, sum = 0, w = 340, h, x = (g_w - w) / 2, y = 30, over, on; char b[120], s[60];
    for (i = 0; i < units(); i++) if (selected(i) && ready(U(i)) && !spy_is_hired(U(i))) { n++; one = i; sum += price(U(i)); } if (!n || (s16)M16(U(one) + 0x264) == 12 || (n == 1 && assassin_ready(U(one)))) { was = held; return; }
    h = n == 1 && !tower(U(one)) ? 82 : 64; y = ui_mid(n == 1 && tower(U(one)) ? 70 + 118 : h); over = ui_begin(x, y, w, h); if (!was) began = held ? over : 1; was = held; if (n == 1) sprintf(b, "%s with %d kills", rank_name(U(one), rank_of(U(one))), kills(U(one))); else sprintf(b, "%d units have earned a promotion", n); ui_text(x + 28, y + 12, 1, b);
    if (n == 1) { sprintf(s, "Promote to %s: %d LED", rank_name(U(one), rank_of(U(one)) + 1), sum); if (h > 64) ui_text(x + 28, y + h - 20, 4, rank_of(U(one)) == RANKS - 1 && branch(U(one)) ? "Tougher, hits harder, and repairs itself" : g_gain[branch(U(one))]); } else sprintf(s, "Promote them: %d LED", sum); on = ui_button(x + 28, y + 36, ui_width(s) + 20, s); ui_end(); if (M32(0x48822c) && over) { if (M32(0x48822c) == 1 && on && began) rank_do(0); M32(0x48822c) = 0; }
}
