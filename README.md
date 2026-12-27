<div align="center">

```text
╔════════════════════════════════════════════════════════════════════════════╗
║ ░▒▓ 0x4C4544 ▓▒░            TERMINAL :: V1.15b           ░▒▓ 1997-2026 ▓▒░ ║
╠════════════════════════════════════════════════════════════════════════════╣
║                                                                            ║
║       ▀▀█▀▀ █  █ █▀▀                                                       ║
║         █   █▀▀█ █▀▀  ┌───────┐   ┌───────┐   ┌───────┐                    ║
║         █   █  █ █▄▄  │ █     │   │ █▀▀▀  │   │ █▀▀▄  │                    ║
║                       │ █     │   │ █▀▀   │   │ █   █ │                    ║
║                       │ █▄▄▄  │ █ │ █▄▄▄  │ █ │ █▄▄▀  │ █                  ║
║                       └───────┘   └───────┘   └───────┘                    ║
║                                                                            ║
║                       ┌────────────────┐   █   █   ███   ████   ████       ║
║                       │ ▓▓▓▓▓▓▓▓▓▓▓▓▓▓ │   █ █ █  █   █  █   █  █          ║
║                       │ ▒▒▒▒▒▒▒▒▒▒▒▒▒▒ │   █ █ █  █████  ████   ▀▀▀█       ║
║                       └────────────────┘    █ █   █   █  █  █   ▄▄▄█       ║
║                                                                            ║
║            [▮▮▮▮▮▮▮▮▮▮▮▮▮▮▮▮▮▮▮▮▮▮]   HD REMASTER  •  NATIVE x64           ║
╠════════════════════════════════════════════════════════════════════════════╣
║    UNOFFICIAL RECOMPILATION  •  D3D11 / D3D12 / OPENGL  •  ALPHA v0.1.0    ║
╚════════════════════════════════════════════════════════════════════════════╝
```

**An unofficial native 64-bit Windows HD remaster of *The L.E.D. Wars* (1997)**
*by Larian Studios &amp; Ionos — decompiled for study, recompiled locally from your own copy.*

<p>
  <a href="https://github.com/glhj2814/The-L.E.D-Wars-Decomp/releases"><img src="https://img.shields.io/badge/RELEASE-v0.1.0--ALPHA-eb5000?style=for-the-badge&labelColor=181410" alt="Release v0.1.0-alpha"></a>
  <img src="https://img.shields.io/badge/PLATFORM-WINDOWS%20x64-be180a?style=for-the-badge&labelColor=181410" alt="Platform Windows x64">
  <img src="https://img.shields.io/badge/RENDERERS-D3D11%20|%20D3D12%20|%20OPENGL%204.3-0088cc?style=for-the-badge&labelColor=181410" alt="Renderers D3D11, D3D12, OpenGL 4.3">
  <img src="https://img.shields.io/badge/GAME%20FILES-NONE%20INCLUDED-8ce146?style=for-the-badge&labelColor=181410" alt="No Game Files Included">
  <a href="LICENSE.md"><img src="https://img.shields.io/badge/LICENSE-MIT%20(CODE%20ONLY)-ffb428?style=for-the-badge&labelColor=181410" alt="MIT License (Code Only)"></a>
</p>

<p>
  <a href="#quick-start"><img src="https://img.shields.io/badge/▸%20QUICK%20START-3e2a14?style=flat-square" alt="Quick Start"></a>
  <a href="#what-we-built"><img src="https://img.shields.io/badge/▸%20WHAT%20WE%20BUILT-3e2a14?style=flat-square" alt="What We Built"></a>
  <a href="#war-of-attrition"><img src="https://img.shields.io/badge/▸%20WAR%20OF%20ATTRITION-3e2a14?style=flat-square" alt="War of Attrition"></a>
  <a href="#graphics-audio"><img src="https://img.shields.io/badge/▸%20GRAPHICS%20%26%20AUDIO-3e2a14?style=flat-square" alt="Graphics and Audio"></a>
  <a href="#how-it-works"><img src="https://img.shields.io/badge/▸%20HOW%20IT%20WORKS-3e2a14?style=flat-square" alt="How It Works"></a>
  <a href="#status-benchmarks"><img src="https://img.shields.io/badge/▸%20BENCHMARKS-3e2a14?style=flat-square" alt="Benchmarks"></a>
  <a href="#legal-credits"><img src="https://img.shields.io/badge/▸%20LEGAL%20%26%20CREDITS-3e2a14?style=flat-square" alt="Legal and Credits"></a>
</p>

</div>

