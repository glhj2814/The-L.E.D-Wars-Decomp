/* The colours of the armies. Four colours per army at 0x49303c, dark to light, are read by the original art and the HD art alike. The player can choose their own
   (Teal is new: it sits in four places of the game's palette that only hold a filler), and two tones tell more: allies wear
   the player's colour and purple, other alliances gold beside their own, companies white, rebels orange, hired soldiers black. */
#include "settings.h"
#include "tutorial.h"
typedef struct { const char *name; u8 c[4]; } Cloth;
enum { TEAL, BLUE, RED, GREEN, GREY, PURPLE, GOLD, ORANGE, BLACK, WHITE, CLOTHS };
static const Cloth g_cloth[CLOTHS] = {{"Teal", {92, 93, 94, 95}}, {"Blue", {124, 125, 126, 127}}, {"Red", {25, 23, 22, 27}}, {"Green", {220, 221, 222, 223}}, {"Grey", {193, 195, 197, 199}}, {"Purple", {60, 61, 62, 63}},
    {"Gold", {34, 187, 15, 12}}, {"Orange", {34, 244, 17, 245}}, {"Black", {224, 225, 226, 229}}, {"White", {232, 236, 240, 243}}};
static const u8 g_first[8][4] = {{124, 125, 126, 127}, {25, 23, 22, 27}, {220, 221, 222, 223}, {193, 195, 197, 199}, {212, 211, 208, 206}, {224, 227, 229, 232}, {60, 61, 62, 63}, {28, 29, 30, 31}};     /* as in the original */
static int g_wears[4] = {BLUE, RED, GREEN, GREY}; u8 g_two[8];     /* g_two: the second tone for the HD art, 0 for none */

const char *uniform_name(int p) { return g_cloth[g_wears[p & 3]].name; }
/* An army belongs to a country or to a company. Which one stands in the name of the player, a part of saved games; the names shown follow the colour of the uniform */
static const char *const g_land_[CLOTHS] = {"Tidewall Republic", "Aldermoor Crown", "Karsk Republic", "Fallow Federation", "Twin Border Union", "Realm of Vesper", "Sahrun Emirate", "Nine Harbours", "Nocturne Dominion", "Hochfirn Alliance"},
    *const g_firm[CLOTHS] = {"Cogwright Works", "Evermore Group", "Deepwell Oil", "Genesis Seedworks", "Stonejaw Mining", "Augur Logic", "Vaultmark Holding", "Meridian Freight", "Hammerfall Arms", "Ninth Trial Labs"};
/* rebels, named after what they left: a country, a company, a band, an order of zealots */
static const char *const g_rebels[4][CLOTHS] = {{"Broken Tide", "The Uncrowned", "Black Lung Brigade", "Scythe Brotherhood", "The Old Border", "Children of the Guru", "Sons of the Dune", "The Uninsured", "The Empty Throne", "The Avalanche"},
    {"Workshop Strikers", "Worthless Shares", "The Dry Wells", "Wild Seed", "The Buried Shift", "Ghost Code", "Bad Debt", "Lost Cargo", "The Misfires", "Test Subjects"},
    {"Unpaid Lances", "Stray Jackals", "Loose Hounds", "Cut Vipers", "Lone Wolves", "Bare Skulls", "Torn Coats", "Fallen Devils", "Lost Guard", "Last Ravens"},
    {"The Drowned Oath", "Wildfire", "Homeless Sons", "The Thorn Vow", "The Faithless", "The Torn Banner", "The Second Dawn", "Burnt Torch", "Sleepless Vigil", "The Cold Oath"}};
/* companies that rule a country, or countries that are run as a company: "Mixed2" to "Mixed8" in the name of the player, the tenths of them that belong to the company */
static const char *const g_state[CLOTHS] = {"Harbour State Combine", "Crown Estates", "The Ore Commune", "Fallow Land Bank", "Ironmarch Protectorate", "The Vesper Mandate", "Treasury State of Orun", "Free Port Concession", "The Charter", "Glacier Authority"},
    *const g_state_lore[CLOTHS] = {
    "The harbour bought the town, then the town bought shares. Every citizen votes with what he owns.",
    "The queen is the largest shareholder. Her guards wear the crest of the house and are paid by the day.",
    "The miners own the mine, and the mine owns the ministry. Strikes are treason, and dividends a duty.",
    "It lent seed to the farm states until they were its own. The parliament meets in the counting house.",
    "A company was hired to guard a border and never left. Now it collects the tolls as well.",
    "Prophets and accountants rule it together. Nobody can tell their sermons apart.",
    "Once the treasury of a kingdom. The king could not pay, so the treasury kept the kingdom.",
    "A strip of docks sold for ninety-nine years. Its police, courts and army are listed on the exchange.",
    "A sheet of paper with a seal gave ten men the right to make war. The paper has outlived the ten.",
    "It sells the ice of its own mountains by the ton. Citizens may leave when their debt is paid."};
