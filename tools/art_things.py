"""Everything small: what's on the ground, what flies, what burns. Each picture's name, size, and how it looks NEW and OLD."""
import math
import random

import numpy as np

from pic import Model, Pic
from symbols import SYMS, turn

# The palettes' indices. Ground things: line, wall, roof, accent (whose side it's on), wood, metal, glass, soot, fire
LINE, WA0, WA1, WA2, RO0, RO1, AC0, AC1, WO, ME0, ME1, GL, SO0, SO1, FI = range(1, 16)
# What flies: line, greys, fire from dark red to white, brown, steel, bird
FL, G0, G1, G2, G3, R0, R1, O0, O1, Y0, Y1, WH, BR, ST, TR = range(1, 16)


def grid(p):
    """Coordinates from the bottom left, instead of the middle"""
    p.o = (-p.w / 2, -p.h / 2)
    return p


def box(p, x0, y0, x1, y1, i):
    p.poly([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], i)


# Materials of what stands on the ground, and their indices from dark to light
BLK, WALL, ROOF, SIDE, WOOD, STEEL, GLASS, CHAR, FIRE = range(1, 10)
GROUND = {BLK: [LINE], WALL: [LINE, WA0, WA0, WA1, WA1, WA2], ROOF: [LINE, SO1, RO0, RO0, RO1, RO1], SIDE: [AC0, AC1], WOOD: [LINE, WO],
          STEEL: [LINE, SO1, ME0, ME0, ME1], GLASS: [GL], CHAR: [LINE, SO0, SO1], FIRE: [FI]}


def stand():
    p = Model(24, 24)
    grid(p.mat)
    grid(p.lum)
    return p


def heap(p, tops, m, seed):
    """Rubble: heights every 2 dots from x = 1"""
    r = random.Random(seed)
    for k, h in enumerate(tops):
        x = 1 + 2 * k
        for y in range(int(h) + 1):
            p.poly([(x - .3, y), (x + 2.2, y), (x + 1.6 + r.random(), min(h, y + 1.4)), (x + r.random() * .6, min(h, y + 1.2))], m, r.uniform(.05, .3) + .5 * y / max(h, 1))


def hangar(hit=False):
    """A canvas one, of the Bessonneau kind, its guy ropes out"""
    p = stand()
    if hit:
        heap(p, [1, 2, 3, 2, 4, 3, 2, 3, 5, 3, 1], CHAR, 1)
        for x0, x1, y in ((3, 5, 10), (9, 8, 13), (15, 18, 11), (20, 19, 7)):
            p.bar(x0, 0, x1, y, .8, WOOD, .3)
        p.bar(5, 9.4, 8.2, 12, .7, WOOD, .3)
        p.poly([(8.4, 5), (8, 12.6), (12, 9), (15, 4)], ROOF, .25)
        return p.done(GROUND, grain=.25)
    p.bar(20.6, 12, 20.6, 23, .7, WOOD, .8)
    p.poly([(20.8, 18.4), (24, 18.8), (24, 22.2), (20.8, 22.8)], SIDE, .8)
    p.poly([(20.8, 18.4), (24, 18.8), (24, 19.8), (20.8, 19.8)], SIDE, .1)
    p.bar(.2, 0, 3, 7, .45, WOOD, .3)
    p.bar(23.8, 0, 21, 7, .45, WOOD, .3)
    n = 14
    for k in range(n):          # the roof, a shallow arch with the light on its left
        t, u = math.pi * k / n, math.pi * (k + 1) / n
        x, y, v, w = 12 - 9.6 * math.cos(t), 6.4 + 7.4 * math.sin(t), 12 - 9.6 * math.cos(u), 6.4 + 7.4 * math.sin(u)
        p.poly([(x, 0), (x, y), (v, w), (v, 0)], ROOF, .32 + .62 * math.sin((t + u) / 2) * (.82 if k > n / 2 else 1))
    for x in (6.6, 12, 17.4):
        p.bar(x, 5, x + (x - 12) * -.12, 13.2, .5, ROOF, .28)
    p.box(5, 0, 19, 6.8, BLK, 0)
    p.band(5, 8.2, 0, 6.8, ROOF, .35, .62)
    p.band(15.8, 19, 0, 6.8, ROOF, .25, .5)
    p.poly([(5, 6.8), (19, 6.8), (17, 8), (7, 8)], ROOF, .3)
    p.box(9.6, .6, 14.4, 1.5, WOOD, .8)
    p.box(11.6, .6, 12.4, 4.4, STEEL, .5)
    return p.done(GROUND, grain=.07)


