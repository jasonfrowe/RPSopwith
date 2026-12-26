#!/usr/bin/env python3
"""Generate Sopwith's sound effects: PSG streams, and PCM samples.

An effect is one or two PSG voices, each a list of steps (step_t in src/sfx.c): so many
60 Hz frames with the channel's registers set one way and its pitch sliding. The big
moments are samples instead. From 6502 Driver's.

The PSG's channels 0-3 are the engines' (src/engine.c); the effects have 4-7.

Writes:
  music/sfx.bin          the PSG streams, loaded at XRAM_SFX_DATA
  src/gen/sfx_ids.h      an id per effect, its lane and its voices' offsets
  music/pcm/<name>.wav   the samples, 22050 Hz mono, 16-bit: the build packs these (mkpcm.py),
                         so they can be edited or replaced. Existing ones are kept without --pcm.

Usage: python3 tools/gen_sfx.py [--pcm]
"""

import math
import random
import struct
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RATE = 22050

SINE, SQUARE, SAW, TRI, NOISE = range(5)
RESTART = 0x80

# The PSG's tables: levels, and the ms that a full change of volume takes.
LEVEL = [256, 204, 168, 142, 120, 102, 86, 73, 61, 50, 40, 31, 22, 14, 7, 0]
ATTACK = [2, 8, 16, 24, 38, 56, 68, 80, 100, 250, 500, 800, 1000, 3000, 5000, 8000]
DECAY = [6, 24, 48, 72, 114, 168, 204, 240, 300, 750, 1500, 2400, 3000, 9000, 15000, 24000]