> [!IMPORTANT]
> **No game files are included. You need your own copy of *The L.E.D. Wars*.**
> The build translates machine code on your PC directly from your own `LED.exe` (`V1.15b`, **394,752 bytes**, SHA-256 `c816c3a9…1f0d`). The finished `ledwars.exe` contains that translated code — **do not share it.** This is an alpha fan project, unaffiliated with Larian Studios, Ionos, or Arrakis N.V.

---

<a id="what-we-built"></a>
```text
[ SYS.PANEL 01 ] ─────────────────────────────────── [▮▮▮▮▮▮▮▮▮▮▯▯] ── SUMMARY
```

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
```text
[ SYS.PANEL 02 ] ─────────────────────────────── [▮▮▮▮▮▮▮▮▮▮▮▮] ── QUICK START
```

## ▸ Quick Start

### Option A — Single Installer *(Recommended)*

1. Download **`ledwars-hd-remaster-setup.exe`** from the [**v0.1.0-alpha Release**](https://github.com/glhj2814/The-L.E.D-Wars-Decomp/releases).
2. Point it at the folder containing your **`LED.exe`** (`V1.15b`).
3. Choose a renderer (**Direct3D 11**, **Direct3D 12**, or **OpenGL 4.3**) and whether to include **War of Attrition**.
4. Missing **Python** (from python.org) or **MSVC Build Tools** (from Microsoft, several GB) are only downloaded if you explicitly approve.

> *The installer is unsigned, so Windows may show an unknown-publisher prompt. Uninstalling keeps your saves, game folder, Python, and compiler.*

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
<summary><b>▸ Manual CMake build &amp; environment variables</b></summary>

From an **x64 Native Tools Command Prompt**:

```powershell
python -m pip install -r tools/recomp/requirements.txt
cmake -G Ninja -B build/cmake -DCMAKE_BUILD_TYPE=Release -DLEDWARS_EXE="C:/Games/LEDWARS/LED.exe"
cmake --build build/cmake
```

Copy `ledwars.exe`, `ledwars.pdb`, `ledwars-launcher.exe`, `ledwars-smk.dll`, and `tools\` from `build/cmake` into your game folder. Pass `-DLEDWARS_RENDERERS=d3d12` or `opengl` (or a semicolon list like `"d3d11;d3d12;opengl"`) to change renderers.

| Environment Variable | Purpose |
|---|---|
| `LEDWARS_DIR` | Override game directory |
| `LEDWARS_USERDIR` | Override saves/settings folder |
| `LEDWARS_HDDIR` | Override HD art/film/sound folder *(default `userdata\hd`)* |
| `LEDWARS_FPS` | Override frame-rate cap *(`0` for uncapped)* |
| `LEDWARS_SCRIPT`, `LEDWARS_LOG`, `LEDWARS_SOUND` | Scripted test runs *(see [`src/host_media.c`](src/host_media.c))* |

</details>

---

<a id="war-of-attrition"></a>
```text
[ SYS.PANEL 03 ] ────────────────────────── [▮▮▮▮▮▮▮▮▮▮▯▯] ── WAR OF ATTRITION
```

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
```text
[ SYS.PANEL 04 ] ────────────────────────── [▮▮▮▮▮▮▮▮▮▯▯▯] ── GRAPHICS & AUDIO
```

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
* **Multiplayer:** **New Game → Multiplayer** → Host / Local Network / By Address. Requires **TCP &amp; UDP port `47621`**, matching versions/mods/scenario, and a trusted network (no password or encryption).

---

<a id="how-it-works"></a>
```text
[ SYS.PANEL 05 ] ────────────────────────────── [▮▮▮▮▮▮▮▮▮▮▯▯] ── ARCHITECTURE
```

## ▸ How It Works

```mermaid
flowchart LR
    EXE["Your LED.exe<br/>(V1.15b, 1997)"] --> RECOMP["tools/recomp<br/>(Capstone x86 -> C)"]
    RECOMP --> GEN["Translated C<br/>(local only, never shared)"]
    SRC["src/<br/>Native x64 Layer"] --> BUILD["CMake + Ninja + MSVC"]
    GEN --> BUILD
    BUILD --> OUT["ledwars.exe<br/>D3D11 / D3D12 / OpenGL"]
    TESTS["tests/<br/>CPU comparison &amp; check_repo.py"] -.-> RECOMP
    TESTS -.-> OUT
```

| Folder | Role |
|---|---|
| [`src/`](src/) | Native Windows layer: rendering, audio, Smacker video, input, networking, settings, War of Attrition, tutorials |
| [`launcher/`](launcher/) | Custom-drawn Windows launcher styled from your own copy at runtime |
| [`tools/`](tools/) | Recompiler (`recomp/`), build helper, AI upscaling pipelines (`hdart/`, `hdaudio/`), emblems &amp; map generators |
| [`installer/`](installer/) | NSIS setup program &amp; consent-gated tool bootstrapper |
| [`tests/`](tests/) | Instruction-vs-CPU parity tests, networking fuzzing, stand-in binary, and `check_repo.py` safety guard |
| [`docs/`](docs/), [`include/`](include/) | Reverse-engineering notes ([`architecture_map.md`](docs/architecture_map.md), [`symbols.json`](docs/symbols.json)), format specs, [`game_structs.h`](include/game_structs.h) |

### Verification &amp; CI

GitHub Actions ([`.github/workflows/build.yml`](.github/workflows/build.yml)) validates every push on Windows without game assets using `tests/standin.py`:

```powershell
# Local CI-equivalent build & test (no LED.exe needed)
cmake -G Ninja -B build/ci -DCMAKE_BUILD_TYPE=Release -DLEDWARS_STANDIN=ON
cmake --build build/ci
ctest --test-dir build/ci

# Verify no game files, translated code, or personal paths exist before committing
python tests/check_repo.py --game C:/Games/LEDWARS
git config core.hooksPath .githooks
```

Crash reports are written to `userdata\crashes` (last 20 kept; keep `ledwars.pdb` beside `ledwars.exe` for symbolicated traces). The launcher's **Send** button opens a pre-filled GitHub issue with names, paths, and IPs stripped (configurable via `-DLEDWARS_REPO=owner/name`).

---

<a id="status-benchmarks"></a>
```text
[ SYS.PANEL 06 ] ────────────────────── [▮▮▮▮▮▮▮▯▯▯▯▯] ── BENCHMARKS & ROADMAP
```

## ▸ Status &amp; Benchmarks

Tested on **one PC only** *(Intel Core i9-12900K, RTX 3080 10 GB, 32 GB DDR4-3600, Windows 11 Home, NVMe SSDs)* — these are **not** minimum requirements.

| Scenario | Resolution | Measured Performance |
|---|---|---|
| Quiet mission *(uncapped)* | 2560×1440 | `~1,360 FPS` |
| 80-unit battle *(uncapped)* | 2560×1440 | `480 – 535 FPS` |
| 80-unit battle *(modern lighting 100%)* | 2560×1440 | Held `240 FPS` |
| 4 armies, ~800 units *(War of Attrition)* | 2560×1440 | `144 – 165 FPS` *(2–3 late frames / 1,000)* |
| 4K tests *(RTX 3080)* | 3840×2160 | Held `60` / `144` / `240 FPS` *(>60 untested on physical 4K monitor)* |

### Known Limitations &amp; What's Next

* **Alpha status:** tested by scripts across all 14 missions and short War of Attrition wars; not yet played end-to-end by hand on multiple PCs, AMD/Intel GPUs, or physical LAN pairs.
* **Legacy dialogs:** multiplayer lobby and Open/Save dialogs still use standard Windows dialogs.
* **Planned:** player-requested tweaks, continuing War of Attrition stories, **Linux / Steam Deck** support, **Vulkan** renderer, **online War of Attrition**, and custom online faction names.

---

<a id="legal-credits"></a>
```text
[ SYS.PANEL 07 ] ─────────────────────────── [▮▮▮▮▮▮▮▮▮▮▮▮] ── LEGAL & CREDITS
```

## ▸ Legal &amp; Credits

### Original Game (1997)

All rights and credit for *The L.E.D. Wars* belong to its creators: **Larian Studios** (developer), **Ionos** (publisher), and **Arrakis N.V.** (copyright notice) — including Swen Vincke (project leader &amp; programming), Stefaan Decorte (editor programming), Piet Dierickx, Kurt Huyghe, Tom Hendrickx, Luc Pollet (artwork), and Kirill Pokrovsky (music). Full credits are inside the game.

> **"Abandonware" has no legal meaning.** *The L.E.D. Wars* remains copyrighted by its owners. This repository contains **no** game executable, art, films, audio, music, or translated game code, and does not link to downloads. Do not attach game files or compiled `ledwars.exe` binaries to issues, PRs, or forks. **Rights holders:** open an issue for prompt action, or use GitHub's [DMCA process](https://docs.github.com/en/site-policy/content-removal-policies/dmca-takedown-policy).

### This Remaster

Created by [**glhj2814**](https://github.com/glhj2814) with [Claude Code](https://claude.com/claude-code) using Ghidra, Capstone, Python, MSVC, CMake, and Ninja (and optionally 4x-SGI, 4x-FSDedither-Riven, UniverSR, and PyTorch). See [**LICENSE.md**](LICENSE.md) for every dependency and licence.

The project's own source code is released under the **MIT License** — this does **not** cover the original game or any `ledwars.exe` built from it.

<div align="center">

`[ END TRANSMISSION :: 0x4C4544 :: THANKS FOR PLAYING ]`

</div>
