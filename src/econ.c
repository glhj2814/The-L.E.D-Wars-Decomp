/* The economies of War of Attrition. LED from the fields is the same for everybody; what an army gets on top of it, and what large or small stocks cost, follows from how it is organised.
   Five models, taken from economics and not from any real country:
     MARKET   companies: capital earns interest, whoever drives a rival out takes over his customers, and "drive" (0 to 10, raised by ruthless acts, lost with time) raises the profit of
              every load. Prices follow supply and demand, and nobody helps who fails.
     SPOILS   mercenaries: they live on what they destroy, the more the harder they drive. No enemy, no income.
     PLANNED  countries: every working harvester, refinery and building brings a fixed ration, low stocks get support, and a part of every loss is replaced. Large stocks cost overhead,
              and loot brings nothing.
     GIFTS    zealots: every follower gives, the more the stronger the faith; when it is lost, hardly anything.
     SHADOW   rebels: supporters, scrap from every battlefield they stand on, and a cut of the richest enemy's stores.
   A state company has a share of the first and the rest of the third. Drive, prices and the figures of the last minute are not kept in a saved game: they build up again.
   The second half decides what the computer's armies spend: the original builds half as much again as the strongest rival has, of everything, until nobody has a crate of LED left. */
#include "settings.h"
#include "tutorial.h"
#include <math.h>
enum { MARKET, SPOILS, PLANNED, GIFTS, SHADOW, MODELS };
enum { FIELDS, INTEREST, TAKEN, RATIONS, SUPPORT, REPLACED, GIVEN, SCRAP, CUT, OVERHEAD, SOURCES };
#define MOST_DRIVE 10.f
static const char *const g_model[MODELS] = {"Market economy", "Spoils of war", "Supply plan", "Economy of gifts", "Shadow economy"};
static const char *const g_what[MODELS] = {
    "Capital earns interest and rivals who fall leave you their customers. Ruthless acts raise your drive, and drive your profit. Prices go up and down, and nobody helps you when you fail.",
    "You live on what you destroy. Every kill brings loot, more of it the harder you drive. Without an enemy there is only the harvest.",
    "Every harvester, refinery and building brings a fixed ration each minute. Low stocks get support, and a part of each loss is replaced. Large stocks cost overhead, and loot brings nothing.",
    "Every follower gives what he can, and faith makes them generous. When the faith is gone, so are the gifts.",
    "Supporters bring a little each minute, every battlefield brings scrap, and a cut of your richest enemy's stores finds its way to you."};
static const char *const g_source[SOURCES] = {"Price and drive, on the harvest", "Interest", "Loot and new customers", "Rations", "Low-stock support", "Losses replaced", "Gifts", "Scrap", "Cut from the enemy's stores", "Overhead"};
static float g_drive[4]; static int g_now[4][SOURCES], g_last[4][SOURCES], g_yield[4], g_was[4], g_price = 100, g_page, g_told; static u16 g_seen[4]; static u32 g_tick, g_supply, g_usual;

static int me(void) { return (int)M32(0x4585b4); } static u32 T(int k); static void recruits(int p); int spy_place(int type, int p, int x, int y); int band_camp(int p, int *x, int *y);
static int units(void) { return (int)M32(0x4585fc); } static int houses(void) { return (int)M32(0x4586bc); }
static u32 U(int i) { return M32(0x4585f8) + i * 0x266; } static u32 B(int i) { return M32(0x4586b8) + i * 0x114; }
static u32 REC(int p) { return 0x477288 + p * 0x8e; }
static int own(u32 u) { return (s16)M16(u + 0x212); } static int kind(u32 u) { return (s16)M16(u + 0x264); }
static int lives(u32 u) { return !(M8(u + 0x21c) & 2); } static int stands(u32 b) { return !(M8(b + 0xc8) & 2) && (s16)M16(b + 0xf8) < 1; }
static int plays(int p) { return p >= 0 && p < 4 && M16(REC(p) + 0x8c) && pact_size(p) > 0; }
static int thinks(int p) { return p != me() || M32(REC(p)) == 1; }                  /* the computer decides for him */
static int off(void) { static int v = -1; if (v < 0) v = getenv("LEDWARS_SCRIPT") && getenv("LEDWARS_NOECON"); return v || war_even() || war_lesson(); }     /* test wars without any of it */

