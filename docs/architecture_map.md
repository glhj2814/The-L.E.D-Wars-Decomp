# L.E.D. Wars: architecture map of LED.exe

Static analysis of the 1997 Watcom C++ Win32 executable (image base 0x400000).
Addresses are virtual addresses in the original image. Names match
`docs/symbols.json`; record layouts are in `include/game_structs.h`. Items marked
(?) are uncertain. Nothing here was confirmed by running the game, except that the
file formats in section 7 were checked with a parser on all shipped files.

Calling convention: Watcom register calls. The first four arguments are in
eax, edx, ebx, ecx, the rest are on the stack.

## 1. Program flow

`watcom_start` 0x449194 -> `WinMain` 0x424f5c:

1. Register window classes (0x424e14), create the window at desktop size (0x424dc8).
2. `ddraw_init` 0x40fb50, `init_palette` 0x42c62c, `alloc_back_buffer` 0x419a58
   (width x height bytes), `load_game_data` 0x422a18.
3. Play `lariono.smk`, `x_intro.smk`, `data.smk` with `play_smk` 0x43570c. ESC skips.
4. Message loop. When `PeekMessage` finds nothing, run one mode function (section 2).

The window procedure is `main_wndproc` 0x424a84. It stores input in globals, and the
mode functions poll and clear them:

| Input | Global | Value |
|---|---|---|
| Character | 0x458568 | last WM_CHAR code |
| Key released | 0x458808 | virtual key, used for F1-F10 and digits |
| Ctrl, Shift | 0x4586cc, 0x4586d0 | non-zero while held |
| Mouse position | 0x488220, 0x488240 | minus the cursor hotspot 0x488230, 0x488234 |
| Buttons held | 0x48823c | bit 0 left, bit 1 right |
| Click | 0x48822c | 1 left released, 2 right released |
| Double click | 0x488238 | |
| Application inactive | 0x458920 | set by WM_ACTIVATEAPP (0x1c) when another program comes to the front; modes then return to the title. The remaster does not pass that message on |

## 2. Modes

Flags are tested in this order and the first one set wins. If the multiplayer lobby is
open (0x4587d0), `poll_lobby` 0x42beb8 runs first in each iteration.

| Order | Flag | Function | Mode |
|---|---|---|---|
| 1 | 0x458760 | 0x40e01c | Tile cutter and collision editor |
| 2 | 0x458764 | 0x41d4d4 | Tile group editor |
| 3 | 0x45876c | 0x4039e4 | Animation editor |
| 4 | 0x458770 | 0x406148 | Building type editor |
| 5 | 0x458774 | 0x43c0fc | Unit type editor |
| 6 | 0x458768 | 0x413020 | Map editor |
| 7 | 0x458778 | 0x433f54 | Mission briefing |
| 8 | 0x45877c | 0x4144c8 | End-of-mission statistics |
| 9 | 0x488208 | 0x40c354 | Credits |
| 10 | 0x45856c | 0x4170f4 | Gameplay |
| - | none | WM_PAINT -> 0x41b6e0 | Title: `title.pcx` under a real Win32 menu bar |

With no flag set the loop blocks in `WaitMessage`, unless the lobby is open. The six
editors are complete, but the shipped menu has no items for them.

Each mode has an "entered" flag that triggers its set-up on the first call: briefing
0x458adc, statistics 0x4583e8, credits 0x457e84.

### Transitions

```
title --Easy/Medium/Hard (0x81-0x83)--> briefing, mission 1
title --Continue (0x80)---------------> briefing, current mission
title --Open .map (0x66)--------------> gameplay
title --About (0x7e)------------------> credits --ESC/Enter--> title
title --Multiplayer (0x71)------------> lobby dialog --Begin--> gameplay (network)
briefing --Enter or button------------> gameplay
briefing --ESC------------------------> title
gameplay --result set and SPACE-------> statistics (mission + 1 on a victory)
gameplay --Options, QUIT--------------> statistics (same mission)
gameplay --Q, net failure, minimised--> title
statistics --Enter/ESC/button---------> briefing, or title after a network game
briefing for mission 15 or 16 --------> plays outtro.smk --> credits
```

* `handle_menu_command` 0x424388 receives the menu. Commands that start something call
  `hide_title_menu` 0x423ff0, which removes the menu, hides the cursor, captures the
  mouse and stores the client rectangle at 0x46b050.
* `show_title_menu` 0x4240f4 undoes that. It does nothing while a mode flag is set, so
  clear the flag first.
* Difficulty 0x45891c is 2 easy, 1 medium, 0 hard. It adds 2000 LED per step to player
  0's starting stock (0x4255d4).
* `end_mission` 0x416e0c clears 0x45856c and sets 0x45877c.
* To test mission N, set 0x45881c to N and send command 0x80; commands 0x81-0x83 all start mission 1.
* The current mission is 0x45881c. In the briefing `+`, `-`, `*`, `7` and `9` change it.
* The briefing plays extra videos before missions 1 (`chuck`), 4 (`oil`) and 9 (`tank`).

### Network game start

`multiplayer_dialog_proc` 0x42a884 owns the lobby. The host's Begin button sends
message 0x6a with a random seed of 1 (0x42a1d4) and calls `start_network_game`
0x42a3b4; clients do the same on receipt. That function resets all game globals
(0x42a210), loads the chosen map and `.dat`, then sets 0x4587d4 and 0x45856c.

Lobby messages: 5 player left, 0x64 join, 0x65 player data, 0x66 full player list,
0x67 removed by the host, 0x68 player slot, 0x69 map name, 0x6a begin.

## 3. Timing

### Frame and tick

`game_frame` 0x4170f4 draws one frame per idle iteration. **There is no frame limit.**
Simulation steps are separate:

```
now = timeGetTime()
if tick_every_frame (0x45874c) or now - last_tick (0x462358) > interval (0x458714):
    last_tick = now
    single player: tick_single_player 0x416cec
    network:       tick_network 0x416b78
```

* The interval is 50 ms by default and the test is strict, so about 19-20 ticks/s.
* At most one tick runs per frame; lost time is not made up.
* The Game speed slider sets 10-100 ms, through order 0xd9 so that all players agree.

### One tick (0x416cec)