/* Who they are, told before the war begins. The world is that of the campaign, twenty years later, when LED U.S. has broken into these ten companies: L.E.D., the Life Evolution Drug, the companies that fight for it with their own armies, and the
   people of its video messages: John Faber Jr., who founded LED U.S., Colonel Wiggie, Doctor Zakowski and the LED Guru. The words and the armies are ours. */
static const char *const g_land_lore[CLOTHS] = {
    "Fishermen and engineers who threw the companies out of their harbours and have grown their own LED since.",
    "An old kingdom. Its queen has taken LED for sixty years and does not mean to stop now.",
    "Miners who rose against their company and hanged its flag upside down. Every family owes the state a soldier.",
    "Farm states that joined hands when the LED fields made them rich, and every neighbour jealous.",
    "Old enemies who united out of fear of the companies. Its generals agree on nothing but the next war.",
    "The LED Guru once preached here. Half the court still believes that the drug speaks to them.",
    "It sold sand, then oil, now LED. Its treasury is deep, its army young and untested.",
    "Harbour towns that insure each other. An attack on one is an attack on all, or so the treaty says.",
    "Nobody has seen its ruler for ten years. Doctor Zakowski is said to know why, and keeps silent.",
    "Mountain people who stayed out of every war, until LED was found under their glaciers."}, *const g_firm_lore[CLOTHS] = {
    "The workshops of LED U.S. They built the first harvesters and kept the best ones.",
    "The sales office of LED U.S. It promised long life to everybody and sold it to a few.",
    "The fuel depots of LED U.S. The oil is nearly gone, and nobody may see its books.",
    "It left LED U.S. with the patent on the seed. Who sows without paying meets its tanks.",
    "The mines of LED U.S. It digs where others dare not, and buries its accidents.",
    "The computers of LED U.S. They foresaw the breakup, and advise against peace since.",
    "The treasury of LED U.S. It has lent to all nine sisters and has come to collect.",
    "The trucks and ships of LED U.S. On the day of the breakup they kept the cargo.",
    "The armoury of LED U.S. It arms all nine sisters and knows the weak spot of each.",
    "The laboratories of LED U.S. Doctor Zakowski ran away from them with the research."};
static const char *const g_bands[CLOTHS] = {"Broken Lances", "Coin Jackals", "Debt Hounds", "Pit Vipers", "Winter Wolves", "Laughing Skulls", "The Turncoats", "Powder Devils", "The Last Guard", "Carrion Ravens"}, *const g_band_lore[3] = {
    "Veterans without a home. Few of them, and each is worth two of anybody else. They look for a base to take.",
    "An elite band that has fought for everybody and trusts nobody. It has no land, and has come to take some.",
    "A handful of legends. Armies have given up when they heard the name. All that they lack is a place to stay."};