class Voice:
    """level and sustain: 0 loud to 15 silent. attack, decay, release: 0 fast to 15 slow."""

    def __init__(self, wave, level, attack=0, sustain=15, decay=8, release=3, duty=255, pan=0):
        self.regs = dict(wave=wave, level=level, attack=attack, sustain=sustain, decay=decay, release=release,
                         duty=duty, pan=pan)
        self.steps = []

    def to(self, hz, frames, end=None, new=False, **regs):
        """Hold hz for some frames, or slide to end over them. new starts a new note."""
        self.regs.update(regs)
        slide = round((end - hz) * 3 / frames) if end else 0
        self.steps.append((frames, slide, round(hz * 3), new or not self.steps, dict(self.regs)))
        return self

    def notes(self, freqs, frames):
        for f in freqs:
            self.to(f, frames, new=True)
        return self

    def louder(self, gain):
        """The same voice, its levels as near to gain times as loud as they go."""
        def level(n):
            return min(range(16), key=lambda i: abs(LEVEL[i] - LEVEL[n] * gain)) if n < 15 else 15
        v = Voice(**self.regs)
        v.steps = [(*s[:4], dict(s[4], level=level(s[4]["level"]), sustain=level(s[4]["sustain"]))) for s in self.steps]
        return v

    def stream(self):
        out = b""
        for frames, slide, freq, new, r in self.steps:
            assert 0 < frames < 128 and 0 <= freq + slide * frames < 65536 and -32768 <= slide < 32768
            out += struct.pack("<BhHBBBBB", frames | (RESTART if new else 0), slide, freq, r["duty"],
                               r["level"] << 4 | r["attack"], r["sustain"] << 4 | r["decay"],
                               r["wave"] << 4 | r["release"], (r["pan"] * 2 & 0xFE) | 1)
        return out + b"\0"

    def render(self):
        """What the PSG makes of it, near enough, at RATE."""
        rng, out, vol, phase, state = random.Random(1), [], 0.0, 0.0, "a"
        spf = RATE // 60
        tail = (0, 0, self.steps[-1][2], False, dict(self.steps[-1][4]))
        for frames, slide, freq, new, r in self.steps + [tail]:
            if new:
                state = "a"
            if frames == 0:
                state, frames = "r", DECAY[r["release"]] * 60 // 1000 + 1
            top, low, w, d = LEVEL[r["level"]], LEVEL[r["sustain"]], r["wave"], r["duty"] / 256
            up, down = 256000 / ATTACK[r["attack"]] / RATE, 256000 / DECAY[r["decay" if state != "r" else "release"]] / RATE
            for k in range(frames * spf):
                phase = (phase + (freq + slide * (k // spf)) / 3 / RATE) % 1
                if w == NOISE:
                    s = rng.uniform(-1, 1) if phase <= d else -1
                elif w == SQUARE:
                    s = 1 if phase <= d else -1
                elif w == SAW:
                    s = 1 - 2 * phase if phase <= d else -1
                elif abs(phase - 0.5) > d / 2:
                    s = -1
                else:
                    s = -math.cos(2 * math.pi * phase) if w == SINE else 1 - 4 * abs(phase - 0.5)
                out.append(s * vol / 256)
                if state == "a":
                    vol += up
                    if vol >= top:
                        vol, state = top, "d"
                else:
                    vol = max(vol - down, low if state == "d" else 0)
        return out


def add(*parts):
    """Lists of samples together, the shorter ones ending early."""
    out = [0.0] * max(map(len, parts))
    for p in parts:
        for i, v in enumerate(p):
            out[i] += v
    return out


def loudness(x):
    """The RMS of the loudest 50 ms."""
    n, best = RATE // 20, 0
    x = x + [0.0] * max(0, n - len(x))
    for i in range(0, len(x) - n + 1, n // 3):
        w = x[i:i + n]
        m = sum(w) / n
        best = max(best, sum((v - m) ** 2 for v in w) / n)
    return math.sqrt(best)


def matched(voices, target):
    """The voices as loud as target: between them their levels only say how they balance."""
    gain, best = 1.0, (1e9, voices)
    for _ in range(4):
        now = [v.louder(gain) for v in voices]
        got = loudness(add(*(v.render() for v in now))) * 32767 * 63 / 256
        best = min(best, (abs(got - target), now), key=lambda t: t[0])
        gain *= target / got
    return best[1]


# ---------------------------------------------------------------- the PSG's

def gun():
    """Two rounds a step, while it's held"""
    v = Voice(NOISE, 5, sustain=14, decay=1, release=2, duty=150)
    return v.to(3200, 2, 1500).to(2500, 3, 900, new=True),


def flak():
    return Voice(NOISE, 7, sustain=15, decay=2, release=3, duty=200).to(1500, 4, 500),


def clang():
    """A shot on a roof that holds"""
    return Voice(SQUARE, 8, sustain=14, decay=3, release=4, duty=40).to(1840, 2).to(1310, 5),


def drop():
    """The rack lets go"""
    return Voice(SQUARE, 8, sustain=13, decay=2, release=2, duty=60).to(190, 2).to(120, 3, new=True),


def whistle():
    """Down it goes"""
    return Voice(SINE, 8, attack=5, sustain=5, decay=11, release=4).to(1500, 60, 1050).to(1050, 60, 620),


def dive():
    """And down we go"""
    return Voice(SAW, 8, attack=4, sustain=7, decay=10, release=5, duty=150).to(720, 70, 330).to(330, 60, 150),


def move():
    return Voice(SINE, 8, sustain=13, decay=2, release=2).to(740, 2),


def flip():
    return Voice(NOISE, 9, attack=3, sustain=14, decay=6, release=5, duty=90).to(500, 6, 1600).to(1600, 7, 500),


def fill():
    """A little more in the tank"""
    return Voice(SINE, 9, sustain=14, decay=2, release=2).to(520, 2, 620),


def warn():
    return Voice(SQUARE, 7, sustain=9, decay=6, release=3, duty=100).to(660, 7).to(495, 7, new=True).to(660, 7, new=True).to(495, 7, new=True),


def stall():
    """The wires go quiet, then it drops"""
    return (Voice(SQUARE, 7, sustain=10, decay=8, release=5, duty=90).to(440, 12, 330).to(392, 12, 280, new=True).to(330, 22, 130, new=True),
            Voice(TRI, 6, sustain=10, decay=8, release=5).to(220, 12, 165).to(196, 12, 140, new=True).to(165, 22, 65, new=True))


def land():
    n = (523.25, 659.25, 783.99, 1046.5)
    return (Voice(SQUARE, 7, sustain=11, decay=6, release=8, duty=100, pan=-16).notes(n, 5),
            Voice(TRI, 6, sustain=10, decay=6, release=8, pan=16).notes([f * 1.5 for f in n], 5))


def count_up():
    return (Voice(SQUARE, 7, sustain=12, decay=5, release=7, duty=80).notes((783.99, 1174.66), 4),
            Voice(TRI, 6, sustain=12, decay=5, release=7).notes((1567.98, 2349.32), 4))


# The lanes: some of the PSG's voices each, and one lane's effects cut off no other's. Each effect with its loudness.
PSG = [
    ("GUN", 1, ((gun, 1900), (flak, 1100), (clang, 1500))),
    ("FALL", 1, ((drop, 1700), (whistle, 1300), (dive, 1700))),
    ("CHIME", 2, ((move, 1100), (flip, 900), (fill, 700), (warn, 1700), (stall, 2300), (land, 2500), (count_up, 2100))),
]


# ---------------------------------------------------------------- samples

def sweep(a, b, n, curve=1.0):
    """The phase of a tone going from a to b Hz over n samples."""
    out, p = [], 0.0
    for i in range(n):
        p += 2 * math.pi * a * (b / a) ** ((i / n) ** curve) / RATE
        out.append(p)
    return out


def lowpass(x, a, b):
    """Two poles, the cutoff going from a to b Hz."""
    out, p, q = [], 0.0, 0.0
    for i, v in enumerate(x):
        g = 1 - math.exp(-2 * math.pi * a * (b / a) ** (i / len(x)) / RATE)
        p += g * (v - p)
        q += g * (p - q)
        out.append(q)
    return out


def noise(n, seed):
    r = random.Random(seed)
    return [r.gauss(0, 1) for _ in range(n)]


def fall(i, tau):
    return math.exp(-i / RATE / tau)


def blast(secs, f0, f1, c0, c1, tau, seed):
    """An explosion: noise that darkens as it dies, over a falling thump."""
    n = int(secs * RATE)
    body = [v * fall(i, tau) / math.sqrt(c0 * (c1 / c0) ** (i / n)) for i, v in enumerate(lowpass(noise(n, seed), c0, c1))]
    top = max(map(abs, body))
    thump, crack = sweep(f0, f1, n, 0.5), noise(n, seed + 1)
    return [math.tanh(1.5 * (body[i] / top + 0.8 * math.sin(thump[i]) * fall(i, tau * 1.1) + 0.15 * crack[i] * fall(i, 0.012)))
            for i in range(n)]


def after(secs, gain, x):
    return [0.0] * int(secs * RATE) + [gain * v for v in x]


def bits(x, count, seed, first, last):
    """What comes down after it"""
    r = random.Random(seed)
    out = [0.0] * len(x)
    for _ in range(count):
        at, hz, g = int(r.uniform(first, last) * RATE), r.uniform(700, 2600), r.uniform(0.05, 0.16)
        for i in range(min(1800, len(x) - at)):
            out[at + i] += g * fall(i, 0.018) * math.sin(2 * math.pi * hz * i / RATE) * math.sin(3.7 * math.pi * hz * i / RATE)
    return add(x, out)


def boom():
    """A bomb"""
    return blast(1.0, 170, 28, 4200, 120, 0.24, 11)


def crash():
    """A plane, or a building: wood and wire"""
    return bits(blast(1.15, 210, 40, 6500, 220, 0.2, 14), 22, 5, 0.1, 0.9)


def blaze():
    """The oil goes up: two blasts, and a roar"""
    x = blast(2.0, 130, 22, 3600, 90, 0.5, 17)
    return bits(add(x, after(0.22, 0.8, blast(1.7, 160, 26, 2600, 100, 0.4, 19))), 12, 6, 0.4, 1.7)


def hit():
    """Something's come through the canvas"""
    n = int(0.3 * RATE)
    low, hiss = sweep(260, 70, n, 0.6), lowpass(noise(n, 21), 5200, 700)
    ring = [sum(math.sin(2 * math.pi * hz * i / RATE) * fall(i, t) for hz, t in ((330, .05), (587, .04), (1210, .02))) for i in range(n)]
    return [math.tanh(1.3 * math.sin(low[i]) * fall(i, .06) + 1.8 * hiss[i] * fall(i, .035) + .4 * ring[i]) for i in range(n)]


def squawk():
    """A bird, surprised"""
    n = int(0.34 * RATE)
    out, p = [], 0.0
    for i in range(n):
        t = i / n
        two = t * 2 % 1
        p += 2 * math.pi * (1500 - 700 * two + 90 * math.sin(2 * math.pi * 62 * i / RATE)) / RATE
        buzz = sum(math.sin(k * p) / k for k in range(1, 6))
        out.append(buzz * math.sin(math.pi * min(1, two * 1.25)) ** .7 * (1 - .4 * t))
    return out


def moo():
    """The ox had no part in this"""
    n = int(1.05 * RATE)
    out, p = [], 0.0
    y = [0.0] * 6
    rough = wander(n, 77, 26)
    for i in range(n):
        t = i / n
        hz = 118 + 48 * math.sin(math.pi * min(1, t * 1.25)) - 26 * t + 3 * rough[i]
        p = (p + hz / RATE) % 1
        src = (1 - 2 * p) + .06 * rough[i]
        s = 0.0
        for k, (f0, f1, bw, g) in enumerate(((290, 560, 90, 1.0), (720, 980, 120, .5), (2300, 2300, 220, .12))):
            f = f0 + (f1 - f0) * math.sin(math.pi * min(1, max(0, t * 1.4 - .12))) ** 2     # the mouth opens
            r = math.exp(-math.pi * bw / RATE)
            v = src * (1 - r) + 2 * r * math.cos(2 * math.pi * f / RATE) * y[2 * k] - r * r * y[2 * k + 1]
            y[2 * k + 1], y[2 * k] = y[2 * k], v
            s += g * v
        out.append(s * min(1, t * 9) * min(1, (1 - t) * 4))
    return out


def wander(n, seed, hz):
    """Noise that takes about 1 / hz seconds to change its mind, -1 to 1"""
    r, step = random.Random(seed), RATE / hz
    v = [r.uniform(-1, 1) for _ in range(int(n / step) + 3)]
    out = []
    for i in range(n):
        k, t = int(i / step), i / step % 1
        t = t * t * (3 - 2 * t)
        out.append(v[k] * (1 - t) + v[k + 1] * t)
    return out


# In mkpcm.py's order (CMakeLists.txt); each with its loudness
PCM = {"boom": (boom, 4400), "crash": (crash, 4600), "blaze": (blaze, 5200), "hit": (hit, 3400), "squawk": (squawk, 1900), "moo": (moo, 2800)}


def save(path, x):
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", round(max(-1, min(1, v)) * 32767)) for v in x))


def main():
    blob, rows = b"", []
    for lane, _, effects in PSG:
        for fn, target in effects:
            at = []
            for v in matched(fn(), target):
                at.append(len(blob))
                blob += v.stream()
            rows.append((fn.__name__.upper(), lane, at))
    (ROOT / "src/gen").mkdir(exist_ok=True)
    (ROOT / "music" / "sfx.bin").write_bytes(blob)

    for name, (fn, target) in PCM.items():
        folder = ROOT / "music" / "pcm"
        if (folder / f"{name}.wav").exists() and "--pcm" not in sys.argv:
            continue
        x = fn()
        n, gain = int(0.05 * RATE), target / loudness(x) / 32767
        save(folder / f"{name}.wav", [v * gain * min(1, (len(x) - i) / n) for i, v in enumerate(x)])  # to silence, without a click

    h = ["/* Generated by tools/gen_sfx.py: do not edit by hand. */", "#ifndef SFX_IDS_H", "#define SFX_IDS_H", "",
         "enum {", "    /* On the PSG */"]
    h += [f"    SFX_{name}," for name, _, _ in rows]
    h += ["    /* Samples, in the order of pcm.bin (CMakeLists.txt) */", "    SFX_PCM,"]
    h += [f"    SFX_{name.upper()}{' = SFX_PCM' if i == 0 else ''}," for i, name in enumerate(PCM)]
    h += ["    SFX_COUNT", "};", "", f"#define SFX_BLOB_SIZE {len(blob)}", "", "enum {"]
    h += [f"    LANE_{lane}," for lane, _, _ in PSG]
    first = [sum(n for _, n, _ in PSG[:k]) for k in range(len(PSG) + 1)]
    h += ["    LANE_COUNT", "};", f"#define LANE_VOICES {{{', '.join(map(str, first))}}} /* where each lane's begin */", "", "#ifdef SFX_TABLES", "#define SFX_NO_VOICE 0xFFFF", "static const struct {",
          "    uint8_t lane;", "    uint16_t voice[2]; /* offsets in the blob */", "} sfx_table[SFX_PCM] = {"]
    h += [f"    {{LANE_{lane}, {{{at[0]}, {at[1] if len(at) > 1 else 'SFX_NO_VOICE'}}}}}, /* {name} */"
          for name, lane, at in rows]
    h += ["};", "#endif", "", "#endif /* SFX_IDS_H */", ""]
    (ROOT / "src" / "gen" / "sfx_ids.h").write_text("\n".join(h))
    print(f"{len(rows)} PSG effects, {len(blob)} bytes; {len(PCM)} samples")


if __name__ == "__main__":
    main()