1. Advance 0x458724 and the game tick 0x4585cc.
2. Stamp new orders (0x428ad8), then run them (0x4280e4).
3. Stop here if paused (0x45871c).
4. Clear every player's alive flag (0x42d38c).
5. `update_buildings` 0x407bf0: production, resources, power, construction, AI.
6. `update_units` 0x4397c8 -> `update_unit` 0x439108 for each unit on the map.
7. Set `tick_happened` 0x458728.
8. `update_projectiles` 0x442d94.
9. `ai_step` 0x436120: full work every 100 ticks.
10. Every 20 ticks (0x458720): `grow_led_fields` 0x416ab4.

`update_unit` counts down reload and wait, burns aircraft fuel, follows or requests a
path, then runs the handler for the unit's command:

| Command | Handler | Command | Handler |
|---|---|---|---|
| 0 idle | 0x43a6fc | 9 unload | 0x43704c |
| 2 attack unit | 0x415a60 | 10 board transport | 0x436dd0 |
| 3 build | 0x40ba4c | 11 attack building | 0x415ddc |
| 4 harvest | 0x41e798 | 12 repair | 0x431054 |
| 5 seed | 0x4327dc | 13 sabotage | 0x431864 |
| 6 seeder home | 0x432ab0 | 14 follow | 0x402058 |
| 7 harvester home | 0x41ea74 | 16 refuel | 0x416258 |
| 8 wait for passengers | 0x436c60 | | |

Path search (`find_path` 0x401194) is a two-front A* limited to 0x800 steps per tick for
all units together. An unfinished search is saved and resumed by the same unit
(0x45890c) in the next tick; other units wait.

### Network lockstep (0x416b78)

`src/net.c` stands in for DirectPlay: the host listens on TCP port 47621 and relays, a UDP answer on the same port lets games be found. Messages are checked for
size, sender and range on arrival (`well_formed`), and orders against the map in the tick they run (`order_fits`), equally on every PC. `tests/net_test.py` runs
two or more copies on 127.0.0.1 and compares their state at every tick; `tests/net_fuzz.py` sends damaged traffic. `src/invite.c` adds the lines for
friends outside the own network to the host's lobby: a button asks the router to open the TCP port (`src/join.c`, UPnP or NAT-PMP), then a code with the
public address and port is shown, and `read_typed` takes it instead of an address. The port is closed when the network thread ends. Only when the router
does not tell the address, a second button lets the host ask a STUN server of Google, else Cloudflare (`join_ask`); never by itself. `tests/join_test.py` checks this against a pretend router and server; it is untested with real ones.

Each tick sends this player's orders and a ready message, then waits for the others in
0x428c50 (3 s timeout, then resend). Results: 0 lost, 1 waiting, 2 tick done. A checksum
of unit state (0x40eea0) is compared; a mismatch writes debug dumps (0x40f1b8).

### Things that run per frame, not per tick

These depend on the frame rate and need a limiter or a time base on a modern PC:

* Map scrolling (0x43f730): pixels per frame, accelerating up to 0x458844.
* Credits scrolling (0x40c270).
* Palette cycling (0x42c69c): five colours from index 0xb6 step every 32 frames.
* Blinking text and mouse cursor animation (0x43143c).

Unit, effect and projectile animation is safe: it only advances on a tick. `src/smooth.c` draws units, their smoke and shots between the
last two ticks: it changes the positions before 0x4398bc and 0x4435d8 draw and puts them back right after, so the simulation never sees them. Videos and the
briefing text are paced by Smacker or by `timeGetTime` / 66.

### Random numbers

`game_rand` 0x40ee4c always advances a counter (0x45880c). In single player it returns
the C library `rand()`; in network games it returns the counter itself. It is reseeded
with `srand(1)` at every start (0x40ee88). A remaster must keep the call order and the Watcom
`rand()` sequence for replays to match. Weapon visuals use a separate generator
(0x422be4).

## 4. Drawing a gameplay frame

Everything is drawn into one 8-bit buffer at 0x4585a4, in this order:

| Step | Function |
|---|---|
| Clamp the camera 0x458484, 0x458488 | in 0x4170f4 |
| Queue building sprites, find the building under the mouse | 0x407edc |
| Queue unit sprites, find the unit under the mouse | 0x4398bc |
| Queue map overlays (trees) and effects | 0x43759c, 0x434f84 |
| Simulation tick, when due | section 3 |
| Terrain, scorch marks, LED and oil fields | 0x4164d0, 0x40c1c4, 0x4167e0 |
| Sorted sprites with health bars | 0x42948c |
| Projectiles, fog | 0x4435d8, 0x4334f8 |
| HUD, options menu, mouse input, edge scroll | 0x43f730 |
| Choose and animate the cursor | 0x4314d4, 0x43143c |
| Present | 0x40fdd0 |

Input is handled after drawing and turned into orders with `queue_order` 0x425cac;
nothing changes units directly from the user interface. Order codes are in
`game_structs.h`.

Gameplay keys: `o` options, `p` pause, `c` constructor, `h` last attack, `a` ally or war
with the player under the mouse, `s`/`x` stance, `?` screenshot, Enter chat (network),
1-9 bookmarks (Ctrl sets), F1-F10 groups (Ctrl locks), SPACE ends a finished mission,
Shift+Q quits.

## 5. In-game Options menu

| Part | Address |
|---|---|
| Open: loads `gfx\options.pcx` once into 0x458c0c, toggled by `o` | 0x43d718 |
| Close: empty function | 0x43d744 |
| Open flag | 0x458840 |
| Draw and handle, once per frame | 0x43d748 |
| Slider: draws, handles the mouse, returns the new value | 0x43d544 |
| Slider images 0x133 (groove) and 0x134 (knob), loaded on demand | 0x43d4d4 |

Call chain: 0x4170f4 -> 0x43f730 -> `draw_hud` 0x43f544 -> `options_menu` 0x43d748.
While it is open the normal panels and unit input are skipped, but the **simulation keeps
running**. The 640x480 picture is drawn over the map with palette index 0 transparent
(0x44869f).

Sliders are at x = 0xdc and are active while the left button is held from 10 pixels above
to 10 pixels below:

| y | Label | Value | Range | Condition |
|---|---|---|---|---|
| 50 | Game speed | 100 - 0x458718 | 0-90 | sends order 0xd9 |
| 100 | Scroll speed | 0x458844 | 4-96 | |
| 150 | SFX volume | 0x4588f8 | 0-100 | |
| 200 | L.E.D. speed | 0x458460 | 0-100 | single player |
| 250 | Difficulty | 0x458918 - 6 | 0-26 | single player |
| 300 | Console size | 0x458bf8 | 0-8 | message lines |

