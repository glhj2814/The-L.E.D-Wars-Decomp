# Developer notes

How the project works, how it is tested, and where it stands. For features and setup, see the [README](../README.md).

## How it works

```mermaid
flowchart LR
    EXE["Your LED.exe<br/>(V1.15b, 1997)"] --> RECOMP["tools/recomp<br/>(Capstone x86 -> C)"]
    RECOMP --> GEN["Translated C<br/>(local only, never shared)"]
    SRC["src/<br/>Native x64 Layer"] --> BUILD["CMake + Ninja + MSVC"]
    GEN --> BUILD
    BUILD --> OUT["ledwars.exe<br/>D3D11 / D3D12 / Vulkan / OpenGL"]
    TESTS["tests/<br/>CPU comparison &amp; check_repo.py"] -.-> RECOMP
    TESTS -.-> OUT
```

| Folder | Role |
|---|---|
| [`src/`](../src/) | Native Windows layer: rendering, audio, Smacker video, input, networking, settings, War of Attrition, tutorials |
| [`launcher/`](../launcher/) | Custom-drawn Windows launcher styled from your own copy at runtime |
| [`tools/`](../tools/) | Recompiler (`recomp/`), build helper, AI upscaling pipelines (`hdart/`, `hdaudio/`), emblems &amp; map generators |
| [`installer/`](../installer/) | NSIS setup program &amp; consent-gated tool bootstrapper |
| [`tests/`](../tests/) | Instruction-vs-CPU parity tests, networking fuzzing, stand-in binary, and `check_repo.py` safety guard |
| [`docs/`](.), [`include/`](../include/) | Reverse-engineering notes ([`architecture_map.md`](architecture_map.md), [`symbols.json`](symbols.json)), format specs, [`game_structs.h`](../include/game_structs.h) |

## Verification &amp; CI

GitHub Actions ([`.github/workflows/build.yml`](../.github/workflows/build.yml)) validates every push on Windows without game assets using `tests/standin.py`:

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

## Status and benchmarks

Tested on **one PC only** *(Intel Core i9-12900K, RTX 3080 10 GB, 32 GB DDR4-3600, Windows 11 Home, NVMe SSDs)* — these are **not** minimum requirements.

| Scenario | Resolution | Measured Performance |
|---|---|---|
| Quiet mission *(uncapped)* | 2560×1440 | `~1,360 FPS` |
| 80-unit battle *(uncapped)* | 2560×1440 | `480 – 535 FPS` |
| 80-unit battle *(modern lighting 100%)* | 2560×1440 | Held `240 FPS` |
| 4 armies on the three large maps, biggest battles included | 2560×1440 | Held `60` / `120` / `144` / `240 FPS`; at most `1.6%` late frames, on the largest island map at `240` |
| 4 armies on the largest island map, sharpening and HDR on | 2560×1440 | Held `60` / `120` / `144` / `240 FPS`; at most `0.64%` late frames, and one single frame of `655 ms` |
| 80-unit battle, 5× art *(modern lighting 100%)* | 3840×2160 | Held `60` and `144 FPS` with all four renderers; at a `240` limit Direct3D 11 and 12 held `240`, OpenGL and Vulkan `210 – 216` *(rendered at 4K, not seen on a 4K monitor above 60 Hz)* |

## Known Limitations &amp; What's Next

* **Alpha status:** tested by scripts across all 14 missions and short War of Attrition wars; not yet played end-to-end by hand on multiple PCs, or on AMD/Intel GPUs. LAN and online play are **untested** between two real PCs.
* **Legacy dialogs:** multiplayer lobby and Open/Save dialogs still use standard Windows dialogs.
* **Planned:** player-requested tweaks, continuing War of Attrition stories, **Linux / Steam Deck** support, and custom online faction names.

## Environment variables

| Environment Variable | Purpose |
|---|---|
| `LEDWARS_DIR` | Override game directory |
| `LEDWARS_USERDIR` | Override saves/settings folder |
| `LEDWARS_HDDIR` | Override HD art/film/sound folder *(default `userdata\hd`)* |
| `LEDWARS_FPS` | Override frame-rate cap *(`0`: the monitor's rate, `100000`: none)* |
| `LEDWARS_SCRIPT`, `LEDWARS_LOG`, `LEDWARS_SOUND` | Scripted test runs *(see [`src/host_media.c`](../src/host_media.c))* |
