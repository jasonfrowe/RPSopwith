#!/usr/bin/env python3
"""Draws everything, twice: NEW, and OLD as it was in 1984.

  .venv/bin/python tools/gen_art.py [--sheet DIR]

Writes, all of it committed, so that a build needs neither numpy nor pillow:
  images/new.bin, old.bin    all the pictures of one look, as src/xram.h's art_t has them
  images/light.bin           the palettes of the sky and the ground, for each light of the day (light_t)
  src/gen/assets.h, .c       where a picture is, what of it can be hit, the ground, and what stands on it

What can be hit is the original's shapes, whatever the look: the game plays the same in both.
"""
import math
import random
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

import art_planes as planes
import art_things as things
import lettering
from pic import Pic, pack4, rgb555, show
from symbols import SYMS, ground, hmirror, objects, plane, turn

ROOT = Path(__file__).resolve().parent.parent
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 + 1 / 32
BANDS, SKY_COLS, SKY_TILES = 26, 64, 192        # rows of 8 lines, each with a palette
STATIC = 16                                     # tiles of the ground that never change
HUD_W, HUD_H = 320, 32
LOGO_W, LOGO_H = 256, 40
WORLD = 3000


def rgb(c):
    return tuple(int(c[i:i + 2], 16) for i in (1, 3, 5))


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def ramp(stops, t):
    """stops: [(where, colour)]"""
    for (a, c), (b, d) in zip(stops, stops[1:]):
        if t <= b:
            return mix(rgb(c), rgb(d), max(0, (t - a) / (b - a)))
    return rgb(stops[-1][1])


# ---------------------------------------------------------------- the sky, 512 lines round

# Indices, in every band: 0 its colour, 1 the next band's, 2-5 cloud from its base up, 6-9 far hills, 10-13 the nearer ones
CLOUD, FAR, NEAR = 2, 6, 10


def sky():
    a = np.zeros((BANDS * 8, SKY_COLS * 8), np.uint8)
    H, W = a.shape
    for y in range(H):
        for x in range(W):
            a[y, x] = 1 if (y % 8) / 8 > BAYER[y % 4, x % 4] else 0

    def cloud(cx, base, w, h, seed):
        r = random.Random(seed)
        puffs = [(cx + r.uniform(-.38, .38) * w, r.uniform(.0, .5) * h, r.uniform(.3, .55) * h) for _ in range(int(w / 5))]
        puffs.append((cx, .35 * h, .6 * h))
        for y in range(int(base - h * 1.2), int(base) + 1):
            for x in range(int(cx - w), int(cx + w)):
                up = base - y
                best = max((1 - ((x - px) ** 2 + ((up - py) * 1.15) ** 2) / pr ** 2, (up - py) / pr, px - x) for px, py, pr in puffs)
                if best[0] <= 0 or up < 0:
                    continue
                lit = .5 + .34 * best[1] + .22 * up / h + (BAYER[y % 4, x % 4] - .5) * .22
                a[y % H, x % W] = CLOUD + min(3, max(0, int(lit * 4)))
    cloud(92, 46, 62, 22, 3)
    cloud(330, 63, 80, 27, 8)
    cloud(222, 23, 48, 13, 5)
    cloud(462, 31, 52, 14, 11)

    def ridge(base, height, seed, idx, rough):
        """Every 256 lines the same, for the tiles"""
        r = random.Random(seed)
        waves = [(k, r.uniform(0, 6.28), 1 / k ** rough) for k in range(1, 14)]
        total = sum(g for _, _, g in waves)
        top = [base - height * (sum(g * math.sin(2 * math.pi * k * x / 256 + p) for k, p, g in waves) / total) for x in range(256)]
        for x in range(W):
            t = top[x % 256]
            slope = top[(x + 1) % 256] - top[(x - 1) % 256]
            for y in range(max(0, round(t)), H):
                deep = (y - base + height * .7) / 40 + (BAYER[y % 4, x % 4] - .5) * .5
                light = 3 if slope < -.4 and y - t < 4 else 2
                a[y, x] = idx + (3 if light == 3 else min(2, max(0, 2 - int(deep * 2.4))))
    ridge(140, 30, 21, FAR, .8)
    ridge(168, 20, 4, NEAR, .9)
    a[186:] = NEAR
    return a