Buttons are part of the picture. The code tests the mouse against a "pressed" image, draws
it while the button is held, and acts when 0x48822c is 1:

| Button | Position | Image | Action |
|---|---|---|---|
| SAVE | 0x49, 0x16c | 0x491e04 | 0x416f44 |
| LOAD | 0x4c, 0x1a4 | 0x491e08 | 0x417044, single player; then abandons the frame (0x458908) |
| RESUME | 0x1b4, 0x16c | 0x491e00 | clears 0x458840 |
| QUIT | 0x1b4, 0x1a4 | 0x491e0c | 0x416e0c |

If the picture is missing, the function draws a plain text menu instead.

**Adding "PC Settings".** The picture has an unused framed area at about x 244-395,
y 360-448, between the two button columns. Suggested approach:

```
in the options handler, after the four buttons:
    draw "PC SETTINGS" in the free area with draw_text_format 0x43056c
    if left click inside it: clear the click (0x48822c), set port_page = 1
if port_page: draw the remaster's own page and skip the original controls
```

Keep the new settings out of the order stream, because they are local to one computer.
Do not show the page during network play if it can stall the message loop. The title menu
is a real Win32 menu (resource MENU_1), so the same page can also get an item there; menu
command numbers 0x66-0x83 are taken.

## 6. Resolution

`screen_width` 0x45859c (640) and `screen_height` 0x4585a0 (480) are initialised data and
no game code sets them to anything else. They are used widely, but several places assume
640x480.

Follows the variables:

* Display mode, back buffer size, clip limits of the blitters, camera clamping, sprite
  culling, mouse limits, edge scrolling, "centre on" commands, pause and timeout text.
* The right-hand build and information panels, placed at width - 128, - 212 and - 412.
* Radar (0x430a74), placed relative to the height.

Fixed and must change for another size:

| Address | Problem |
|---|---|
| 0x40fdd0, 0x40fec0 | present: 480 rows of 160 dwords |
| 0x4164d0, 0x4334f8 | terrain and fog: right edge is column + 20 and bottom edge is row + 15; sizes must also be multiples of 32 |
| 0x457eec, 0x457ef0 | row pitch used by the assembler blitters, static 640 |
| 0x4584a4, 0x4584a8 | pitch and limits of the circle routine 0x41bb38, static 640 and 480 |
| 0x433f54, 0x40c354 | briefing and credits copy width x height bytes from 640x480 pictures, so they would read past the end |
| 0x4144c8, 0x41b6e0 | statistics and title: clamped to 640x480, drawn at the top left |
| 0x43d748 | options: fixed coordinates |
| 0x43cf34, 0x43d148 | message log starts at y 0x1b8; resources are at fixed positions |

The map viewport is the whole screen, with the panels drawn over it. In the original the camera stays
between 0x20 and (map size x 32 - screen size - 0x20) on both axes, so a screen larger
than the map minus 64 pixels breaks the clamp.

Suggested order: scale a 640x480 frame first, then add a wide mode for gameplay only and
keep full-screen pictures at 640x480.

`playing()` in `src/host_win.c` decides when the picture is wide: 0x45856c stays set when a mission is started from inside another one,
so the briefing, statistics and credits flags must be clear as well.

`src/fixes.c` repairs faults of the original: throwing away a map (0x41205c) also clears the selected and hovered unit and building.
The original kept them for one frame of the next map and could crash when a game was loaded with a unit selected.

`no_page_flip` 0x4587b4 is 1 and never written, so the page-flip path (0x40ffac,
0x410060, 0x41008c, 0x4100f4) is dead code.

## 7. Data

### Arrays

| Global | Count | Record | Content |
|---|---|---|---|
| 0x4585f8 | 0x4585fc | 0x266 | units |
| 0x4585f0 | 0x4585f4 | 0x266 | unit types (25) |
| 0x4586b8 | 0x4586bc | 0x114 | buildings |
| 0x4586b0 | 0x4586b4 | 0x114 | building types (28) |
| 0x477288 | 8 | 0x8e | players |
| 0x4585dc | 0x4585d4 x 0x4585d8 | 8 | map cells |
| 0x4585e8 | 0x488248 x 0x488244 | 0x1a | collision, occupancy and path work area |
| 0x4585ec | same as the map | 1 | fog: 0 hidden, 1 seen |
| 0x4584d8 | same as the map | 2 | connected land and sea regions |
| 0x458c5c | 0x458c60 | 0x26 | projectiles |
| 0x488a00 | 0x458af0 | pointers | effects, 0x54 each |
| 0x476048 | 0x4585c0, max 128 | 0x14 | orders for this tick |
| 0x475648 | 0x4585c4 | 0x14 | orders held back until the next tick |
| 0x477718 | ring of 128 | 0x14 | orders sent, for resending |
| 0x48ff50 | 0x458b6c | 0x10 | map overlays |
| 0x45b8d0 | 0x457c30 | 8 | scorch marks |
| 0x458534 | 0x458538 | pointers | images, 0x28 each, reference counted |
| 0x45a060 | 8 | 0x308 | AI state per player |
| 0x488e30 | 8 x 8 | 0x1c4 | AI strength map |

Freed units (flag 2 at 0x21c) and buildings (flag 2 at 0xc8) stay in the array and are
reused. Arrays move when they grow, so code must hold indices, not pointers.

A unit's type record and a live unit share one layout; the same holds for buildings.
Spawning copies the type record and its lists.

### Rules worth keeping

* Resources: 0 LED, 1 power, 2 seeds, 3 oil, 4 unused. A player's stock is `stored`
  (limited by storage buildings) plus `cash` (the unlimited starting amount).
* Refunds: 2/3 of a building's cost, 3/4 for a cancelled unit.
* LED density grows by 1 per growth step. Units of weight 12 or more reset the LED cell
  they stand on.
* Damage, aim, waiting times and sabotage all call `game_rand`. A saboteur has an even
  chance to deal 2000 damage or to capture the building, and is used up either way.
* Victory: every other player that takes part has no unit or building left (0x42d3a8).
* The AI builds towards 1.5 times the strongest rival's unit counts, capped by the
  difficulty value 0x458918.

### Files

All integers are little-endian. Parsing with these layouts used every byte of all 27
shipped maps, `unit.000` and `building.000`.

**.MAP and the map part of a saved game** (0x4121ac load, 0x411ecc save)