int econ_model(int p) { return army_rebel(p) ? SHADOW : army_zealot(p) ? GIFTS : army_band(p) ? SPOILS : army_company(p) ? MARKET : PLANNED; }
static int share(int p, int m) { int k = army_mix(p); if (k && !army_rebel(p)) return m == MARKET ? k : m == PLANNED ? 100 - k : 0; return econ_model(p) == m ? 100 : 0; }     /* per cent */
float econ_drive(int p) { return p >= 0 && p < 4 ? g_drive[p] : 0; }
static void book(int p, int what, int n) { if (n > 0 && what != FIELDS && dipl_embargo(p)) n = n * 3 / 5;            /* LED comes in, or goes out when n < 0 */
    if (!n) return; if (n < 0) { n = -min(-n, pact_stock(p, 0)); if (!n || !pact_pay(p, -n)) return; } else pact_pay(p, -n);
    g_now[p][what] += n;
}
static void push(int p, float n) { int s = share(p, MARKET) + share(p, SPOILS); if (s) g_drive[p] = min(max(g_drive[p] + n * s / 100, 0), MOST_DRIVE); }
void econ_ruthless(int p, int n) { if (p >= 0 && p < 4 && large_on() && !off()) push(p, (float)n); }      /* robbery, blackmail, a friend sold */

