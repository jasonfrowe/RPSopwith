#!/usr/bin/env python3
"""Films the game for README.md and for Discord (10 MB at most, free): docs/sopwith.gif.

  .venv/bin/python tools/make_gif.py [--sheet FILE]     --sheet: a picture of every eighth frame, to look it over

Each scene is an emulator script, filmed at 20 frames a second. Needs numpy and Pillow, and the game built.
"""

import argparse
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tests"))
from run import Game, last_target  # noqa: E402

OUT = ROOT / "docs/sopwith.gif"
EVERY = 3        # of the game's 60 frames a second
ALIKE = 9        # how far apart two colours must be, of 255


class Film(Game):
    n = 0

    def film(self, seconds, *then):
        """Then: (after so many seconds, a script's lines)"""
        then = sorted(then, key=lambda t: t[0])
        for k in range(round(seconds * 60 / EVERY)):
            while then and then[0][0] * 60 / EVERY <= k:
                self(*then.pop(0)[1:])
            self.n += 1
            self(f'shot "{self.out}/{self.n:04}.png"', f"run {EVERY}")
        return self

    def aloft(self, x, y, mode=1, level=0, angle=0):
        """Flying at full throttle, there"""
        return self.fly(mode, level).take_off()("run 60").put(0, x, y)(f"poke o_angle {angle}")


def title(g):
    g("run 170").film(1.5)


def take_off(g):
    g.fly(1).film(2.6, (.1, "press x"), (1.1, "release x", "press comma"), (1.3, "release comma"))


def bomb(g):
    """On a factory"""
    g.aloft(1850, 110)("run 30").poke16("clock_", 70).film(3.2, (.05, "press b"), (.2, "release b"))    # clock_: no hints now


def dogfight(g):
    """Behind one of them, at dusk"""
    g.aloft(2250, 130, 2, 1)("run 130").put(0, 1850, 130).put(2, 2020, 130)("poke o_angle 0", "poke o_angle+2 0", "poke o_orient+2 0", "run 24")
    g.film(3, (0, "press space"), (2.4, "release space"))


def night(g):
    """Guns on the hangar and the oil"""
    g.aloft(1610, 140, 1, 2, 15)("run 26").film(2.8, (0, "press space"), (1.35, "press comma"), (1.7, "release comma"), (1.7, "release space"))


def was(g):
    """The look of 1984"""
    g.aloft(1700, 120, 1, 3)("run 30").film(2.8, (.8, "press g"), (.9, "release g"))


def crash(g):
    g.aloft(1500, 130)("run 30").poke16("clock_", 70).film(1.9, (.1, "press slash"), (.5, "release slash"))


def win(g):
    last_target(g.fly()).film(2.6)


SCENES = [title, take_off, bomb, dogfight, night, was, crash, win]


def shoot(scene):
    with tempfile.TemporaryDirectory() as tmp:
        g = Film(tmp, scene.__name__)
        scene(g)
        g.run()
        ims = [Image.open(p).convert("RGB") for p in sorted(Path(tmp).glob("[0-9]*.png"))]
    # Of colours alike, only the commonest is kept: a palette for the whole scene
    raw = [np.asarray(im).astype(int) @ (65536, 256, 1) for im in ims]
    seen, count = np.unique(np.stack(raw), return_counts=True)
    rgb = np.stack([seen >> 16, seen >> 8 & 255, seen & 255], 1)
    kept = np.zeros((0, 3), int)
    for c in rgb[np.argsort(-count)]:
        if len(kept) < 255 and (not len(kept) or ((kept - c) ** 2).sum(1).min() > ALIKE ** 2):
            kept = np.vstack([kept, c])
    to = ((rgb[:, None] - kept[None]) ** 2).sum(2).argmin(1).astype(np.uint8)
    out = []
    for r in raw:
        im = Image.fromarray(to[np.searchsorted(seen, r)].repeat(2, 0).repeat(2, 1), "P")
        im.putpalette(kept.astype(np.uint8).tobytes())
        out.append(im)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sheet")
    a = ap.parse_args()
    with ThreadPoolExecutor(5) as pool:
        ims = [im for scene in pool.map(shoot, SCENES) for im in scene]
    ims[0].save(OUT, save_all=True, append_images=ims[1:], duration=EVERY * 1000 // 60, loop=0, optimize=False, disposal=1)
    mb = OUT.stat().st_size / 1e6
    print(f"{OUT.relative_to(ROOT)}: {len(ims)} frames, {len(ims) * EVERY / 60:.1f} s, {mb:.1f} MB")
    if a.sheet:
        few = ims[::8]
        sheet = Image.new("RGB", (8 * 240, -(-len(few) // 8) * 180))
        for i, im in enumerate(few):
            sheet.paste(im.convert("RGB").resize((240, 180)), (i % 8 * 240, i // 8 * 180))
        sheet.save(a.sheet)
    if mb >= 10:
        sys.exit("too big for Discord")


if __name__ == "__main__":
    main()