def factory(hit=False):
    """Brick, with a saw-toothed roof of glass"""
    p = stand()
    if hit:
        heap(p, [5, 7, 4, 3, 5, 2, 3, 2, 8, 11, 4], WALL, 2)
        heap(p, [2, 2, 1, 2, 3, 1, 2, 1, 3, 3, 1], CHAR, 3)
        p.bar(6, 1, 11, 9, .7, STEEL, .3)
        p.bar(13, 1, 10, 7, .7, STEEL, .3)
        return p.done(GROUND, grain=.4)
    for k in range(5):          # the chimney, round
        p.box(17.6 + k * .76, 0, 18.4 + k * .76, 22, WALL, (.5, .72, .56, .38, .22)[k])
    p.box(17.2, 20.8, 21.8, 21.8, WALL, .3)
    p.box(17.4, 18.2, 21.6, 19.2, SIDE, .8)
    for k in range(3):
        x = 1.6 + k * 5.3
        p.poly([(x, 9), (x, 13.4), (x + 5.3, 9.6), (x + 5.3, 9)], ROOF, .55)
        p.poly([(x, 13.4), (x + 5.3, 9.6), (x + 5.3, 10.3), (x + .6, 13.6)], ROOF, .85)
        p.poly([(x, 9), (x, 13), (x + .9, 12.4), (x + .9, 9)], GLASS)
    p.band(1.6, 17.6, 0, 9.4, WALL, .28, .66)
    p.box(1.6, 8.9, 17.6, 9.5, WALL, .9)
    for x in (2.8, 6.4, 10, 13.6):
        p.box(x, 4.6, x + 2.2, 7.4, BLK, 0)
        p.box(x + .3, 5.6, x + 1.9, 7.1, GLASS)
    p.box(7.6, 0, 11.2, 3.8, BLK, 0)
    p.box(1.6, 3.2, 7.2, 3.9, SIDE, .1)
    p.box(11.6, 3.2, 17.6, 3.9, SIDE, .1)
    return p.done(GROUND, grain=.16)


def tank_oil(hit=False):
    """A riveted boiler on trestles"""
    p = stand()
    if hit:
        heap(p, [2, 4, 3, 2, 3, 2, 3, 4, 6, 4, 2], CHAR, 4)
        p.poly([(2.4, 3), (2, 9), (4.4, 11), (5, 6), (8, 4)], STEEL, .25)
        p.poly([(20.6, 3), (22, 8), (19, 9.4), (18, 5), (15, 3)], STEEL, .4)
        p.bar(6, 1, 9, 8, .8, WOOD, .3)
        return p.done(GROUND, grain=.3)
    for x in (5, 10.6, 17.2):
        p.box(x, 0, x + 1.2, 6, WOOD, .7)
    p.bar(5.6, .6, 11, 5, .6, WOOD, .2)
    p.bar(17.6, .6, 12, 5, .6, WOOD, .2)
    n = 12
    for k in range(n):
        y0, y1 = 5 + 9.6 * k / n, 5 + 9.6 * (k + 1) / n
        t = (k + .5) / n
        e = 1.7 * (1 - math.sqrt(1 - (2 * t - 1) ** 2))
        v = .12 + .95 * t if t < .8 else .92 - (t - .8) * 1.1
        p.box(2.2 + e, y0, 21.8 - e, y1, STEEL, v)
    for x in (6, 17.6):
        p.band(x, x + .7, 5.2, 14.4, STEEL, .02, .5)
    p.band(8.8, 15.2, 8, 11.6, SIDE, .1, .9, 2)
    p.box(10.8, 14.4, 13.2, 16, STEEL, .5)
    p.box(10.4, 15.6, 13.6, 16.3, STEEL, .85)
    return p.done(GROUND, grain=.08)


