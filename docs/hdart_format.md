# HD art files

Made on the player's PC from the player's own game by `tools/hdart`. Never commit or share them.
They live in `<user folder>\hd\` (`hd_dir()`; `LEDWARS_HDDIR` overrides it).

    python tools/hdart/make_art.py --game <game folder> --models <folder with sgi.pth and riven.pth> --out <hd folder> [--scale 5]

The art is 5 times larger than the original: the 480 lines of the game become 2400, enough for the 2160 of a 4K screen. The models enlarge 4 times; for 5 they
work a second time on their own picture, which is then made as small as needed. `--scale 4` leaves the second pass out (1920 lines, enough for 1440p). The game reads
both, the number stands in the header; art.pack and modern.pack must have the same.

`--stub` writes `art-stub.pack` with plain enlargement and needs no models (PyTorch and the other Python packages are still needed). The tool prints
`progress NN% text` lines, writes to a `.tmp` file first and renames it when done. In the launcher this is "Create HD art": about 320 MB, about
30 minutes on one PC with an RTX 3080 while other work ran.

`tools/hdart/material.py` finishes each enlarged picture. Units, buildings and effects are held to the original (`refine`): outlines come partly straight
from its pixels, and made small again the picture has the same colours, so nothing melts or glares. Buildings and gun towers use the average of both models,
and their dotted bare earth is evened out first (`calm`), because the models take the dots for cracks (the lists of units and buildings in `static` say
which tile groups are which: `looks()`). `dress` then gives each part the surface of its material, told by its colour in the original (`kinds`) and, for buildings, by
their name in the game's list (`MADE_OF` in `make_art.py`): brushed and
worn metal, concrete, wood, cloth, rubber, glass. Ground gets grains, blades and ripples by its colour. It works from the picture and fixed noise, so the same game always gives the same pack. The noise is the same along
every ground tile's border, so neighbours fit, and the same for all frames of an animation, so nothing flickers.

The second pass takes 16 times the work, so only screens, letters, icons, effects, vehicles and soldiers get it; ground and buildings are stretched from 4x to 5x and take their
surface at full size from `material.py`.

The game uses the pack only with the art style "AI HD art". Without a usable pack it shows the upscaled pixel art filter.

## art.pack (little-endian)

Header, 32 bytes: `char magic[8]` = `LEDHDART`, `u32 version` = 1, `u32 scale` = 5 (4 to 6 are read; S below), `u32 count`, `u32 names_offset`, `u32 names_size`, `u32 0`.
Then `count` entries of 32 bytes, sorted by (kind, id):

| Offset | Type | Field |
|---|---|---|
| 0 | u16 | kind: 0 ground/unit tile (index in PICLIST.2), 1 sprite (index in IMAGE_I.000), 2 full picture (.PCX) |
| 2 | u16 | id. For kind 2: index in the name list |
| 4 | u16, u16 | original width, height. HD size is exactly S times that |
| 8 | u32 | flags: bit 0 = fully opaque with no team colour or shadow (no mask stored) |
| 12 | u32 | 0 |
| 16 | u64 | file offset of the colour data |
| 24 | u64 | file offset of the mask data, 0 if none |

The colour and mask data of each picture start on a 16-byte boundary.

Names: zero-terminated upper-case file names such as `TITLE.PCX`, in id order.

Colour: BC3 (DXT5), 4x4 pixel blocks of 16 bytes each, block rows top to bottom; `W*H` bytes in all, where W and H are the HD size, each filled up to a multiple of 4 with the last pixels. RGB is not premultiplied, sRGB values as the
game shows them. Alpha is coverage, 0 to 255; colour is spread outward under see-through pixels so edges never go dark.
Mask: BC5, 16 bytes per block, the same size as the colour data. Red = team colour coverage, green = shadow coverage (alpha is 0 where there is only shadow).
Green 255 means the picture underneath is darkened by 38%: `under *= 1 - 0.38 * green`; lighter shadows are stored as
lower values. See-through white (wakes, rings) is stored as white with a low alpha, not in the mask.
Where red is set, the RGB is a neutral grey ramp: grey 255 = the brightest team shade. Final = lerp(rgb, rgb.r * team, red).

Team pixels are palette indices 1-4 and 60-63 (pink in gamepal). Shadow is the pure green range used by unit and building tiles.

Font sheets (`FONTn.PCX`) are 288 wide, the part with letters. Red = the letter itself, alpha = the letter with its dark rim; the
colours come from the running game. `OPTIONS.PCX` is see-through where the original has colour 0. The minimap is not in the pack: `src/hdart.c`
draws it, as large as the art, from the map in memory.

## modern.pack

The same format and the same numbers as art.pack, for the modern end of the slider; every picture comes from a 3D model. `src/hdart.c` opens it when it lies beside art.pack. Differences:

- Kinds 16 and up are tiles again, as one side of a war has them: 16 a country, 17 a company, 18 a band of mercenaries, 19 zealots, 20 rebels, 21 fully improved, 22 a spy, 23 an envoy, 24 an assassin, 25 to 28 the leaders: chief executive, president, director, Inquisitor. A tile that a side does not have comes from kind 0.
- Where a picture is solid (alpha 1), the green of the mask tells what is paint: the setting "Paint of your vehicles" and its two sisters colour that part. Elsewhere green is the shadow, as in art.pack.
- Sprites 4000 and up have no original. 4000 + 5 x unit type + direction is the wreck of a vehicle, 4200 + building type a ruin. `src/ruin.c` lays them on the ground.

## films\NAME.hdv, films\NAME.wav and sound\NAME.WAV
Described in `docs/hdfilm_format.md` and `docs/hdsound.md`.
