<div align="center">

<img src="docs/assets/banner.svg" alt="The L.E.D. Wars: unofficial HD remaster. Bring your own copy, no game files." width="100%">

**An unofficial native 64-bit Windows HD remaster of *The L.E.D. Wars* (1997)**
*by Larian Studios &amp; Ionos — decompiled for study, recompiled locally from your own copy.*

<p>
  <a href="https://github.com/glhj2814/The-L.E.D-Wars-Decomp/releases"><img src="docs/assets/badge_release.svg" alt="Release v0.1.0-alpha"></a>
  <img src="docs/assets/badge_platform.svg" alt="Platform Windows x64">
  <img src="docs/assets/badge_renderers.svg" alt="Renderers D3D11, D3D12, OpenGL 4.3">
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
> The build translates machine code on your PC directly from your own `LED.exe` (`V1.15b`, **394,752 bytes**, SHA-256 `c816c3a9…1f0d`). The finished `ledwars.exe` contains that translated code — **do not share it.** This is an alpha fan project, unaffiliated with Larian Studios, Ionos, or Arrakis N.V.

---

<a id="what-we-built"></a>
<img src="docs/assets/panel_01.svg" alt="What We Built" width="100%">

## ▸ What We Built

We studied the 1997 PC executable with Ghidra, built a local x86-to-C recompiler around Capstone, and wrote a brand-new **64-bit Windows native layer** replacing DirectDraw, DirectPlay, Win95 windowing, old sound calls, and Smacker video playback — while preserving all 14 missions, rules, AI, and the original `~19.6 ticks/s` simulation speed.

| Subsystem | Readout | Summary of Changes |
|---|---|---|
| **Core Engine** | `[▮▮▮▮▮▮▮▮▮▮]` | True 64-bit Windows binary — no compatibility mode, wrappers, VM, or 256-colour mode. All 14 missions, briefings, films, saves, victory/defeat, and credits work. |
| **Rendering** | `[▮▮▮▮▮▮▮▮▮▮]` | **Direct3D 11**, **Direct3D 12**, or **OpenGL 4.3** in 16:9 / 16:10 / ultrawide, borderless fullscreen, multi-monitor, 4K, and 60–240 Hz / Steady max with smooth unit interpolation. |
| **Art &amp; Lighting** | `[▮▮▮▮▮▮▮▮▮▯]` | Three art styles (Original, 3× pixel upscale, optional 4× AI HD) plus an **Original-to-Modern** slider with relief, soft shadows, metallic sheen, animated water, and dynamic fire lighting. |
| **Controls &amp; UI** | `[▮▮▮▮▮▮▮▮▮▮]` | In-game **PC Settings** &amp; Help screens, modern LMB/RMB controls, number-key control groups, F-key bookmarks, double-click/quick-select keys, wheel/middle/side mouse buttons, and controller support. |
| **Audio &amp; Video** | `[▮▮▮▮▮▮▮▮▮▯]` | Independent volume sliders, background mute, disc-free music files (`wav`/`mp3`/`flac`/`wma`), clean Smacker decoder (`src/smk.c`), and optional cleaned-up SFX / speech. |
| **Multiplayer** | `[▮▮▮▮▮▮▮▮▯▯]` | LAN &amp; direct-address networking on TCP/UDP port `47621` replacing DirectPlay, with validated network packets (original lobby window retained). |
| **Launcher &amp; Mods** | `[▮▮▮▮▮▮▮▮▮▮]` | Self-contained Windows launcher styled from your own copy's font, logo, buttons, and icon. Local builder, AI tool manager, `mods\` folder/zip loader, and crash reporter. |
| **Base Mechanics** | `[▮▮▮▮▮▮▮▮▮▮]` | Building/tower **Repair**, **Repair all**, 3-tier **Fortify** walls, and 3-tier tower **Better guns** (War of Attrition) with visual badges and steel tinting (disabled in MP for lockstep). |
| **War of Attrition** | `[▮▮▮▮▮▮▮▮▯▯]` | Optional new large-scale mode on **1000×1000** (~60× original max) or **248×248** maps: 6 faction types, branching stories, alliances, leaders, espionage, R&amp;D, mercenaries, debt, and smarter AI. |
| **Tutorials** | `[▮▮▮▮▮▮▮▮▮▮]` | Built-in interactive tutorials replacing the missing printed manual: **The Basics** (29 lessons) and **War of Attrition** (25 lessons). |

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

