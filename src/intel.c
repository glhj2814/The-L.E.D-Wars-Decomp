/* What an army knows about the others in War of Attrition. The minimap shows an enemy only after a spy has reported on him: his units as long as the report is fresh, his buildings
   for good (building +0x56 holds 0x4900 | one bit for each army that knows it, so saved games keep that). A spy also brings home what the army he visits knows about others.
   Every spy has a reason of his own to do this work, and for enough money he can be bought by another side: by the player on the page of reports, by a rich computer army now and then. */
#include "settings.h"
#include "tutorial.h"
#include "people.h"
#define FRESH 3600                                    /* ticks: three minutes */
#define KNOWN 0x4900
#define AGENT 12
enum { MONEY, FAME, REVENGE, DUTY };
static const char *const g_motive[4] = {"money", "fame", "revenge", "his country"}; static const int g_cost[4] = {6000, 9000, 7000, 16000};
static u32 g_until[4][4], g_tick; static int g_page, g_was; static char g_word[160];
static int me(void) { return (int)M32(0x4585b4); } static int units(void) { return (int)M32(0x4585fc); } static u32 U(int i) { return M32(0x4585f8) + i * 0x266; }
static int houses(void) { return (int)M32(0x4586bc); } static u32 B(int i) { return M32(0x4586b8) + i * 0x114; }
static int lives(u32 u) { return !(M8(u + 0x21c) & 2) && !M16(M32(u + 0x1c) + 0x10); } static int own(u32 u) { return (s16)M16(u + 0x212); } static int kind(u32 u) { return (s16)M16(u + 0x264); }
static int stands(u32 b) { return !(M8(b + 0xc8) & 2); } static int owner(u32 b) { return (s16)M16(b + 0x92); }
static int mask(u32 b) { u16 v = M16(b + 0x56); return (v & 0xff00) == KNOWN ? v & 15 : 0; }
static int plays(int p) { return p >= 0 && p < 4 && M16(0x477288 + p * 0x8e + 0x8c) && pact_size(p) > 0; }
static int fresh(int p, int q) { return M32(0x4585cc) < g_until[p][q]; }
static int ours(int p) { return !large_on() || p < 0 || (p & 3) == me() || (p < 4 && pact_side(p) == 1); }
int intel_sees(int p) { return ours(p) ? 1 : fresh(me(), p & 3) ? 2 : 0; }                  /* units of army p on the minimap: 0 no, 1 where the land is explored, 2 everywhere */
int intel_house(u32 b) { return ours(owner(b)) ? 1 : mask(b) >> me() & 1 ? 2 : 0; }
void intel_show(u32 b, int p) { M16(b + 0x56) = (u16)(KNOWN | mask(b) | 1 << p); M32(0x458868) = 1; }     /* found by scouts */
int intel_knows(int p) { return ours(p) || fresh(me(), p & 3); }
void intel_new_map(void) { memset(g_until, 0, sizeof g_until); g_page = g_was = 0; g_tick = 0; g_word[0] = 0; }
static void again(void) { M32(0x458868) = 1; }        /* the game draws the minimap afresh */
static void learn(int p, int q, u32 until) { int i; if (until > g_until[p][q]) g_until[p][q] = until; for (i = 0; i < houses(); i++) if (stands(B(i)) && owner(B(i)) == q) M16(B(i) + 0x56) = (u16)(KNOWN | mask(B(i)) | 1 << p); if (p == me()) again(); }
static int copy(int p, int q) {                       /* army p gets everything that army q knows about others; how many armies that is */
    int r, i, n = 0; for (r = 0; r < 4; r++) if (r != p && r != q && plays(r) && fresh(q, r) && g_until[q][r] > g_until[p][r]) { g_until[p][r] = g_until[q][r]; n++; }
    for (i = 0; i < houses(); i++) if (stands(B(i)) && mask(B(i)) >> q & 1 && owner(B(i)) != p) M16(B(i) + 0x56) = (u16)(KNOWN | mask(B(i)) | 1 << p); if (p == me()) again(); return n;
}
/* ---- a report ---- */
static const char *where(u32 b) { static const char *const n[9] = {"north-west", "north", "north-east", "west", "middle", "east", "south-west", "south", "south-east"}; int x = (s16)M16(b + 0xc4) / 32 * 3 / max((int)M32(0x4585d4), 1), y = (s16)M16(b + 0xc6) / 32 * 3 / max((int)M32(0x4585d8), 1); return n[min(max(y, 0), 2) * 3 + min(max(x, 0), 2)]; }
static u32 weak_house(int q) { int i, k, best = 1 << 30; u32 r = 0; for (i = 0; i < houses(); i++) { u32 b = B(i); int n = 0, t = (s16)M16(b + 0xde); if (!stands(b) || owner(b) != q || t == 11 || t == 12 || t == 13 || t == 15 || t == 16) continue;
    for (k = 0; k < units(); k++) { u32 u = U(k); if (own(u) == q && lives(u) && (s16)M16(u + 0x1ea) > 0 && abs((s16)M16(u + 0x222) - (s16)M16(b + 0xc4)) < 320 && abs((s16)M16(u + 0x224) - (s16)M16(b + 0xc6)) < 320) n++; } if (n < best) { best = n; r = b; } } return r; }