/* A unit of army q falls to army p. worth: what it has cost in LED, oil and the rest */
void econ_kill(int p, int q, u32 u, int worth) {
    int i, r, x = (s16)M16(u + 0x222), y = (s16)M16(u + 0x224), work = kind(u) == 5 || kind(u) == 4 || kind(u) == 20; if (!large_on() || off() || worth <= 0) return;
    if (p >= 0 && p < 4 && p != q) {
        int d = (int)(g_drive[p] * 10); push(p, work ? 1.f : .12f);
        if (share(p, SPOILS)) book(p, TAKEN, worth * (37 + d * 2 / 10) / 100);
        if (work && share(p, MARKET)) book(p, TAKEN, worth * (20 + d * 2 / 10) / 100 * share(p, MARKET) / 100);
    }
    if (q >= 0 && q < 4 && share(q, PLANNED)) book(q, REPLACED, worth * (work ? 25 : 4) / 100 * share(q, PLANNED) / 100);
    for (r = 0; r < 4; r++) if (plays(r) && share(r, SHADOW)) for (i = 0; i < units(); i++) if (own(U(i)) == r && lives(U(i)) && U(i) != u && abs((s16)M16(U(i) + 0x222) - x) < 14 * 32 && abs((s16)M16(U(i) + 0x224) - y) < 14 * 32) { book(r, SCRAP, worth * 11 / 100); break; }
}
/* A building of army q falls to army p */
void econ_raze(int p, int q, int worth) {
    int d; if (!large_on() || off() || worth <= 0) return;
    if (p >= 0 && p < 4 && p != q) { d = (int)(g_drive[p] * 10); push(p, 1.f); if (share(p, MARKET)) book(p, TAKEN, worth * (35 + d * 4 / 10) / 100 * share(p, MARKET) / 100); if (share(p, SPOILS)) book(p, TAKEN, worth * (35 + d * 2 / 10) / 100); if (share(p, SHADOW)) book(p, SCRAP, worth * 25 / 100); }
    if (q >= 0 && q < 4 && share(q, PLANNED)) book(q, REPLACED, worth * 25 / 100 * share(q, PLANNED) / 100);
}
static void fields(int p) {                           /* a load comes in: the game counts all LED that harvesters bring */
    u16 n = M16(REC(p) + 0x80); int k = (u16)(n - g_seen[p]), pct = 0; g_seen[p] = n; if (!k || k > 8000) return; g_yield[p] += k; g_supply += k;
    if (share(p, MARKET)) pct += (g_price - 82 + (int)(g_drive[p] * 6)) * share(p, MARKET) / 100;     /* a margin on every load */ if (share(p, SPOILS)) pct += (g_price - 100) / 2; if (share(p, GIFTS) && !faith_lost(p)) pct += 2 * faith(p); pct += duty_income(p);
    if (dipl_embargo(p)) pct -= 17; book(p, FIELDS, k * pct / 100);
}
static void minute(int p) {
    int i, n = 0, dig = 0, ref = 0, house = 0, s, led = pact_stock(p, 0); if (!plays(p)) return;
    for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == p) { n++; dig += kind(U(i)) == 5; }
    for (i = 0; i < houses(); i++) if (stands(B(i)) && (s16)M16(B(i) + 0x92) == p) { house++; ref += (s16)M16(B(i) + 0xde) == 4; }
    if ((s = share(p, MARKET)) != 0) book(p, INTEREST, min(led * 3 / 100, 900) * s / 100);
    if ((s = share(p, PLANNED)) != 0) {
        book(p, RATIONS, min(16 * min(dig, 3 * ref) + 25 * ref + 4 * house, 500) * s / 100); if (led < 1500 && house) book(p, SUPPORT, 300 * s / 100);
        if (led > 25000) book(p, OVERHEAD, -(led - 25000) * 3 / 100 * s / 100);
    }
    if (share(p, GIFTS)) book(p, GIVEN, faith_lost(p) ? n : min(n, 200) * (270 + 10 * faith(p)) / 10);
    if (share(p, SHADOW)) {
        int q, rich = -1, cut; book(p, GIVEN, min(3 * n + 150, 600)); for (q = 0; q < 4; q++) if (q != p && plays(q) && spy_enemy(p, q) && (rich < 0 || pact_stock(q, 0) > pact_stock(rich, 0))) rich = q;
        if (rich >= 0 && (cut = min(pact_stock(rich, 0) * 3 / 100, 500)) > 20 && pact_pay(rich, cut)) { g_now[rich][CUT] -= cut; book(p, CUT, cut); }
    }
    recruits(p); g_drive[p] = max(g_drive[p] - 1, 0); g_was[p] = g_yield[p]; g_yield[p] = 0; memcpy(g_last[p], g_now[p], sizeof g_last[p]); memset(g_now[p], 0, sizeof g_now[p]);
    { char b[300]; int k; n = sprintf(b, "econ: army %d, %s, fields %d", p, g_model[econ_model(p)], g_was[p]); for (k = 0; k < SOURCES; k++) if (g_last[p][k]) n += sprintf(b + n, ", %s %+d", g_source[k], g_last[p][k]); LOG("%s, drive %.1f, price %d, %d in store", b, g_drive[p], g_price, pact_stock(p, 0)); }
}
/* Bands and zealots come without a base. A computer that has LED but no barracks, or more LED than they can spend, takes on fighters in the field, for a quarter more than they cost in a factory, mercenaries for half as much again; a player buys tanks on the black market */
static void recruits(int p) {
    static const u8 troops[2][8] = {{1, 0, 19, 3, 0, 1, 19, 6}, {16, 19, 16, 0, 16, 19, 16, 1}}; static int at[4]; int i, x = 0, y = 0, n = 0, all = 0, spent = 0, most, busy = 0, zeal = army_zealot(p), men = 0; u32 b = 0;
    if (!army_band(p) || !thinks(p) || ai_prev(p)) return; for (i = 0; i < units(); i++) men += own(U(i)) == p && lives(U(i)); if (men > (zeal ? 130 : 60)) return;
    for (i = 0; i < houses(); i++) if (stands(B(i)) && (s16)M16(B(i) + 0x92) == p) { int k = (s16)M16(B(i) + 0xde); busy |= k == 5 || k == 9; if (!b) b = B(i); } if ((most = (pact_stock(p, 0) - (busy ? 5000 : 1500)) * 3 / 5) < 300) return;     /* with barracks: only what those cannot spend */
    if (b) { x = (s16)M16(b + 0xc4) / 32 + 2; y = (s16)M16(b + 0xc6) / 32 + 4; } else if (!band_camp(p, &x, &y)) return;
    while (n < (zeal ? 15 : 9)) { static const u8 blades[8] = {16, 19, 1, 16, 19, 0, 16, 3}; int guild = army_guild(p), k = guild ? blades[at[p] % 8] : troops[army_zealot(p) != 0][at[p] % 8], c = max((s16)M16(T(k) + 0x1dc), 50) * (zeal ? 5 : guild ? 9 : 6) / 4; if (spent + c > most ) break; for (i = 0; i < units() && !(M8(U(i) + 0x21c) & 2); i++);     /* the game gives him the first free place */ if (!spy_place(k, p, x, y)) break; if (!zeal && i < units() && own(U(i)) == p) { M16(M32(U(i) + 0x1c) + 0x42) = 0xe101; if (guild && at[p] % 8 < 4 && k != 1) assassin_make(U(i), 0); }     /* a veteran, as in band.c */ pact_pay(p, c); spent += c; n++; at[p]++; }
    for (i = 0; i < units(); i++) if (own(U(i)) == p && lives(U(i)) && (s16)M16(U(i) + 0x1ea) > 0 && kind(U(i)) != 12) { M8(U(i) + 0x210) |= 0x40; all++; }
    if (n) LOG("econ: army %d takes on %d fighters in the field for %d LED, %d in all", p, n, spent, all);
}
static void prices(void) {                            /* once a minute: much LED on the market makes it cheap, little makes it dear */
    int want; if (!g_supply && !g_usual) return; if (!g_usual) g_usual = max(g_supply, 1); want = 100 + (int)(((double)g_usual / max(g_supply, 1) - 1) * 60); want = min(max(want, 75), 130); g_price += (want - g_price) / 2;
    g_usual = max((g_usual + g_supply) / 2, 1); g_supply = 0;
}
void econ_new_map(void) { int p; memset(g_drive, 0, sizeof g_drive); memset(g_now, 0, sizeof g_now); memset(g_last, 0, sizeof g_last); memset(g_yield, 0, sizeof g_yield); memset(g_was, 0, sizeof g_was); g_price = 100; g_page = g_told = 0; g_tick = g_supply = g_usual = 0; for (p = 0; p < 4; p++) g_seen[p] = M16(REC(p) + 0x80); }
void econ_frame(void) {                               /* once per tick */
    u32 t = M32(0x4585cc); int p; if (t == g_tick || !large_on()) return; g_tick = t; if (off()) return; for (p = 0; p < 4; p++) if (M16(REC(p) + 0x8c)) fields(p);
    if (t > 900 && t % 300 == 170) minute((int)(t / 300 % 4)); if (t % 1200 == 1100) prices();
    if (!g_told && t > 2600) { char b[160]; g_told = 1; sprintf(b, "%s: press A and then Economy to see what brings you LED", g_model[econ_model(me())]); notice(b); }
}
/* ---- what the computer buys ---- */
#define ABILITY_PURSE 256
#define ABILITY_TYPES 512
static int hits(u32 t, int k) { int i, n = (s16)M16(t + 0x1f6); u32 l = M32(t + 0x1f2); for (i = 0; l && i < n; i++) if ((s16)M16(l + 2 * i) == k) return 1; return 0; }
static u32 T(int k) { return M32(0x4585f0) + k * 0x266; }
static int price(int k) { int i, n = 0; for (i = 0; i < 4; i++) n += max((s16)M16(T(k) + 0x1dc + 2 * i), 0); return max(n, 50); }
static float g_use[4][32]; static u32 g_when[4]; static int g_no[4][2];
static void useful(int p) {                           /* what each kind of unit is worth against the enemies there are, for its price: 1 is the best */
    static const u8 fighter[] = {0, 1, 2, 3, 6, 7, 8, 9, 10, 11, 16, 19, 21}; int i, j, there[64] = {0}, all = 0; float top = 0, danger[64] = {0};
    for (i = 0; i < units(); i++) { u32 u = U(i); if (lives(u) && own(u) >= 0 && own(u) < 4 && kind(u) >= 0 && kind(u) < 64 && (own(u) == p ? 0 : spy_enemy(p, own(u)))) { there[kind(u)]++; all++; } }
    for (i = 0; i < 64; i++) if (there[i]) danger[i] = (float)there[i] * (.3f + max((s16)M16(T(i) + 0x1ea), 0) / 40.f); memset(g_use[p], 0, sizeof g_use[p]); if (!all) return;
    for (j = 0; j < (int)sizeof fighter; j++) { int k = fighter[j]; u32 t = T(k); float reach = 0, sum = 0; for (i = 0; i < 64; i++) if (there[i]) { sum += danger[i]; if (hits(t, i)) reach += danger[i]; }
        g_use[p][k] = sqrtf(max((s16)M16(t + 0x1ea), 0) * (float)max((s16)M16(t + 0x1e8), 1)) / price(k) * (.25f + .75f * reach / max(sum, .001f)); top = max(top, g_use[p][k]); }
    if (top > 0) for (j = 0; j < 32; j++) g_use[p][j] /= top;
}
int econ_reserve(int p) {                             /* so much stays in store */
    static const int least[MODELS] = {2500, 1000, 1200, 500, 500}; int q, foe = 0, r = least[econ_model(p)] + hire_need(p) * 3 / 2, mine = pact_size(p);
    for (q = 0; q < 4; q++) if (q != p && plays(q) && spy_enemy(p, q)) foe = max(foe, pact_size(q)); if (ai_alarmed(p)) return min(r, hire_need(p)); if (mine * 10 < foe * 7) return min(r, least[econ_model(p)] * 2 / 5 + hire_need(p));     /* in need everything goes into troops */
    if (mine * 10 >= foe * 11) r += min(rnd_wants(p), 3000);     /* ahead: something is left for better weapons */ return r;
}
/* May the computer of army p begin a unit of this kind: called by ai_try_produce of the rewritten game */
int econ_may(int p, int type) {
    int left; if (!large_on() || p < 0 || p > 3 || war_lesson() || !thinks(p) || ai_prev(p) || ai_old(p)) return 1; if (type == 5 || type == 4 || type == 20 || type == 15) return 1;
    if (!g_when[p] || M32(0x4585cc) < g_when[p] || M32(0x4585cc) - g_when[p] > 600) { g_when[p] = M32(0x4585cc) + 1; useful(p); if (g_no[p][0] + g_no[p][1]) LOG("econ: army %d saved %d times and left out %d units of little use, reserve %d", p, g_no[p][0], g_no[p][1], econ_reserve(p)); g_no[p][0] = g_no[p][1] = 0; }
    left = pact_stock(p, 0) - max((s16)M16(T(type) + 0x1dc), 0); if (!ai_without(ABILITY_PURSE) && left < econ_reserve(p)) { g_no[p][0]++; return 0; }
    if (!ai_without(ABILITY_TYPES) && type >= 0 && type < 32 && g_use[p][type] > 0 && g_use[p][type] < .3f && left < 8000) { g_no[p][1]++; return 0; } return 1;
}
void orig_004097E4(Cpu *c); void hook_004097E4(Cpu *c) { if (!econ_may((s16)M16(EAX + 0x92), (int)EDX)) { EAX = 0; RET(0); return; } orig_004097E4(c); }     /* EAX: the building that should begin a unit of type EDX */
/* ---- the page in the panel of alliances ---- */
int econ_page(void) { return g_page; } void econ_toggle(void) { g_page = !g_page; }
static int rows(int p) { int k, n = 0; for (k = 0; k < SOURCES; k++) n += g_last[p][k] != 0; return n; }
int econ_height(void) { return 186 + 48 * field_open() + 18 * rows(me()) + (share(me(), MARKET) + share(me(), SPOILS) ? 22 : 0); }
void econ_draw(int x, int y, int w, int click) {
    int p = me(), m = econ_model(p), k, Y = y + 40; char b[160]; sprintf(b, army_mix(p) ? "%s and plan, %d per cent market" : "%s", g_model[m == PLANNED && army_mix(p) ? MARKET : m], army_mix(p)); ui_text(x + 28, y + 16, 1, b);
    sprintf(b, "%d LED in store", pact_stock(p, 0)); ui_text(x + w - 28 - ui_width(b), y + 16, 3, b); ui_flow(x + 28, Y, w - 56, g_what[m]); Y += 56;
    if (share(p, MARKET) + share(p, SPOILS)) { sprintf(b, "Drive: %d of 10", (int)(g_drive[p] + .5f)); ui_text(x + 28, Y, 3, b); ui_bar(x + 160, Y + 3, 120, (int)(g_drive[p] * 10)); sprintf(b, "Price of LED: %d per cent", g_price); ui_text(x + w - 28 - ui_width(b), Y, g_price < 100 ? 4 : 2, b); Y += 22; }
    ui_text(x + 28, Y, 1, "The last minute"); Y += 18; sprintf(b, "%d", g_was[p]); ui_text(x + 28, Y, 3, "Harvest"); ui_text(x + w - 28 - ui_width(b), Y, 2, b); Y += 18;
    for (k = 0; k < SOURCES; k++) if (g_last[p][k]) { sprintf(b, "%+d", g_last[p][k]); ui_text(x + 28, Y, 3, g_source[k]); ui_text(x + w - 28 - ui_width(b), Y, g_last[p][k] < 0 ? 4 : 2, b); Y += 18; }
    if (field_open()) { int at = x + 28, n; static const char *const say_[3] = {"Sell 1000 oil: %d", "Buy 1000 oil: %d", "Buy a tank: %d"}; ui_text(x + 28, Y + 4, 1, "Black market, in LED"); Y += 22; for (k = 0; k < 3; k++) { sprintf(b, say_[k], field_price(k)); n = ui_width(b) + 20; if (ui_button(at, Y, n, b) && click) notice(field_trade(p, k) ? k == 2 ? "The tank stands at your base. Nobody asks where it comes from" : "Done. The price has moved" : k == 0 ? "You do not have 1000 oil" : "Not enough LED"); at += n + 8; } }
    if (ui_button(x + 28, y + econ_height() - 34, ui_width("Back") + 20, "Back") && click) g_page = 0;
}