def tank(hit=False):
    """A Mark IV: tracks all the way round, and a gun in its side"""
    p = stand()
    hull = [(.6, 4.4), (4.6, 10), (8, 12), (16.4, 12), (22.6, 7.6), (23.4, 5), (21, .8), (17, 0), (6, 0), (2.4, 1.2)]
    if hit:
        q = [(x, y * .82) for x, y in hull]
        p.poly(q, CHAR, .3)
        p.poly([(3, 3), (6, 7.6), (15, 8), (20, 5), (18, 2), (6, 1.6)], CHAR, .75)
        p.poly([(8, 6), (10, 11), (12, 7), (14, 9.4), (15, 6)], BLK, 0)
        p.bar(15, 6, 21, 9.6, .9, STEEL, .3)
        heap(p, [1, 1, 2, 1, 1, 0, 1, 2, 1, 1, 1], CHAR, 5)
        return p.done(GROUND, grain=.3)
    p.poly(hull, STEEL, .16)
    c = (12, 5.8)
    inner = [(c[0] + (x - c[0]) * .86, c[1] + (y - c[1]) * .76) for x, y in hull]
    p.poly(inner, ROOF, .6)
    p.poly([q for q in inner if q[1] < 6.5], ROOF, .4)
    p.poly([(4.6, 10), (8, 12), (16.4, 12), (18.6, 10.4), (17.6, 10.2), (8.2, 10.9), (5.4, 9.6)], STEEL, .7)
    for k in range(12):         # the track's plates
        p.bar(3.4 + k * 1.5, 0, 3.4 + k * 1.5, 1.2, .5, BLK, 0)
    p.poly([(8.4, 11.4), (9, 14.2), (13.4, 14.2), (14, 11.4)], ROOF, .8)
    p.box(10.2, 12.4, 12.4, 13.2, BLK, 0)
    p.poly([(8.2, 3), (8.2, 8), (14, 8), (15.6, 6.8), (15.6, 3.6), (14, 3)], ROOF, .92)
    p.poly([(8.2, 3), (8.2, 4.2), (15.6, 4.2), (15.6, 3.6), (14, 3)], ROOF, .3)
    p.bar(15, 5.6, 21.4, 6.1, 1.0, BLK, 0)
    p.box(4.8, 5, 7, 7.2, SIDE, .8)
    return p.done(GROUND, grain=.1, thin=(BLK,))


