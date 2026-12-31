<div align="center">

<img src="docs/assets/banner.svg" alt="The L.E.D. Wars: unofficial HD remaster. Bring your own copy, no game files." width="100%">

**An unofficial native 64-bit Windows HD remaster of *The L.E.D. Wars* (1997)**
*by Larian Studios &amp; Ionos — decompiled for study, recompiled locally from your own copy.*

<p>
  <a href="https://github.com/glhj2814/The-L.E.D-Wars-Decomp/releases"><img src="docs/assets/badge_release.svg" alt="Release v0.3.4-alpha"></a>
  <img src="docs/assets/badge_platform.svg" alt="Platform Windows x64">
  <img src="docs/assets/badge_renderers.svg" alt="Renderers D3D11, D3D12, Vulkan 1.1, OpenGL 4.3">
  <img src="docs/assets/badge_files.svg" alt="No Game Files Included">
  <a href="LICENSE.md"><img src="docs/assets/badge_license.svg" alt="MIT License (Code Only)"></a>
</p>

<p>
  <a href="#quick-start"><img src="docs/assets/badge_go_start.svg" alt="Quick Start"></a>
  <a href="#what-we-built"><img src="docs/assets/badge_go_built.svg" alt="What We Built"></a>
  <a href="#war-of-attrition"><img src="docs/assets/badge_go_attrition.svg" alt="War of Attrition"></a>
  <a href="#graphics-audio"><img src="docs/assets/badge_go_graphics.svg" alt="Graphics and Audio"></a>
</p>

</div>

> [!IMPORTANT]
> **No game files are included. You need your own copy of *The L.E.D. Wars*.**
> The build translates machine code on your PC directly from your own `LED.exe` (`V1.15b`, **394,752 bytes**; copies with small changes are accepted, with a note). The finished `ledwars.exe` contains that translated code, and `ledwars-original.dat` next to it is a copy of your `LED.exe` — **do not share either.** This is an alpha fan project, unaffiliated with Larian Studios, Ionos, or Arrakis N.V.

**Coming in the future: Linux and Steam Deck.** The remaster runs on Windows for now.

<p align="center">
  <img src="docs/screenshots/attrition_battle.jpg" alt="War of Attrition: a base under attack, with coloured shots and explosions" width="100%">
  <br><em>War of Attrition with AI HD art and modern lighting</em>
</p>

| Original art | AI HD art and modern lighting |
|---|---|
| <img src="docs/screenshots/mission_original.jpg" alt="Mission 13 with the original art"> | <img src="docs/screenshots/mission_remaster.jpg" alt="The same moment with AI HD art and modern lighting"> |

<p align="center"><em>The same moment of mission 13, both running in the remaster</em></p>

<details>
<summary><b>▸ More screenshots: 32:9 ultrawide and PC Settings</b></summary>

<img src="docs/screenshots/ultrawide_32x9.jpg" alt="A War of Attrition battle in 32:9" width="100%">

<img src="docs/screenshots/pc_settings.jpg" alt="The Graphics page of the in-game PC Settings" width="100%">

</details>

---

<a id="what-we-built"></a>
<img src="docs/assets/panel_01.svg" alt="What We Built" width="100%">

## ▸ What We Built

We studied the 1997 PC executable with Ghidra, built a local x86-to-C recompiler around Capstone, and wrote a brand-new **64-bit Windows native layer** replacing DirectDraw, DirectPlay, Win95 windowing, old sound calls, and Smacker video playback — while preserving all 14 missions, rules, AI, and the original `~19.6 ticks/s` simulation speed.

There is also a full decompiled version of the game, rewritten as readable C. It is in a private repository for now and is not part of this one.

