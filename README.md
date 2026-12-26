# The L.E.D. Wars HD Remaster (unofficial)

*The L.E.D. Wars* is a real-time strategy game from 1997, developed by Larian Studios and published by Ionos. This is an HD remaster of it. The original PC
game was decompiled for study, and its code is recompiled from your own copy as a 64-bit program for
modern Windows, with the same missions, rules and speed, sharper pictures, and the problems of modern PCs fixed.

**No game files are included. You need your own copy of the game.** The game's code is translated on your PC from your own `LED.exe`. The program you
build contains that translated code, so please do not share it. This is a fan project, not connected with Larian Studios, Ionos or Arrakis N.V.

**This is an alpha.** Everything below works on the PC it was made on, but it has not been tried on others yet. Suggested features and tweaks, new chapters of the story and versions for other platforms are planned, see [What's next](#whats-next). Please report what goes wrong under Issues; the game writes a log and, after a crash, a report that you can attach.

## What works
* All 14 missions, the films, the briefings, saving and loading, victory and defeat screens, and the credits.
* Multiplayer over a local network or by address, in place of the old DirectPlay.
* Direct3D 11, Direct3D 12 or OpenGL picture (you choose when building) at any window size, borderless full screen, in 16:9 throughout.
* Three looks: the original art, upscaled pixel art, or AI HD art made on your PC.
* A launcher in the look of the game: font, logo, buttons and icon are read from your own copy, and it looks plain until it has found one.
* Settings pages inside the game, mods, controllers and modern mice.

## Everything that changed from the original
The missions, rules, numbers and computer players are the ones of 1997. This is what is different.

### Runs on modern PCs
* **A real 64-bit Windows program.** No compatibility mode, wrapper, virtual machine or 256-colour screen mode is needed.
* **Direct3D 11, Direct3D 12 or OpenGL 4.3** draw the picture, in place of DirectDraw.
* **Original files stay as they are.** Saves, settings and logs go to a folder of their own.
* **Switching to another program** pauses a mission. The original threw it away.
* **Music from files:** the tracks can be wav, mp3, flac or wma, so no disc is needed.

### Picture
* **16:9 everywhere.** Missions show more of the map. The title, briefing, result and credits screens fill the width with pieces of their own artwork,
  and the big films fill the screen. 16:10 and wider screens work too, and "Widescreen" can be turned off.
* **Your unit colour:** ten to choose from in PC Settings > System, or Automatic: teal in War of Attrition, the original blue in the campaign.
* **Any window size, borderless full screen, choice of monitor and 4K.**
* **Three looks:** the original art, upscaled pixel art, or HD art and HD films made on your PC from your own game files.
* **Frame rates** of 60, 120, 144 or 240, or Steady max, the rate of your monitor. In a battle too large for the chosen rate, the game settles on the highest one your PC keeps even. The original's speed depended on the PC.
* **Units and shots glide** between the 20 steps a second in which the rules move them. "Smooth movement" turns this off.
* **Graphics presets** in the game and the launcher: Low, Medium, High, Ultra, or Automatic, which picks the art style and frame rate from your graphics card and
  monitor and says why. Changing one of those settings yourself makes it Custom.
* **Extras:** scanlines, brightness, contrast, colour strength, vertical sync, choice of graphics card and a frame counter.
* **Bases go down in style:** damaged buildings smoke and burn, dying ones go up in several blasts and their ruins burn on, all with the game's own animations.
* **Map edges:** the view goes as far as vehicles can drive, so large ones are no longer cut off, and the outermost tiles match the ground beside them.

### Menus
* **No Windows menu bar.** The title screen has a menu in the style of the game with everything that was in it: new game and difficulty, continue, multiplayer, open,
  music, priority, credits and quitting to the desktop.
* **PC Settings pages** in the game and in the launcher.
* **Esc** opens Options in a mission and closes it again. On the title screen it leaves the program.
* **Options pauses the mission.** In the original the battle went on behind it. A network game cannot pause.
* **Quit to Desktop** on the title screen. In a mission, Quit at the end of the PC Settings list asks whether you want the main menu or the desktop.
* **A help page** in the game lists the controls, because modern Windows cannot open the old help file.

### Controls
* **Modern mouse buttons:** left selects, right gives orders. "Mouse buttons: Original" brings back the old way.
* **Quick selection:** all of the same type in view (a key or a double click), the same on the whole map (the key twice), all fighting units, all units in
  view, and the next idle worker. Shift adds units or takes them away.
* **Groups on the number keys**, as in later games: Ctrl and a number sets one, the number selects it, twice goes there. Map bookmarks moved to the F keys.
* **Every key, mouse button and controller button can be changed.**
* **Wheel, middle and side mouse buttons** work: scroll, drag the map, jump to the constructor or the last attack.
* **Basic controller support.**

### Sound
* **Separate volumes** for effects, films and music, a master volume, and silence in the background if you want it.
* **Enhanced sound (optional):** cleaned-up effects and film speech, made on your PC, and AI voices only if you ask for them.

### Multiplayer
* **Local network or address** in place of DirectPlay, which modern Windows no longer has.
* **Network messages are checked.** The original trusted everything other PCs sent.

### Fixed
* **The map no longer races.** It moved a set distance per drawn frame, so on a modern PC it shot across the screen. It now has a fixed speed that you choose.
* **Fast mice no longer slow the game.** The original handled one mouse message per turn, and a modern mouse sends very many.
* **The game speed is always right:** about 19.6 steps per second, as in 1997, at any frame rate.
* **Damaged or write-protected saves** show a message instead of ending the game, and saving works in folders with a dot in their name.

### Repairing and fortifying buildings

Select one of your buildings to repair or fortify it, in the campaign and in War of Attrition. **Repair** costs up to 40% of the price of the building, paid bit by bit, and you can stop at
any time; **Repair all** does the whole base. **Fortify** has three levels, each half as strong again as the building was at first and dearer than the last, and a badge on the building
shows its level, with a light tint of steel in the HD looks. In War of Attrition the enemies repair and fortify too; in the campaign they play as they always did.

**Cannon turrets and rocket towers** follow the same rules. Select one to repair it or to fortify it in three levels, each half of its first strength. In War of Attrition you can also raise its attack power with **Better guns**: three
levels with a quarter more damage each, and the last one shoots one cell further. Guns are half as dear once your Research centre has developed that level of weapons. With several towers one button improves them all, and the better a
tower is, the more steel it shows. Computer armies improve theirs when they are rich.

**Badges show the level.** A fortified building or tower carries a small badge with a stone wall and one to three lights. Better guns show the same cogwheel as upgraded vehicles. You see the badges of your own army and of your allies.

Not in multiplayer, where all PCs must stay in step.

### War of Attrition
*Optional: the launcher asks whether to install this mode when it builds the game.*

**New Game > War of Attrition** is a new mode with large battles: great maps of 1000 x 1000 cells (about 60 times the area of the largest original map, 128 x 128) with rivers, bridges, winding roads, woods and cliffs, or smaller ones of 248 x 248 cells; 2 or 4 armies and about 60 or 150
units each from the start, more or fewer by the cause of the war. With 4 armies everyone fights everyone. The enemies are smarter than in 1997: they gather and attack together
from changing directions, pick valuable and weakly guarded targets, turn back when they are losing, defend their bases, hunt harvesters and send badly damaged units
for repair. The campaign keeps the original enemy unless you turn on "Smarter enemy" in PC Settings > System. The ground was laid out for this remaster; units and buildings come from your own game files.

**Armies that learn:** before every wave a computer army chooses between one great attack, quick raids, building up first, waiting for an opening and taking the LED fields. The situation, the character
of its leader and its own memory decide: afterwards it compares what it destroyed with what it lost, repeats what worked, and after a bad defeat wants better odds. In battle its units fire together
at whoever falls soonest, it turns to a weaker place when the target is better guarded than it looked, and it strikes back when it has beaten off an attack or when an enemy's army is far from home.

**More than one way to win:** destroying every enemy, or making them surrender, always wins. Besides that every role has goals of its own; press **A**, then **Goals**, to see how far you are.

| You lead | You also win with |
|---|---|
| a country | three LED or oil fields claimed and held for three minutes (five together with an ally), or an alliance of everybody who is left |
| a country at war with companies | breaking the monopoly: more LED than all enemy companies together, with your fields claimed, for three minutes; or an alliance of everybody who is left |
| a company at war with countries | cornering the market: two thirds of all LED in the valley (at least 40,000) for two minutes; or winning in court: three fields claimed by your lawyers for three minutes |
| a company among companies | cornering the market, or ruining the rivals: raid, steal and burn until none of them has 2,000 LED left for a minute |
| a mercenary band | becoming a corporation: eight buildings of your own and 30,000 LED, both kept for three minutes, or 120 destroyed enemies |
| zealots | restoring the empire they once had: half of all buildings in the valley (at least eight) held for three minutes, or 50 enemies won over |

When the time begins to run your enemies know it, and turn on you.

**One slider from 1997 to today:** with AI HD art, "Original to modern" on the Graphics page blends the original pixels (left) into the HD art (middle) and on into a modern look (right): relief, soft shadows, shining metal, moving water, and fires and explosions that light up their surroundings. Every step between is a blend. Menus and films stay unlit. Shots and explosions become three-dimensional fire: lit fireballs with shock waves and sparks, glowing tracers, energy beams with lightning in them, and missile trails. It is drawn by all three renderers; full strength held 240 frames a second at 2560x1440 in a test battle of 80 units on an RTX 3080.

**Modern art:** at the right end of that slider every vehicle, soldier, ship, building, tree, LED flower and build-menu icon is a picture of a 3D model that was built after the original drawing. Sites grow in stages, damage leaves burnt holes, soldiers fall, ships sink in a ring of foam, and vehicles and buildings leave wrecks and ruins behind for a while. In War of Attrition countries, companies, mercenaries, zealots and rebels have vehicles and soldiers of their own. **These pictures (about 500 MB) are not in this repository.** Without them the slider still works, with the AI HD art under the modern light.

**Paint:** your vehicles, your buildings and the uniforms of your soldiers can each be painted whole, in 14 colours or in the colour of your army (PC Settings, System). Glass, tracks and guns keep their material.

**Every side has its own fire:** in War of Attrition, from the middle of the slider upwards, zealots shoot in purple, mercenaries in acid green with gold, everybody else in the colour of the uniform, so you can tell whose shots cross a large battle.

**Signs, flags and logos:** the turning "Ledus" sign of the original stands in every base and shows the emblem and the name of its owner: a worn flag for a country, a clean logo for a company, a badge with a price tag for a band, a crest for zealots, and for rebels the sign they left with a fist sprayed over it. There are 80, drawn for this remaster by `tools/emblems/make_emblems.py`.

**Banners:** the menu shows who fights whom. Zealots carry a crowned, winged sword with a halo above a praying crowd, mercenaries a skull struck on a coin with rifles and a profit chart made of cartridges, countries a fortress in a wreath, companies a drop of LED in a gear. They are drawn by the remaster itself.

**You choose what counts:** the **Victory** button in the briefing, before you press "To war", offers every way (the default), war only, one of the goals of your role alone, or holding out for twenty minutes.
Beating everybody always ends the war, whatever you choose. The choice is saved with the game.

**Three kinds of maps**, or one by chance: Open Sea, where every army has a harbour and a fleet; Coast, a bay that only two countries share while the others are
landlocked; and Landlocked, without any sea.

**LED is what every war is about.** The richest fields lie between the armies in the middle of the land and coast maps, armies prefer targets beside rich fields and rivals with full stores,
and news tells you when somebody runs out. Oil comes second, and a few wars are fought over it.

**Every war has a cause**, drawn by chance: a border dispute, a war for oil, the rise of an empire, an arms race, revenge for a lost war, a broken treaty, a failed
harvest, the fall of the old order, a hostile takeover, a broken contract, a resource monopoly, a stolen formula, a price war, nationalisation or unpaid debts, and
by the water control of the sea or access to it. It decides who starts with the larger army, the larger base or the fuller stores, who bears a grudge, and what kind of leader
each army has. The enemies then decide by their situation whom to attack and why, when to hold back and with whom to make peace.

**Who they are:** War of Attrition is set about twenty years after the campaign. LED U.S., the company you served there, has broken into ten, from the workshops to the laboratories, and its founder is missing. The companies hold the power, the countries fade. Before each war a page tells in a line or two who the armies are. The stories are ours, set in the world of the campaign and its video messages.

**Free war or story:** the first button of the menu. A **free war** (the default) has a random cause, and you choose the sides: Country against Country (the default), Country against
Company, Company against Country, Zealots against Mercenaries, Mercenaries against Zealots, a mercenary band against countries, Company against Company, or by chance. The first one named is you; with four armies it is
two allies against two. The **Mercenary Story** and the **Zealot Story** are two long, branching tales: victory, defeat, a betrayed ally and your own answers decide which chapter comes next.
Later versions continue them, and your progress is kept (`large\STORY.TXT` and `large\STORYZ.TXT` in your user folder).

**Countries and companies start differently.** A country has a base grown over many years, more oil, plenty of seeds and rich LED fields around it, but little refined LED. A company has half as
much refined LED again and mercenaries under contract from the first day, but a smaller base, fewer soldiers of its own, less oil and worn-out fields.
When countries fight companies, every country also holds more of the map: two outposts at LED fields towards the middle, each with a refinery, a power plant, a turret, a harvester and guards, and one of them claimed by law.
Every company has a few assassins from the first day, and investors who send LED every minute, as countries call up conscripts for nothing. Their number comes from test wars, so that neither side has the better chances.

**Spies, diplomats and lawyers.** Only countries have spies. A company sends lawyers, who can negotiate like a diplomat. Both can claim land with LED or oil: they go to the nearest field and need ten seconds there. Every army can
hold three claims, and posts and the minimap show the border. A lawyer's claims make the company's own troops stronger, a diplomat's claims make the allies of his country stronger and
less likely to change sides, each by 6 per cent in attack and 3 in defence. Rivals build three times as slowly on claimed land. They can make a counteroffer, which the owner may refuse, or take the claim over with
twice as many fighters. A diplomat also opens trade between allied countries, which gives back a tenth of all costs. A lawyer who wins a negotiation gets mercenaries a quarter cheaper for three
minutes and a look into the books of the other side.

**Attacks planned with allies.** The panel of alliances has a page for plans. Choose an enemy and either his most valuable building or the place you look at. Your allies gather at a marked meeting point,
say when they are ready, and set out with you when you give the word. They can also be asked to guard your base. An ally who is about to change sides does not follow your plans.

**A better computer player.** Computer armies save for harvesters before they run out of LED, compare their strength with the defenders before they attack, and attack together with their allies.

**They also fight differently.** A country's troops cost a fifth less, and every battle won makes its whole army hit 4% harder and take 2% less damage, up to five times; a lost
battle takes one step back. Victories do not move a company's soldiers, but money does: companies hire outside mercenaries, or give **combat pay** (press A), a minute of 20% more damage and 10%
less harm for a very high price.

**Zealots against mercenaries is a war about what LED is.** L.E.D., the Life Evolution Drug, gives years and strength. To zealots it is the blessing of the land, given to those who love it and never to be sold. To mercenaries it is a claim to corporate immortality: whoever owns enough of it need never die, and neither need his company. The briefings, the army descriptions and both long stories are built on this.

**Zealots despise mercenaries,** most of all because they change their allegiance so often. For a zealot there is one flag. Zealots hit anybody who fights for money 20% harder, never hire them, never take them in and never form an alliance with a company or a band.
Mercenaries think no better of them: blindly devoted fools, bound to nations that keep failing in a world that belongs more and more to private companies. In a war between the two, each side has its own briefing.

**Mercenary bands:** A band has no base and few soldiers, and the fewer they are the harder they hit. Send a negotiator into an
enemy building to take over a base, or beat an army until it surrenders and hands you everything. Rival bands do the same.

**Alliances:** press **A** in War of Attrition. Armies ally as countries do: weaker ones join against the strongest, gifts and kept treaties earn trust and broken ones
cost it. An army that is beaten can surrender on terms: it joins the victor's alliance and pays half of its LED and oil. You can demand that, refuse it, or surrender
yourself. Allies see what you see, share LED and oil (you can turn that off), defend each other's bases and wear two-tone uniforms in your colour and purple.
Your alliance wins when no enemy is left outside it. Some armies are allied from the first day. An alliance holds as long as it pays: a losing side, a weak friend
with full stores or old wounds can make an ally change sides or turn on you. The panel shows who is loyal, uneasy or about to go. Some beaten armies never surrender:
they become rebels, talk to nobody and find new volunteers. Each group has a name of its own that tells what it left, a country, a company, a band or an order of zealots.

**Uniforms** show who is who: a country wears one colour, a company adds white, rival allies add gold, rebels wear orange over their old colour, and hired mercenaries
black with the colour of their employer.

**Countries and companies:** every army, yours too, belongs to one of them. Companies fight with mercenaries, who stay as long as they get their pay every minute.
Countries call up conscripts, who fill the gaps of a shrunken army and are loyal unless their leader is failing or the country is close to its end. A soldier who is
about to die may then change sides, to you or away from you. A country can also hire mercenaries. They cost much more, do half as much damage again and wear black
with the colour of their employer, but a richer enemy can hire them away, and so can you. The more they win, the stronger and the dearer they get.

**Ranks:** a unit that has destroyed 2, 5 and 10 enemies can be promoted to Corporal, Sergeant and Captain, a quarter tougher and more dangerous each time, for much less than
a mercenary costs. A promoted unit looks the part: its edges are trimmed with bronze, silver or gold, soldiers
wear steel, hired mercenaries dark gear, and a small shield beside it shows one chevron, two or a star; the shields of mercenaries are red.

**Uniforms:** saboteurs, spies and assassins can put on the uniform of any enemy in their panel, and take it off again. Nobody of that army or its allies shoots at them then. Four things give them away:
* they change clothes while an enemy looks on,
* a guard sees a saboteur or spy in his own uniform,
* an enemy sees them beside your own soldiers or buildings and nobody shoots at them,
* an assassin attacks.

An army that has seen through somebody is alarmed: soldiers nearby go after him, and for a minute it checks papers, so that no uniform is safe there. The same rules hold for the agents of your enemies: whoever wears your colours
and walks freely among their men is a spy, and your guards will tell you. After loading a saved game everybody wears his own uniform.

**Assassins:** whoever fights for money cannot be a saboteur. Mercenaries have assassins instead, a rank above all others with an icon of its own, a red dagger. They sabotage nothing, they kill.
A mercenary on foot, hired by a country or serving a company or a band, can become one after 10 to 30 kills. A vehicle counts as much as three soldiers, so ten vehicles are enough, while someone who fights
only soldiers needs thirty. Select him to promote him. No other unit costs as much, and he wants the highest wage too. In return nobody on foot hits harder: he does three times the damage, a
weakened enemy often falls at one blow, and he takes on light vehicles alone. Every further kill feeds his **bloodlust** and
makes him more dangerous, a soldier a little, a light vehicle three times and a large vehicle six times as much. When it is full he does twice the damage, almost every blow at a weakened enemy kills, and
his icon turns from a red dagger on black to a white dagger on blood red. The enemies' mercenaries can become assassins too.

**Backstab:** sell an ally out and take a part of its stores and some of its units. If it did not keep its side of the bargain or has betrayed you before, few will blame you;
otherwise nobody trusts you any more. Countries and companies remember betrayals in later wars.

**R&D:** every army has a Research centre. Select it to develop better armour and better weapons for vehicles, three levels each, for LED and time. New vehicles then
come out improved: a quarter tougher or a quarter more damage per level, a fifth dearer, and more metallic to look at with each level. Vehicles you already have can be improved for a price, and you can go on
building the standard ones. The enemies do research too.

**The price of mercenaries:** press A and choose "Mercenaries". Pay what a group asks, offer less, or pay more to be trusted. A war that goes badly, missed paydays, broken treaties
and a richer enemy raise the price; victories and a good name lower it. A group nobody trusts is cheap and easy to beat down, but quicker to betray you, and so is one that got less
than it asked. Mercenaries go to the highest bidder and have no loyalty, only a memory of their pay. The longer an employer has paid them on time, the harder they are to bribe or hire away; double pay and bonuses count
extra, and two half paydays count as a missed one. After the third missed payday in a row they begin to leave: some join an enemy who can pay, others abandon the war altogether. A higher rank costs
more everywhere: wages, promotion, repairs, vehicle upgrades and bribes. Countries pay their promoted veterans too.

**Sending an agent:** press A and choose "Send agent" to find him, pick his mission, then click the name of the country, company or band he should go to. He walks there by himself.

**Saboteur, spy or envoy:** an agent's mission decides which one he is, and a small icon beside him shows it: a bomb, an eye, a white flag, a pair of scales or a speech bubble. A country
sends diplomats, a company lawyers and a mercenary band negotiators. After five seconds in that role nobody shoots at them by themselves and no stray shot hurts them. Somebody can still kill one on purpose:
then the conscripts of his country fight harder for a minute (mercenaries do not care), and his side and its friends turn on the killer. Whoever kills a spy or a saboteur is proud of
it, and his whole army fights harder for a minute.

**Upgraded vehicles** carry a small cogwheel with one to three lights. There are three ways to get one. Research improves all vehicles. Beside a vehicle factory or a repair centre a
vehicle can be upgraded at once, without any research, but that costs more than a new plain one: select the building. And a vehicle that was badly hit in battle, has destroyed
an enemy and comes home to be repaired is upgraded for nothing more than the repair.

**What you know about the enemy:** the minimap does not show enemies until a spy has reported on them. Give an agent the mission "Report" and send him: you learn where the enemy
stands, what LED, oil, troops and buildings it has, where it is weak and who is the weakest enemy. A report lasts three minutes, or as long as the spy stays there; buildings stay on
the minimap. He also copies what that enemy's own spies have found out. Press A and choose "Spy reports" to read them.

**Spies have motives of their own:** money, fame, revenge or duty. You can buy an enemy spy with everything he knows, and a rich enemy can buy yours, for a lot of LED.

**How loyal your troops are** is up to you if you want: press A and choose "Loyalty". The more loyal they are the harder they fight, but the more of them turn rebel when you are
losing. They come nearer to the level you choose every minute, while pay, victories and defeats go on changing it. "Natural" leaves it all to the war.

**The zealot mission:** War of Attrition has a mission of its own. You are a zealot who has left his failing nation with about sixty fellow believers in the nation, most of them on foot and without a base, to take the land back
from three armies of about 150 units each. They love their nation with the devotion of a religion. Every battle you win raises that faith and every battle you lose lowers it. Faith makes you hit harder and take less harm, and the
higher it is the more enemies come over to your cause.

**Zealots:** now and then one of the most loyal turns into a zealot. He does almost half as much damage again and wears white.
He is much harder to turn than a loyal soldier. Zealots pray to no god. They are devoted to the idea of their country as others are to a religion. All zealots of an army share this faith:
it rises with every battle won, falls with every battle lost, and with it their strength and their power to win others over, even enemies. Each defeat in a row costs more faith, and
after the third it is gone: the zealots fight like ordinary soldiers until the next victory brings it back. From faith 5 of 9 on
the **Blessings of the Faithful** are upon them: with every step of faith they hit harder and take less harm still, and their wounds close by themselves. The flame of a blessed zealot burns under a golden ring.
A flame marks a zealot, grey ashes one who has lost his faith. If one does rebel because you are losing, up to twelve troops and vehicles near him go with him, however loyal they were.

**Loyal soldiers:** a few soldiers in every army are exceptionally loyal, and long service and victories make more. They do a quarter more damage and take a fifth less. But when their
side is losing, they are the ones who refuse to accept it: they may march off and fight on as rebels in orange, against everybody.

**Agents:** the saboteur of the original is a spy and a diplomat here. Every army starts with one, and the alliance panel hires more. Select him to choose his role; he can change it at any time.
Only a saboteur can sabotage a building (as in the original), and only armies that do not fight for money have saboteurs. A spy steals supplies, sows distrust between allies, reports, hides in an enemy army in its own uniform and hurts it from within, or bribes its soldiers.
A diplomat (for a company: a lawyer) negotiates and claims land.
The enemies have agents too, and your pointer still shows a disguised one as a target.

### Choosing a war, and outposts near you

New Game, War of Attrition opens a list of every kind of war: free wars between two sides, the five stories and the Zealot Mission. It scrolls with the mouse wheel, the arrow keys, the bar beside it or a controller. After that you choose the size of the armies and the map.

So that nobody has to search a huge map for the war, the enemies have small outposts near your base, and on the great maps more of them on the way to each enemy. Some are fortified and guarded, others are not. Scouts show you the nearest ones when the war begins. Soldiers on foot can take any building that is far from the base of its owner: put them beside it, with no armed defender near, for eight seconds, and four more for each level of its walls. Your enemies can do the same to you.

The game waits while the page of alliances or an offer is open. An army you refuse holds it against you and does not ask again for a long time; after a second refusal it never does. Allies keep their word for at least seven minutes, twelve on the great maps, and then need a real reason to break it.

### Formations, and time to read

Every army begins in formation and faces the middle of the map: tanks in front, soldiers behind them, rocket launchers at the back and jeeps on the flanks. Countries hold a line of platoons, companies and mercenaries attack in a wedge, state companies march in columns, zealots stand in a crescent and rebels in loose squads. The war waits until you have read what it is about and click "To war".

### Unpaid wages and debt

These are two different things. Mercenaries who miss three paydays may walk away or join an enemy; only soldiers on foot do that. What you cannot pay also becomes a debt, which grows by a tenth every minute. You are warned twice. Then your creditors come at every payday, first for vehicles and then for buildings, until the debt is gone. You can pay it off at any time on the page "Mercenaries: hire and pay". Your enemies can go into debt as well.

### Leaders
Every army has one leader: a company a **CEO**, a country a **President** or an **Emperor**, mercenaries a **Director**, zealots an **Inquisitor**. A leader takes a sixth of the damage, hits twice as hard, and is better kept near the
troops than in front of them. An assassin has about one chance in three to kill one, every half minute. Press A and use the button to find yours; the panel at the bottom of the screen has the special ability.

| Leader | Units within 8 cells | Special ability |
| --- | --- | --- |
| CEO | 15% more damage, for 5 LED each every 10 seconds | Hostile takeover: buys an enemy building below 40% strength for twice its price, every 2 minutes |
| President, Emperor | soldiers take 20% less damage | Call to arms: 6 conscripts for 300 LED, every 3 minutes |
| Director | each kill pays 10% of the victim's price | Better offer: hires up to 3 enemy mercenaries, every 2 minutes |
| Inquisitor | never change sides, 25% more damage below half health | Judgement: a beam with five times the damage, and one chance in ten that each enemy beside the target joins you, every 90 seconds |

When a leader falls, the army does 15% less damage for a minute. After three minutes a new one can be hired for 2000 LED. Rebels hire nobody: after a minute the most experienced of them takes over. The computer's armies use all of this too.

### Rebels, state companies and the troops of every side
**Rebels:** the menu has a side "You: Rebels" and a **Rebel Story**, a branching tale of its own. A rebellion has one of ten causes, from an empty ballot box to half a year without wages. Any unit can be the
one that breaks ranks first. That unit becomes the leader, and the aim of the rebellion decides what it is called: President, CEO, Director or Inquisitor. A leader hits twice as hard and is very hard
to kill; an assassin may manage it, but the odds favour the leader. When a leader falls, another unit takes over after a minute. Every cause has a victory of its own, such as founding the free state or collecting the wages.

**State companies:** "You: 30%, 50% or 70% Company" leads a country that is run like a company, or the other way round. The share decides how much of each side it has: conscripts or paid soldiers,
spies or lawyers, victories or combat pay, raw or refined riches.

**The build menu shows your own troops:** behind the original entries of a barracks and a vehicle factory stand those only your side has. They cost LED, which is paid when they are ready; click again to cancel.

| Side | Barracks | Vehicle factory |
| --- | --- | --- |
| Country | Mercenaries, Loyal guard, Diplomat | Guard tank |
| Company | Mercenaries, Assassin, Lawyer | Prototype |
| State company | Mercenaries, Loyal guard, Assassin, agent | Guard tank, Prototype |
| Mercenary band | Veterans, Assassin, Negotiator | Raider |
| Zealots | The faithful, Saboteur | Oath tank |
| Rebels | Volunteers, Saboteur | Stolen tank |

**Saved games:** units that were on a long march go on after loading. The original forgets their way.

### Tutorial

The game came with a printed manual that new players do not have, so **New Game > Tutorial > The Basics** teaches the game on a small new map: moving the view, selecting, orders, power, oil,
LED, sowing, building an army, defence, transports, repairs, aircraft, sabotage and a first battle. Its 29 lessons end when you have done what they ask for, and Next skips one. The map is new and
contains nothing of the original; units, buildings and ground pictures come from your own copy of the game.

**New Game > Tutorial > War of Attrition** explains the new mode in twenty-five lessons on one of its own maps: countries and companies, the panel of alliances, gifts and treaties, agents and spy
reports, fortifying, research, vehicle upgrades, ranks, mercenaries, loyalty, zealots and the effect of victories. You do each thing yourself while the other countries sleep. After the last
lesson they wake up, and the lesson becomes a real war.

### New around the game
* **A launcher** with settings, building, AI tools, mods and crash reports.
* **Mods:** files or zips in a folder replace game files without touching the originals.
* **Crash reports** that you can read, delete, or choose to send.

Some oddities are kept on purpose, because they are part of the original. One example: loading a saved game gives you some free LED.

## Build the game
The game program is made on your PC, from your own copy. You need:
* your own `LED.exe`: 394,752 bytes, window title "V1.15b", SHA-256 `c816c3a9…1f0d`. Other versions are refused.
* Visual Studio 2022 with C++ (or its Build Tools). It brings CMake and Ninja with it.
* Python 3.10 or newer, with the packages in `tools/recomp/requirements.txt`.

Except by the installer, and only if you agree there, nothing is installed or downloaded for you. If something is missing, you are told what it is and where to get it.

### With the installer
Download `ledwars-hd-remaster-setup.exe` from the [releases](https://github.com/glhj2814/The-L.E.D-Wars-Decomp/releases) and start it. It asks for the folder with your `LED.exe`, installs the launcher and makes
the game. If Python or the C++ compiler is missing, it shows what it would download, from python.org and Microsoft, and does so only if you agree. The compiler needs several GB.
The installer is not signed, so Windows may warn about an unknown publisher. Removing it in the Windows settings keeps your saves, your game folder, Python and the compiler.

### From the launcher
1. Start `ledwars-launcher.exe` and choose your game folder on the Game page.
2. Open the "Build the game" page. It looks at your PC and shows what it found. This stays on your PC.
3. Choose what the game draws with: Direct3D 11, Direct3D 12 or OpenGL 4.3. The recommended one is already marked. One that cannot run is grey, with the reason.
4. Choose whether to install **War of Attrition**, the extra mode with huge maps. Without it you have the original campaign and multiplayer with all improvements.
5. Press "Build the game".

Only the renderer you chose is built in. To change it, or to add or remove War of Attrition, build again. Your saved games stay. The new `ledwars.exe` goes into your game folder. The one before is kept as
`ledwars.old.exe`.

A release holds the source in the `source` folder next to the launcher. The launcher also finds the source if it is inside it. If yours is elsewhere,
use "Choose source folder".

### From a command prompt
In the source folder:

    python -m pip install -r tools/recomp/requirements.txt
    python tools/build_game.py --game "C:/Games/LEDWARS" --renderer d3d11

`--renderer` is `d3d11`, `d3d12` or `opengl`. `--attrition no` leaves out War of Attrition. `--dry-run` only checks what is needed. `--jobs` limits how many files are compiled at once.

### By hand
In an "x64 Native Tools" prompt, in the project folder:

    python -m pip install -r tools/recomp/requirements.txt
    cmake -G Ninja -B build/cmake -DCMAKE_BUILD_TYPE=Release -DLEDWARS_EXE="C:/Games/LEDWARS/LED.exe"
    cmake --build build/cmake

Then copy `ledwars.exe`, `ledwars.pdb`, `ledwars-launcher.exe`, `ledwars-smk.dll` and the `tools` folder from `build/cmake` into the game folder.
`-DLEDWARS_RENDERERS=d3d12` or `opengl` builds another renderer, and a list such as `"-DLEDWARS_RENDERERS=d3d11;d3d12;opengl"` builds several (for developers).

## Play
Start `ledwars-launcher.exe`, or `ledwars.exe` directly. Original files are never changed: saves and anything else the game writes go to `userdata\` next to
`ledwars.exe`.

* **PC Settings:** in the title screen's Options menu, or press **Esc** in a mission and choose PC SETTINGS. They work with mouse, keyboard and controller,
  and apply at once; only the graphics card needs a restart.
* **Locked out by a setting?** Hold **Shift** while starting, or start with `--reset-pc-settings`.
* **Alt+Enter** switches between window and full screen. **Esc** (or **O**) in a mission opens the game's own options, with Save and Load, and pauses.
* **Mouse:** the wheel scrolls the map, the middle button drags it, and the side buttons find the constructor and the last attack. All can be changed.
* **Music:** put your disc's tracks in `music\track02.wav`, `track03.mp3` and so on (wav, mp3, flac, wma), or insert the disc. Then turn on "Music" in
  the title screen's Options menu.
* **Your own battle sounds, War of Attrition only:** put clips (mp3, wav, m4a, wma) in a folder `woa_sounds` next to `ledwars.exe`. One of them at random replaces the
  cry of a fallen soldier, and the one with "fah" in its name, or `defeat.mp3`, is heard when an enemy surrenders or is destroyed. Without clips you hear the original
  sounds, and the campaign always does. The clips are not part of the download, because other people made them. The launcher opens their pages for you (page Build):
  [fah](https://www.myinstants.com/en/instant/original-fah-91906/), [guha](https://www.101soundboards.com/sounds/23987221-guha-calebcity),
  [oah](https://www.101soundboards.com/sounds/24021346-oah), [calebcityj](https://www.101soundboards.com/sounds/23987222-calebcityj) and
  [he needs some milk](https://www.101soundboards.com/sounds/31294196-he-needs-some-milk-sound-effect-hd). `battle_sounds.txt` in the download (here in `docs`) has the steps.
* **Mods:** files in `mods\<name>\` replace game files with the same path, for example `mods\mymod\gfx\title.pcx`.
  A `.zip` file in `mods\` works the same way; it is unpacked once into `userdata\modcache`. Programs inside a zip are left out.
* To start a game, choose New Game on the title screen, then a difficulty.
* **Selecting:** **T** takes all units of the same type in view, and pressed twice on the whole map. **F** takes all fighting units, **E** all units in view, **I**
  goes to the next idle worker, **G** goes to the selection. The Help page on the title screen lists all keys.
* Problems are written to `ledwars.log`.
* If the game crashes, it saves a report in `userdata\crashes` (the last 20 are kept). Read, delete or send reports on the launcher's Crash reports page.
  Sending opens a filled-in issue on this project's GitHub page in your browser. Nothing is posted until you submit it there, and issues are public.
  Names, folders and network addresses are taken out of the report. Keep `ledwars.pdb` next to `ledwars.exe` so that reports name the functions.
  Anyone building a fork can set their own project with `-DLEDWARS_REPO=owner/name`, or leave it empty to remove the send button.

### Art style
| Look | What it is |
|---|---|
| Original | the game's own pictures: sharp, smooth or blocky |
| Upscaled pixel art (default) | everything redrawn at three times the size with smooth edges, films included. Needs nothing extra |
| AI HD art | units, buildings, ground, effects, menus, text and films upscaled at four times the size from your own game files, then held to the shapes and colours of the original, with surfaces that suit the material: metal, concrete, wood, cloth, glass, soil, grass and water |

**The AI tools are optional.** Nothing is downloaded unless you agree. You do not need them to play.

To use them, open the launcher's "AI upscaling" page and press "Set up AI tools". It shows what each tool is, its download size, its size on disk
and its licence. You tick what you want. Setting up needs 64-bit Python 3.10 to 3.13, which the launcher does not install. The AI engine is large:
several GB on a PC with an NVIDIA card. Without an NVIDIA card, making HD pictures and films is very slow. The same page can remove the tools again.

The work is done on your PC, from your own game files. Before a job has made its files, the page shows the space it needs and the free space. While a longer job runs,
it shows the time left.

| Job | Space needed | Time measured |
|---|---|---|
| HD art | about 210 MB | about 6 minutes |
| HD films | about 140 MB | about 4 minutes |
| Enhanced sound, with the speech of the films | about 70 MB | about 15 seconds |

The times are from one PC with an RTX 3080 that was doing other work too. Yours will differ.

Enhanced sound cleans up the sounds and film speech. It uses no AI model. If you choose, "Add AI voices" then adds high tones to the voices with an AI
sound model. What an AI model adds is invented: it was not in the original.

### Multiplayer
Choose New Game, then Multiplayer, on the title screen. One player chooses Host Game. The others choose Local Network to find it, or By Address and
type the address of the host's PC. The lobby that follows is still a window of its own.

* The host's PC needs TCP and UDP port 47621 open. Windows may ask about its firewall the first time.
* Everybody needs the same version, mods and scenario.
* There is no password and no encryption: play with people you trust, on a network you trust.
* If the host closes the program, the match ends for everyone.

## Not finished
* Multiplayer was tested with up to four copies on one PC, not yet between two real PCs. Reports are welcome.
* It was only run on one PC (Intel Core i9-12900K, NVIDIA RTX 3080, Windows 11). Slower PCs and AMD or Intel graphics are untested. What the Automatic preset picks for other cards is an estimate.
* The largest battles, four armies and about 800 units, run at 144 to 165 frames per second on the same PC, with 2 to 3 pictures in a thousand late.
* War of Attrition has been tested mostly by scripts and in short wars. Expect the balance between the sides to change.
* At 2560x1440 on the same PC, with no limit, a battle of 80 units ran at 480 to 535 frames per second and a quiet mission at about 1360 (25-second tests).
* 4K (3840x2160) held 60, 144 and 240 frames per second in tests with an RTX 3080, but above 60 it has not been seen on a real 4K screen.
* A test script has won all 14 missions, but no one has played them all by hand yet. Reports are welcome.
* The multiplayer lobby and the windows for opening and saving files are still ordinary Windows dialogs.
* There is no Linux or Steam Deck version.

## What's next
This is an alpha, and more is coming soon:
* **Your suggestions:** features and tweaks that players ask for. Post yours under Issues.
* **Story updates:** War of Attrition has one long story, and updates will carry it on.
* **Other platforms**, such as Linux and Steam Deck. Nothing is ready to try yet.
* **A Vulkan renderer.** Not started. The game draws with Direct3D 11, Direct3D 12 or OpenGL today.
* **War of Attrition online.** The mode is for one player for now. Network games run the original multiplayer maps.
* **Your own faction name** in online War of Attrition.

## How it is made
1. **Study.** The program was taken apart with Ghidra. `docs/architecture_map.md`, `docs/symbols.json` and `include/game_structs.h` describe what was found.
2. **Translate.** `tools/recomp` follows the machine code of your `LED.exe` with Capstone and writes it out as C.
3. **Replace Windows 95.** `src` is a new native layer in place of DirectDraw, DirectPlay, the old sound and window calls, and the film player.
4. **Compare.** `tests` runs translated instructions next to the real processor and compares the results.

| Folder | Contents |
|---|---|
| `src` | the native layer: picture, sound, input, files, network, settings |
| `launcher` | the launcher |
| `tools` | the translator, and the tools that make HD art, films and sounds |
| `tests` | the tests |
| `docs`, `include` | notes on the original program and on the file formats used here |

### The PC it was made on
The remaster was made and tested on this PC, mostly at 2560x1440. These are not the minimum requirements: slower PCs have not been tried yet.

| Part | |
|---|---|
| Processor | Intel Core i9-12900K, 16 cores, 24 threads |
| Graphics card | NVIDIA GeForce RTX 3080, 10 GB |
| Memory | 32 GB DDR4-3600 (2 x 16 GB) |
| Mainboard | MSI PRO Z690-A WIFI DDR4 |
| Drives | Samsung 970 EVO Plus 2 TB and SPCC 2 TB, both NVMe |
| System | Windows 11 Home |

### Automatic builds and tests
GitHub builds and tests every change on Windows (`.github/workflows/build.yml`). It has no game, so `tests/standin.py` writes a small program of our own that
takes the place of `LED.exe`. The game program itself is only ever made on your PC. To do the same yourself:

    cmake -G Ninja -B build/ci -DCMAKE_BUILD_TYPE=Release -DLEDWARS_STANDIN=ON
    cmake --build build/ci
    ctest --test-dir build/ci

Before you propose a change, run `python tests/check_repo.py --game C:/Games/LEDWARS`. It finds game files, translated game code and private paths, none of
which may be uploaded. `git config core.hooksPath .githooks` runs the check before every commit. Pushing a tag such as `v1.0` prepares a draft release with the launcher and its tools; a person has to publish it.

| Variable | Use |
|---|---|
| `LEDWARS_DIR` | game folder, if the program is somewhere else |
| `LEDWARS_USERDIR` | folder for saves and settings |
| `LEDWARS_HDDIR` | folder for the HD art, films and sounds, instead of `userdata\hd` |
| `LEDWARS_FPS` | overrides the frame rate setting, 0 for no limit |
| `LEDWARS_SCRIPT`, `LEDWARS_LOG`, `LEDWARS_SOUND` | scripted test runs, see `src/host_media.c` |

## Credits and licence
### The original game
All credit for *The L.E.D. Wars* belongs to the people who made it:

| | |
|---|---|
| Developer | Larian Studios |
| Publisher | Ionos |
| Copyright notice in the program | 1997 Arrakis N.V. |
| Project leader and programming | Swen Vincke |
| Editor programming | Stefaan Decorte |
| Artwork | Piet Dierickx, Kurt Huyghe, Tom Hendrickx, Luc Pollet |
| Music | Kirill Pokrovsky |

These names come from the game's own credits. The full list is in the game, under Credits.

**About "abandonware":** some websites list this game as abandonware. That word has no legal meaning. It does not make the game free or put it in the public
domain, and the copyright still belongs to its owners. So this project:

* contains no game program, art, films, sounds, music or translated game code, in the repository or in its releases
* does not offer the game or link to downloads of it, and cannot help you find a copy
* works only with a copy you already have the right to use.

Please do not post game files, or a `ledwars.exe` you built, in issues, pull requests or forks. **Rights holders:** if anything here concerns you, please open
an issue and it will be dealt with promptly. GitHub's [DMCA process](https://docs.github.com/en/site-policy/content-removal-policies/dmca-takedown-policy) is
open to you as well.

### The remaster
The remaster was made by [glhj2814](https://github.com/glhj2814) with
[Claude Code](https://claude.com/claude-code), using Ghidra, Capstone, Python, Visual C++, CMake and Ninja, and optionally 4x-SGI, 4x-FSDedither-Riven,
UniverSR and PyTorch. **[LICENSE.md](LICENSE.md)** names every tool, its authors and its licence.

The project's own code is under the MIT licence: use it, change it and share it. That does not cover the original game, or a `ledwars.exe` built from it.
