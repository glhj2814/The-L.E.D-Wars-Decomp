# Enhanced sound

Same sounds, voices and film speech, cleaner playback. Only a few samples were listened to; the rest was judged by numbers and
spectrograms only.

## Making the files

    python tools/hdaudio/make_sound.py --game <game folder> --out <hd folder>

Players do this with "Create enhanced sound" on the launcher's AI upscaling page, after ticking "Enhanced sound, no AI" under "Set up AI tools".

Needs numpy. Film sound is read with `src/smk.c`, built as a small DLL with `cl`, or taken from a ready one with `--smkdll` (the launcher passes its
`ledwars-smk.dll`, so players need no compiler). `--only NAME` makes one file. About 70 MB on disk, most of it film speech; about 15 seconds on one PC with an RTX 3080 while
other work ran (this step does not use the graphics card).
Writes `sound/NAME.WAV` (53 files) and `films/NAME.wav` (MIS01, MIS02, MIS-01, MIS-02). Prints `progress NN% text` lines.

## What the originals are

All effects and voices: 11025 Hz, 8-bit, mono, 0.4 to 2 s. Film tracks: 11025 Hz, 8-bit, stereo (nearly mono). Nothing is
clipped. DC offset is about -1 step of 256 (LEDGUN -7). There is little above 5 kHz in most sounds. The 8-bit rounding noise is
about -53 dB below full scale, roughly 30 dB under a typical sound: a faint hiss or grit in decays and pauses.

## What is done

1. Offset removed (mean for effects, a 25 Hz high-pass for films).
2. A gentle spectral gate set to the 8-bit rounding noise (at most 9 dB), then every sample is held within one 8-bit step of
   the original, so nothing bigger than the rounding error can be changed.
3. Resampled to exactly 4 times the rate (44100 Hz, 16-bit) with a long windowed-sinc low-pass at 5.4 kHz.
4. 1 ms fade in and 5 ms fade out, so no clicks at the ends.
5. Loudness (RMS) set equal to the original (never raised by more than half a decibel). The length is exactly 4 samples for each original sample.

This step adds no new high tones (no bandwidth extension). That is a separate, optional step, described below.

Expect a small difference. The difference signal is 24 to 43 dB under the sound, and quiet parts are 0 to 2 dB quieter.

## AI voices (optional)

"Add AI voices" on the launcher's page runs after the step above and rewrites its files:

    python tools/hdaudio/ai_voice.py --in <hd folder> --out <hd folder> --universr <UniverSR folder>

It needs PyTorch and the UniverSR model, which are downloaded only if the player ticks them and agrees. The model adds the missing high tones above
5.4 kHz to voices (effect names INF, JEEP, HEAVY, TNK, LED, CONST, OIL, PL, VOICE and CRY, with or without a number) and to film speech. Below
5.4 kHz the sound stays as the step above made it. The new highs are held at least 20 dB under the 1 to 3 kHz band, so that hiss does not turn into
lisping. What the model adds is invented, not recorded.

`sound/ai_voices.txt` notes whether this was done or left half done. To go back, or to start over, create enhanced sound again.

## Playing

Setting `enhanced_sound` ("Enhanced sound" on the Audio page, on by default). Files are read from `<hd folder>\sound` and `<hd folder>\films`.
The hd folder is `userdata\hd`, or `LEDWARS_HDDIR`.

The effects and voices are read by a thread at the start of the game. Until they are read, the originals play. A film's track is read when the film
opens.

Each file has a `ledo` chunk: version 1, length and CRC-32 of the original sample data, rate, channels, bits. An effect is
replaced only when the game's buffer starts with exactly those bytes in the same format; a film track only when all of the film's sound matches.
Anything else, including mods and damaged files, plays the original.

The game keeps its own buffer as before. The host plays a second buffer in its place and converts positions and frequencies,
so the game sees the same sizes, format and positions.