```
int32 width, height
MapCell[width * height]
int32 building_count
  per building: Building, then int16 lists:
    producible[producible_count], producible_extra[producible_count],
    attackable[..], unlocks_units[..], unlocks_buildings[..]
int32 unit_count
  per unit: Unit, buildable[..], attackable[..], UnitExtra, passengers[..]
int32 overlay_count
int32 0xabcdef00, then Overlay[overlay_count]   (old files: no mark, 12-byte records)
saved games only: int32 0xbabababa, then fog[width * height]
```

**static\unit.000, static\building.000**: int32 count, then the same unit or building
records.

**.DAT** (0x425888 read, 0x425940 write): text, one setting per line. Keys: `playerN
plays`, `.led`, `.oil`, `.seeds`, `.power`, `.stored_led`, `.stored_oil`,
`.stored_seeds`, `.ai`, `.name`, `.friends`, `.unit_limit`, `.building_limit`,
`.knowledge_unit`, `.knowledge_building` (each prefixed with `playerN`), `counter`,
`handicap`, and `(description)` followed by the briefing text with `#` as line break.

**Saved game**: a `.map` and a `.dat` with the same base name, chosen in a Windows file
dialog (0x4123d0). Scorch marks, effects, projectiles, groups and pending orders are not
in the layout above.

**Replay** (0x40f55c write, 0x40f5fc read): 32-byte input records, one per frame. Because
input is per frame and frames are not paced, replays only match with
`tick_every_frame`. (?) Recording has no caller in this build.

**Other**: `static\col.000` one collision class per ground tile, `groups.000` tile
groups, `animt.000` animations, `luplist.000` translucency tables, `gamepal` 256 six-bit
colours. Pictures come from three files with separate indexes; file 2 holds 32x32 ground
tiles.

## 8. Notes for the remaster

* Keep `Unit`, `Building` and `UnitExtra` as file records and convert them when loading;
  they contain 32-bit pointers that mean nothing in a file.
* Original faults to keep out: the region dump (0x40f00c) reads 26 bytes per cell from a
  2-byte array, and `start_unit_path` 0x401958 divides a cell number by the map height in
  one branch where the width is meant, which only works on square maps (all shipped maps
  are square).
* F1-F10 are accepted as group keys, but the group tables (0x46ad50, 0x46ae50) hold eight
  slots per player, so F9 and F10 reach into the next player's slots. Limit them.
* The build-time divisor 0x4586c8 is 4 after loading data and 10 after a network game
  has reset the globals, so production speed can differ between the first single-player
  game and one played after a network game.

* Hooks: `HOOKS` in `tools/recomp/recomp.py` lists functions wrapped by `src/settings_ui.c` (0x43d748 Options screen, 0x43f730 game input,
  0x43f544 HUD, 0x43143c pointer animation). `PATCH` lists the five instructions that assumed a width of 640.
* Widescreen: `wide_update` in `src/host_win.c` swaps the back buffer 0x4585a4 and sets 0x45859c, 0x457eec and 0x4584a4.
  The width is a multiple of 32, 640 to 1728 (`GWMAX` in `src/host.h`, enough for 32:9; the smallest map of the original is 64 cells = 2048 wide). Options and settings pages are drawn 640 wide in the middle.
  Title, briefing, results and credits too: `page()` in `src/settings_ui.c` moves the back buffer and the pointer for the length of the call, and `sides()`
  fills the rest just before the picture is shown (hooks 0x40fdd0 and 0x40fec0). `page_copy` replaces their picture copies (PATCH 0x4342dc, 0x40c3a9).
* Big films are 640x360. `film_view()` makes `layout()` enlarge them until they fill the window; the empty bands stay outside.
* The game subtracts the pointer hotspot from x but not from y. `mouse_msg` corrects y; otherwise the map cannot scroll up.

HD art (`src/hdart.c`, `src/hdart_list.c` and a half in each renderer): hooks on the blitters note every draw call, the graphics card repeats them at 5x (`HX`, the number in the header of the pack) from `art.pack`
(`docs/hdart_format.md`), and pixels the notes do not explain come from the HD filter. HD films: `src/hdfilm.c` (`docs/hdfilm_format.md`),
handed over by `video_film`. Enhanced sound: `src/hdsound.c` (`docs/hdsound.md`). The game's own 8-bit frame and state stay unchanged.

Saved games: the game trusts every count in a `.map`, so `save_ok` (`src/files.c`) checks the sizes before a load, and a save is tried for write access first.
Kept as in the original: loading adds `difficulty_choice * 2000` LED with the difficulty of now; `handicap=` is read from the wrong place (0x42586a), so the
difficulty is 0 after a load; movement paths, selection, groups, camera, tick counter, random state and some counters are not saved.

### How the remaster does it

* `src/tutorial.c` writes the tutorial map (ground from `src/tutorial_map.h`, made by `tools/tutorial/make_ground.py`) and opens it through command 0x66. The hook of `load_map` 0x4121ac
  knows the map by its ground, places units and buildings with 0x437e7c and 0x406cbc and uncovers the fog; `ai_step` 0x436120 is skipped there. The lessons run in the hook of 0x43cf34.
* `src/crash.c` writes `userdata/crashes/crash-*.txt` on its own thread, without the heap, and masks private text. Exit code 70.
  Heap corruption and fast-fail crashes end the process before it can run.
* Renderers: `src/video.h` is the interface and `src/video.c` picks one. Direct3D 11 is `video_d3d11.c` with `hdart_d3d11.c`, Direct3D 12 is
  `video_d3d12.c`, Vulkan 1.1 is `video_vulkan.c`, OpenGL 4.3 is `video_opengl.c`. The CMake option `LEDWARS_RENDERERS` says which ones are compiled; a player's build has one,
  named in the resource `RENDERERS` of `ledwars.exe` for the launcher. Both Direct3D versions use the shaders in `hlsl_frame.h` and `hlsl_art.h`.
  Vulkan uses the same text as SPIR-V in `spirv.h`: after a change run `tools/spirv.py --dxc dxc.exe` (`--check` tells whether it is needed). `vulkan-1.dll` is loaded when the game
  starts, the headers are in `third_party/vulkan`; `LEDWARS_VK_DEBUG=1` in a scripted run turns on Khronos' validation layer, if it is installed.
  A change there must also be made in the GLSL of `video_opengl.c`. With several in one build, the environment variable `LEDWARS_RENDERER` picks
  one, and `LEDWARS_D3D_DEBUG=1` in a scripted run writes the messages of Direct3D 12's own checks to the log.