def ox(hit=False):
    """In the ground things' palette, but of hide and horn: the walls' colours are its coat, SIDE its pale patches"""
    p = Model(16, 16)
    grid(p.mat)
    grid(p.lum)
    if hit:
        p.poly([(1, 0), (1.4, 2.6), (4, 3.8), (10, 3.6), (13, 2.4), (14, 0)], WALL, .55)
        p.poly([(1, 0), (2, 1.2), (12, 1.2), (14, 0)], WALL, .25)
        for x in (3, 4.6, 8, 9.6):
            p.bar(x, 3, x + .5, 6.2, .8, WALL, .3)
        p.poly([(12.4, 0), (12.4, 2), (15.6, 1.4), (15.6, 0)], WALL, .7)
        return p.done(GROUND, grain=.12)
    for x, v in ((2.6, .4), (4.4, .22), (9, .4), (10.6, .22)):
        p.bar(x, 0, x, 4.4, 1.0, WALL, v)
    n = 6
    for k in range(n):          # the barrel of it, round
        f = lambda t: (3.4 + 5.4 * t)
        p.poly([(1.2, f(k / n)), (12.4, f(k / n)), (12.2, f((k + 1) / n)), (1.6, f((k + 1) / n))], WALL, .22 + .72 * k / n)
    p.poly([(4.6, 3.6), (8.4, 3.6), (7.8, 5.4), (6, 6.4), (5, 5.2)], SIDE, .8)
    p.poly([(11, 5.2), (11.2, 9), (12.8, 9.4), (15.2, 7), (15.4, 5.4), (14.2, 5), (12.8, 6)], WALL, .72)
    p.poly([(14.2, 5), (15.5, 5.2), (15.3, 6.4), (14.2, 6.4)], SIDE, .8)
    p.bar(12.6, 9, 12.4, 10.8, .6, GLASS)
    p.bar(13.4, 8.8, 14.4, 10.4, .6, GLASS)
    p.bar(1.4, 8, .7, 4.2, .6, WALL, .15)
    return p.done(GROUND, grain=.1)


def bomb(k):
    p = Pic(8, 8, 45 * k)
    p.poly([(3.4, 0), (2, 1.6), (-1, 1.6), (-2.4, .5), (-2.4, -.5), (-1, -1.6), (2, -1.6)], ST)
    p.poly([(2.6, .9), (1.6, 1.6), (-1, 1.6), (-1, .7)], G3)
    p.poly([(-1.8, 0), (-3.8, 1.8), (-3.0, 0), (-3.8, -1.8)], G0)
    return p.done(outline=None)


def bird(k):
    """Its wings up, or down"""
    a = np.zeros((4, 8), np.uint8)
    pts = [((0, 0), (1, 1), (2, 2), (3, 2), (4, 1), (5, 0)), ((0, 2), (1, 1), (2, 1), (3, 1), (4, 1), (5, 2))][k]
    for x, y in pts:
        a[y, x + 1] = FL
    a[2 if k == 0 else 1, 4] = WH
    return a


def flock(k):
    a = np.zeros((16, 16), np.uint8)
    for i, (x, y) in enumerate(((7, 13), (3, 10), (11, 11), (0, 6), (9, 7), (5, 4), (12, 3), (1, 1))):
        up = (i + k) & 1
        for dx, dy in (((0, 0), (1, 1), (2, 1), (3, 0)) if up else ((0, 1), (1, 0), (2, 0), (3, 1))):
            a[y + dy, min(15, x + dx)] = FL
    return a


def debris(k):
    r = random.Random(k + 5)
    p = Pic(8, 8, r.uniform(0, 360))
    if k == 0:                  # the pilot, on his way out
        p = Pic(8, 8)
        p.disc(0, 2.4, 1.3, BR)
        p.poly([(-1.2, 1.4), (1.2, 1.4), (1, -1.2), (-1, -1.2)], ST)
        p.bar(-1, 1, -3.2, 3, .9, ST)
        p.bar(1, 1, 3.2, 3, .9, ST)
        p.bar(-.6, -1, -1.6, -3.6, .9, FL)
        p.bar(.6, -1, 1.6, -3.6, .9, FL)
        return p.done(thin=(ST,))
    c = [BR, G1, O0, BR, ST, Y0, G0][k - 1]
    n, s = r.choice((3, 4, 5)), r.uniform(1.6, 3)
    p.poly([(s * r.uniform(.6, 1.2) * math.cos(t), s * r.uniform(.5, 1) * math.sin(t)) for t in np.linspace(0, 2 * math.pi, n + 1)[:-1]], c)
    p.poly([(0, 0), (s * .8, 0), (0, s * .7)], [Y0, G3, Y1, WH, G3, WH, G2][k - 1])
    return p.done(solid=.3)


