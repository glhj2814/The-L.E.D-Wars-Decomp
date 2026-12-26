/* Going into debt, in War of Attrition. Wages an army cannot pay become a debt that grows by a tenth every minute. After two warnings its creditors come at every payday: first for vehicles, then
   for buildings as well, and each lowers the debt by half its price. Mercenaries who walk away for lack of pay are something else (hire.c): they are soldiers and leave on foot */
#include "settings.h"
#include "tutorial.h"
static int g_debt[4], g_late[4];                      /* LED; paydays in a row that ended with a debt */
static int me(void) { return (int)M32(0x4585b4); } static u32 U(int i) { return M32(0x4585f8) + i * 0x266; } static u32 B(int i) { return M32(0x4586b8) + i * 0x114; }
static int units(void) { return (int)M32(0x4585fc); } static int houses(void) { return (int)M32(0x4586bc); }
int on_foot(u32 u) { int k = (s16)M16(u + 0x264); return k == 2 || k == 11 || k == 12 || k == 16 || k == 19; }
static int vehicle(u32 u, int p) { int k = (s16)M16(u + 0x264); return !(M8(u + 0x21c) & 2) && !M16(M32(u + 0x1c) + 0x10) && (s16)M16(u + 0x212) == p && !on_foot(u) && k != 22 && k != 23 && !lead_kind(u) && !(M8(u + 0x210) & 1); }
static int stands(u32 b, int p) { return !(M8(b + 0xc8) & 2) && (s16)M16(b + 0x92) == p && (s16)M16(b + 0xf8) < 1; }
int debt_of(int p) { return g_debt[p & 3]; } void debt_new_map(void) { memset(g_debt, 0, sizeof g_debt); memset(g_late, 0, sizeof g_late); }
int debt_pay(int p) { int n = min(g_debt[p], pact_stock(p, 0)); if (n <= 0 || !pact_pay(p, n)) return 0; if ((g_debt[p] -= n) <= 0) g_debt[p] = g_late[p] = 0; LOG("debt: army %d pays back %d LED, %d are left", p, n, g_debt[p]); return n; }
static int take_vehicle(int p) {                      /* the dearest. Of those that do not fight, one of each kind is left */
    int i, k, same[64] = {0}, best = -1, top = 0; for (i = 0; i < units(); i++) if (vehicle(U(i), p) && (k = (s16)M16(U(i) + 0x264)) >= 0 && k < 64) same[k]++;
    for (i = 0; i < units(); i++) { u32 u = U(i); int c = max((s16)M16(u + 0x1dc), 1); if (!vehicle(u, p) || (k = (s16)M16(u + 0x264)) < 0 || k > 63 || ((s16)M16(u + 0x1ea) <= 0 && same[k] < 2) || c <= top) continue; top = c; best = i; }
    if (best < 0) return 0; g_debt[p] -= max(top / 2, 100); LOG("debt: the creditors of army %d take vehicle type %d for %d LED", p, (s16)M16(U(best) + 0x264), max(top / 2, 100)); game(0x43822c, U(best), 0, 0, 0); return 1;
}
static int take_house(int p) {                        /* the dearest of which there are two, and never one of the last four */
    static u32 note; int i, k, n = 0, same[64] = {0}, best = -1, top = 0; if (!note) note = galloc(32); for (i = 0; i < houses(); i++) if (stands(B(i), p) && (k = (s16)M16(B(i) + 0xde)) >= 0 && k < 64) { same[k]++; n++; } if (n < 5 || !note) return 0;
    for (i = 0; i < houses(); i++) { u32 b = B(i); int c = max((s16)M16(b + 0x6c), 1); if (!stands(b, p) || (k = (s16)M16(b + 0xde)) < 0 || k > 63 || same[k] < 2 || c <= top) continue; top = c; best = i; }
    if (best < 0) return 0; k = pact_stock(p, 0); memset(MEM(note), 0, 32); M16(note + 8) = (u16)best; M16(note + 12) = (u16)p; game(0x427a20, note, 0, 0, 0); k = pact_stock(p, 0) - k; if (k > 0) pact_pay(p, k); k = max(k, top / 2);     /* the game's own way to sell; the money goes to them */
    g_debt[p] -= k; LOG("debt: the creditors of army %d sell building type %d for %d LED", p, (s16)M16(B(best) + 0xde), k); return 1;
}
void debt_payday(int p, int owed) {                   /* once a minute, after the wages. owed: what could not be paid */
    char t[160]; int i, v = 0, h = 0; if (p < 0 || p > 3 || war_lesson()) return; if (g_debt[p]) g_debt[p] += g_debt[p] / 10; if (owed > 0) g_debt[p] += owed; if (!g_debt[p]) return; debt_pay(p);
    if (!g_debt[p]) { if (p == me()) notice("Your debts are paid"); return; } g_late[p]++; LOG("debt: army %d owes %d LED, payday %d", p, g_debt[p], g_late[p]);
    if (g_late[p] < 3) { if (p == me()) { sprintf(t, g_late[p] == 1 ? "Going into debt: you owe %d LED. In two minutes your creditors come for vehicles and buildings" : "You still owe %d LED. In one minute your creditors take vehicles, and then buildings", g_debt[p]); notice(t); } return; }
    for (i = 0; i < min(g_late[p] - 2, 3) && g_debt[p] > 0; i++) v += take_vehicle(p); if (g_debt[p] > 0 && (g_late[p] > 3 || !v)) h = take_house(p); if (g_debt[p] <= 0) g_debt[p] = g_late[p] = 0;
    if (p != me()) return; if (!v && !h) sprintf(t, "Your creditors find nothing more to take. You owe %d LED", g_debt[p]); else { sprintf(t, "Debt: your creditors take %d vehicle%s", v, v == 1 ? "" : "s"); if (h) strcat(t, " and sell a building"); if (!v) strcpy(t, "Debt: your creditors sell one of your buildings"); if (g_debt[p]) sprintf(t + strlen(t), ". You still owe %d LED", g_debt[p]); else strcat(t, ". You are free of debt"); } notice(t);
}
