# HD films

Made on the player's PC from the player's own films by `tools/hdart/make_films.py`. Never commit or share them.
One file per film: `<hd_dir()>\films\NAME.hdv`, NAME being the upper-case name of `GFX\NAME.SMK`. Read by `src/hdfilm.c`.

    python tools/hdart/make_films.py --game <game folder> --models <folder with sgi.pth> --out <hd folder> [--smkdll F] [--only NAME]

The films are decoded by the remaster's `src/smk.c`, built as a DLL with the Visual C compiler (`cl`) unless `--smkdll` gives a ready one (the launcher
passes its `ledwars-smk.dll`, so players need no compiler). `--only NAME` makes one film.

In the launcher this is "Create HD films": about 200 MB, about 8 minutes on one PC with an RTX 3080 while other work ran.

## NAME.hdv (little-endian)

Header, 64 bytes:

| Offset | Type | Field |
|---|---|---|
| 0 | char[8] | `LEDHDFLM` |
| 8 | u32 | version = 1 |
| 12 | u32, u32 | original width, height (at most 1024) |
| 20 | u32, u32 | HD width, height: the same whole number of times the original, 4 to 12, at most 8192 |
| 28 | u32 | frame count, same as the original's |
| 32 | u32, u32 | 0 |
| 40 | u64 | size of the original .smk in bytes |
| 48 | u64 | FNV-1a 64 hash of the original .smk |
| 56 | u64 | 0 |

Then one index entry per frame, 16 bytes: `u64 offset` (from the start of the file), `u32 size`, `u32 0`.
Then the pictures: each a baseline JPEG, 4:4:4, quality 92, HD width x height. Identical frames share one picture.
Every frame stands alone, so seeking is exact and looping costs nothing. Frame rate and sound stay in the original film.

The reader refuses a file whose size, hash, dimensions or frame count do not match the original, or whose index points outside
the file. A picture that does not decode to the stated size switches HD off for that film, with one line in the log.

## How the pictures are made

Enlarged with `sgi.pth`: 12x (3840x2160) for the 320x180 films, which fill the screen, 5x for the others; `--scale 4` makes all of them 4x. The model enlarges 4x. Films of up to 200 frames go through it a second time and are
then made as small as needed; the long talking heads are enlarged from 4x to 5x without it, which would take an hour. The 96x72 talking heads are mixed half and half with plain bicubic so faces do not look painted. Steadying: the previous
HD pixel is kept unless the film pixel under it changed, a neighbouring one changed by more than 32 of 255, or the new HD colour
is more than 20 to 32 of 255 away. When more than half of the pixels change by more than 40 of 255 (a scene cut), everything is redrawn.

The 640x68 and 84x64 films are animated parts of a larger picture: within 4 original pixels of their border the colours are
pulled back to the original's, so no seam shows. Nothing is shifted or cropped.

`make_films.py` prints `progress NN% text` lines for the launcher's bar.

## In the game

The HD film is used only with art style 4 (AI HD art, setting `S_FILTER`). Styles 0 to 3 play the original film, which goes
through the same filter as the rest of the picture. The setting is checked at every frame, so a change applies at once.
A missing or unusable `.hdv` plays the original. `S_HDSOUND` (enhanced film sound) is separate.
