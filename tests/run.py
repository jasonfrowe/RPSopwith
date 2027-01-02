#!/usr/bin/env python3
"""Runs the tests in the emulator, six at a time: well under a minute.

  tests/run.py              everything
  tests/run.py menu bomb    some; --list names them
  tests/run.py --out DIR    keeps the screenshots there

A test writes an emulator script with a Game's help; `wait` and `peek` in it check as it goes. What it dumps is checked after."""

import argparse
import array
import re
import subprocess
import sys
import tempfile
import time
import wave
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tests/original"))
import compare  # noqa: E402

BUILD = ROOT / "build/llvm-mos/release/RPSopwith"
ROM, EMU = BUILD / "RPSopwith.rp6502", BUILD / "rp6502-emu"

TITLE, FLY, PAUSE, BONUS, ENTRY = range(5)  # src/main.c
FLYING, STALLED, FALLING, CRASHED = range(4)  # src/game.h
PLANES = 4  # objects: the planes, then the targets


class Game:
    def __init__(self, out, name):
        self.out, self.name, self.s, self.keys, self.heard = Path(out), name, ["seed 3"], [], False

    def __call__(self, *lines):
        self.s += lines
        return self

    def tap(self, key="space", then=6):
        return self(f"press {key}", "run 4", f"release {key}", f"run {then}")

    def hold(self, key, frames):
        return self(f"press {key}", f"run {frames}", f"release {key}")

    def state(self, n, frames=600):
        return self(f"wait state {n} {frames}")

    def fly(self, mode=0, level=0, music=True):
        """On the runway"""
        self("run 100", f"poke debug_level {level}", f"poke music_on {int(music)}")
        for _ in range(mode):
            self.tap("down")
        return self.tap().state(FLY, 60)("run 60")

    def take_off(self):
        return self.hold("x", 60).hold("comma", 13)

    def poke16(self, what, v):
        return self(f"poke {what} {v & 255}", f"poke {what}+1 {v >> 8 & 255}")

    def put(self, i, x, y):
        """Object i there, with no way in between"""
        for a in "o_x", "o_px":
            self.poke16(f"{a}+{2 * i}", x)
        for a in "o_y", "o_py":
            self.poke16(f"{a}+{2 * i}", y)
        return self

    def get(self, key, what, n=1):
        """what's n bytes are result[key] afterwards, as a number"""
        self.keys.append(key)
        return self(f"dump {what} {n}")

    def shot(self, name):
        return self(f'shot "{self.out}/{self.name}-{name}.png"')

    def wav(self, name, frames):
        self.heard = True
        return self(f'wav "{self.out}/{self.name}-{name}.wav" {frames}')

    def rms(self, name):
        """Of what was recorded, 1 being full scale"""
        with wave.open(str(self.out / f"{self.name}-{name}.wav")) as w:
            a = array.array("h", w.readframes(w.getnframes()))
        mean = sum(a) / len(a)
        return (sum((v - mean) ** 2 for v in a) / len(a)) ** .5 / 32768

    def run(self):
        path = self.out / f"{self.name}.txt"
        path.write_text("\n".join(self.s) + "\n")
        r = subprocess.run([EMU, ROM, *([] if self.heard else ["--mute"]), "--script", path, "--save-file", self.out / f"{self.name}.sav"],
                           capture_output=True, text=True, timeout=100)
        assert r.returncode == 0, (r.stderr or r.stdout).strip()
        rows = [l for l in r.stdout.splitlines() if re.fullmatch(r"([0-9A-F]{2} ?)+", l.strip())]
        assert len(rows) == len(self.keys), r.stdout
        self.s, keys, self.keys = ["seed 3"], self.keys, []
        return {k: int.from_bytes(bytes.fromhex(v), "little") for k, v in zip(keys, rows)}


def signed(v, n):
    return v - (1 << 8 * n) if v >> (8 * n - 1) else v


def t_original(g):
    """Our war is the original's, step by step"""
    bad = compare.compare(g.out)
    assert not bad, f"{len(bad)} games aren't: tests/original/compare.py"


def t_demo(g):
    """The 6502 plays the same war as a compiler with 32-bit ints"""
    r = g("run 5000").get("steps", "steps", 2).get("hash", "sim_hash", 4).run()
    assert r["steps"] > 700
    assert r["hash"] == compare.demo_hash(g.out, r["steps"])