* Frame timing: a picture is drawn first and then waits for its moment (`frame_wait`, called by each renderer just before showing it). `tests/frame_times.py` plays by itself and lists late frames; the goal is at most 1 to 2% missed slots at every offered rate. Enhanced sounds are read by a thread at the start, because reading them at the first shot froze the picture for up to 0.1 s.
* `launcher/look.c` draws the launcher with the game's font (`FONT1.PCX`), logo (`TITLE.PCX`) and buttons (`OPTIONS.PCX`), read from the player's copy at every start, and writes `userdata/look/ledwars.ico`. Without them it is drawn plain. `tools/icon.py` makes the icons inside the programs while building: game art only in `ledwars.exe`, a plain one in the launcher, which may be given away.
  Also from `OPTIONS.PCX`: the screen frame around a page (`look_frame`), the gauges with their blue lights (`look_gauge`), the - and + plates (`look_plate`); `%` from `FONT3.PCX`; the pointer from
  `STATIC\IMAGE_D.000`. The game's own menus make no sound, so the launcher makes none.
* `ledwars-launcher.exe --paint FILE` paints bitmaps for the setup program (`look_paint`; the file, UTF-16, names one a line: path|w|h|kind|word). `installer/setup.nsi` calls it while it runs, so the logo, the soldier and the
  buttons on its pages come from the player's copy and setup.exe holds none of them. Without a copy both are plain, in the same colours.
* Ray tracing: looked at on 28 December 2026 and left out. The game hands over finished flat pictures: no geometry, no normals, no depth, no light positions, so there is nothing for rays to hit. The 3D models behind the
  modern art are turned into sprites beforehand and are not there when the game runs.
* `src/large.c` is War of Attrition with 2 or 4 armies, opened like the tutorial, on three great maps (`src/world_*.h`, made by `tools/tutorial/make_world.py GAME land SIZE OUT.h`, tile numbers deflated and unpacked by `unzip.c`) or three small ones of 248x248 (`src/large_*.h`, `make_ground.py --large=land`). The enemy divides the map by 8; keep maps square (`start_unit_path`) and under 1024 cells, because positions are 16-bit pixels.
* `src/way.c`: the place of a cell in the sorted list of the path search, found through an index by cost instead of a walk along the list. `WAY` in `tools/recomp/recomp.py` puts the calls into `find_path` 0x401194. In the missions and the original multiplayer game the order of the list is the same, with the original's mistake of forgetting the list when its first cell gets cheaper, so ways and network games do not change. In War of Attrition (`large_map()`) three things differ. `way_head`: that mistake is corrected. `way_aim`: the search from the unit takes its guess of the distance from a map of the land in squares of four cells (`field`, one for each goal, the last 48 are kept) instead of a straight line; only the order in which cells are looked at changes. `way_fail` and `way_known`: a room without a way out is remembered for 100 steps of the rules, for armies of the computer. All of it depends only on the map and the steps of the rules and is emptied by `way_new_map`. `LEDWARS_WAYCHECK` compares every place with the old walk and counts searches and refusals; with 2 every refused search is made all the same, to find wrong refusals.
* `src/hot.h`: functions in `HOT` of `tools/recomp/recomp.py` (now `find_path`) are written to `gen/hot.c` with registers and flags as local variables, which is faster. Results are the same: single searches made by both translations from the same state left the same registers and the same memory. On the large island maps 8 frames a second became 90 to 135.
* `src/cells.c`: the original keeps cell numbers in 16 bits (255x255 at most). `WIDE` in `tools/recomp/recomp.py` replaces the instructions that store or read them: four more bits stand in UnitExtra +0x46 and +0x42 for the goals (+0x18 with +0x1a, +0x252) and the last work cell (extra +4), and in the upper half of an order's code; steps of a path follow from the unit's own row. Maps with up to 65536 cells behave exactly as before.
* The minimap of War of Attrition shows the ground: `shade()` in hdart.c gives every tile its mean colour (tile pictures: table of pointers at 0x480208). The game holds 256 trees (0x48ff50, `0x4373d0` plants one at a pixel position).
  It runs `ai_init` 0x408be4 again after placing the units (homes and counts), raises `path_budget` 0x458910 to 0x4000 and guards the order queue (`queue_order` 0x425cac never checks its 128 places).
* `src/claim.c`: claims to land. Building +0x5c holds 0x8000 | x/4 << 7 | y/4 of the owner's n-th claim (an eighth on maps wider than 508), +0x5e 0x5472 once the trade rebate for the building is paid; the building timer +0xf8 is held back two ticks of three on a rival's claim. `can()` in spy.c says who may do what.
* `src/goal.c`: ways to win by role, checked once a second for a human player; `goal_won()` makes `check_game_result` 0x42d3a8 answer 2. The count of kills or converts stands in four unused bytes behind the name of player 5 (0x477288 + 4 * 0x8e + 0x60).
* Computer armies, `src/ai.c`: `think` picks a strategy per wave, `judge` scores it with `ai_loss` (called from the damage hooks). `LEDWARS_TURBO=8` runs scripted wars faster, `build/run/fast.sh` compares old and new armies.
* `src/kill.c`: assassins. UnitExtra +0x48 = 'ASSN' (hired mercenaries: 'MERC'); the number of vehicles among a unit's kills stands in bits 2-7 of +0x40, above the rank. `assassin_blow` is the last factor in the damage hook 0x43850c in spy.c.
* `src/plan.c`: attacks planned with allies; `look()` in ai.c asks `plan_for()` before its own plans. `LEDWARS_AIOLD` (a mask of armies, test scripts only) switches the newer behaviour of the computer off, for comparisons (`economy`, `go`, `joins`).
* `src/wartut.c`: the tutorial of War of Attrition. While `war_lesson()` is true the computer's planning (0x436120), diplomacy, wages and enemy agents are off; the last lesson turns them on. Not kept in saved games.
* `src/ai.c` (War of Attrition, and the campaign with the setting `smarter_enemy`; never in network games or the tutorial): once a second `look()` decides per army between gathering, attacking, turning back and defending.
  It swaps the target in `ai_players` (+0x2f4, +0x2f8, strength +0x304) while `ai_send_to_target` 0x409b64 runs. `ai_choose_enemy` 0x409e74 gets another rival per army and wave, and `ai_combat_unit_step` 0x4362a0 sends jeeps and Cougars after harvesters.