def cut(a):
    """(tiles, map)"""
    tiles, index, out = [], {}, []
    for r in range(BANDS):
        for c in range(SKY_COLS):
            t = pack4(a[r * 8:r * 8 + 8, c * 8:c * 8 + 8])
            if t not in index:
                index[t] = len(tiles)
                tiles.append(t)
            out.append(index[t])
    assert len(tiles) <= SKY_TILES, f"{len(tiles)} tiles of sky"
    return b"".join(tiles) + bytes(32 * (SKY_TILES - len(tiles))), bytes(out), len(tiles)


# Each light: the sky from the top down, the cloud from its base up, the far hills and the near ones from their feet up,
# and the ground: grass lit, grass, its shade, earth in four, stones
LIGHTS = dict(
    noon=dict(sky=[(0, "#4a78a8"), (.4, "#7ca4c4"), (.75, "#b4c8d0"), (1, "#d4d8d0")], cloud=("#98a8b4", "#b8c2c8", "#d6dad8", "#ecebe4"),
              far=("#a4b4b8", "#92a4ac", "#8296a0", "#98a8ac"), near=("#80907c", "#6e8068", "#5e7058", "#7c8c6c"),
              ground=("#8c9854", "#5e7038", "#3c4c28", "#66523a", "#5a4732", "#4c3b2a", "#3a2d21", "#786650")),
    dusk=dict(sky=[(0, "#383a58"), (.35, "#74586c"), (.62, "#b87c64"), (.85, "#dca878"), (1, "#e8c898")], cloud=("#54485c", "#7c5c64", "#ac7c6c", "#d8a884"),
              far=("#a88070", "#90706c", "#786064", "#a07c70"), near=("#68504c", "#584444", "#48383c", "#6c5048"),
              ground=("#948450", "#60603a", "#38402a", "#584030", "#4c382c", "#402e26", "#30241f", "#6c5444")),
    night=dict(sky=[(0, "#0a0e1a"), (.4, "#141c30"), (.75, "#26344c"), (1, "#3c4c60")], cloud=("#1a2234", "#262f44", "#384358", "#566176"),
               far=("#2c3a4e", "#263346", "#202c3c", "#34445a"), near=("#1c2830", "#182228", "#141c22", "#26343a"),
               ground=("#4c5c50", "#2c3c34", "#1a2622", "#2c2826", "#262322", "#1f1d1d", "#171617", "#403c3a")),
    dawn=dict(sky=[(0, "#6c84a0"), (.4, "#a0aab4"), (.7, "#d0c0b4"), (1, "#e4d8c0")], cloud=("#9898a4", "#b8b0b0", "#d4c8bc", "#ece0cc"),
              far=("#b0acb0", "#9c9ca6", "#8a8e9c", "#aca8a8"), near=("#88907c", "#74806e", "#627060", "#8c8c74"),
              ground=("#a0a464", "#6c7a48", "#445434", "#6c5a44", "#60503c", "#524432", "#3e3428", "#80705c")),
)


def light(L):
    """light_t: a palette for each band of the sky, then the ground's"""
    pals = []
    for r in range(BANDS):
        t = lambda k: min(1, k / 20)
        p = [rgb555(ramp(L["sky"], t(r))), rgb555(ramp(L["sky"], t(r + 1)))]
        haze = ramp(L["sky"], t(r))
        p += [rgb555(mix(rgb(c), haze, .10)) for c in L["cloud"]]
        p += [rgb555(c) for c in L["far"]] + [rgb555(c) for c in L["near"]]
        pals += p + [0] * (16 - len(p))
    return pals + [0] + [rgb555(c) for c in L["ground"]] + [0] * 7


# ---------------------------------------------------------------- the ground

