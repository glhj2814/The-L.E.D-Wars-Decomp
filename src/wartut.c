/* The second tutorial: War of Attrition, on one of its own maps, with four countries of which three sleep until the last lesson. A lesson ends when the player has done what it asks for, or with
   Next. After the last one the others wake up and it goes on as an ordinary war; a saved game of it is an ordinary war as well. */
#include "settings.h"
#include "tutorial.h"
enum { W_WAR, W_SIDES, W_LAND, W_OPEN, W_GIFT, W_ALLY, W_FRIENDS, W_PLAN, W_AGENT, W_REPORT, W_READ, W_ROLES, W_SUIT, W_CLAIM, W_FORT, W_RESEARCH, W_SHOP, W_RANK, W_HIRE, W_LOYAL, W_ZEALOT, W_LEADER, W_ORDERS, W_BOUNTY, W_JOBS, W_VICTORY, W_COMPANY, W_ECON, W_BELIEF, W_END, LESSONS };
static const struct { const char *name, *text; } g_lesson[LESSONS] = {
    {"A larger war", "War of Attrition is about LED. Two or four armies fight on one huge map, make friends and betray each other. In these lessons nobody attacks you, so take your time."},
    {"Countries and companies", "You lead a country. It has a large base, oil, seeds and rich fields. Its troops cost a fifth less, and victories make them stronger. A company has less land, but refined LED, mercenaries and assassins, and buys its strength with combat pay."},
    {"The land", "This map is far larger than those of the campaign, and there is room behind your base too. Roads lead over bridges and fords to your neighbours and the middle. Water, cliffs and trees stop tanks. The richest fields lie in the middle, so build refineries out there."},
    {"Talking to others", "Press <pact> to open the panel of alliances. It shows who is at war with whom, and what you can do about it."},
    {"Gifts", "Press Gift beside one of the others. It costs 1000 LED and earns trust. Old grudges and broken promises cost trust."},
    {"An alliance", "Now press Ally beside the same country. Weaker armies like to stand together against the strongest one. You can also demand a surrender from an army that is nearly beaten."},
    {"Friends", "Allies share LED and oil and win together. A shaky ally may betray you. Backstab betrays him first, but the others remember it."},
    {"Attack together", "Press <pact> and then Plan with allies. Choose an enemy and press Gather: your allies meet at the marked place. Bring your own troops, then press Attack now. They can also guard your base."},
    {"Your agent", "You do not know how strong the enemies are, and the minimap does not show them. Press <pact> and then Send agent: that selects your agent."},
    {"A spy", "In the panel of the agent choose the role Spy, press Report, and then the name of an enemy behind Send to. He walks there in disguise. This one time his report comes at once."},
    {"The report", "Press <pact> and then Spy reports: LED, oil, troops, weak spots and the weakest enemy. That enemy is on the minimap now. A report grows old after three minutes."},
    {"One agent, many roles", "You can change his role in his panel. Only a saboteur blows up buildings, and mercenaries have none. A spy steals, bribes and reports, but only countries have spies. A diplomat negotiates, and nobody may shoot him. A company sends lawyers instead."},
    {"Uniforms", "Saboteurs, spies and assassins can wear the uniform of an enemy, whose men then let them pass. Change it where nobody looks. They are caught if a guard sees them in their own uniform, or sees them beside your men unharmed. Then the whole army is alarmed."},
    {"Claimed land", "Select your agent, make him a diplomat and press Claim land. He goes to the nearest field you know and needs ten seconds there. Your allies then hit harder and trade gets cheaper. A lawyer's claim makes the company's own troops stronger. Rivals build slowly there, unless they buy the claim or take it by force."},
    {"Fortify", "Click one of your buildings and press Fortify in its panel. Three levels make it stronger and change its walls. Repair is in the same panel. Turrets and rocket towers have a panel too: fortify them, and give them better guns. A badge with a small wall shows the level."},
    {"Research", "Click your Research centre and develop Armour or Weapons. Every new vehicle is then better, looks more like steel and costs a little more."},
    {"Upgrades", "Click your Vehicule factory and press Upgrade a vehicle. That is quick and expensive. A vehicle that survives a hard battle and is repaired gets better for nothing. Its icon is a cogwheel."},
    {"Ranks", "Some of your soldiers have destroyed three enemies. Press <pact> and then Promote. A shield shows the rank. Vehicle crews have ranks of their own, a hexagon: tanks load faster, pilots are harder to hit, ships shoot further. All cost more to keep."},
    {"Mercenaries", "Press <pact>, then Mercenaries. They are expensive and hit hard, and go to the highest bidder: a richer enemy can hire them away. Pay them on time and they stay longer, miss three paydays and they leave. A foot soldier among them can become an assassin after 30 kills, or 10 vehicles."},
    {"Loyalty", "Press the Loyalty button in the same panel. Loyal soldiers fight harder, but may leave you as rebels when you are losing badly."},
    {"Zealots", "One of your soldiers has become a zealot: white uniform, a flame as his icon. He worships his country. Victories feed that faith, and enemies join him. From faith 5 on they are blessed: stronger still, and they heal. Three lost battles in a row end it all."},
    {"Your leader", "Every army has one leader. Press <pact> and then the button to find yours. Each form of rule has its own, a President or an Emperor for example, with gifts of his own; you choose the rule before a war. He is a Led Man, the strongest soldier there is. When he falls the army fights worse for a minute, and a new one costs 2000 LED."},
    {"Orders to all", "Your leader can command the whole army at once. Select him, or press <pact> and then Army orders, and press Defend our base. He can also send everybody against the resources, the army or the base of an enemy. When he falls, his order ends. Press L to find him, C to find your constructor."},
    {"Bounties", "On the same page you can offer LED for the leader, the constructor or the best fighter of an enemy. Whoever does it brings back half as much again and a bonus of your faction. Only an assassin can take a contract: he strikes better and brings double. Others put bounties on your people too."},
    {"Everybody has a job", "Select a unit and read what it is good at. Jeeps hunt harvesters, light tanks hunt long guns, rocket men hunt vehicles, transports heal soldiers beside them, constructors mend vehicles, and long guns step back when somebody comes too close."},
    {"A victory", "Enemies have come close to your army. Beat them. Every battle won makes a country's army hit harder, up to five times. A lost one takes a step back."},
    {"The others", "A band has few but very strong soldiers and no base: it sends an agent into one, or forces a surrender. To zealots LED is the blessing of the land, to mercenaries a claim to a company that never dies. A beaten army may turn into rebels, who never give up."},
    {"Economies", "Press <pact> and then Economy: it shows what brings you LED. Countries plan: rations, support when stocks are low. Companies live from interest and from ruthless deals, mercenaries from loot, zealots from gifts, rebels from friends and scrap. Beside it you choose whether idle troops help each other."},
    {"What they fight for", "Press <pact> and then Beliefs. A democracy defends itself best at home, military rule strikes best far away, a company grows or saves. The goal of the war adds something of its own. The Assassins Guild hits hardest of all, and pays the most for it."},
    {"Now it is serious", "That is all. You need not destroy everybody: press <pact>, then Goals, for other ways to win. Press Finish and the others wake up: this becomes a real war, and you know how to win it."}};