* War of Attrition is optional: `-DLEDWARS_ATTRITION=OFF` defines `LEDWARS_NO_ATTRITION`, which leaves out the maps (`src/large.c`) and the menu entries (`src/settings_ui.c`). The resource `RENDERERS` of ledwars.exe also names `attrition`, so the launcher can tell what is installed.
* `src/form.c`: formations at the start of a War of Attrition (`form_army`, called from `src/large.c`; bands ask `form_spot`).
* `src/debt.c`: unpaid wages become a debt; creditors take vehicles and sell buildings with the original `order_sell_building` 0x427a20. `src/spy.c` calls `debt_payday` once a minute.
* `src/ruin.c`: extra blasts when a building dies (0x4418e0), smoke and fire on damaged buildings and ruins. Uses `spawn_effect` 0x434e84 and a random generator of its own, never `game_rand`, so network games stay in step.
* `src/pact.c`: alliances in War of Attrition. Who is with whom is only in the game's own bits (`ally_mask`), which saved games keep in the units; trust, gifts and offers start anew after loading. The panel opens with the `a` key and `check_game_result` 0x42d3a8 counts allies as won.
* `src/spy.c`: agents (unit type 12), deserters, pay and conscription. Hooks `damage_unit` 0x43850c (a unit about to fall under a quarter of its strength may change sides through `convert_unit` 0x438694), `find_nearest_enemy_unit` 0x415528 and `can_attack_unit` 0x4154b0 (a disguised agent is not picked as a target) and `sabotage_step` 0x431864 (missions). For drawing, `spy_draw` lends him the player number of his uniform. Disguises and missions are not saved. Whether an army is a country, a company or rebels stands in the name of its player.
* `src/rnd.c`: vehicle upgrades. They only raise `max_strength` and `fire_power` of the unit against its type; the levels of an army are kept in unused bytes 0x4c-0x4f of its Research centre (type 8).
* `src/warsound.c`: the player's own clips from `woa_sounds`, read with Media Foundation in a thread. Hook 0x410d34 (play_sound_file) replaces `sound\\cry.wav` in War of Attrition only; `warsound_defeat` is called by pact.c.
* `src/hire.c`: the price and loyalty of mercenaries. UnitExtra +0x44 holds 0x4c00 | loyalty (0-100); `hire_ask` sets a price from the war and the employer's name, `hire_minute` runs after payday. `rank_set` raises the unit's own price (+0x1dc) a quarter per rank, which the original uses for repairs.
* Rebels who leave an army are player 5 to 8 (4 + the army they come from), named "Rebels" in the player record; `hire_rise`, `hire_hearts`, and `rebel()` in ai.c. Loyalty of 90 and more counts as devoted. The records of all eight players hold four list pointers at +0x64 that must never be cleared.
* Uniforms: `Agent.dress` (saboteurs, spies and assassins), `change`, `looks`, `at_home`, `cover` (once a second) and `alarm_` in spy.c; hunters get the original order 0xc9 (`order_attack_unit`) through `rts_attack`. Not kept in saved games.
* Roles of agents, immunity, outrage and morale: `spy_role`, `envoy`, `fallen`, `force` and `harm` in spy.c; the icon is `hd_role` (M_ROLE) and `ui_role`.
* Vehicle upgrades: `rnd_shop` (at once), `mended` (after a battle); UnitExtra +0x46 holds 0x5600 | upgrades that did not come from research. Icon: `hd_tech`, `ui_tech`.
* `src/intel.c`: reports of spies, the hidden minimap (`intel_sees`, `intel_house`, used in `src/hdart.c`) and spies who sell themselves. Building +0x56 holds 0x4900 | a bit for each army that knows it. 0x458868 = 1 has the game draw its minimap afresh.
* The player's goal for loyalty: `hire_level`, building +0x58 holds 0x4700 | 0-3.
* Sides of a free war: `war_sides` in `src/war.c` (1 countries, 2 and 3 a country and a company, 4 and 5 zealots and mercenaries with cause 19, 6 a band and countries, 7 companies); tests: `LEDWARS_WAR=-2,seed,map` with `LEDWARS_SIDES`. Victories of countries and combat pay: `src/band.c`; building +0x5a is 0x4600 | victories << 4 | faith (10: lost). The rebate of a fifth: `rnd_frame` in `src/rnd.c`.
* The zealot mission: cause 18 in `src/war.c`, the faith in `src/band.c` (the player is named "Zeal0" to "Zeal9"; the digit is the faith, so saved games keep it).
* Ranks on screen: mode bits M_RANK and M_MERC (trim and dark gear in the unit shader, `trim()` for the original art), `hd_badge` draws the shield.
* `src/tower.c`: the same for turrets (unit 22) and rocket towers (unit 23): the buildings 16 and 12 turn into these units when they are ready. UnitExtra +0x46 = 0x5400 | walls | guns << 2 | kind of work << 4 | steps left << 5 (vehicles use 0x5600 there, rnd.c).
* `src/fort.c`: repairing and fortifying. Building +0x50 holds 0x4600 | level, +0x52 0x5700 | steps left to fortify, +0x54 0x5250 while under repair; 0x406ebc picks the picture for the damage. The armour is drawn
  by the art shaders (`M_METAL` x level on the ground tiles, with `M_PLATE` on the building above them) or by `armour()` in `src/hdart.c` for the original art.
