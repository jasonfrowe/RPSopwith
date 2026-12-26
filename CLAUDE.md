# Sopwith for the Picocomputer 6502 (llvm-mos C)

A port of the 1984 DOS game, by way of SDL Sopwith (GPL v2+, so this is too). `../RP6502_Driver` and `../RPMegaRacer` are the models for sound,
saves and tests. HANDOFF.md has the current state: keep it up to date. SDK docs: https://picocomputer.github.io/

## Build / test
- `cmake --preset llvm-mos/Release`, then `cmake --build --preset llvm-mos/Release -j8` → `build/llvm-mos/release/RPSopwith/`.
- `python3 tests/run.py [names] [--out DIR]`: about 15 seconds. All must pass before a commit. `--out` keeps the screenshots: look at them after changing the picture.
- The tests poke `debug_level` (where a game starts) and read `late`, `pictures` and `sim_hash`.
- **The `.sav` beside the ROM is the player's own scores.** Give every emulator run its own `--save-file`.
- `input.c`'s `stale`: a button held since before the flying began doesn't count, as A starts a game and drops bombs. `war()` allows no bombs on the ground, which 1984 did.
- Change the controls, and change `src/help.txt`, README.md and the manual. Commit and push only when the user says so.
- After a change to how it looks: `.venv/bin/python tools/make_gif.py` (`docs/sopwith.gif`, under 10 MB for Discord) and `tools/make_manual.py` (the PDF,
  12 pages that don't grow: look for text cut off at the bottom; and `Screenshots/`). The scenes put planes where shots hit, found by trying.
- `.github/workflows/web.yml` publishes the web player on a push to `main`. README.md's `<!-- rp6502 -->` block tells it what to build.
- `cmake -P tools/rp6502.cmake` updates the SDK's files.

## The rules: `src/sim.c`
- **They're the original's, step for step: 10 steps a second.** Test: `original` plays 360 games of random keys against recordings of SDL Sopwith.
  When it fails, `tests/original/compare.py --with SDL_SOPWITH/src` says at which step they part, and on what.
- One difference is on purpose: an ox shot by the enemy doesn't cost us points (`penalty()`; `BETTER` in compare.py). Another needs the same.
- Division rounds towards 0 and a shift rounds down. The autopilot depends on which. `int` has 16 bits.
- With `CALM` (that test only) debris hits nothing, as it flies by chance. So debris isn't compared.
- `demo` checks that the 6502 plays the same war as the host's compiler does.
- Objects: planes (0 is ours), targets, oxen, then what comes and goes, from `O_FREE`. y counts up, and an object's is its top line.

## The picture: `src/gfx.c`, `src/hud.c`
- Plane 0: the sky, a mode 2 for each row of 8 lines, so each has its palette and its speed. Plane 1: the ground, a ring of 48 columns with 5 tiles
  each of their own, drawn as they come and when a bomb digs; the instruments; and all sprites. Plane 2: text and the logo.
- `gfx_build(phase)` draws objects between the last step and this one, `phase` sixths of the way, so the picture is up to a step behind.
- **Change what's on the screen only in `gfx_show()`**, just after vsync. The sprite lists take turns.
- **The text** (`tools/lettering.py`): our own font, and a mode 1 config and palette for each line of a letter (as in RP6502_Driver), so a `C_` colour is
  a ramp down the letter, and one that's clear on some lines is a plate's edge. `text_panel()` also writes the row above and the row below: nothing checks.
  Glyphs from 96 are the headings (`BIG_`): `text_big()`. There's room for one more cell, and no lower case.
- 60 pictures a second. Test: `rate`.
- **A palette at an odd address isn't used, and nothing says so.** `xram.h` asserts it. The OPL2's registers must start a page, the PSG must be in one.
- `tools/gen_art.py` makes `images/*.bin` and `src/gen/assets.*`: planes in `art_planes.py`, the rest in `art_things.py`, 1984's from `tools/original/`.
  `--sheet DIR` for previews. NEW and 1984 have the same layout (`art_t`). **NEW is meant to be realistic: no black outlines, period paint, graded light (`Model` in `pic.py`). The user rejected a cartoonish set.** The masks for collisions are always 1984's, so the looks play alike.

## Sound: three devices at once
- **OPL2: all music** (`music.c`), streamed. Tunes are text in `tools/songs.py`; `gen_music.py` arranges, `mkopl.py` packs at build, `hear_music.py` measures.
- **PSG**: channels 0-3 the engine (`engine.c`), 4-7 effects in lanes (`sfx.c`, `gen_sfx.py`).
  **A held note only sounds at levels no louder than its attack level.** Test: `sounds`.
- **PCM**: one sample at a time (`sfx.c`). `gen_sfx.py` keeps WAVs that are there, as they may have been edited; `--pcm` makes them again.
  A new sample goes in CMakeLists.txt too, in the order of `src/gen/sfx_ids.h`.
- To hear a run: `wav "f.wav" FRAMES` in a script, without `--mute`. Measure an effect with `music_on` poked to 0.
- **The music is songs and marches of the First World War, for a regimental band: the user rejected generic tunes.** Public domain only; the original's title
  tune is from 1939 and isn't. Take a melody from a score, not from memory.
