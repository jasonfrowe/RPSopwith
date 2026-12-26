"""The biplanes: side views at 32 angles, from above at 16 for a roll, and from behind for the flight into the sun"""
import numpy as np

from pic import Model
from symbols import SYMS, plane, turn

CELL = 24
# Indices: black, 4 of the fuselage's paint, 4 of the wings', metal, the propeller's halves, the markings from the outside in
BLACK, F0, W0, METAL, PROP_A, PROP_B, M0, M1, M2 = 1, 2, 6, 10, 11, 12, 13, 14, 15
# Materials
BLK, FUS, WNG, MET, PA, PB, R0, R1, R2, TAN, STR = range(1, 12)
RAMPS = {BLK: [BLACK], FUS: [2, 3, 4, 5], WNG: [6, 7, 8, 9], MET: [BLACK, METAL, METAL], PA: [PROP_A], PB: [PROP_B], R0: [M0], R1: [M1], R2: [M2], TAN: [8], STR: [F0]}


def side(angle, orient=False):
    p = Model(CELL, CELL, angle, origin=(0, .4), flip=orient)
    up, down, front = p.light(0, 1), p.light(0, -1), p.light(1, 0)
    mid = (up + down) / 2
    # the wheels' legs, the skid, the struts between the wings
    p.bar(2.4, -1.6, 3.8, -4.2, .55, BLK, 0)
    p.bar(5.2, -1.6, 3.8, -4.2, .55, BLK, 0)
    p.bar(-9.2, .2, -10.2, -1.3, .6, BLK, 0)
    # the fuselage, round: from its top line to its bottom one
    top = lambda x: 1.75 if x > 4 else 2.0 - .11 * (4 - x) if x > -3 else 1.25 - .06 * (-3 - x)
    low = lambda x: -1.9 if x > 3 else -1.9 + .135 * (3 - x)
    xs = [8.0, 4.0, 1.0, -3.0, -7.0, -10.8]
    for k in range(6):
        u, v = k / 6, (k + 1) / 6
        for x0, x1 in zip(xs, xs[1:]):
            h = lambda x, t: low(x) + (top(x) - low(x)) * t
            p.poly([(x0, h(x0, u)), (x0, h(x0, v)), (x1, h(x1, v)), (x1, h(x1, u))], FUS, down + (up - down) * (.1 + .9 * v) - .04)
    # the hump of the guns, the cockpit's edge and the head in it
    p.poly([(5, 1.6), (4.4, 2.6), (1, 2.5), (.4, 1.6)], FUS, up)
    p.disc(-.8, 2.5, 1.0, BLK, .1)
    p.disc(-.5, 2.75, .5, TAN, .6)
    # the cowling: bare metal, lit along its top
    for k in range(5):
        y = -2.1 + k * .84
        p.poly([(5.7, y), (8.3, y * .94), (8.3, (y + .84) * .94), (5.7, y + .84)], MET, down + (up - down) * (k + .5) / 5)
    p.poly([(8.3, -1.9), (8.8, -1.1), (8.8, 1.1), (8.3, 1.9)], MET, front * .7)
    # the tail: fin and rudder in three stripes, and the tailplane edge on
    p.poly([(-8.0, 1.0), (-9.0, 3.4), (-9.6, 4.2), (-9.6, .5)], FUS, mid)
    p.poly([(-9.4, 4.1), (-9.4, .4), (-10.1, .4), (-10.1, 4.3)], R0)
    p.poly([(-10.1, 4.3), (-10.1, .4), (-10.7, .5), (-10.7, 4.1)], R1)
    p.poly([(-10.7, 4.1), (-10.7, .5), (-11.3, 1.0), (-11.3, 3.4)], R2)
    p.bar(-10.6, .9, -7.2, .9, .7, WNG, up)
    # the roundel
    p.disc(-5.0, .15, 1.45, R0)
    p.disc(-5.0, .15, .95, R1)
    p.disc(-5.0, .15, .5, R2)
    # the wings, thin, edge on, one ahead of the other
    for x in (.9, 4.6):
        p.bar(x - .7, -1.7, x, 5.2, .5, STR, .5)
    for x0, x1, y in ((-2.6, 5.0, -2.3), (-2.0, 6.6, 4.7)):
        p.poly([(x0, y - .1), (x1 - 1, y), (x1, y + .7), (x1 - .9, y + 1.55), (x0 + 2.6, y + 1.35)], WNG, up)
        p.poly([(x0, y - .1), (x1 - 1, y), (x1, y + .6), (x0, y + .4)], WNG, down)
    # the wheel, and the propeller: a blur of two halves that swap
    p.disc(3.8, -4.3, 1.6, BLK, 0)
    p.disc(3.8, -4.3, .7, MET, .6)
    p.poly([(9.0, .3), (9.5, .7), (9.5, 4.7), (9.1, 4.9)], PA)
    p.poly([(9.0, -.3), (9.5, -.7), (9.5, -4.7), (9.1, -4.9)], PB)
    p.disc(9.0, 0, .6, MET, .6)
    return p.done(RAMPS, thin=(PA, PB), solid=.36)


