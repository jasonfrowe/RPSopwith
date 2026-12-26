"""Drawing in palette indices: shapes at many times the size, then for each pixel the index that covers the most of it."""
import math

import numpy as np
from PIL import Image, ImageDraw

SS = 8


class Pic:
    """Coordinates are pixels from the middle, y up, before turning by angle (degrees, to the left)"""

    def __init__(self, w, h, angle=0.0, origin=(0.0, 0.0), flip=False):
        self.w, self.h = w, h
        self.img = Image.new("L", (w * SS, h * SS), 0)
        self.d = ImageDraw.Draw(self.img)
        self.c, self.s = math.cos(math.radians(angle)), math.sin(math.radians(angle))
        self.o, self.flip = origin, -1 if flip else 1

    def at(self, x, y):
        y *= self.flip
        X, Y = x * self.c - y * self.s, x * self.s + y * self.c
        return ((X + self.o[0] + self.w / 2) * SS, (self.h / 2 - Y - self.o[1]) * SS)

    def light(self, nx, ny):
        """How much a side that faces (nx, ny) faces up, -1 to 1"""
        ny *= self.flip
        return nx * self.s + ny * self.c

    def poly(self, pts, i):
        self.d.polygon([self.at(*p) for p in pts], fill=i)

    def disc(self, x, y, r, i):
        X, Y = self.at(x, y)
        r *= SS
        self.d.ellipse((X - r, Y - r, X + r, Y + r), fill=i)

    def bar(self, x0, y0, x1, y1, t, i):
        """A line t thick"""
        n = math.hypot(x1 - x0, y1 - y0) or 1
        a, b = -(y1 - y0) / n * t / 2, (x1 - x0) / n * t / 2
        self.poly([(x0 + a, y0 + b), (x1 + a, y1 + b), (x1 - a, y1 - b), (x0 - a, y0 - b)], i)

    def done(self, solid=0.42, outline=None, thin=()):
        """An array of indices. A pixel is clear if less than solid of it is covered; thin ones win with less."""
        a = np.asarray(self.img).reshape(self.h, SS, self.w, SS).transpose(0, 2, 1, 3).reshape(self.h, self.w, SS * SS)
        n = np.stack([(a == i).sum(2) for i in range(16)], 2).astype(float) / (SS * SS)
        clear = n[:, :, 0].copy()
        n[:, :, 0] = 0
        for i in thin:
            n[:, :, i] *= 2.2
        out = np.where(1 - clear >= solid, n.argmax(2), 0).astype(np.uint8)
        if outline is not None:
            f = np.pad(out > 0, 1)
            near = f[:-2, 1:-1] | f[2:, 1:-1] | f[1:-1, :-2] | f[1:-1, 2:]
            out[(out == 0) & near] = outline
        return out


class Model:
    """Shapes of a material, each as light as it's told: no outlines, the light does it. ramps: material -> its indices, dark to light.
    Coordinates as in Pic"""

    def __init__(self, w, h, angle=0.0, origin=(0.0, 0.0), flip=False):
        self.mat, self.lum = Pic(w, h, angle, origin, flip), Pic(w, h, angle, origin, flip)

    def light(self, nx, ny):
        """How bright a side that faces (nx, ny) is, the sun being high and a little to the left"""
        a = self.mat
        ny *= a.flip
        x, y = nx * a.c - ny * a.s, nx * a.s + ny * a.c
        return min(1, max(0, .5 + .46 * y - .14 * x))

    def poly(self, pts, m, v=.5):
        self.mat.poly(pts, m)
        self.lum.poly(pts, 1 + round(v * 254))

    def disc(self, x, y, r, m, v=.5):
        self.mat.disc(x, y, r, m)
        self.lum.disc(x, y, r, 1 + round(v * 254))

    def bar(self, x0, y0, x1, y1, t, m, v=.5):
        self.mat.bar(x0, y0, x1, y1, t, m)
        self.lum.bar(x0, y0, x1, y1, t, 1 + round(v * 254))

    def box(self, x0, y0, x1, y1, m, v=.5):
        self.poly([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], m, v)

    def band(self, x0, x1, y0, y1, m, v0, v1, n=6):
        """From (.., y0) as light as v0 to y1's v1"""
        for k in range(n):
            a, b = y0 + (y1 - y0) * k / n, y0 + (y1 - y0) * (k + 1) / n
            self.box(x0, min(a, b), x1, max(a, b), m, v0 + (v1 - v0) * (k + .5) / n)

    def done(self, ramps, solid=.45, thin=(), grain=0.0, seed=1):
        w, h = self.mat.w, self.mat.h
        cut = lambda p: np.asarray(p.img).reshape(h, SS, w, SS).transpose(0, 2, 1, 3).reshape(h, w, SS * SS)
        m, l = cut(self.mat), cut(self.lum).astype(float)
        on = m > 0
        n = on.sum(2)
        lum = np.where(n, l.sum(2) / np.maximum(n, 1), 0) / 255
        lum = lum + (np.random.default_rng(seed).random((h, w)) - .5) * grain
        out = np.zeros((h, w), np.uint8)
        for y in range(h):
            for x in range(w):
                if n[y, x] < solid * SS * SS:
                    continue
                c = np.bincount(m[y, x], minlength=16).astype(float)
                c[0] = 0
                for t in thin:
                    c[t] *= 2.4
                r = ramps[int(c.argmax())]
                out[y, x] = r[min(len(r) - 1, max(0, int(lum[y, x] * len(r))))]
        return out


def pack4(a):
    a = np.asarray(a, np.uint8)
    return ((a[:, 0::2] << 4) | a[:, 1::2]).tobytes()


def rgb555(c):
    """(r, g, b) or #rrggbb as the VGA has it; None is clear"""
    if c is None:
        return 0
    if isinstance(c, str):
        c = tuple(int(c[i:i + 2], 16) for i in (1, 3, 5))
    r, g, b = (min(31, max(0, round(v * 31 / 255))) for v in c)
    return r | g << 6 | b << 11 | 0x20


def show(frames, pal, cols=8, scale=5, back=(120, 170, 220)):
    """A sheet to look at"""
    pal = [back if c is None else tuple(int(c[i:i + 2], 16) for i in (1, 3, 5)) if isinstance(c, str) else c for c in pal]
    pal += [(255, 0, 255)] * (16 - len(pal))
    h, w = max(f.shape[0] for f in frames) + 2, max(f.shape[1] for f in frames) + 2
    rows = (len(frames) + cols - 1) // cols
    out = np.zeros((rows * h, cols * w, 3), np.uint8) + np.array(back, np.uint8)
    lut = np.array(pal, np.uint8)
    for k, f in enumerate(frames):
        y, x = k // cols * h + 1, k % cols * w + 1
        out[y:y + f.shape[0], x:x + f.shape[1]] = lut[f]
    return Image.fromarray(out).resize((cols * w * scale, rows * h * scale), Image.NEAREST)