* `src/trial.c`: test aid. `trial 1` to `trial 4` in a test script send every kind of unit and building through what it is for and write OK, FAIL or SKIP.
* `place_unit()` in `src/tutorial.c` puts units on the map without a factory. A harvester or seeder must be told the type of its home (UnitExtra +8, `unit_home`), as `finish_unit_production` 0x4073f4 does; without it `harvester_go_home` finds no refinery and the harvester waits full in the field for ever. `unit_homes()` repairs wars saved before.
* `src/rank.c`: ranks. UnitExtra +0x40 holds 0x5200 | rank, kills come from the original counter at +0x20; a rank raises `max_strength` and `fire_power` by one step like an R&D level. `branch()` tells soldiers, ground crews (and turrets), aircraft and ships apart; `crew()` sets the loading time (+0x23c) or the range (+0x1ec) from the type and the rank, `rank_dodge()` is asked by `harm` in `src/spy.c`. The badge of a crew is `hd_badge` with M_METAL: a hexagon.
* `src/band.c`: mercenary bands without a base. Player name "Band1" to "Band3" is the class, UnitExtra +0x42 holds 0xe100 | class for its first soldiers. Buildings change hands as in `sabotage_step` 0x431864.
* `src/duty.c`: jobs of the unit types (`duty_taste` weighs targets for `focus` and `helper` in ai.c; `duties` heals, mends, steps back, raids and guards once a second), the leader's orders to the whole army (`orders`, at most 30 units a second), bounties (UnitExtra +0x3c = 0x8000 | who offers it << 13 | LED / 50; `duty_kill` from the damage hook in spy.c; contracts are not saved) and creeds (`g_creed` by form of rule or business, `g_aim` by the goal of the war; `duty_force`, `duty_shield`, `duty_income`). `LEDWARS_DUTYNO` leaves parts out in test wars: 1 jobs, 2 bounties of the computer, 4 creeds.
* The Assassins Guild is a band with the player name "Band4" (`army_guild`, sheet 9 of emblems.h, letter `g` in `LEDWARS_FACTIONS`).
* `src/lead.c`: one leader for every army. `arrive` makes a Led Man (type 11) with at least strength 60, fire 8 and range 6 (`gear`; wars saved before December 29, 2026 keep the infantryman they had); rebels promote any unit (`raise`). `surround` notes once a second who stands near him, `lead_force` and `lead_shield` are asked by `force` and `harm` in `src/spy.c`; `deed` holds the four abilities, `think` is the computer. The pictures are kinds 25 to 28 of `modern.pack`. The upper byte of UnitExtra +0x42 is 0xea to 0xf1 (CEO, President, Director, Inquisitor, Emperor, Chancellor, Chairman, Marshal; the last four and the President follow the form of rule, `duty_leader` in `src/duty.c`), the bits 2 to 7 of that word belong to `src/cells.c`. Test: `pact 42,player`, and 10 to 14 instead of the player as described at `lead_test`.
* `src/sub.c`: the troops of a side in the build menu, drawn after the original grid (hook 0x43e5e8, icons by 0x43e02c). An order in training is not saved; it is paid for on delivery.
* Player names carry the kind of side: "Rebels", "RebelC", "RebelB", "RebelZ"; "Mixed2" to "Mixed8" are state companies, the digit is the share of company in tenths. The scenario file of `src/large.c` must write the same names.
* `march_note()` in `src/large.c`: loading clears +0x252 and with it the way of a unit, in the original as well; on War of Attrition maps the order is given again. `save_ok()` in `src/files.c` accepts maps up to 1024 x 1024.
* `src/story.c`, `src/story_text.h`: the story from war to war; `large\STORY.TXT` in the user folder keeps the chapter id. It branches by victory, defeat, a betrayed ally and the player's answers; an open end is a NULL that a later version fills in. Published ids stay.
* `src/pact.c` also keeps `large\HISTORY.TXT`: who betrayed whom, one line "who|whom|how often".
* `src/war.c`: causes of war. `war_begin` rolls the cause before the map is written; `war_choose` weighs the reasons to attack each rival by leader. `LEDWARS_WAR=cause,seed` fixes both for tests, `-1` is an even start. Leaders and grudges are drawn anew after loading a saved game.
* `src/uniform.c`: the armies' colours, 4 palette numbers each at 0x49303c. Teal is palette 92 to 95, a filler that no battlefield picture uses. The HD shaders draw a second tone from `HdOp.q`.
* Network games of War of Attrition: the host's button (`src/invite.c`, `net_war_choice` in `src/net.c`) picks a map name `WOA-armies-size-map-sides-seed.map`; every PC makes the same war from it. A button on one of the mode's
  pages becomes an order of kind 0xde (`src/people.c`): the original stores and sorts it like its own and does nothing with it. `war_people` carries it out on every PC in the same step, as the person who sent it (`war_as` swaps
  what `war_mine` lists as belonging to one person). The rules run in `war_step` (`src/large.c`) right after each step of the game, not with the picture. On maps of more than 65,536 cells bits 16 to 27 of an order's kind hold the
  upper bits of its cells (`order_code` in `src/cells.c`, `keep_high` in `src/net.c`). Who leaves is played on by the computer (`war_left`); saves, goals and the black market stay out.
* Leftovers of an earlier mission made network games drift apart. Between `g_beginning` and the end of `begin_net_game` 0x42a3b4, `src/net_test.c` clears the armies (0x45a060, 0x458918), the list of shots, a mark in the unit types and
  puts closed rows below the region map 0x4584d8, which `find_building_site` 0x41ffdc reads past its end. `stack_clean` gives routines that read a number they never set a 0. Missions keep what the original does.
  `LEDWARS_NETMEM=FILE` writes the original's memory as a game begins, `LEDWARS_TRACE=FILE` every random number with its caller, `LEDWARS_MISSIONHASH=N` check sums in missions. A test program made with
  `LEDWARS_POISON_BUILD=1` and `/DLEDWARS_POISON` fills unset memory with `LEDWARS_POISON=HEX`; two copies with different patterns must stay equal.
* Sharpening, HDR: `frame_extra` in `src/video.c` hands four numbers to the last shader (`ps_out`). Sharpening compares each pixel with its four neighbours in the window. HDR10 (`hdr_wanted`, `hdr_look` in `src/preset.c`; Direct3D
  and Vulkan): the finished picture stays in 8 bits, and the fourth channel of the modern light says how much a pixel shines, from white up to the chosen peak. In the picture before the light 0.976 there marks fire, 1 menus and letters.
* The frame rate setting keeps the numbers of older versions; `settings_next` puts 165 and 360 in their place in the list. Unlimited skips `steady`.
* Test script command `pact WHAT,ARMY` presses a button of the panel (numbers in `pact_do`).
* Test script commands: `lesson N`, `view X,Y` (cells), `give TYPE` and `house TYPE` (placed at the last `view`).
* `src/preset.c` (game and launcher): the graphics presets and what Automatic picks from card memory, monitor and refresh rate. They set only art style, frame rate limit and smooth movement; `preset_changed` turns the preset to Custom when one of these is changed by hand. A settings file without `graphics_preset` counts as Custom. `LEDWARS_PRESET_PC` (`name|MB|width|height|Hz|HD art`) pretends to be another PC.
* `launcher/crash.c` lists reports and builds the address of a prefilled GitHub issue (about 4000 characters at most). It never sends anything itself.
* The original's menu bar is never attached to the window; `h_SetMenu` only remembers whether the game wants it. While it does, `title_idle()` is true and
  `title_frame()` in `src/settings_ui.c` draws the title with a menu of its own, whose entries post the same WM_COMMAND numbers.
