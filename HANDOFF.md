# Handoff: 2026-12-26

## State
- Rewritten on SDK 0.46 and playable from end to end in the emulator: three modes, missions one after the other, high scores. **Not yet run on hardware, as far as is known.**
- Nothing is committed yet.
- `tests/run.py`: 17, all passing. 60 pictures a second, at most 3 late in a fight.
- Room: about 7 KB of RAM, less the stack.

## The user asked for
- The latest SDK, CLAUDE.md and this file.
- Better colours, and a game that feels right: it was "just a bit off".
- Modern graphics, with the old ones as an option.
- A sound engine using OPL2, PSG and PCM together, and better music.

## Then, after playing it
- The music was generic: now it's what the pilots sang. The NEW look was cartoonish: redrawn, muted and without outlines.
- A on the gamepad started a game and blew it up: it dropped a bomb on the runway. Fixed; tests `pad_start`, `pad_home`.
- How to fly home with a gamepad wasn't clear: B does it too now, and the game says so.
- After that: "much better". The text wasn't pretty: now slab letters with shading, brass-edged plates and big headings (`tools/lettering.py`), after RP6502_Driver's.
- "BACK CLIMBS" on the menu wasn't understood: it's STICK UP: DIVES or CLIMBS.

## What was done
- **The rules** were ported again from SDL Sopwith, and compared with it step by step. The keys are now read every frame, so no tap is lost.
- **The picture**: NEW and 1984, four lights (noon, dusk, night, dawn) mission by mission, a map with everything on it.
- **The sound**: Tipperary, Colonel Bogey, Mademoiselle from Armentières and Garryowen on the OPL2, an engine that follows speed and throttle, guns, falling bombs, and samples.

## To check by playing
The user likes the second round better, but hasn't said more about the music. They haven't yet judged the new text.
- **The feel.** The rules are the original's, but the plane turns by a 16th each step while a key is held, as in 1984. If that's still "off", it's now a choice to
  make, not a bug to find. The picture is up to a step (0.1 s) behind, for smoothness: `behind` in `src/gfx.c`.
- **Loudness**: music against engine against guns. `src/engine.c`, `tools/gen_sfx.py`, `MASTER` in `tools/gen_music.py`. Measured, the music is about as loud as the first version's.
- **The tunes**: `tools/songs.py`.
- **Pushing the stick up dives** by default, for arrows and gamepad. The menu changes it.

## To check on hardware
- 60 pictures a second in VS COMPUTER; streaming music during a crash; the gamepad's buttons.

## Bugs worth remembering
- **Every sprite and letter had wrong colours**: their palettes were at an odd address. The VGA ignores those silently.
- **The autopilot turned a moment early or late**: `>> 8` where the original divides.

## Left over from the first version
Not used by the build any more, and not deleted: `srcbak/`, `docs/`, `tools/assets/`, `tools/convert_sprite.py`, `export_ground_bin.py`, `extract_sopwith_ground.py`,
`generate_minimap_png.py`, `generate_terrain_mode2_assets.py`, and all of `images/` but `new.bin`, `old.bin` and `light.bin`. Ask the user before removing them.

## Publishing
- A push to `main` publishes https://jasonfrowe.github.io/RPSopwith/RPSopwith/ (GitHub Pages, with GitHub Actions as its source).