| Subsystem | Readout | Summary of Changes |
|---|---|---|
| **Core Engine** | `[▮▮▮▮▮▮▮▮▮▮]` | True 64-bit Windows binary — no compatibility mode, wrappers, VM, or 256-colour mode. All 14 missions, briefings, films, saves, victory/defeat, and credits work. |
| **Rendering** | `[▮▮▮▮▮▮▮▮▮▮]` | **Direct3D 11**, **Direct3D 12**, **Vulkan 1.1**, or **OpenGL 4.3** in 16:9 / 16:10 / ultrawide up to 32:9, borderless fullscreen, multi-monitor, 4K, optional HDR, and 60–360 FPS / Steady max / Unlimited with smooth unit interpolation. |
| **Art &amp; Lighting** | `[▮▮▮▮▮▮▮▮▮▯]` | Three art styles (Original, 3× pixel upscale, optional 5× AI HD for 4K screens) plus an **Original-to-Modern** slider with relief, soft shadows, metallic sheen, animated water, and dynamic fire lighting. |
| **Controls &amp; UI** | `[▮▮▮▮▮▮▮▮▮▮]` | In-game **PC Settings** &amp; Help screens, modern LMB/RMB controls, number-key control groups, F-key bookmarks, double-click/quick-select keys, wheel/middle/side mouse buttons, and controller support. |
| **Audio &amp; Video** | `[▮▮▮▮▮▮▮▮▮▯]` | Independent volume sliders, background mute, disc-free music files (`wav`/`mp3`/`flac`/`wma`), clean Smacker decoder (`src/smk.c`), and optional cleaned-up SFX / speech. |
| **Multiplayer** | `[▮▮▮▮▮▮▮▮▯▯]` | LAN, direct-address, and **join code** networking on TCP/UDP port `47621` replacing DirectPlay, with validated network packets (original lobby window retained). Untested between two real PCs. |
| **Launcher &amp; Mods** | `[▮▮▮▮▮▮▮▮▮▮]` | Self-contained Windows launcher styled like the game's Options screen with your own copy's font, logo, metal buttons, gauges, pointer, and icon. Local builder, AI tool manager, `mods\` folder/zip loader, and crash reporter. |
| **Base Mechanics** | `[▮▮▮▮▮▮▮▮▮▮]` | Building/tower **Repair**, **Repair all**, 3-tier **Fortify** walls, and 3-tier tower **Better guns** (War of Attrition) with visual badges and steel tinting (disabled in MP for lockstep). |
| **War of Attrition** | `[▮▮▮▮▮▮▮▮▯▯]` | Optional new large-scale mode on **1000×1000** (~60× original max) or **248×248** maps: very different factions, branching stories, alliances, leaders, espionage, R&amp;D, mercenaries, debt, and smarter AI. |
| **Tutorials** | `[▮▮▮▮▮▮▮▮▮▮]` | Built-in interactive tutorials replacing the missing printed manual: **The Basics** (29 lessons) and **War of Attrition** (30 lessons). |

### Classic 1997 Bugs Fixed

* **Runaway scrolling:** map panning now uses a fixed user-configurable speed instead of per-frame steps.
* **High-DPI mouse stalls:** modern high-polling-rate mice no longer choke the simulation loop.
* **CPU-dependent game speed:** locked to `~19.6` logic steps per second regardless of frame rate.
* **Focus loss &amp; saves:** Alt-Tab pauses single-player missions instead of losing them; damaged or write-protected saves show an error instead of crashing; folders with dots in their name now save properly.
* **Map edges &amp; destruction:** camera reaches full vehicle bounds, outermost tiles match neighboring terrain, and dying buildings smoke, burn, and detonate in staged blasts.

<details>
<summary><b>▸ Controls &amp; Quality-of-Life Reference</b></summary>

| Input | Action |
|---|---|
| `Left Click` / `Right Click` | Select / give orders *(switchable to **Original** in PC Settings)* |
| `T` / `T`×2 | Select all units of same type in view / whole map *(also double-click)* |
| `F` / `E` / `I` / `G` | All fighting units / all in view / next idle worker / jump to selection |
| `Ctrl + 0–9` / `0–9` / `0–9`×2 | Assign / select / jump to unit group *(map bookmarks moved to `F` keys)* |
| `Mouse Wheel` / `Middle` / `Side` | Scroll map / drag camera / jump to constructor &amp; last attack |
| `Esc` *(or `O`)* | Pause &amp; open Options / PC Settings in mission *(exits on title screen)* |
| `Esc`, `B` on a controller, or hold `Left Click` | Skip a film, one press for each |
| `Alt + Enter` | Toggle windowed / borderless fullscreen |
| `A` *(War of Attrition)* | Open Alliances, Goals, Mercenaries, Agents, Spy Reports, Plans &amp; Loyalty |
| `Shift` on launch | Reset locked-out PC settings *(or run with `--reset-pc-settings`)* |

Original files are never touched: saves, settings, logs (`ledwars.log`), mod caches, and the last 20 crash reports go under `userdata\`.

</details>

---

<a id="quick-start"></a>
<img src="docs/assets/panel_02.svg" alt="Quick Start" width="100%">

## ▸ Quick Start

### Option A — Single Installer *(Recommended)*

1. Download **`ledwars-hd-remaster-setup.exe`** from the [**v0.3.4-alpha Release**](https://github.com/glhj2814/The-L.E.D-Wars-Decomp/releases).
2. Point it at the folder containing your **`LED.exe`** (`V1.15b`). The two official patches, 1.14b and then 1.15b, bring an unpatched game to that version. If another patch replaced `LED.exe`, keep the 1.15b file there too, under any other name.
3. Choose a renderer (**Direct3D 11**, **Direct3D 12**, **Vulkan 1.1**, or **OpenGL 4.3**) and whether to include **War of Attrition**.
4. Missing **Python** (from python.org) or **MSVC Build Tools** (from Microsoft, several GB) are only downloaded if you explicitly approve.

> *The installer is unsigned, so Windows may show an unknown-publisher prompt. Uninstalling keeps your saves, game folder, Python, and compiler.*
>
> *This is an alpha, tested on one PC with an NVIDIA graphics card. AMD and Intel graphics are untested.*
>
> *After a crash, open **Crash reports** in the launcher and press **Send to GitHub**. The report lists your PC's specs: processor, graphics card, memory, and Windows version. If you write an issue by hand, please include all four. Never attach game files or the built `ledwars.exe`.*

### Option B — Build from the Launcher

Open `ledwars-launcher.exe` (also available in `ledwars-launcher-windows-x64.zip`), select your game folder on **Game**, then go to **Build the game**, pick a renderer and War of Attrition option, and press **Build the game**. Your previous binary is kept as `ledwars.old.exe`.

### Option C — Command Line / Manual CMake

Requires **Visual Studio 2022 with C++** (or Build Tools, with CMake &amp; Ninja) and **Python 3.10+**.

```powershell
# Automated build helper
python -m pip install -r tools/recomp/requirements.txt
python tools/build_game.py --game "C:/Games/LEDWARS" --renderer d3d11
# Flags: --renderer d3d11|d3d12|vulkan|opengl  --attrition no  --dry-run  --jobs N
```

<details>
<summary><b>▸ Manual CMake build</b></summary>

From an **x64 Native Tools Command Prompt**:

```powershell
python -m pip install -r tools/recomp/requirements.txt
cmake -G Ninja -B build/cmake -DCMAKE_BUILD_TYPE=Release -DLEDWARS_EXE="C:/Games/LEDWARS/LED.exe"
cmake --build build/cmake
```

Copy `ledwars.exe`, `ledwars.pdb`, `ledwars-launcher.exe`, `ledwars-smk.dll`, and `tools\` from `build/cmake` into your game folder. Pass `-DLEDWARS_RENDERERS=d3d12`, `vulkan` or `opengl` (or a semicolon list like `"d3d11;d3d12;vulkan;opengl"`) to change renderers.

</details>

---

<a id="war-of-attrition"></a>
<img src="docs/assets/panel_03.svg" alt="War of Attrition" width="100%">

## ▸ War of Attrition

An optional large-scale mode, set about **20 years after the campaign**: LED U.S. has broken apart, nations are fading, and new powers fight over what is left. Enable **War of Attrition** when you build the game.

* **Huge battlefields:** maps up to about **60×** the area of the largest 1997 map, with 2 or 4 armies, rivers, bridges, cliffs and open sea.
* **Factions with a character:** countries, companies, mercenary bands, zealots and rebels. Each has its own leader, special ability, economy and ways to win.
* **Smarter enemies:** armies change their strategy, use formations and hit-and-run attacks, protect their bases, and learn from wins and losses.
* **Diplomacy and espionage:** alliances, truces, backstabs, spies, bounties and the Assassins Guild.
* **Leaders and veterans:** your leader can command the whole army at once, and experienced soldiers, crews and pilots earn promotions.
* **Stories or free war:** branching mercenary, zealot and rebel stories, or a war between sides you choose.
* **Multiplayer *(untested)*:** wars for 2 to 4 armies, led by people or the computer. It works between copies on one PC, but hasn't been tested between two real PCs or over the internet.
* **Its own look:** made-up flags and emblems for every faction, with a different set for each form of rule.

The built-in tutorial explains the rest in 30 lessons.

---

<a id="graphics-audio"></a>
<img src="docs/assets/panel_04.svg" alt="Graphics & Audio" width="100%">

## ▸ Graphics &amp; Audio

| Art Style | Gauge | Details |
|---|---|---|
| **Original** | `[▮▮▮▮▯▯▯▯▯▯]` | Authentic 1997 pixels (sharp, smooth, or blocky). |
| **Upscaled pixel art** *(default)* | `[▮▮▮▮▮▮▮▯▯▯]` | Built-in 3× edge-smoothing redraw (including films). Zero extra downloads. |
| **AI HD art** *(optional)* | `[▮▮▮▮▮▮▮▮▮▮]` | Local 5× upscaling, 2400 lines for a 4K screen, from your own files (`4x-SGI`, `4x-FSDedither-Riven`) with material-aware surfaces and shape/colour fidelity. |

* **Original-to-Modern slider:** with AI HD art, smoothly blend from 1997 pixels (left) → AI HD art (middle) → modern lighting, soft shadows, metallic reflections, moving water, shockwaves, lightning beams, and lit fireballs (right). Optional 3D-model replacement art (~500 MB) is **not** in this repository.
* **Leaders are Led Men:** the strongest foot soldier of the original game, twice as tough as others of his type, with the abilities of a CEO, head of state, Director or Inquisitor (War of Attrition).
* **Leaders carry a flag:** every CEO, head of state, Director, Inquisitor and rebel leader wears a waving flag on the back, in the colour and with the emblem of the army (War of Attrition).
* **Weapon colours:** every shot gets a random bright colour, shared by its beam or missile, its trail, and its explosion. With **By army**, each side in War of Attrition fires in a colour of its own instead. With **By unit**, shots and explosions have the colour of the unit that fired: its paint, or the uniform of its army, in the campaign too. Needs AI HD art and the slider at the middle or further right.
* **Graphics presets:** Low, Medium, High, Ultra, or **Automatic** (detects GPU &amp; monitor). Extras include sharpening, scanlines, brightness, contrast, saturation, VSync, GPU picker, FPS counter, and 10 unit / 14 paint colours.
* **HDR (optional):** fire, blasts, beams, and highlights shine brighter than the rest of the picture. Needs an HDR screen with HDR on in Windows, and Direct3D 11, Direct3D 12, or Vulkan. Off by default; checked by measurement, not yet by eye.
* **Enhanced sound (optional):** non-AI cleanup for SFX and film speech; optional **Add AI voices** pass using UniverSR to synthesize high frequencies.

> Optional AI tools are downloaded from their original sources **only after you tick and approve them** in the launcher's **AI upscaling** page (requires 64-bit Python 3.10–3.13; NVIDIA GPU strongly recommended).

| Local Job | Disk Space | Measured Time *(RTX 3080)* |
|---|---|---|
| HD art | ~320 MB | ~30 minutes |
| HD films | ~200 MB | ~8 minutes |
| Enhanced sound &amp; film speech | ~70 MB | ~15 seconds |

### Music, Mods &amp; Multiplayer

* **Music:** drop disc tracks as `music\track02.wav`, `track03.mp3`, etc. (`wav`/`mp3`/`flac`/`wma`), or insert the original disc.
* **Mods:** place loose replacements in `mods\<name>\` (e.g., `mods\mymod\gfx\title.pcx`) or drop a `.zip` into `mods\` (executables inside zips are ignored).
* **Multiplayer:** **New Game → Multiplayer** → Host / Local Network / By Code or Address. Requires **TCP &amp; UDP port `47621`**, matching versions/mods/scenario, and a trusted network (no password or encryption). For War of Attrition, the host presses its button in the lobby.
* **Join codes:** the host can ask for a code in the lobby and send it to friends. The code contains the host's internet address, so only share it with people you trust. The game asks your router for the address and opens the port only when you press the button. If the router can't tell the address, a second button asks a Google or Cloudflare server.
* **Untested online:** network play works between copies on one PC. It is **untested** between two real PCs, with real routers, or over the internet.

---

Made by glhj2814 with [Claude](https://claude.com/claude-code), Anthropic's AI model, which wrote much of the code. Credits and licences are in [LICENSE.md](LICENSE.md).

<div align="center">
  <img src="docs/assets/footer.svg" alt="End Transmission" width="100%">
</div>