1. Download **`ledwars-hd-remaster-setup.exe`** from the [**v0.1.0-alpha Release**](https://github.com/glhj2814/The-L.E.D-Wars-Decomp/releases).
2. Point it at the folder containing your **`LED.exe`** (`V1.15b`).
3. Choose a renderer (**Direct3D 11**, **Direct3D 12**, or **OpenGL 4.3**) and whether to include **War of Attrition**.
4. Missing **Python** (from python.org) or **MSVC Build Tools** (from Microsoft, several GB) are only downloaded if you explicitly approve.

> *The installer is unsigned, so Windows may show an unknown-publisher prompt. Uninstalling keeps your saves, game folder, Python, and compiler.*
>
> *This is an alpha, tested on one PC with an NVIDIA graphics card. AMD and Intel graphics are untested.*

### Option B — Build from the Launcher

Open `ledwars-launcher.exe` (also available in `ledwars-launcher-windows-x64.zip`), select your game folder on **Game**, then go to **Build the game**, pick a renderer and War of Attrition option, and press **Build the game**. Your previous binary is kept as `ledwars.old.exe`.

### Option C — Command Line / Manual CMake

Requires **Visual Studio 2022 with C++** (or Build Tools, with CMake &amp; Ninja) and **Python 3.10+**.

```powershell
# Automated build helper
python -m pip install -r tools/recomp/requirements.txt
python tools/build_game.py --game "C:/Games/LEDWARS" --renderer d3d11
# Flags: --renderer d3d11|d3d12|opengl  --attrition no  --dry-run  --jobs N
```

<details>
<summary><b>▸ Manual CMake build</b></summary>

From an **x64 Native Tools Command Prompt**:

```powershell
python -m pip install -r tools/recomp/requirements.txt
cmake -G Ninja -B build/cmake -DCMAKE_BUILD_TYPE=Release -DLEDWARS_EXE="C:/Games/LEDWARS/LED.exe"
cmake --build build/cmake
```

Copy `ledwars.exe`, `ledwars.pdb`, `ledwars-launcher.exe`, `ledwars-smk.dll`, and `tools\` from `build/cmake` into your game folder. Pass `-DLEDWARS_RENDERERS=d3d12` or `opengl` (or a semicolon list like `"d3d11;d3d12;opengl"`) to change renderers.

</details>

---

<a id="war-of-attrition"></a>
<img src="docs/assets/panel_03.svg" alt="War of Attrition" width="100%">

## ▸ War of Attrition

Set roughly **20 years after the campaign**, LED U.S. has fractured into ten competing firms, nations are fading, and new powers rise. Enable **War of Attrition** during build to unlock:

* **Massive battlefields:** **1000×1000** (~60× the area of the largest 1997 map) or **248×248** cells across **Open Sea**, **Coast**, and **Landlocked** maps — with rivers, bridges, roads, woods, cliffs, 2 or 4 armies, ~60–150 starting units each, formations, and 17 random war causes.
* **Adaptive AI &amp; learning:** armies pick strategies per wave (all-out push, raids, buildup, waiting, claiming LED fields), focus fire, retreat when outmatched, defend bases, hunt harvesters, repair wounded units, and learn from wins/losses.
* **Branching stories &amp; free war:** free wars between chosen or random sides, the **Zealot Mission**, and branching **Mercenary**, **Zealot**, and **Rebel** stories (progress saved in `large\STORY*.TXT`).
* **80 custom emblems &amp; faction banners:** rendered by [`tools/emblems/make_emblems.py`](tools/emblems/make_emblems.py) and [`src/banner.c`](src/banner.c) onto every base's rotating sign and war briefing screen.
* **Deep faction systems:** alliances, truces, gifts, backstabs, joint attack plans, surrenders, mercenary wages/debt/creditors, troop loyalty &amp; zealot faith, disguises &amp; espionage, spies/diplomats/lawyers claiming LED/oil fields, unit ranks (Corporal/Sergeant/Captain), **Assassins** with bloodlust, **R&amp;D** armour/weapon tiers, and faction-specific paint &amp; tracer colours.

| Faction | Leader &amp; Aura *(8 cells)* | Special Ability | Signature Alternate Victory Goals |
|---|---|---|---|
| **Country** | **President / Emperor** — soldiers take 20% less damage | *Call to arms* — 6 conscripts for 300 LED *(3m)* | Hold 3 LED/oil fields *(5 w/ ally)*, break corporate monopoly, or unite all survivors |
| **Company** | **CEO** — +15% damage *(5 LED/unit/10s)* | *Hostile takeover* — buy enemy building &lt;40% HP *(2m)* | Corner ⅔ of valley LED *(≥40k)*, win 3 court claims, or bankrupt all rivals (&lt;2k LED) |
| **State Company** | Mix of Country &amp; Company *(30% / 50% / 70%)* | According to share | Hybrid conscript/mercenary economy, spies or lawyers, Guard tanks &amp; Prototypes |
| **Mercenary Band** | **Director** — kills pay 10% of victim cost | *Better offer* — hire up to 3 enemy mercs *(2m)* | Become a corporation *(8 buildings &amp; 30k LED, 3m)* or destroy 120 enemies |
| **Zealots** | **Inquisitor** — never defect; +25% dmg &lt;50% HP | *Judgement* — 5× damage beam + 10% convert *(90s)* | Hold half of all buildings *(≥8, 3m)* or convert 50 enemies |
| **Rebels** | Promoted defector *(10 rebellion causes)* | Auto-replaced after 1m | Cause-specific victory *(free state, unpaid wages, etc.)* |

*Eliminating every enemy always wins regardless of selected **Victory** mode. War of Attrition is currently single-player.*

<details>
<summary><b>▸ Faction-exclusive build menus, agents &amp; optional battle sounds</b></summary>

| Side | Extra Barracks Units | Extra Factory Units |
|---|---|---|
| Country | Mercenaries, Loyal guard, Diplomat | Guard tank |
| Company | Mercenaries, Assassin, Lawyer | Prototype |
| State company | Mercenaries, Loyal guard, Assassin, Agent | Guard tank, Prototype |
| Mercenary band | Veterans, Assassin, Negotiator | Raider |
| Zealots | The faithful, Saboteur | Oath tank |
| Rebels | Volunteers, Saboteur | Stolen tank |

**Optional `woa_sounds\` clips:** drop audio clips (`mp3`, `wav`, `m4a`, `wma`) into `woa_sounds\` next to `ledwars.exe` to replace fallen-soldier cries and defeat stingers in War of Attrition only. Clips are not distributed here — see [`docs/battle_sounds.txt`](docs/battle_sounds.txt) and the launcher's Build page links: [fah](https://www.myinstants.com/en/instant/original-fah-91906/), [guha](https://www.101soundboards.com/sounds/23987221-guha-calebcity), [oah](https://www.101soundboards.com/sounds/24021346-oah), [calebcityj](https://www.101soundboards.com/sounds/23987222-calebcityj), and [he needs some milk](https://www.101soundboards.com/sounds/31294196-he-needs-some-milk-sound-effect-hd).

</details>

---

<a id="graphics-audio"></a>
<img src="docs/assets/panel_04.svg" alt="Graphics & Audio" width="100%">

## ▸ Graphics &amp; Audio

| Art Style | Gauge | Details |
|---|---|---|
| **Original** | `[▮▮▮▮▯▯▯▯▯▯]` | Authentic 1997 pixels (sharp, smooth, or blocky). |
| **Upscaled pixel art** *(default)* | `[▮▮▮▮▮▮▮▯▯▯]` | Built-in 3× edge-smoothing redraw (including films). Zero extra downloads. |
| **AI HD art** *(optional)* | `[▮▮▮▮▮▮▮▮▮▮]` | Local 4× upscaling from your own files (`4x-SGI`, `4x-FSDedither-Riven`) with material-aware surfaces and shape/colour fidelity. |

* **Original-to-Modern slider:** with AI HD art, smoothly blend from 1997 pixels (left) → AI HD art (middle) → modern lighting, soft shadows, metallic reflections, moving water, shockwaves, lightning beams, and lit fireballs (right). Optional 3D-model replacement art (~500 MB) is **not** in this repository.
* **Graphics presets:** Low, Medium, High, Ultra, or **Automatic** (detects GPU &amp; monitor). Extras include scanlines, brightness, contrast, saturation, VSync, GPU picker, FPS counter, and 10 unit / 14 paint colours.
* **Enhanced sound (optional):** non-AI cleanup for SFX and film speech; optional **Add AI voices** pass using UniverSR to synthesize high frequencies.

> Optional AI tools are downloaded from their original sources **only after you tick and approve them** in the launcher's **AI upscaling** page (requires 64-bit Python 3.10–3.13; NVIDIA GPU strongly recommended).

| Local Job | Disk Space | Measured Time *(RTX 3080)* |
|---|---|---|
| HD art | ~210 MB | ~6 minutes |
| HD films | ~140 MB | ~4 minutes |
| Enhanced sound &amp; film speech | ~70 MB | ~15 seconds |

### Music, Mods &amp; Multiplayer

* **Music:** drop disc tracks as `music\track02.wav`, `track03.mp3`, etc. (`wav`/`mp3`/`flac`/`wma`), or insert the original disc.
* **Mods:** place loose replacements in `mods\<name>\` (e.g., `mods\mymod\gfx\title.pcx`) or drop a `.zip` into `mods\` (executables inside zips are ignored).
* **Multiplayer:** **New Game → Multiplayer** → Host / Local Network / By Address. Requires **TCP &amp; UDP port `47621`**, matching versions/mods/scenario, and a trusted network (no password or encryption). Network play was restored to replace the DirectPlay original, but it is **untested** between two real PCs, on a LAN or over the internet.

---

Credits and licences are in [LICENSE.md](LICENSE.md).

<div align="center">
  <img src="docs/assets/footer.svg" alt="End Transmission" width="100%">
</div>
