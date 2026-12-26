#!/usr/bin/env python3
"""Plays our war and SDL Sopwith's with the same random keys, and compares every step: where the plane is to 1/256 of a dot, its angle, speed, fuel,
bombs, score, the ground, and the enemy.

  compare.py                 ours against original.json, the original's games as they were recorded (tests/run.py does this)
  compare.py --with DIR      against the original itself, and says where they part. DIR is the src of https://github.com/fragglet/sdl-sopwith
  compare.py --with DIR --record    and writes original.json

Debris hits nothing here, in either: it flies by chance."""

import argparse
import hashlib
import json
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
GOLD = HERE / "original.json"
STEPS = 1500
GAMES = [(s, m, l) for m in range(3) for l in (0, 1, 3) for s in range(1, 41)]  # seed, mode, level
# Here the enemy shoots an ox, and the original takes our points for that
BETTER = {(13, 2, 0)}
MODULES = "move auto init object symbol games end splat main".split()


def cc(*args):
    subprocess.run(["cc", "-w", "-O1", *map(str, args)], check=True)


def build_ours(d):
    cc("-DNDEBUG", "-DCALM", f"-I{ROOT}/src", "-o", d / "ours", HERE / "ours.c", ROOT / "src/gen/assets.c")
    return d / "ours"


def build_theirs(d, src):
    (d / "config.h").write_text("".join(f'#define PACKAGE_{n} "x"\n' for n in ("STRING", "NAME", "VERSION", "TARNAME", "URL")))
    text = (src / "swcollsn.c").read_text()
    both = "(ob1->ob_type == EXPLOSION && ob2->ob_type == EXPLOSION)"
    assert both in text
    (d / "calm.c").write_text(text.replace(both, both.replace("&&", "||")))
    inc = ["-fcommon", f"-I{d}", f"-I{src}"]
    objects = []
    for f in [src / f"sw{m}.c" for m in MODULES] + [d / "calm.c", HERE / "theirs.c"]:
        objects.append(d / (f.stem + ".o"))
        cc("-c", *inc, "-o", objects[-1], f)
    # What it wants of the screen, the keys and the sound does nothing
    r = subprocess.run(["cc", "-o", d / "theirs", *objects], capture_output=True, text=True)
    missing = set(re.findall(r'"_(\w+)", referenced', r.stderr)) | set(re.findall(r"undefined reference to `(\w+)'", r.stderr))
    (d / "nothing.c").write_text("".join(f"long {m}() {{ return 0; }}\n" for m in sorted(missing)))
    cc("-o", d / "theirs", *objects, d / "nothing.c")
    return d / "theirs"


def play(exe, game):
    return subprocess.run([exe, *map(str, game), str(STEPS)], capture_output=True, text=True).stdout


def digest(out):
    return hashlib.sha1(out.encode()).hexdigest()[:12]


def compare(d, theirs=None):
    """The games that aren't the same"""
    ours = build_ours(d)
    gold = json.loads(GOLD.read_text())
    with ThreadPoolExecutor(8) as p:
        if theirs:
            pairs = list(zip(GAMES, p.map(lambda g: play(ours, g), GAMES), p.map(lambda g: play(theirs, g), GAMES)))
            return [(g, a, b) for g, a, b in pairs if a != b and g not in BETTER]
        outs = p.map(lambda g: play(ours, g), GAMES)
        return [(g, a, None) for g, a in zip(GAMES, outs) if g not in BETTER and digest(a) != gold["%d %d %d" % g]]


def demo_hash(d, steps):
    return int(subprocess.run([build_ours(d), str(steps)], capture_output=True, text=True, check=True).stdout, 16)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--with", dest="src", type=Path)
    ap.add_argument("--record", action="store_true")
    a = ap.parse_args()
    with tempfile.TemporaryDirectory() as t:
        t = Path(t)
        theirs = build_theirs(t, a.src.resolve()) if a.src else None
        if a.record:
            GOLD.write_text(json.dumps({"%d %d %d" % g: digest(play(theirs, g)) for g in GAMES}, indent=0) + "\n")
        bad = compare(t, theirs)
        for g, x, y in bad[:5]:
            print("seed %d, mode %d, level %d" % g, end=": ")
            if y is None:
                print("not the original's. --with DIR says where")
                continue
            x, y = x.splitlines(), y.splitlines()
            i = next((i for i, (p, q) in enumerate(zip(x, y)) if p != q), min(len(x), len(y)))
            print("they part at", "\n  before " + x[max(0, i - 1)], "\n  ours   " + (x + ["(ended)"])[i], "\n  theirs " + (y + ["(ended)"])[i])
        n = len(GAMES) - len(BETTER)
        print(f"{n - len(bad)} of {n} games as the original, and {len(BETTER)} not on purpose")
        sys.exit(bool(bad))