# Indices: 1 lit grass, 2 grass, 3 its shade, 4-7 earth, 8 a stone
def earth():
    """The tiles that don't change: nothing; 8 of earth, 4 x 2; 4 of rock, for deep down; the rest spare"""
    r = random.Random(12)
    a = np.zeros((8, STATIC * 8), np.uint8)
    n = np.random.default_rng(3)
    def patch(w, h, lo, stones, tone):
        g = n.random((h // 2, w // 4))
        g = np.kron(g, np.ones((2, 4))) * .35 + n.random((h, w)) * .65
        p = np.where(g > .7, tone[0], np.where(g > .26, tone[1], tone[2])).astype(np.uint8)
        for _ in range(stones):
            x, y = r.randrange(w - 2), r.randrange(h - 1)
            p[y, x] = 8
            p[y + 1 if y + 1 < h else y, x] = 7
        return p
    e = patch(32, 16, 4, 3, (4, 5, 6))
    d = patch(32, 8, 5, 1, (6, 6, 7))
    for k in range(4):
        a[:, (1 + k) * 8:(2 + k) * 8] = e[:8, k * 8:k * 8 + 8]
        a[:, (5 + k) * 8:(6 + k) * 8] = e[8:, k * 8:k * 8 + 8]
        a[:, (9 + k) * 8:(10 + k) * 8] = d[:, k * 8:k * 8 + 8]
    return a


def tiles(a):
    return b"".join(pack4(a[:, x:x + 8]) for x in range(0, a.shape[1], 8))


# ---------------------------------------------------------------- the instruments

# Indices: 1 the edge, 2-5 wood or metal, 6 glass, 7 its shine, 8 land, 9 fuel, 10 rounds, 11 bombs, 12 throttle, 13 empty, 14 brass, 15 white
MAP_X, MAP_W, MAP_Y, MAP_H = 80, 160, 2, 28
GAUGE_X, GAUGE_W = 256, 56
GAUGE_Y = (3, 10, 17, 24)


def icon(a, x, y, rows, i):
    for r, row in enumerate(rows):
        for c, ch in enumerate(row):
            if ch == "#":
                a[y + r, x + c] = i


ICONS = [("..#..", ".###.", "#####", "#####", ".###."), ("..#..", ".###.", ".###.", ".###.", ".###."),
         (".#.#.", "..#..", ".###.", ".###.", "..#.."), ("#...#", ".#.#.", "..#..", ".#.#.", "#...#")]


def hud(old):
    a = np.zeros((HUD_H, HUD_W), np.uint8)
    if old:
        a[:] = 1
        a[0, :] = 15
        a[MAP_Y:MAP_Y + MAP_H, MAP_X:MAP_X + MAP_W] = 6
    else:
        n = np.random.default_rng(8)
        grain = np.cumsum(n.random((HUD_H, HUD_W)) - .5, 1) * .12
        for y in range(HUD_H):
            for x in range(HUD_W):
                v = math.sin(y * .9 + grain[y // 2, x] * 1.2) + BAYER[y % 4, x % 4] - .5
                a[y, x] = 4 if v > .72 else 2 if v < -.8 else 3
        a[0], a[1], a[-1] = 1, 5, 1
        def well(x, y, w, h):
            a[y - 2:y + h + 2, x - 2:x + w + 2] = 1
            a[y - 2, x - 1:x + w + 1] = 14
            a[y - 1:y + h + 1, x - 2] = 14
            a[y - 1:y + h + 1, x + w + 1] = 14
            a[y + h + 1, x - 1:x + w + 1] = 14
            a[y:y + h, x:x + w] = 6
        well(MAP_X, MAP_Y + 1, MAP_W, MAP_H - 1)
        well(5, 4, 66, 24)
        for x in (74, 245):
            a[5:7, x:x + 2] = 14
            a[26:28, x:x + 2] = 14
    for k, y in enumerate(GAUGE_Y):
        a[y - 1:y + 6, GAUGE_X - 1:GAUGE_X + GAUGE_W + 1] = 1
        a[y:y + 5, GAUGE_X:GAUGE_X + GAUGE_W] = 13
        if not old:
            icon(a, GAUGE_X - 7, y + 1 if y < 24 else y, ICONS[k], 1)
        icon(a, GAUGE_X - 8, y, ICONS[k], (9, 10, 11, 12)[k])
    return a


# ---------------------------------------------------------------- the title

LETTERS = {
    "S": [(9, 2.2), (6.5, .6), (3, .6), (.8, 3), (.8, 5), (3, 7.2), (6.8, 8.4), (9, 10.4), (9, 13), (6.8, 15.4), (3, 15.4), (.6, 13.4)],
    "O": [(3.2, .6), (6.8, .6), (9.2, 3.4), (9.2, 12.6), (6.8, 15.4), (3.2, 15.4), (.8, 12.6), (.8, 3.4), (3.2, .6), (6.8, .6)],
    "P": [(1, 16), (1, .8), (6.6, .8), (9.2, 3), (9.2, 6.8), (6.6, 9), (1, 9)],
    "W": [(.2, 0), (2.8, 15), (5.6, 5), (8.4, 15), (11, 0)],
    "I": [(1, 0), (1, 16)],
    "T": [(-.4, .8), (9.8, .8), (4.7, .8), (4.7, 16)],
    "H": [(1, 0), (1, 16), (1, 8), (9, 8), (9, 0), (9, 16)],
}
WIDE = dict(S=10, O=10, P=10, W=11.2, I=2, T=9.4, H=10)


def logo():
    """Slab letters, as on a squadron's board: aged brass, bevelled, on their shadow. Indices: 1 the shadow, 2-7 the face, dark to light"""
    k, S = 1.72, 8
    face = Image.new("L", (LOGO_W * S, LOGO_H * S), 0)
    d = ImageDraw.Draw(face)
    x = 21.0
    def stroke(p, q, t):
        n = math.hypot(q[0] - p[0], q[1] - p[1]) or 1
        u, v = -(q[1] - p[1]) / n * t / 2, (q[0] - p[0]) / n * t / 2
        d.polygon([(p[0] + u, p[1] + v), (q[0] + u, q[1] + v), (q[0] - u, q[1] - v), (p[0] - u, p[1] - v)], fill=255)
    for ch in "SOPWITH":
        pts = [((x + px * k * 1.46) * S, (5.4 + py * k) * S) for px, py in LETTERS[ch]]
        for p, q in zip(pts, pts[1:]):
            flat = abs(q[1] - p[1]) < abs(q[0] - p[0]) * .5
            stroke(p, q, (2.3 if flat else 4.6) * S)
        if ch in "SO":
            for p in pts[1:-1]:
                d.ellipse((p[0] - 1.3 * S, p[1] - 1.3 * S, p[0] + 1.3 * S, p[1] + 1.3 * S), fill=255)
        feet = dict(P=[(1, 0), (1, 16)], W=[(.2, 0), (11, 0)], I=[(1, 0), (1, 16)], T=[(4.7, 16)], H=[(1, 0), (1, 16), (9, 0), (9, 16)]).get(ch, [])
        for px, py in feet:
            X, Y = (x + px * k * 1.46) * S, (5.4 + min(15.4, max(.5, py)) * k) * S
            stroke((X - 4.4 * S, Y), (X + 4.4 * S, Y), 1.9 * S)
        x += WIDE[ch] * k * 1.46 + 9.6
    on = np.asarray(face.resize((LOGO_W, LOGO_H), Image.BOX)) > 118
    a = np.zeros((LOGO_H, LOGO_W), np.uint8)
    for n in (2, 1):
        a[n:, n:][on[:-n, :-n]] = 1
    grain = np.random.default_rng(6).random((LOGO_H, LOGO_W)) - .5
    pad = np.pad(on, 1)
    for y in range(LOGO_H):
        for x in range(LOGO_W):
            if on[y, x]:
                v = 4.6 - 2.6 * abs((y - 14) / 22) + grain[y, x] * .8
                if not pad[y, x + 1] or not pad[y + 1, x]:
                    v += 1.3
                elif not pad[y + 2, x + 1] or not pad[y + 1, x + 2]:
                    v -= 1.7
                a[y, x] = 2 + min(5, max(0, int(v)))
    return a


def old_logo():
    font = dict(S=" ### #    ###     ####   ", O=" ### #   ##   ##   # ### ", P="#### #   ##### #    #    ", W="#   ##   ## # ### ###   #",
                I="### #  #  # ###", T="#####  #    #    #    #  ", H="#   ##   #######   ##   #")
    font["S"] = " #####     ###     ##### "
    a = np.zeros((LOGO_H, LOGO_W), np.uint8)
    x = 13
    for ch in "SOPWITH":
        w = len(font[ch]) // 5
        for y in range(5):
            for c in range(w):
                if font[ch][y * w + c] == "#":
                    a[7 + y * 6:12 + y * 6, x + c * 6:x + c * 6 + 5] = 3
                    a[12 + y * 6, x + c * 6 + 1:x + c * 6 + 6] = 2
        x += w * 6 + 8
    return a


# ---------------------------------------------------------------- the two looks

CYAN, MAGENTA, WHITE, BLACK = "#55ffff", "#ff55ff", "#ffffff", "#000000"
PALS = ["PLANE_US", "PLANE_RED", "PLANE_GOLD", "PLANE_GREY", "OURS", "THEIRS", "OX", "FX", "HUD", "LOGO", "SPARE"]


def pal16(p):
    p = [rgb555(c) for c in p]
    return p + [0] * (16 - len(p))


def palettes(old):
    if old:
        us, them = [None, CYAN, MAGENTA, WHITE], [None, MAGENTA, CYAN, WHITE]
        hud_ = [None, BLACK] + [BLACK] * 5 + [CYAN, WHITE, CYAN, WHITE, MAGENTA, CYAN, "#303030", MAGENTA, WHITE]
        p = [us, them, them, them, us, them, us, [None, CYAN, MAGENTA, WHITE], hud_, us, us]
    else:
        hud_ = [None, "#100c09", "#2e2018", "#3a291e", "#463326", "#6a523e", "#14191a", "#28302e", "#59663c", "#b48c3c", "#bcb49c", "#a04a34", "#6888a0", "#1f1a17", "#94784a", "#e4dcc8"]
        logo_ = [None, "#1a1410", "#4a3820", "#6c5430", "#8c7040", "#ac9058", "#ccb47c", "#ece0b8"]
        p = [*planes.NEW_PALS, things.OURS, things.THEIRS, things.OX, things.FX, hud_, logo_, []]
    return [pal16(x) for x in p]


def words(v):
    return struct.pack(f"<{len(v)}H", *v)


def pack(old):
    """art_t"""
    parts = [("pal", words(sum(palettes(old), [])))]
    parts.append(("plane", b"".join(pack4(f) for f in (planes.old() if old else planes.new()))))
    parts += [("font", lettering.font()[0]), ("font_pal", words(sum((pal16(p) for p in lettering.palettes(old)), [])))]
    thing = b""
    for name, n, w, h, new, was in things.THINGS:
        for k in range(n):
            f = (was if old else new)(k)
            assert f.shape == (h, w), name
            thing += pack4(f)
    parts.append(("thing", thing))
    parts.append(("hud", pack4(hud(old))))
    parts.append(("logo", b"".join(pack4((old_logo() if old else logo())[:, x:x + 64]) for x in range(0, LOGO_W, 64))))
    if old:
        parts += [("sky_map", bytes(BANDS * SKY_COLS)), ("sky_tile", bytes(SKY_TILES * 32)), ("ground_tile", bytes(STATIC * 32))]
    else:
        t, m, n = cut(sky())
        print(n, "tiles of sky")
        parts += [("sky_map", m), ("sky_tile", t), ("ground_tile", tiles(earth()))]
    return parts


# ---------------------------------------------------------------- what can be hit

def masks():
    """[(name, how many, width, rows of 16 bits)]"""
    def one(s):
        return [sum((1 << (15 - x)) for x, v in enumerate(r) if v) for r in s]
    T, H = SYMS["swtrgsym"], SYMS["swhtrsym"]
    m = [("PLANE", [plane(a, 0) for a in range(16)] + [plane(a, 1) for a in range(16)]), ("SPIN", SYMS["swhitsym"]),
         ("TARGET", [T[0], T[1], T[2], T[3], hmirror(T[3])]), ("WRECK", [H[0]]), ("OX", SYMS["swoxsym"]), ("FLOCK", SYMS["swflksym"]),
         ("BOMB", [turn(SYMS["swbmbsym"][k % 2], k // 2) for k in range(8)]), ("DEBRIS", SYMS["swexpsym"]), ("BIRD", SYMS["swbrdsym"]), ("DOT", [[[1]]])]
    return [(n, len(s[0][0]), len(s[0]), [one(x) for x in s]) for n, s in m]


def tables():
    g = ground()
    assert len(g) == WORLD
    h = ["/* Generated by tools/gen_art.py: do not edit by hand. */", "#ifndef ASSETS_H", "#define ASSETS_H", "", "#include <stdint.h>", ""]
    c = ["/* Generated by tools/gen_art.py: do not edit by hand. */", '#include "assets.h"', ""]
    h += [f"#define WORLD {WORLD}", "extern const uint8_t ground0[WORLD]; /* as it was before the war */", ""]
    c += ["const uint8_t ground0[WORLD] = {"] + ["    " + ", ".join(map(str, g[i:i + 30])) + "," for i in range(0, WORLD, 30)] + ["};", ""]

    h += ["/* What can be hit: 16 pixels a row, the left one the highest bit */", "enum {"]
    sizes, rows, at = [], [], 0
    for name, w, hh, syms in masks():
        h.append(f"    SYM_{name} = {len(sizes)},")
        for s in syms:
            sizes.append((w, hh, at))
            rows += s
            at += len(s)
    h += [f"    SYM_COUNT = {len(sizes)}", "};", "extern const uint8_t sym_w[SYM_COUNT], sym_h[SYM_COUNT];", "extern const uint16_t *const sym_rows[SYM_COUNT];", ""]
    c += [f"static const uint16_t rows[{len(rows)}] = {{"] + ["    " + ", ".join(f"0x{v:04X}" for v in rows[i:i + 16]) + "," for i in range(0, len(rows), 16)] + ["};"]
    for n, k in (("w", 0), ("h", 1)):
        c.append(f"const uint8_t sym_{n}[SYM_COUNT] = {{{', '.join(str(s[k]) for s in sizes)}}};")
    c += ["const uint16_t *const sym_rows[SYM_COUNT] = {" + ", ".join(f"rows + {s[2]}" for s in sizes) + "};", ""]

    targets = [(o[1], o[2], 0 if o[5] == "PLAYER1" else 1, o[6] == "MIRROR") for o in objects() if o[0] == "TARGET"]
    oxen, flocks = [o[1] for o in objects() if o[0] == "OX"], [o[1] for o in objects() if o[0] == "FLOCK"]
    ps = [next(o for o in objects() if o[0] == "PLANE" and o[5] == f"PLAYER{p}") for p in (1, 2, 4, 3)]
    h += [f"#define TARGETS {len(targets)}", f"#define OXEN {len(oxen)}", f"#define FLOCKS {len(flocks)}", f"#define FLOCK_L 370", "#define FLOCK_R 2630", "#define PLANES 4", "",
          "enum { HANGAR, FACTORY, OIL, TANK };", "typedef struct",
          "{", "    uint16_t x;", "    uint8_t kind, side, mirror;", "} target0_t;", "extern const target0_t targets0[TARGETS]; /* from left to right */",
          "extern const uint16_t oxen0[OXEN], flocks0[FLOCKS];", "typedef struct", "{", "    uint16_t x, left, right; /* its home, and the land it guards */", "    uint8_t orient;",
          "} plane0_t;", "extern const plane0_t planes0[PLANES]; /* ours first */", ""]
    assert targets == sorted(targets)
    c += ["const target0_t targets0[TARGETS] = {"] + [f"    {{{x}, {k}, {s}, {int(m)}}}," for x, k, s, m in targets] + ["};"]
    c += [f"const uint16_t oxen0[OXEN] = {{{', '.join(map(str, oxen))}}}, flocks0[FLOCKS] = {{{', '.join(map(str, flocks))}}};"]
    c += ["const plane0_t planes0[PLANES] = {" + ", ".join(f"{{{o[1]}, {o[3]}, {o[4]}, {o[2]}}}" for o in ps) + "};", ""]

    h += ["/* An object goes from where it was to where it is in 6 frames. How far it's still behind, by how far it goes (& 127) */", "extern const int8_t behind[6][128];", ""]
    c += ["const int8_t behind[6][128] = {"] + ["    {" + ", ".join(str(round((d - 128 if d > 63 else d) * (5 - f) / 6)) for d in range(128)) + "}," for f in range(6)] + ["};"]
    h += ["/* The pictures: where in art_t's thing[] each kind starts, and its frames' sizes */", "enum {"]
    at, kinds = 0, []
    for name, n, w, hh, _, _ in things.THINGS:
        h.append(f"    PIC_{name},")
        kinds.append((w, hh, at))
        at += n * w * hh // 2
    h += ["    PIC_COUNT", "};", "extern const uint8_t pic_w[PIC_COUNT], pic_h[PIC_COUNT];", "extern const uint16_t pic_at[PIC_COUNT], pic_size[PIC_COUNT];", ""]
    c += [f"const uint8_t pic_w[PIC_COUNT] = {{{', '.join(str(k[0]) for k in kinds)}}}, pic_h[PIC_COUNT] = {{{', '.join(str(k[1]) for k in kinds)}}};"]
    c += [f"const uint16_t pic_at[PIC_COUNT] = {{{', '.join(str(k[2]) for k in kinds)}}}, pic_size[PIC_COUNT] = {{{', '.join(str(k[0] * k[1] // 2) for k in kinds)}}};"]
    h += [f"#define THING_BYTES {at}", f"#define PLANE_CELL {planes.CELL}", f"#define PLANE_FRAMES {len(planes.new())}", "#define PLANE_ABOVE 32 /* 16 of a roll, or a tailspin's 4 */", "#define PLANE_SUN 48",
          f"#define PLANE_BYTES (PLANE_CELL * PLANE_CELL / 2)", "", "/* Palettes */", "enum {"] + [f"    PAL_{p}," for p in PALS] + ["    PAL_COUNT", "};",
          f"enum {{ PROP_A = {planes.PROP_A}, PROP_B = {planes.PROP_B} }}; /* colours of a plane's: the propeller's two halves */", "",
          f"#define BANDS {BANDS}", f"#define SKY_COLS {SKY_COLS}", f"#define SKY_TILES {SKY_TILES}", f"#define STATIC_TILES {STATIC}", f"#define LIGHTS {len(LIGHTS)}",
          f"#define HUD_W {HUD_W}", f"#define HUD_H {HUD_H}", f"#define LOGO_W {LOGO_W}", f"#define LOGO_H {LOGO_H}",
          f"#define MAP_X {MAP_X}", f"#define MAP_Y {MAP_Y}", f"#define MAP_W {MAP_W}", f"#define MAP_H {MAP_H}",
          f"#define GAUGE_X {GAUGE_X}", f"#define GAUGE_W {GAUGE_W}", "", "/* The headings: 16 lines high, the glyphs of the upper half and then the lower one's */"]
    for name, at, cells in lettering.font()[1]:
        h += [f"#define BIG_{name} {at}, {cells}"]
    h += ["/* Colours of the text: tools/lettering.py */", "enum {"] + [f"    C_{c}," for c in lettering.COLOURS] + ["};", "", "#endif", ""]
    (ROOT / "src/gen").mkdir(exist_ok=True)
    (ROOT / "src/gen/assets.h").write_text("\n".join(h))
    (ROOT / "src/gen/assets.c").write_text("\n".join(c))


def sheets(out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    a = sky()
    for name, L in LIGHTS.items():
        p = np.array(light(L), np.uint16).reshape(-1, 16)
        rgbs = np.stack([(p & 31), (p >> 6) & 31, (p >> 11) & 31], 2) * 255 // 31
        im = np.zeros((*a.shape, 3), np.uint8)
        for r in range(BANDS):
            im[r * 8:r * 8 + 8] = rgbs[r][a[r * 8:r * 8 + 8]]
        Image.fromarray(im).resize((1024, BANDS * 16), Image.NEAREST).save(out / f"sky-{name}.png")
    for old in (False, True):
        P = [[tuple(int(v >> s & 31) * 255 // 31 for s in (0, 6, 11)) if v & 32 else (110, 130, 150) for v in p] for p in palettes(old)]
        tag = "old" if old else "new"
        show([old_logo() if old else logo()], P[PALS.index("LOGO")], 1, 4).save(out / f"logo-{tag}.png")
        show([hud(old)], P[PALS.index("HUD")], 1, 4).save(out / f"hud-{tag}.png")
    show(planes.old(), [None if False else (20, 20, 20)] + [rgb(CYAN), rgb(MAGENTA), rgb(WHITE)], 8, 4).save(out / "planes-old.png")


def main():
    if "--sheet" in sys.argv:
        return sheets(sys.argv[sys.argv.index("--sheet") + 1])
    tables()
    for old in (False, True):
        parts = pack(old)
        data = b"".join(p for _, p in parts)
        (ROOT / "images" / ("old.bin" if old else "new.bin")).write_bytes(data)
    print(", ".join(f"{n} {len(p)}" for n, p in parts), "=", len(data))
    was = [0] * 16 * BANDS + pal16([None, WHITE])
    (ROOT / "images/light.bin").write_bytes(b"".join(words(light(L)) for L in LIGHTS.values()) + words(was))


if __name__ == "__main__":
    main()