def bullet(k):
    return np.array([[0, 0, 0, 0], [0, Y1, WH, 0], [0, WH, Y1, 0], [0, 0, 0, 0]] if k == 0 else
                    [[0, R1, R1, 0], [R1, Y0, Y1, R1], [R1, Y1, Y0, R1], [0, R1, R1, 0]], np.uint8)


def puff(k):
    """Smoke, thinner as it goes: the VGA can't see through things, so it has holes"""
    r = random.Random(3)
    a = np.zeros((8, 8), np.uint8)
    size, most, c = [(2.0, 1.0, (G1, G0)), (3.0, .92, (G2, G1)), (3.7, .72, (G3, G2)), (4.0, .34, (G3, G3))][k]
    for y in range(8):
        for x in range(8):
            d = math.hypot(x - 3.5, y - 3.5)
            if d < size and r.random() < most:
                a[y, x] = c[0] if y < 4 + r.random() * 2 - 1 else c[1]
    return a


def flame(k):
    a = np.zeros((12, 8), np.uint8)
    r = random.Random(20 + k)
    for x in range(8):
        h = (11 - 2.6 * abs(x - 3.5 + (k - 1) * .8)) * r.uniform(.65, 1)
        for y in range(12):
            t = y / max(h, .1)
            if t < 1:
                a[11 - y, x] = WH if t < .15 and 2 <= x <= 5 else Y1 if t < .35 else Y0 if t < .55 else O0 if t < .8 else R1
    return a