static const char *const g_guild[CLOTHS] = {"The Quiet Hand", "House of Masks", "Veiled Knives", "The Last Whisper", "Needle and Thread", "Night Auditors", "The Ninth Seal", "The Closed Eye", "Silent Ledger", "Glass Daggers"};
static const char *const g_devout[CLOTHS] = {"Oath of the Tide", "Eternal Flame", "Sacred Homeland", "The Harvest Vow", "Keepers of the Sword", "The Risen Banner", "The First Dawn", "The Torchbearers", "The Long Vigil", "The Winter Oath"};
const char *army_lore(int p) {
    if (army_rebel(p)) return p == (int)M32(0x4585b4) ? "Until yesterday you served them. Now you know why nobody should. The people are watching." : "They served another flag until yesterday. Now they have a leader and a cause of their own.";
    if (army_mix(p)) return p == (int)M32(0x4585b4) ? army_mix(p) >= 50 ? "Your company owns a country: its fields, its courts and its people. The shareholders want more." : "Your country is run like a company. The flag is old, the accounts are new, and both want LED." : g_state_lore[g_wears[p & 3]];
    if (army_zealot(p) && p != (int)M32(0x4585b4) && army_band((int)M32(0x4585b4)) && !army_zealot((int)M32(0x4585b4))) return "Blind, devoted fools. They kneel before LED fields that could make a company immortal.";
    if (army_zealot(p) && p != (int)M32(0x4585b4)) return "To them LED is the blessing of their land. Whoever sells it, or fights for pay, is damned.";
    if (army_zealot(p)) return "Your country is your faith, and LED its blessing. You will restore the empire it once was.";
    if (army_guild(p)) return p == (int)M32(0x4585b4) ? "Every name has its price, and nobody collects it better than you. Your people cost a fortune, every minute." : "The guild of the assassins. Few of them, dear beyond measure, and deadlier with every kill.";
    if (army_band(p) && army_zealot((int)M32(0x4585b4))) return "They sell their flag to the highest bidder, and the blessing of the land by the crate.";
    if (army_band(p)) return p == (int)M32(0x4585b4) ? "Always for the highest bidder. LED is your claim to a corporation that never dies." : g_band_lore[army_band(p) - 1];
    if (p == (int)M32(0x4585b4)) return army_company(p) ? "Your piece of LED U.S. The nine others want it, and John Faber Jr. is still missing." : "Your people live from their LED fields. The companies offered money, then threats. Now they send tanks.";
    return (army_company(p) ? g_firm_lore : g_land_lore)[g_wears[p & 3]];
}
int army_rebel(int p) { return !strncmp((char *)MEM(0x4772e0 + (p & 3) * 0x8e), "Rebel", 5); }
static int left(int p) { switch (M8(0x4772e0 + (p & 3) * 0x8e + 5)) { case 'C': return 1; case 'B': return 2; case 'Z': return 3; default: return 0; } }     /* what these rebels left; "Rebels" in saved games of before: a country */
int uniform_cloth(int p) { return g_wears[p & 3]; }
int army_kind(int p) { return army_rebel(p) ? 4 + left(p) : army_mix(p) ? 8 : army_zealot(p) ? 3 : army_guild(p) ? 9 : army_band(p) ? 2 : army_company(p) ? 1 : 0; }     /* the sheets of src/emblems.h */
int army_mix(int p) { const char *s = (const char *)MEM(0x4772e0 + (p & 3) * 0x8e); return p >= 0 && p < 4 && !strncmp(s, "Mixed", 5) && s[5] > '0' && s[5] <= '9' ? (s[5] - '0') * 10 : 0; }     /* per cent */
int army_share(int p) { int m = army_mix(p); return m ? m : army_company(p) ? 100 : 0; }     /* how much of him is a company */
int army_company(int p) { return army_mix(p) >= 50 || !strcmp((char *)MEM(0x4772e0 + (p & 3) * 0x8e), "Company") || (army_band(p) && !army_zealot(p)); }     /* a band is paid as well */
void army_type(int p, int company) { char was[32]; if (company >= 20) { sprintf((char *)MEM(0x4772e0 + (p & 3) * 0x8e), "Mixed%d", min(company / 10, 9)); return; } strcpy((char *)MEM(0x4772e0 + (p & 3) * 0x8e), company > 2 ? company == 6 ? "Zeal0" : company == 7 ? "Band4" : company == 3 ? "Band1" : company == 4 ? "Band2" : "Band3" : company == 2 ? army_rebel(p) ? strcpy(was, (char *)MEM(0x4772e0 + (p & 3) * 0x8e)) : army_zealot(p) ? "RebelZ" : army_band(p) ? "RebelB" : army_company(p) ? "RebelC" : "Rebels" : company ? "Company" : "Country"); }     /* 2: rebels, 3 to 5: a band */
const char *army_name(int p) { return p != (int)M32(0x4585b4) && army_rebel(p) ? g_rebels[left(p)][g_wears[p & 3]] : p == (int)M32(0x4585b4) ? army_rebel(p) ? "Your rebels" : army_mix(p) ? "Your state firm" : army_zealot(p) ? "Your faithful" : army_guild(p) ? "Your guild" : army_band(p) ? "Your band" : army_company(p) ? "Your company" : "Your country" : (army_mix(p) ? g_state : army_zealot(p) ? g_devout : army_guild(p) ? g_guild : army_band(p) ? g_bands : army_company(p) ? g_firm : g_land_)[g_wears[p & 3]]; }
void uniform_frame(void) {
    int p, i, me = (int)M32(0x4585b4), own = g_set[S_UNITCOL], net = M32(0x4587d4) != 0; if (!playing()) return;
    if (!own) own = large_on() ? TEAL : -1; else own--; if (net) own = -1;     /* in a network game everyone keeps the colours that all can talk about */
    for (p = 0; p < 8; p++) {
        const u8 *c = g_first[p]; u8 mix[4]; int w = p < 4 ? p + BLUE : -1, pact = large_on() ? pact_side(p) : 0; g_two[p] = 0;
        if (own >= 0) { if (p == me) w = own; else if (w == own) w = me < 4 ? me + BLUE : BLUE; if (w >= 0) c = g_cloth[w].c; }     /* who wore the player's colour takes the one that is free now */
        if (p < 4 && w >= 0) g_wears[p] = w;
        if (large_on()) { int one = p < 4 ? w : g_wears[p - 4], two = -1; if (one < 0) one = BLUE;     /* two tones: the first lies on the light parts */
            if (p > 3 && hire_rebels(p)) { two = one == ORANGE ? WHITE : one; one = ORANGE; }           /* loyal soldiers who go on alone: orange over the uniform of their army */
            else if (p > 3) two = one == BLACK ? WHITE : BLACK;                                          /* players 5 to 8 are not in the game: hired soldiers wear their colours, spy.c */
            else if (pact == 1) { one = own < 0 ? TEAL : own; two = one == PURPLE ? TEAL : PURPLE; }     /* friends of the player: one uniform for all */
            else if (p != me && army_rebel(p)) { two = one; one = own == ORANGE || two == ORANGE ? WHITE : ORANGE; } else if (army_rebel(p)) two = one == ORANGE ? WHITE : ORANGE;     /* rebels: orange over what is left of the old uniform */
            else if (pact == 2) two = one == GOLD || own == GOLD ? WHITE : GOLD;                    /* another alliance: gold beside their own colour */
            else if (p != me && army_mix(p)) two = one == GOLD ? BLACK : GOLD;                       /* half a state, half a company */
            else if (p != me && army_company(p)) two = one == WHITE ? BLUE : WHITE;                 /* a company; a country wears one colour */
            if (two >= 0) { const u8 *a = g_cloth[one].c, *b = g_cloth[two].c; mix[0] = b[1]; mix[1] = b[2]; mix[2] = a[2]; mix[3] = a[3]; c = mix; g_two[p] = b[2]; } }
        for (i = 0; i < 4; i++) M32(0x49303c + 16 * p + 4 * i) = c[i];
        if (large_on() && p != me) M32(0x4588b0 + 4 * p) = pact == 1 ? 63 : (p < 4 ? army_rebel(p) : hire_rebels(p)) ? 17 : 0x15;     /* on the radar */
    }
}
int army_fire(int p, float *rgb) {                    /* the colour of all that an army fires, 0 to 1; returns 1 for the gold rim of the mercenaries */
    static const u8 c[CLOTHS][3] = {{0, 235, 215}, {45, 120, 255}, {255, 45, 25}, {25, 215, 130}, {165, 185, 215}, {255, 80, 185}, {255, 205, 40}, {255, 120, 15}, {200, 20, 70}, {235, 243, 255}}; static const u8 zeal[3] = {165, 50, 255}, hire[3] = {125, 255, 25}; const u8 *q; int i, q0 = p & 3, band;
    band = p > 3 ? !hire_rebels(p) : army_band(p) && !army_zealot(p); q = p < 4 && army_zealot(p) ? zeal : band ? hire : c[g_wears[q0]]; for (i = 0; i < 3; i++) rgb[i] = q[i] / 255.f; return band;
}
void uniform_palette(u32 *pal) {                      /* teal, in place of the filler */
    static const u32 teal[4] = {0xff383400, 0xff706c00, 0xffa8a400, 0xffdcec34}; int i; for (i = 92; i < 96; i++) if ((pal[i] & 255) > 24 || (pal[i] >> 8 & 255) < 200 || (pal[i] >> 16 & 255) > 24) return; for (i = 0; i < 4; i++) pal[92 + i] = teal[i];
}