def t_menu(g):
    r = g("run 160").shot("menu").tap("up").tap("right").get("music", "music_on").tap("up").tap("right").get("arcade", "arcade") \
        .tap("up").tap("right", 30).get("old", "old").shot("1984").run()
    assert (r["music"], r["arcade"], r["old"]) == (0, 1, 1)
    # and they're kept
    r = g("run 60").get("music", "music_on").get("arcade", "arcade").get("old", "old").run()
    assert (r["music"], r["arcade"], r["old"]) == (0, 1, 1)


def t_take_off(g):
    r = g.fly(1).shot("runway").get("y0", "o_y", 2).take_off()("run 60").shot("up").get("y", "o_y", 2).get("state", "o_state") \
        .get("rounds", "p_rounds").hold("space", 30).get("rounds2", "p_rounds").run()
    assert r["y"] > r["y0"] + 20 and r["state"] == FLYING and r["rounds2"] < r["rounds"]


def t_pad(g):
    g("pad 0 connect western sticks").fly(1)
    g("pad 0 stick 127 0 0 0", "run 60", "pad 0 stick 0 127 0 0", "run 13", "pad 0 stick 0 0 0 0", "run 40").get("y", "o_y", 2).get("bombs", "p_bombs")
    r = g("pad 0 press a", "run 12", "pad 0 release a", "run 12").get("bombs2", "p_bombs").run()
    assert r["y"] > 90 and r["bombs2"] == r["bombs"] - 1, r


def t_pad_start(g):
    """A starts a game and drops bombs: held, or pressed again on the runway, it mustn't blow us up"""
    g("pad 0 connect western sticks", "run 100", "pad 0 press a").state(FLY, 60)
    r = g("run 60", "pad 0 release a", "run 20", "pad 0 press a", "run 30", "pad 0 release a", "run 200").get("state", "o_state").get("crashes", "crashes").get("score", "score", 4).run()
    assert (r["state"], r["crashes"], r["score"]) == (FLYING, 0, 0), r


def t_pad_home(g):
    """B flies home"""
    for button in "b",:
        g("pad 0 connect western sticks").fly().take_off()("run 100", f"pad 0 press {button}", "run 8", f"pad 0 release {button}")
        g("wait p_going_home 1 20", "wait p_at_home 1 3000", "run 90").shot(button).run()


def t_stall(g):
    """Straight up it stalls; nose down, it flies again. (For a novice it's over in a step.)"""
    g.fly(1).hold("x", 60).hold("comma", 25)(f"wait o_state {STALLED} 900").shot("stalled")
    g(f"wait o_state {FLYING} 300").get("state", "o_state").run()


def t_bomb(g):
    """A bomb on the enemy's factory: 100 points and a wreck. It glides 160 dots on the way down"""
    g.fly(1).take_off()("run 60").put(0, 1360, 150)("poke o_angle 0", "run 38").get("targets", "targets_left").tap("b")
    r = g("wait score 100 260", "run 6").shot("boom")("run 60").shot("after").get("bombs", "p_bombs").get("targets2", "targets_left").get("score", "score", 4).run()
    assert r["bombs"] == 4 and r["targets2"] == r["targets"] - 1 and r["score"] == 100, r


def t_home(g):
    """H flies it home, lands, and it's filled up"""
    r = g.fly().take_off()("run 100").hold("space", 60).tap("h")("wait p_at_home 1 3000", "run 120").shot("home") \
        .get("rounds", "p_rounds").get("crashes", "crashes").run()
    assert r["rounds"] == 200 and r["crashes"] == 0


def last_target(g):
    i = PLANES + 9
    return g.put(i, 1344, 81)(f"poke o_side+{i} 1", "poke targets_left 1").hold("space", 24)


def t_win(g):
    """The last target: into the sun, a bonus, and the next mission"""
    r = last_target(g.fly())("run 60").shot("ours").state(BONUS, 1200)("run 100").shot("bonus").state(FLY, 1200)("run 60").shot("next") \
        .get("level", "level").get("score", "score", 4).get("targets", "targets_left").run()
    assert r["level"] == 1 and r["score"] == 475 and r["targets"] > 10, r  # 100, and 25, 50... for each plane left