def blast(k):
    """An explosion, of 7 pictures"""
    n = 32
    r = random.Random(9)
    lobes = [(r.uniform(0, 6.28), r.uniform(.25, .75), r.uniform(.35, .62)) for _ in range(13)]
    grow = [.36, .66, .86, .97, 1.0, 1.0, 1.0][k]
    a = np.zeros((n, n), np.uint8)
    heat = np.zeros((n, n))
    for y in range(n):
        for x in range(n):
            u, v = (x - 15.5) / 15.5, (15.5 - y) / 15.5 - (0, 0, .02, .05, .09, .12, .16)[k]
            h = max(1.05 - math.hypot(u, v) / (.55 * grow), 0) * 1.0
            for t, d, s in lobes:
                q = math.hypot(u - d * grow * math.cos(t), v - d * grow * math.sin(t)) / (s * grow)
                h = max(h, 1 - q)
            heat[y, x] = h
    noise = np.random.default_rng(4).random((n // 2 + 1, n // 2 + 1))
    rag = np.kron(noise, np.ones((2, 2)))[:n, :n]
    heat = heat + (rag - .5) * .42 * (heat > 0) + (np.random.default_rng(7).random((n, n)) - .5) * .12 * (heat > 0)
    steps = [
        ((.08, O0), (.22, Y0), (.42, Y1), (.62, WH)),
        ((.06, R0), (.18, R1), (.3, O0), (.44, O1), (.62, Y0), (.8, Y1)),
        ((.06, G0), (.2, R0), (.36, R1), (.52, O0), (.7, O1), (.88, Y0)),
        ((.06, G1), (.18, G0), (.42, R0), (.6, R1), (.8, O0)),
        ((.08, G2), (.2, G1), (.38, G0), (.72, R0)),
        ((.14, G3), (.28, G2), (.44, G1), (.7, G0)),
        ((.3, G3), (.48, G2), (.66, G1)),
    ][k]
    fall = np.array([[(x + (31 - y)) / 62 for x in range(n)] for y in range(n)])
    if k >= 3:                  # smoke is lit from above, on its left
        heat = heat + (.5 - fall[:, ::-1]) * -.30 * (heat > 0)
    for lim, i in steps:
        a[heat > lim] = i
    if k >= 5:                  # it breaks up
        a[(rag > (.72 if k == 5 else .45)) & (heat < .75)] = 0
    return a


def splat(k):
    """Feathers"""
    r = random.Random(40 + k)
    a = np.zeros((16, 16), np.uint8)
    for _ in range(18 - 6 * k):
        t, d = r.uniform(0, 6.28), r.uniform(1, 4 + 3.4 * k)
        x, y = int(7.5 + d * math.cos(t)), int(7.5 + d * math.sin(t))
        a[y, x] = r.choice((WH, G3, G3, R1))
        a[y, min(15, x + 1)] = r.choice((0, WH))
    return a


def flash(k):
    a = np.zeros((8, 8), np.uint8)
    p = Pic(8, 8, 22 * k)
    for t in range(0, 360, 90):
        c, s = math.cos(math.radians(t)), math.sin(math.radians(t))
        p.poly([(3.9 * c, 3.9 * s), (-1.2 * s, 1.2 * c), (1.2 * s, -1.2 * c)], Y0)
    p.disc(0, 0, 1.6, WH)
    return p.done(solid=.3)


def dot(k):
    """On the map: us, them, a building of ours, one of theirs"""
    a = np.zeros((4, 4), np.uint8)
    a[1:3, 1:3] = [WH, R1, ST, O1][k]
    return a


def heart(k):
    """The lives: a little plane, or where one was"""
    a = Pic(12, 8)
    c = (BR, G3, G2) if k == 0 else (G0, G0, G0)
    a.poly([(4, .8), (4, -1.2), (-5, -.2), (-5, .8)], c[0])
    a.poly([(-1.4, 2.2), (2.6, 2.2), (2.6, 3.2), (-1.4, 3.2)], c[1])
    a.poly([(-1, -1.8), (2.4, -1.8), (2.4, -.8), (-1, -.8)], c[1])
    a.poly([(-4, .5), (-5.6, .5), (-5.6, 2.8)], c[0])
    a.poly([(4.2, -2.6), (5, -2.6), (5, 2.6), (4.2, 2.6)], c[2])
    return a.done(solid=.35)


def fit(sym, w, h, foot=False):
    """One of the original's symbols in a cell of w x h: in the middle, or on its floor"""
    a = np.zeros((h, w), np.uint8)
    s = np.array(sym, np.uint8)
    y, x = (h - s.shape[0]) // (1 if foot else 2), (w - s.shape[1]) // 2
    a[y:y + s.shape[0], x:x + s.shape[1]] = s
    return a


def dots(cells, w, h, i=3):
    a = np.zeros((h, w), np.uint8)
    for x, y in cells:
        a[y, x] = i
    return a


def splash(k):
    """On the windscreen: a bullet's crack, a bird, an ox"""
    r = random.Random(60 + k)
    a = np.zeros((16, 16), np.uint8)
    if k == 0:
        for i in range(9):
            t, x, y = i * .7 + r.uniform(-.2, .2), 7.5, 7.5
            for d in range(r.randint(4, 8)):
                x, y = x + math.cos(t), y + math.sin(t)
                t += r.uniform(-.35, .35)
                if 0 <= x < 16 and 0 <= y < 16:
                    a[int(y), int(x)] = WH if d < 4 else G3
        a[6:10, 6:10] = FL
        return a
    lobes = [(7.5, 7, 3.6)] + [(7.5 + r.uniform(-5, 5), 7 + r.uniform(-5, 4), r.uniform(1, 2.2)) for _ in range(7)]
    for y in range(16):
        for x in range(16):
            h = max(1 - math.hypot(x - u, y - v) / s for u, v, s in lobes)
            if h > 0:
                a[y, x] = R0 if h < .35 else R1
    for x in (4, 8, 11):        # and it runs
        for y in range(9, 11 + r.randint(1, 4)):
            a[y, x] = R0
    if k == 1:
        for _ in range(9):
            a[r.randint(2, 11), r.randint(2, 12)] = r.choice((WH, G3))
    return a


_T, _H = SYMS["swtrgsym"], SYMS["swhtrsym"]
NONE = lambda w, h: (lambda k: np.zeros((h, w), np.uint8))

# name, how many, width, height, new(k), old(k)
THINGS = [
    ("HANGAR", 2, 24, 24, lambda k: hangar(k), lambda k: fit((_T, _H)[k][0], 24, 24, True)),
    ("FACTORY", 2, 24, 24, lambda k: factory(k), lambda k: fit((_T, _H)[k][1], 24, 24, True)),
    ("OIL", 2, 24, 24, lambda k: tank_oil(k), lambda k: fit((_T, _H)[k][2], 24, 24, True)),
    ("TANK", 2, 24, 24, lambda k: tank(k), lambda k: fit((_T, _H)[k][3], 24, 24, True)),
    ("OX", 2, 16, 16, lambda k: ox(k), lambda k: fit(SYMS["swoxsym"][k], 16, 16)),
    ("BOMB", 8, 8, 8, bomb, lambda k: fit(turn(SYMS["swbmbsym"][k % 2], k // 2), 8, 8)),
    ("DEBRIS", 8, 8, 8, debris, lambda k: fit(SYMS["swexpsym"][k], 8, 8)),
    ("BULLET", 2, 4, 4, bullet, lambda k: dots([(1, 1)], 4, 4)),
    ("BIRD", 2, 8, 4, bird, lambda k: fit(SYMS["swbrdsym"][k], 8, 4)),
    ("FLOCK", 2, 16, 16, flock, lambda k: fit(SYMS["swflksym"][k], 16, 16)),
    ("PUFF", 4, 8, 8, puff, lambda k: dots([(3, 3)], 8, 8, 1)),
    ("FLAME", 3, 8, 12, flame, NONE(8, 12)),
    ("BLAST", 7, 32, 32, blast, NONE(32, 32)),
    ("SPLAT", 2, 16, 16, splat, lambda k: dots([(5, 6), (9, 7), (7, 10), (4 + 7 * k, 9), (8, 4)], 16, 16)),
    ("FLASH", 2, 8, 8, flash, NONE(8, 8)),
    ("SPLASH", 3, 16, 16, splash, lambda k: fit(SYMS["swshtsym"][0] if k == 0 else [r[::2] for r in SYMS["swsplsym"][0][::2]], 16, 16)),
    ("DOT", 4, 4, 4, dot, lambda k: dots([(1, 1), (2, 1), (1, 2), (2, 2)], 4, 4, (1, 2, 1, 2)[k])),
    ("LIFE", 2, 12, 8, heart, lambda k: NONE(12, 8)(0) if k else fit([r[1:12] for r in SYMS["swplnsym"][0][4:12]], 12, 8)),
]

# Clear, black, wall 3, roof 2, side 2, wood, steel 2, glass, char 2, fire
OURS = [None, "#15130f", "#4c3a2e", "#74584a", "#98806c", "#4c4c34", "#7e7a58", "#24304c", "#4c5e8c", "#5a4632", "#4c5254", "#868c8c", "#8898a0", "#241f1b", "#3a332c", "#d88428"]
THEIRS = [None, "#15130f", "#46403c", "#6a625c", "#8e8478", "#40443e", "#6c7064", "#4c1614", "#8c2c24", "#5a4632", "#464c50", "#7c8488", "#8898a0", "#241f1b", "#3a332c", "#d88428"]
OX = [None, "#1a130d", "#3e2a1c", "#66462e", "#8e6a48", "#4c4c34", "#7e7a58", "#a08c78", "#cabca4", "#5a4632", "#4c5254", "#868c8c", "#d4c8ac", "#241f1b", "#3a332c", "#d88428"]
FX = [None, "#17161a", "#2c2a2a", "#4c4845", "#75706a", "#a49e96", "#5a1c10", "#a0381a", "#d06820", "#e8942c", "#f4c050", "#fce49c", "#fffaf0", "#6a5238", "#6c7880", "#f4dca0"]
