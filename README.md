# Sopwith for the Picocomputer 6502

David L. Clark's Sopwith, the side-scrolling dogfight of 1984, on the [**RP6502 Picocomputer**](https://picocomputer.github.io/).
Take off, bomb the enemy's factories, hangars, tanks and oil, mind the oxen, and bring the Camel home.

<!-- rp6502
preset: llvm-mos/Release
publish: RPSopwith.zip
frames: 170
-->
[![Sopwith: taking off, bombing a factory, a dogfight at dusk, a raid by night, and the look of 1984](docs/sopwith.gif)](https://jasonfrowe.github.io/RPSopwith/RPSopwith/)

[Play it in your browser](https://jasonfrowe.github.io/RPSopwith/RPSopwith/), with a gamepad or a keyboard.

📖 **[Read the 12-page pilot's manual (5"×7" PDF)](docs/manual/Sopwith_Manual_5x7.pdf)**

| | |
|---|---|
| ![A factory, bombed](Screenshots/bombed.png) | ![A dogfight at dusk](Screenshots/dusk.png) |
| ![Enemy oil, by night](Screenshots/night.png) | ![The look of 1984](Screenshots/1984.png) |

- **The rules of 1984.** How the plane flies, stalls and falls, how bombs drop and how the enemy thinks are the original's, step for step, and
  a test compares them. The picture moves 60 times a second in between.
- **Two looks.** NEW has shaded planes, parallax hills and four times of day. 1984 is the original's pictures in CGA's colours. Press G in flight.
- **Three sound devices at once.** A regimental band on the OPL2 plays what was sung and marched to in 1914-18, engine and guns on the PSG, and sampled explosions.
- NOVICE (endless ammunition, no animals, gentler stalls), EXPERT, or VS COMPUTER with enemy planes. High scores and options are saved.

## Controls

| | Keyboard | Gamepad |
|---|---|---|
| Climb | `,` or down | Stick or d-pad back |
| Dive | `/` or up | Forward |
| Throttle | `X` more, `Z` less, or right and left | Right, left |
| Flip over | `.` | Y |
| Guns | Space | X, right shoulder |
| Bombs | `B` | A, left shoulder |
| Fly home by itself | `H` | B or Select |
| Pause | `P`, Enter or Esc | Start |
| New look or 1984 | `G` | On the menus |
| Leave the game | On the menus | On the menus |

STICK UP on the menu says what pushing the stick (or the up arrow) does: DIVES, as in a real plane, or CLIMBS.

## How to fly

- Hold the throttle open, let it roll, then pull up. Leave the ground before you reach the ox.
- Climbing costs speed, and too little is a stall: put the nose down until it flies again.
- A bomb keeps the plane's speed. From high up, let go long before you're over the target.
- Go home for fuel, bombs and rounds: press H (B on a gamepad), and leave the stick and throttle alone until it has landed. Only the autopilot can land. If you touch the ground yourself, it's a crash.
- Shooting your own buildings, oxen and birds costs points. The planes you have left at the end of a mission earn some.

## Build

Needs the [LLVM-MOS SDK](https://llvm-mos.org/), CMake 3.28 and Python 3. The Picocomputer's tools and emulator are fetched by CMake.

```sh
cmake --preset llvm-mos/Release
cmake --build --preset llvm-mos/Release -j8
build/llvm-mos/release/RPSopwith/rp6502-emu build/llvm-mos/release/RPSopwith/RPSopwith.rp6502
python3 tests/run.py
```

To run it on the hardware: `python3 tools/rp6502.py run build/llvm-mos/release/RPSopwith/RPSopwith.rp6502`.

The art, music and effects are made by scripts in `tools/`, and their output is committed. To make them again: `pip install -r requirements.txt` in
a `.venv`, then `tools/gen_art.py`, `gen_music.py` or `gen_sfx.py`.

The manual's text is `docs/manual/manual.html`; `tools/make_manual.py` takes its pictures, and those above, from the built game, and prints the PDF.
`tools/make_gif.py` films the GIF.

On each push to `main`, `.github/workflows/web.yml` builds the game and publishes the web player to GitHub Pages.

## Licence

GNU GPL, version 2 or later: [COPYING.md](COPYING.md) has version 2, and [LICENSE](LICENSE) version 3. Sopwith is copyright 1984-2000 David L. Clark. The rules and the pictures of 1984 come from
[SDL Sopwith](https://github.com/fragglet/sdl-sopwith), copyright 2001-2005 Simon Howard and others. The tunes are "It's a Long Way to Tipperary",
"Colonel Bogey", "Mademoiselle from Armentières" and "Garryowen", all in the public domain, arranged for this.