def t_lose(g):
    """The last plane: a name on the board, and it's kept"""
    g.fly()("poke score+1 9", "poke crashes 4").hold("x", 60).hold("slash", 20).state(ENTRY, 900)
    r = g("run 60").tap("up").shot("name").tap().tap().tap(then=30).state(TITLE).shot("board").run()
    r = g("run 60").get("kept", "saved+5", 40).run()
    assert 2304 - 300 < max((r["kept"] >> 32 * i) & 0xFFFF for i in range(5)), r


def t_pause(g):
    r = g.fly().take_off().tap("p").state(PAUSE, 30)("run 20").shot("paused").get("a", "steps", 2)("run 60").get("b", "steps", 2) \
        .tap("p").state(FLY, 30)("run 60").get("c", "steps", 2).tap("p").tap("escape").state(FLY, 30).tap("escape").tap("up").tap("enter").state(TITLE, 60).run()
    assert r["a"] == r["b"] < r["c"]


def t_quit(g):
    """The last line of the title's menu, there only from a launcher, ends the program; the pause's goes to the title. Start goes on, whatever is chosen, and Select does nothing"""
    g("run 100").tap("up").tap("escape").shot("alone")("peek choice 5", "poke launched 1").tap("down").shot("title")("press space", "run 60", "expect exit 0").run()
    b = lambda *names: g(*[x for n in names for x in (f"pad 0 press {n}", "run 4", f"pad 0 release {n}", "run 8")])
    g("pad 0 connect western sticks").fly(), b("select").state(FLY, 1), b("start").state(PAUSE, 1).shot("resume"), b("b").state(FLY, 1), b("start", "up").shot("pause")
    b("start").state(FLY, 1), b("start", "up", "a").state(TITLE, 60)("run 60"), b("a").state(FLY, 60), b("start", "up", "a").state(TITLE, 60)("run 60", "poke launched 1"), b("b").shot("b"), b("a")("run 60", "expect exit 0").run()


def t_lights(g):
    for level in range(1, 4):
        g.fly(level=level).take_off()("run 40").shot(f"mission{level + 1}").run()


def t_1984(g):
    g("run 100", "poke debug_level 1").tap("down").tap("down").tap().state(FLY, 60)("run 60").tap("g", 60).take_off()("run 90").shot("fight").tap("b").run()


def t_rate(g):
    """60 pictures a second in the thick of it"""
    g.fly(2, 5).take_off().get("late0", "late", 2).get("n0", "pictures", 2)("press space")
    for _ in range(20):
        g.tap("comma", 20).tap("b", 20)
    r = g.shot("thick").get("late", "late", 2).get("n", "pictures", 2).run()
    assert r["n"] - r["n0"] > 900 and r["late"] - r["late0"] <= 3, r


def t_sounds(g):
    """Each by itself, without the music: a silent one says nothing about it"""
    g.fly(music=False).wav("idle", 60).hold("x", 60).wav("full", 60)("press space").wav("gun", 60)("release space").run()
    levels = {n: g.rms(n) for n in ("idle", "full", "gun")}
    assert levels["idle"] > .01 and levels["full"] > .01 and levels["gun"] > 1.3 * levels["full"], levels
    g("run 360").wav("title", 200).run()  # the band, after the drums
    assert .03 < g.rms("title") < .2, g.rms("title")


TESTS = {k[2:]: f for k, f in list(globals().items()) if k.startswith("t_")}


def one(name, out):
    t = time.time()
    try:
        d = Path(out)
        TESTS[name](Game(d, name))
        return name, None, time.time() - t
    except Exception as e:
        return name, f"{type(e).__name__}: {e}", time.time() - t


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("names", nargs="*")
    ap.add_argument("--out")
    ap.add_argument("--list", action="store_true")
    a = ap.parse_args()
    if a.list:
        sys.exit("\n".join(f"{k:10} {(f.__doc__ or '').strip()}" for k, f in TESTS.items()))
    with tempfile.TemporaryDirectory() as t:
        out = Path(a.out or t).resolve()
        out.mkdir(parents=True, exist_ok=True)
        for f in out.glob("*.sav"):
            f.unlink()
        with ThreadPoolExecutor(6) as p:
            results = list(p.map(lambda n: one(n, out), a.names or TESTS))
    for n, e, s in results:
        print(f"{'FAIL' if e else 'ok  '} {n:10} {s:4.1f} s  {e or ''}")
    sys.exit(any(e for _, e, _ in results))