static int g_want, g_on, g_step, g_base, g_wait, g_press, g_x, g_y, g_foe; static double g_done; static char g_level[40];
static int me(void) { return (int)M32(0x4585b4); } static int units(void) { return (int)M32(0x4585fc); } static u32 U(int i) { return M32(0x4585f8) + i * 0x266; } static int own(u32 u) { return (s16)M16(u + 0x212); } static int kind(u32 u) { return (s16)M16(u + 0x264); }
static int lives(u32 u) { return !(M8(u + 0x21c) & 2) && !M16(M32(u + 0x1c) + 0x10); }
int war_lesson(void) { return g_want || (g_on && large_on()); }
void war_tutorial(void) { war_story(0); war_mission(0); g_want = 1; if (!large_begin(4, 60, 4)) g_want = 0; }
void war_lesson_map(int saved) { g_on = g_want && !saved; g_want = 0; g_step = 0; g_done = 0; g_base = -1; if (g_on) { pact_pay(me(), pact_stock(me(), 0) - 60000); LOG("war lessons: begin"); } }
static u32 house(int a, int b) { int i; for (i = 0; i < (int)M32(0x4586bc); i++) { u32 h = M32(0x4586b8) + i * 0x114; int t = (s16)M16(h + 0xde); if (!(M8(h + 0xc8) & 2) && (s16)M16(h + 0x92) == me() && (t == a || t == b)) return h; } return 0; }
static int enemies(void) { int i, n = 0; for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == g_foe && abs((s16)M16(U(i) + 0x222) / 32 - g_x) < 16 && abs((s16)M16(U(i) + 0x224) / 32 - g_y) < 16) n++; return n; }
static void begin(void) {                             /* what a lesson brings with it */
    int i, n = 0; u32 b; g_base = -1;
    if (g_step == W_SHOP && (b = house(6, 7)) != 0) spy_place(0, me(), (s16)M16(b + 0xc4) / 32 + 2, (s16)M16(b + 0xc6) / 32 + 5);
    if (g_step == W_RANK) for (i = 0; i < units() && n < 5; i++) if (lives(U(i)) && own(U(i)) == me() && kind(U(i)) == 16 && !rank_of(U(i))) { M16(M32(U(i) + 0x1c) + 0x20) = 3; n++; }
    if (g_step == W_ZEALOT) for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == me() && kind(U(i)) == 16) { hire_ordain(U(i)); break; }
    if (g_step == W_VICTORY) { for (g_foe = 0; g_foe < 3 && (g_foe == me() || pact_side(g_foe) == 1); g_foe++); for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == me() && kind(U(i)) == 0) { g_x = (s16)M16(U(i) + 0x222) / 32; g_y = (s16)M16(U(i) + 0x224) / 32; } for (i = 0; i < 4; i++) n += spy_place(16, g_foe, g_x + 5, g_y + 5); LOG("war lessons: %d enemies of army %d at %d,%d", n, g_foe, g_x + 5, g_y + 5); }
}
static int finished(void) {
    int i, m = me(), k;
    switch (g_step) {
    case W_OPEN: return pact_lesson(0, 0);
    case W_GIFT: for (i = 0; i < 4; i++) if (i != m && pact_lesson(1, i)) return 1; return 0;
    case W_ALLY: for (i = 0; i < 4; i++) if (i != m && pact_side(i) == 1) return 1; return 0;
    case W_PLAN: return plan_on();
    case W_ORDERS: return duty_order() != 0;
    case W_AGENT: i = (s32)M32(0x458608); return M32(0x458604) != 2 && i >= 0 && i < units() && own(U(i)) == m && kind(U(i)) == 12;
    case W_REPORT: k = spy_sent(); if (g_base < 0) g_base = k; if (k == g_base) return 0; for (i = 0; i < 4; i++) if (i != m && pact_side(i) != 1 && pact_units(i)) intel_report(m, i); return 1;
    case W_READ: return intel_page() && pact_lesson(0, 0);
    case W_SUIT: k = spy_suits(); if (g_base < 0) g_base = k; return k != g_base;
    case W_CLAIM: return claim_count(m) > 0;
    case W_FORT: return fort_best() > 0;
    case W_RESEARCH: return rnd_busy(m);
    case W_SHOP: for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == m && rnd_shine(U(i))) return 1; return 0;
    case W_RANK: for (i = 0; i < units(); i++) if (lives(U(i)) && own(U(i)) == m && kind(U(i)) != 12 && rank_of(U(i))) return 1; return 0;
    case W_HIRE: return spy_hired(m) > 0;
    case W_LOYAL: if (g_base < 0) { g_base = 0; strncpy(g_level, hire_level(), sizeof g_level - 1); } return strcmp(g_level, hire_level()) != 0;
    case W_VICTORY: if (enemies()) return 0; faith_test(m, 1); return 1;
    }
    return 0;
}
static void next(void) { LOG("war lessons: %d (%s) over", g_step + 1, g_lesson[g_step].name); g_done = 0; if (g_step < LESSONS - 1) { g_step++; begin(); } else { g_on = 0; LOG("war lessons: the war begins"); notice("The other countries wake up. Good luck"); } }
void war_lesson_jump(int n) { if (war_lesson() && n > 0 && n <= LESSONS) { g_step = n - 1; g_done = 0; begin(); } }     /* for test scripts */
static char g_head[80], g_body[1000]; static const char *g_button; static int g_green;
void war_lesson_again(void) { if (g_button) lesson_low(g_head, g_body, g_button, g_green); }     /* pact.c: flags and badges of units are drawn later than the lesson, so it comes once more over them */
void war_lesson_frame(void) {                         /* below the panels */
    char *o = g_body; const char *s, *k; int over, held = M32(0x48823c) & 1, i; g_button = NULL; if (!war_lesson() || g_want || !playing() || M32(0x4587d4) || M32(0x458840) || M32(0x45847c) || M32(0x45871c)) return;
    if (!g_done && finished()) g_done = now_ms(); if (g_done && now_ms() - g_done > 2000) next(); if (!g_on) return;
    for (s = g_lesson[g_step].text; *s && o < g_body + sizeof g_body - 40; ) if (!strncmp(s, "<pact>", 6)) { for (i = 0; i < g_nact && strcmp(g_act[i].id, "pact"); i++); k = i < g_nact && g_key[i] > 0 ? key_name(g_key[i]) : "A"; strcpy(o, k); o += strlen(o); s += 6; } else *o++ = *s++; *o = 0;
    sprintf(g_head, "%d of %d: %s", g_step + 1, LESSONS, g_lesson[g_step].name);
    g_button = g_done ? "Done" : g_step < LESSONS - 1 ? "Next" : "Finish"; g_green = g_done != 0; over = lesson_low(g_head, g_body, g_button, g_green); if (held && !g_press) g_wait = over; g_press = held;
    if (M32(0x48822c) && over) { if (M32(0x48822c) == 1 && over == 2 && g_wait == 2 && !g_done) next(); M32(0x48822c) = 0; }
}
