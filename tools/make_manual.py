#!/usr/bin/env python3
"""Makes the manual's pictures and its PDF, docs/manual/, and README.md's Screenshots/.

  .venv/bin/python tools/make_manual.py          the pictures, from the game as built, and the PDF
  .venv/bin/python tools/make_manual.py --pdf    only the PDF, after a change to manual.html

Needs numpy and Pillow, and Google Chrome to print the PDF. The text is docs/manual/manual.html.
"""

import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT / "tests"), str(ROOT / "tools")]
import art_planes as planes  # noqa: E402
import art_things as things  # noqa: E402
import gen_art as art  # noqa: E402
from make_gif import Film  # noqa: E402
from run import BONUS, ENTRY, PAUSE, STALLED, last_target  # noqa: E402

MAN = ROOT / "docs/manual"
IMG = MAN / "img"
PDF = MAN / "Sopwith_Manual_5x7.pdf"
CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"


def title(g):
    g("run 170").shot("title")("run 500").shot("scores")


def runway(g):
    g.fly(1)("run 150").shot("runway").take_off()("run 24").shot("climb")


def stall(g):
    g.fly(1).hold("x", 60).hold("comma", 25)(f"wait o_state {STALLED} 900", "run 20").shot("stall")


def bomb(g):
    g.aloft(1850, 110)("run 30").poke16("clock_", 70).tap("b")("run 40").shot("falling")("wait score 100 200", "run 14").shot("bombed")


def dogfight(g):
    g.aloft(2250, 130, 2, 1)("run 130").put(0, 1850, 130).put(2, 2020, 130)("poke o_angle 0", "poke o_angle+2 0", "poke o_orient+2 0", "run 24")
    g("press space", "wait score 50 200", "run 22").shot("dusk")


def night(g):
    g.aloft(1610, 140, 1, 2, 15)("run 26", "press space", "wait score 125 200", "run 6").shot("night")


def dawn(g):
    g.aloft(1700, 120, 1, 3)("run 45").shot("dawn").tap("g", 60).shot("1984")


def home(g):
    g.fly().take_off()("run 100").hold("space", 60).tap("h")("wait p_at_home 1 3000", "run 200").shot("home")


def pause(g):
    g.fly(1).take_off().tap("p").state(PAUSE, 30)("run 20").shot("pause")


def win(g):
    last_target(g.fly())("run 40").shot("win").state(BONUS, 1200)("run 100").shot("bonus")


def entry(g):
    g.fly()("poke score+1 9", "poke crashes 4").hold("x", 60).hold("slash", 20).state(ENTRY, 900)("run 60").tap("up").shot("entry")


SHOTS = [title, runway, stall, bomb, dogfight, night, dawn, home, pause, win, entry]


def cut(name, a, pal):
    """Only what isn't clear"""
    a = np.asarray(a)
    y, x = np.where(a)
    a = a[y.min():y.max() + 1, x.min():x.max() + 1]
    rgba = np.zeros((*a.shape, 4), np.uint8)
    for i in np.unique(a[a > 0]):
        v = art.rgb555(pal[i])
        rgba[a == i] = [*((v >> s & 31) * 255 // 31 for s in (0, 6, 11)), 255]
    Image.fromarray(rgba).save(IMG / f"{name}.png", optimize=True)


def pictures():
    IMG.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        def one(f):
            g = Film(tmp, f.__name__)
            f(g)
            g.run()
        with ThreadPoolExecutor(5) as pool:
            list(pool.map(one, SHOTS))
        for f in sorted(Path(tmp).glob("*.png")):
            Image.open(f).convert("RGB").save(IMG / (f.stem.split("-", 1)[1] + ".png"), optimize=True)
    Image.open(IMG / "dusk.png").crop((0, 208, 320, 240)).save(IMG / "hud.png", optimize=True)
    for n in ("title", "bombed", "dusk", "night", "1984"):
        Image.open(IMG / f"{n}.png").resize((640, 480), Image.NEAREST).quantize(256).save(ROOT / f"Screenshots/{n}.png", optimize=True)
    cut("logo", art.logo(), [None, "#1a1410", "#4a3820", "#6c5430", "#8c7040", "#ac9058", "#ccb47c", "#ece0b8"])
    fly = planes.new()[0]
    for k, n in enumerate(("camel", "enemy_red", "enemy_gold", "enemy_grey")):
        cut(n, fly, planes.NEW_PALS[k])
    for n, f, pal in (("hangar", things.hangar, things.THEIRS), ("factory", things.factory, things.THEIRS), ("oil", things.tank_oil, things.THEIRS), ("tank", things.tank, things.THEIRS),
                      ("our_hangar", things.hangar, things.OURS), ("our_oil", things.tank_oil, things.OURS), ("our_tank", things.tank, things.OURS), ("ox", things.ox, things.OX)):
        cut(n, f(0), pal)
    cut("flock", things.flock(0), things.FX)


def pdf():
    subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--no-pdf-header-footer", "--virtual-time-budget=4000",
                    f"--print-to-pdf={PDF}", (MAN / "manual.html").as_uri()], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    print(f"{PDF.relative_to(ROOT)}: {PDF.stat().st_size:,} bytes")


if __name__ == "__main__":
    if "--pdf" not in sys.argv:
        pictures()
    if (MAN / "manual.html").exists():
        pdf()