def above(angle):
    p = Model(CELL, CELL, angle, origin=(0, .4))
    l, r = p.light(0, 1), p.light(0, -1)
    p.poly([(-7.8, -3.6), (-10.2, -3.4), (-10.8, 0), (-10.2, 3.4), (-7.8, 3.6), (-7.0, 0)], WNG, .55)
    for k in range(6):          # the fuselage, round
        u, v = k / 6, (k + 1) / 6
        e = lambda x, t: (2 * t - 1) * (1.9 if x > 0 else 1.9 + .125 * x)
        for x0, x1 in ((8, 0), (0, -10.8)):
            p.poly([(x0, e(x0, u)), (x0, e(x0, v)), (x1, e(x1, v)), (x1, e(x1, u))], FUS, .15 + r * .5 + (l - r) * v * .7)
    for k in range(4):
        p.poly([(5.7, -2 + k), (8.6, -1.8 + k * .9), (8.6, -.9 + k * .9), (5.7, -1 + k)], MET, r + (l - r) * k / 3)
    for y in range(-9, 10, 3):  # the upper wing, ribbed
        p.poly([(-.6, y - 1.5), (-.6, y + 1.5), (5, y + 1.5), (5, y - 1.5)], WNG, .68)
        p.bar(-.6, y, 5, y, .5, WNG, .45)
    p.poly([(-.6, -10.4), (-.6, 10.4), (.4, 10.4), (.4, -10.4)], WNG, .2)
    p.poly([(4.2, 10.4), (5.2, 9.6), (5.2, -9.6), (4.2, -10.4)], WNG, .95)
    for y in (-7.4, 7.4):
        p.disc(2.3, y, 1.9, R0)
        p.disc(2.3, y, 1.25, R1)
        p.disc(2.3, y, .6, R2)
    p.disc(-1.8, 0, 1.1, BLK, .1)
    p.disc(-1.7, 0, .55, TAN)
    p.poly([(9, 0), (9.5, 0), (9.5, 4.8), (9.1, 4.8)], PA)
    p.poly([(9, 0), (9.5, 0), (9.5, -4.8), (9.1, -4.8)], PB)
    return p.done(RAMPS, thin=(PA, PB), solid=.36)


def behind(size):
    """From behind, size 1 near to .2 far"""
    p = Model(CELL, CELL)
    k = size
    q = lambda pts: [(x * k, y * k) for x, y in pts]
    for x in (-1, 1):
        p.bar(2.2 * x * k, -1.6 * k, 3.4 * x * k, -4.6 * k, .6 * k, BLK, 0)
        p.poly(q([(3.0 * x, -6.2), (3.9 * x, -6.2), (3.9 * x, -3.4), (3.0 * x, -3.4)]), BLK, 0)
        for y in (4.2, 7.6):
            p.bar(y * x * k, -2 * k, y * x * k, 5 * k, .55 * k, BLK, .1)
    p.poly(q([(-10.6, -1.6), (0, -2.4), (10.6, -1.6), (10.6, -.7), (0, -1.5), (-10.6, -.7)]), WNG, .5)
    for i in range(6):
        p.disc(0, (.3 + i * .16) * k, (2.6 - i * .42) * k, FUS, .1 + i * .17)
    p.poly(q([(-4.4, .1), (4.4, .1), (4.4, .7), (-4.4, .7)]), WNG, .9)
    p.poly(q([(-.45, .3), (.45, .3), (.35, 3.8), (-.35, 3.8)]), R0)
    p.poly(q([(-11, 4.7), (11, 4.7), (11, 5.3), (-11, 5.3)]), WNG, .1)
    p.poly(q([(-11, 5.2), (11, 5.2), (11, 6.0), (-11, 6.0)]), WNG, .9)
    return p.done(RAMPS, solid=.4 if k > .4 else .28)


def new():
    """52 frames: 32 angles of the side, 16 from above, 4 into the sun (the farthest first)"""
    return [side(360 * a / 32) for a in range(32)] + [above(360 * a / 16) for a in range(16)] + \
           [behind(k) for k in (.2, .42, .68, 1)]


def _cell(sym):
    a = np.zeros((CELL, CELL), np.uint8)
    a[4:20, 4:20] = np.array(sym, np.uint8)
    return a


def old():
    """The original's, 16 x 16 in the middle of ours. Where ours has the roll it has a falling plane's tailspin."""
    hit = [_cell(s) for s in SYMS["swhitsym"]]
    return [_cell(plane(a // 2, 0)) for a in range(32)] + [hit[a % 4] for a in range(16)] + [_cell(s) for s in SYMS["swwinsym"]]


# Clear, black, fuselage, wings, metal, propeller, markings. Ours is in PC10, the brown-green of the Flying Corps; theirs an oxblood, a mauve and a grey
NEW_PALS = [
    [None, "#17140f", "#2c2a1a", "#46442a", "#626040", "#88865e", "#33301f", "#5a5636", "#7c7850", "#aaa478", "#80868a", "#6c6a62", "#a8a498", "#28365c", "#d0ccbc", "#8c2c24"],
    [None, "#160f0e", "#341012", "#581a1a", "#7c2824", "#a44a3c", "#3c1414", "#682020", "#8c3028", "#b85c48", "#80868a", "#6c6660", "#a8a098", "#d0ccc0", "#1c1a18", "#d0ccc0"],
    [None, "#131118", "#28243c", "#403a5a", "#5c567a", "#847ea0", "#3c3420", "#645834", "#8c7c4c", "#b4a474", "#80868a", "#6c6a62", "#a8a498", "#d0ccc0", "#1c1a18", "#d0ccc0"],
    [None, "#101315", "#23292c", "#3a4346", "#566266", "#7e8c8e", "#343a3a", "#5a6260", "#808a86", "#acb4ae", "#80868a", "#6c6a62", "#a8a498", "#d0ccc0", "#1c1a18", "#d0ccc0"],
]