* Pause behind Options: `src/smooth.c` runs the single-player step 0x416cec with the pause flag 0x45871c set while 0x458840 is, so that sliders still work.
* `src/rts.c` has the modern selection and mouse. It changes the selection marks (unit +0x236, 0x458604, 0x458608) and clicks (0x48822c) before the game
  looks at them; in a network game marks are sent as order 0xdd. `controls_version` in the settings file says that groups moved to the number keys.
* The title's WM_PAINT first presents a cleared picture. `g_hold` keeps that off the screen.
* The original only ever calls ClipCursor(NULL). The remaster locks the pointer itself (`clip_want()` in `host_win.c`): to the picture in a
  mission, to the window in fullscreen elsewhere, and not at all in a window while Options or pause is open.
* Test script commands for whole missions: `wipe P` destroys everything of player P (-1: of all enemies) with the game's own damage routines, so
  that the game itself finds the mission won or lost; `status`, `pick TYPE`, `until ADDRESS VALUE` and `battle N` go with it.
* Test script commands `reveal` (no fog) and `mapdump FILE` (regions, collision bytes and units) are for checking map edges.
* The remaster lets the view go to where a big unit on the last free tile ends, 16 pixels before the edge of the map, 4 at the bottom (PATCH 0x41756d and 0x4175b1 in `tools/recomp/recomp.py`, and `hook_0043F730`
  in `src/settings_ui.c`), because large vehicles on the last free tile were cut off. The outermost ring of tiles is still blocked for
  units. In drawing only, `edged()` in `src/hdart.c` shows it with tiles chosen to fit their neighbours, from an enlarged copy of the map,
  because the original ones are often leftovers of the map editor. H, C and minimap clicks go to the same edge (more PATCH lines).
* Speed: the pixel loops of the blitters and of the copy to the screen are done by `bulk_*` and `movs8` in `src/cpu.h`, all turns but the
  last (BULK in `tools/recomp/recomp.py`), so registers, flags and memory end up as in the original code. `trace.000`, a log of the
  developers that the game empties on every turn, goes to the NUL device (`file_path` in `src/files.c`).

## 9. Open questions

* Unit bytes 0x162-0x1d1 and 0x254-0x25d, UnitExtra 0x30-0x4b, Building 0x4c-0x5f and
  0x102-0x113 have no known use.
* The exact meaning of UnitExtra 0x12 and 0x1c, and of Unit 0x260.
* What the 1024-entry table filled by 0x424eec is for.
* The assembler sprite routines 0x445000-0x448200 were classified by use, not read.
* The slider "Original to modern" (`S_LOOK`, 0 to 100, 50 = plain HD art): below 50 `ps_over` lays the original pixels over the HD canvas; above 50 `ps_art` notes heights in the canvas' alpha (1 = never lit) and `src/modern.h`, one text for HLSL and GLSL, lights the whole picture in a pass of its own. `hd_scene()` in `src/hdart_list.c` finds up to 16 lights among the hot sprites.
* `src/banner.c`, `src/banners.h`: the faction banners of the War of Attrition menu, written by `make_emblems.py`, which takes its shapes from `heraldry.py` and `armies.py` in `tools/emblems`. A country has a set of flags for each form of rule (`duty_sheet`).
* `src/fx.c`: the new shots and blasts. `fx_shots()` draws each projectile (0x458c5c) by itself. With `S_WEAPON` 0 the colour is random: `shot_colour()` keeps one for each place in the list and takes a new one when the start, end, weapon or owner changes or the way begins again; the explosion takes it over by `shooter()` and `killer()`, and the small impact clouds of the original (0x458c64) are left out. With 1 it is the colour of its owner (+0x20) in War of Attrition; hooks on 0x4417b0 and 0x441854 note where something explodes; `hd_fx()` puts them on the HD list as `O_FX`, drawn by `MODERN_FX` in `src/modern.h`. Pictures only: no rule and no random number of the game is touched.
* `docs/assets/*.svg`: the pictures of the GitHub page, all written by `python tools/repo_art.py`. They are our own drawings in the mood of the menus; no game file is read. `social.svg` is the source of the social preview: open it in a browser at 1280 x 640, save it as a PNG and set it by hand in the repository settings.
* `src/sign.c`, `src/emblems.h`: building type 23, "Ledus logo". Its head is tile 5755 to 5762 (eight steps of a turn, 5763 damaged), the foot 5764 (5765 damaged). In War of Attrition `sign()` in `src/hdart.c` leaves the head out and draws the emblem of the owner: film slot `HD_SIGNS` with four armies and the post, turned by `ps_film`; the 8-bit picture gets the same, small. Emblems are written by `python tools/emblems/make_emblems.py --game src/emblems.h`, which reads the names from `src/uniform.c`.
  The flags of the leaders are drawn there as well: `sew()` makes twelve pictures of a waving cloth from an emblem when a leader is first seen, into the same film slot, and `sign_flag()` hangs one on his back, called by `rank_marks()` in `src/rank.c`. Where he looks at the viewer, only the upper 22 points are drawn, so that his head hides the pole.
* Rebels: the name of the player says what they left: "Rebels" a country, "RebelC" a company, "RebelB" a band, "RebelZ" zealots (`army_kind()` in `src/uniform.c`).
* Economies: `src/econ.c` (income by model, prices, and `econ_may`, hook 0x4097E4: what the computer may buy; `recruits`: bands and zealots of the computer without a barracks, or with more LED than those can spend, hire in the field; mercenaries hired so are veterans). Balance: `LEDWARS_FACTIONS=crbz` (test scripts only; c country, o company, r rebels, b band, z zealots) sets who fights, everybody for himself; `LEDWARS_BLIND=1` leaves out the drawing. On 30 December 2026, 200 wars of four armies ended with 22 to 27 per cent of victories for each of the five, 25 being even. What evens them out: starting troops in `war_begin`, `drill` and `harm` in spy.c, the percentages in econ.c, `beaten` in pact.c. Diplomat: `src/dipl.c`; `dipl_truce` also stops `foe` in ai.c.
* Around the battle: `src/field.c`: supply lines, garrisons (units with `off_map` -1), dust storms (hook 0x4379A0 for sight; what they look like: `src/weather.c`, kind 5 of MODERN_FX), black market, veterans (`large\VETERANS.TXT`).
* Tactics of a wave: `tactic`, `place`, `hunting` in ai.c. Pause behind pages: `ui_reading`, `pact_paused`. A war to watch in tests: `src/film.c`, LEDWARS_FILM.