static void parts(int q, int *men, int *rest, int *mood) { int i, n = 0, s = 0; *men = *rest = 0; for (i = 0; i < units(); i++) { u32 u = U(i); if (own(u) != q || !lives(u)) continue; n++; s += hire_loyal(u); switch (kind(u)) { case 2: case 11: case 12: case 16: case 19: case 20: case 22: case 23: ++*men; break; default: ++*rest; } } *mood = n ? s / n : 100; }
static void weak(int q, char *o) {                    /* its weaknesses, two at the most */
    int i, men, rest, mood, hurt = 0, all = 0, power = 0, n = 0; const char *s[8]; char h[33]; u32 b; parts(q, &men, &rest, &mood);
    for (i = 0; i < houses(); i++) if (stands(B(i)) && owner(B(i)) == q) { all++; hurt += M16(B(i) + 0x64) * 2 < M16(B(i) + 0x66); power += (s16)M16(B(i) + 0xde) == 1; }
    if (pact_stock(q, 0) < 2000) s[n++] = "hardly any LED"; if (mood < 45) s[n++] = "disloyal soldiers"; if (rest * 4 < men) s[n++] = "few vehicles"; if (all && power < 2) s[n++] = power ? "a single power plant" : "no power plant"; if (hurt * 3 > all) s[n++] = "damaged buildings"; if (pact_stock(q, 3) < 400) s[n++] = "hardly any oil"; if (!all) s[n++] = "no base";
    if (!n && pact_size(q) < pact_size(me())) s[n++] = "smaller than your army"; if (!n && pact_stock(q, 0) < pact_stock(me(), 0)) s[n++] = "poorer than you"; if (!n) s[n++] = men > rest ? "slow, mostly on foot" : "few soldiers on foot"; strcpy(o, "Weak: "); for (i = 0; i < min(n, 2); i++) { if (i) strcat(o, ", "); strcat(o, s[i]); }
    if ((b = weak_house(q)) != 0) { memcpy(h, MEM(b), 32); h[32] = 0; sprintf(o + strlen(o), ". Least guarded: %s, %s", h, where(b)); }
}
static int foe(int q) { return plays(q) && !ours(q); }
static int weakest(int *all) { int q, best = -1; *all = 1; for (q = 0; q < 4; q++) if (foe(q)) { if (!fresh(me(), q)) *all = 0; else if (best < 0 || pact_size(q) < pact_size(best)) best = q; } return best; }
static void news(int q, int n) { char b[200], w[160]; weak(q, w); sprintf(b, "Report on %s: %d LED, %d oil. %s", pact_name(q), pact_stock(q, 0), pact_stock(q, 3), n ? "It knew more. Press A" : "Press A"); pact_news(b); LOG("intel: %s | %s", b, w); }
void intel_report(int p, int q) { int n; if (!plays(q)) return; learn(p, q, M32(0x4585cc) + FRESH); n = copy(p, q); LOG("intel: army %d has a report on army %d, and %d that it held", p, q, n); if (p == me()) news(q, n); }     /* a spy has arrived */
int intel_steal(int p, int q) { int n = copy(p, q); if (n) LOG("intel: army %d steals %d reports from army %d", p, n, q); return n; }
void intel_stay(u32 u, int q) {                       /* every five seconds: a spy who stays near a building of army q keeps the report fresh */
    int i; for (i = 0; i < houses(); i++) if (stands(B(i)) && owner(B(i)) == q && abs((s16)M16(B(i) + 0xc4) - (s16)M16(u + 0x222)) < 480 && abs((s16)M16(B(i) + 0xc6) - (s16)M16(u + 0x224)) < 480) { if (fresh(own(u), q)) learn(own(u), q, M32(0x4585cc) + FRESH); return; }
}
/* ---- spies who sell themselves ---- */
static int motive(u32 u) { return M16(M32(u + 0x1c) + 0x26) * 7 / 3 & 3; }
static int hates(u32 u) { int r = (M16(M32(u + 0x1c) + 0x26) >> 2) & 3; return r == (own(u) & 3) ? (r + 1) & 3 : r; }     /* revenge: on this army; he never works for it */
int intel_price(u32 u, int p) { int m = motive(u); return m == REVENGE && hates(u) == p ? 0 : g_cost[m]; }     /* 0: not for any money */
void intel_motive(u32 u, char *o) { int m = motive(u); if (m == REVENGE) sprintf(o, "He wants revenge on %s. Others can buy him for %d LED.", pact_name(hates(u)), g_cost[m]); else sprintf(o, "He works for %s. An enemy can buy him for %d LED.", m == DUTY && army_company(own(u)) ? "his company" : m == DUTY && army_band(own(u)) ? "his band" : g_motive[m], g_cost[m]); }
static u32 seller(int q, int p, int *c) { int i, k; u32 r = 0; *c = 0; for (i = 0; i < units(); i++) if (kind(U(i)) == AGENT && own(U(i)) == q && lives(U(i)) && spy_role(U(i)) == 2 && (k = intel_price(U(i), p)) > 0 && (!r || k < *c)) { r = U(i); *c = k; } return r; }     /* the cheapest spy of army q that army p can buy */
static int buy(int p, int q) {                        /* he goes over with all that he and his army know; 1: done */
    int c; u32 u = seller(q, p, &c); char b[200]; if (!u || !pact_pay(p, c)) return 0; learn(p, q, M32(0x4585cc) + FRESH); copy(p, q); spy_over(u, p); war_hurt(q, p, 40); LOG("intel: army %d buys a spy of army %d for %d LED", p, q, c);
    if (p == me()) { sprintf(b, "The spy of %s works for you now and has told you all he knows", pact_name(q)); pact_news(b); } else if (q == me()) { sprintf(b, "Your spy has sold you out to %s for %d LED", pact_name(p), c); pact_news(b); } return 1;
}
void intel_frame(void) {
    u32 t = M32(0x4585cc); int q, on = 0, p, c; if (t == g_tick) return; g_tick = t; if (!large_on()) return; for (q = 0; q < 4; q++) on |= fresh(me(), q) << q; if (on != g_was) { g_was = on; again(); }
    if (t % 600 == 350 && t > 2400) { p = (int)(t / 600 % 4); if (plays(p) && !war_man(p) && !army_rebel(p)) for (q = 0; q < 4; q++) if (q != p && spy_enemy(p, q) && seller(q, p, &c) && pact_stock(p, 0) > c * 2 + 4000 && !war_any(3)) { buy(p, q); break; } }     /* a rich army, now and then */
}
/* ---- the page in the panel of alliances ---- */
int intel_page(void) { return g_page; }
static int rows(void) { int q, n = 0; for (q = 0; q < 4; q++) n += foe(q); return n; }
int intel_height(void) { int q, h = 116; for (q = 0; q < 4; q++) if (foe(q)) h += fresh(me(), q) ? 98 : 46; return h; }
void intel_do(int what, int q) {                      /* 1 open or close, 2 buy the spy of army q, 3 show its weakest spot; for test scripts: 4 a report on it (10 + q: army q gets reports on all), 5 it buys the player's spy */
    u32 b; int c; if (what == 1) { g_page = !g_page; g_word[0] = 0; return; } if (what == 4 && q > 9 && getenv("LEDWARS_SCRIPT")) { for (c = 0; c < 4; c++) if (c != q - 10) intel_report(q - 10, c); return; } if (!plays(q)) return; if ((what == 2 && war_send(TO_INTEL, 2, q)) || (g_netwar && what > 3)) return;
    if (what == 2) { if (!seller(q, me(), &c)) sprintf(g_word, "%s has no spy who would come to you", pact_name(q)); else if (!buy(me(), q)) sprintf(g_word, "He asks for %d LED. You cannot pay that", c); else sprintf(g_word, "He is yours for %d LED. He told you all he knows", c); }
    if (what == 3 && (b = weak_house(q)) != 0) { M32(0x45872c) = max((s16)M16(b + 0xc4) - (int)M32(0x45859c) / 2, 0); M32(0x458730) = max((s16)M16(b + 0xc6) - (int)M32(0x4585a0) / 2, 0); M32(0x45873c) = 1; ui_look((int)M32(0x45872c), (int)M32(0x458730)); g_page = 0; pact_toggle(); }
    if (getenv("LEDWARS_SCRIPT")) { if (what == 4) intel_report(me(), q); if (what == 5) { M32(0x477288 + q * 0x8e + 0x40) = 90000; LOG("intel: test, army %d buys: %d", q, buy(q, me())); } }
}
void intel_draw(int x, int y, int w, int h, int click) {
    int q, Y = y + 40, at, hit = 0, who = 0, men, rest, mood, c, all; char b[240]; ui_text(x + 28, y + 16, 1, "Spy reports"); q = weakest(&all); if (q >= 0) { sprintf(b, all ? "Weakest enemy: %s" : "Weakest we know of: %s", pact_name(q)); ui_text(x + w - 28 - ui_width(b), y + 16, 2, b); }
    for (q = 0; q < 4; q++) if (foe(q)) { int f = fresh(me(), q); u32 s = seller(q, me(), &c); ui_colours(x + 28, Y, 0x49303c + 16 * q); ui_text(x + 60, Y, 3, pact_name(q)); at = 0;
        if (f) { int age = max((int)(M32(0x4585cc) + FRESH - g_until[me()][q]), 0) / 20; if (age < 8) strcpy(b, "Up to date"); else sprintf(b, "%d s old", age); } else strcpy(b, "No report"); ui_text(x + w - 28 - ui_width(b), Y, f ? 2 : 4, b); Y += 18;
        if (f) { parts(q, &men, &rest, &mood); sprintf(b, "%d LED, %d oil. %d on foot, %d vehicles, %d buildings", pact_stock(q, 0), pact_stock(q, 3), men, rest, pact_houses(q)); ui_text(x + 60, Y, 3, b); Y += 17; weak(q, b); ui_flow(x + 60, Y, w - 88, b); Y += 35; if (ui_button(x + 60, Y, ui_width("Show weak spot") + 20, "Show weak spot")) { hit = 3; who = q; } at = ui_width("Show weak spot") + 28; }
        if (s) { sprintf(b, "Buy its spy: %d LED", c); if (ui_button(x + 60 + at, Y, ui_width(b) + 20, b)) { hit = 2; who = q; } } else if (!f) ui_text(x + 60, Y, 4, "Send a spy with the mission Report"); Y += 28; }
    if (g_word[0]) ui_flow(x + 28, Y + 2, w - 56, g_word); else ui_flow(x + 28, Y + 2, w - 56, "The minimap shows an enemy once a spy has reported on him. A report lasts three minutes, or as long as the spy stays there."); if (ui_button(x + w - 28 - ui_width("Back") - 20, y + h - 40, ui_width("Back") + 20, "Back")) hit = 1; if (hit && click) intel_do(hit, who);
}
