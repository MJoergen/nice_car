"""What stands beside the road: pictures drawn at any size, in flat colors with no
dither, as a pattern does not hold when the hardware scales it.

picture(kind, pixels) draws a kind at some pixels to a metre, as numbers of COLORS
from 1, and 0 where it is clear. The middle of its bottom row stands on the ground.
"""
import math
import random

import numpy as np
from PIL import Image, ImageDraw

COLORS = [
    (22, 54, 30), (34, 84, 40), (52, 116, 48), (88, 152, 60), (128, 184, 78),   # a tree, from the dark up
    (20, 58, 46), (36, 90, 62), (62, 126, 82),                                  # a pine
    (64, 44, 30), (108, 76, 50),                                                # wood
    (240, 240, 240), (208, 32, 32), (32, 72, 176), (40, 40, 48), (132, 136, 148),
]
LEAF, PINE, WOOD = 1, 6, 9
WHITE, RED, BLUE, DARK, METAL = 11, 12, 13, 14, 15
# The width and the height of each kind in metres, and the pixels to a metre of its
# pictures, from the largest. A tree is 8 tiles, and all but the largest are one.
KINDS = {
    "tree": ((5.0, 6.0), (16, 5.3, 2)),
    "pine": ((3.6, 7.0), (13.6, 4.5, 1.8)),
    "post": ((0.24, 1.0), (32, 10, 4)),
    "sign": ((3.0, 3.2), (20, 9.9, 3.5)),
    "chevron": ((1.8, 1.7), (17.7, 6, 2.5)),
}
MIRROR = {"tree", "pine", "chevron"}   # what is turned over at the right of the road
FINE = 12                              # the parts of a pixel, each way, that are drawn
FONT = {"N": "10001 11001 10101 10011 10001", "I": "111 010 010 010 111", "C": "0111 1000 1000 1000 0111",
        "E": "1111 1000 1110 1000 1111", "3": "1110 0001 0110 0001 1110", "2": "1110 0001 0110 1000 1111"}


class Pen:
    """Draws in metres, from the middle of the bottom, y up."""
    def __init__(self, size, pixels):
        self.k = pixels * FINE
        self.w, self.h = 2 * math.ceil(size[0] * pixels / 2), math.ceil(size[1] * pixels)
        self.image = Image.new("L", (self.w * FINE, self.h * FINE))
        self.d = ImageDraw.Draw(self.image)

    def at(self, x, y):
        return self.w * FINE / 2 + x * self.k, self.h * FINE - y * self.k

    def disc(self, x, y, r, c):
        u, v = self.at(x, y)
        r *= self.k
        self.d.ellipse([u - r, v - r, u + r, v + r], fill=c)

    def shape(self, points, c):
        self.d.polygon([self.at(*p) for p in points], fill=c)

    def box(self, x0, y0, x1, y1, c):
        self.shape([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], c)

    def pixels(self):
        """Each pixel gets the color that most of it has."""
        a = np.array(self.image).reshape(self.h, FINE, self.w, FINE)
        parts = np.stack([(a == c).sum((1, 3)) for c in range(len(COLORS) + 1)])
        return np.where(parts[0] * 2 > FINE * FINE, 0, parts[1:].argmax(0) + 1)


def tree(p):
    p.box(-0.22, 0, 0.22, 2.2, WOOD)
    p.box(-0.22, 0, -0.02, 2.2, WOOD + 1)
    r = random.Random(7)
    blobs = [(0, 3.9, 1.7), (-1.3, 3.2, 1.15), (1.35, 3.1, 1.1), (-0.8, 4.7, 1.05), (0.9, 4.6, 1.1), (0, 5.0, 0.95)]
    blobs += [(1.9 * math.cos(t), 3.7 + 1.5 * math.sin(t), r.uniform(0.45, 0.65))
              for t in (i * math.tau / 11 + r.uniform(-0.2, 0.2) for i in range(11))]
    # The light comes from the upper left: each layer is smaller and further there.
    for layer, (part, move) in enumerate(((1, 0), (0.86, 0.10), (0.62, 0.24), (0.36, 0.36))):
        for x, y, size in blobs:
            p.disc(x - move * size, y + move * size, part * size, LEAF + layer)
    for _ in range(26):
        t, d = r.uniform(0, math.tau), r.uniform(0, 1.7)
        x, y = d * math.cos(t), 3.8 + d * math.sin(t)
        light = y - x - 3.8 > 0
        p.disc(x, y, r.uniform(0.10, 0.19), LEAF + (4 if light else 1))


def pine(p):
    p.box(-0.16, 0, 0.16, 1.2, WOOD)
    p.box(-0.16, 0, -0.02, 1.2, WOOD + 1)
    for bottom, top, half in ((0.8, 3.4, 1.8), (2.2, 4.7, 1.45), (3.6, 5.9, 1.1), (4.9, 7.0, 0.72)):
        n = 5                                   # the teeth of its lower edge
        edge = [(-half + 2 * half * i / (2 * n), bottom + (0.28 if i % 2 else 0)) for i in range(2 * n + 1)]
        p.shape([(0, top)] + edge, PINE + 1)
        p.shape([(0, top)] + [(x, y) for x, y in edge if x >= 0.2 * half] + [(0.1 * half, bottom + 0.3)], PINE)
        p.shape([(0, top), (-half * 0.78, bottom + 0.45), (-half * 0.3, bottom + 0.7)], PINE + 2)


def post(p):
    p.box(-0.12, 0, 0.12, 1.0, WHITE)
    p.box(-0.12, 0.58, 0.12, 0.82, RED)
    p.box(0.06, 0, 0.12, 1.0, METAL)
    p.box(-0.12, 0, 0.12, 0.10, DARK)


def write(p, words, x, y, high, c):
    cell = high / 5
    wide = sum(len(FONT[g].split()[0]) + 1 for g in words if g != " ") - 1 + 2 * words.count(" ")
    x -= wide * cell / 2
    for g in words:
        if g == " ":
            x += 2 * cell
            continue
        rows = FONT[g].split()
        for j, row in enumerate(rows):
            for i, bit in enumerate(row):
                if bit == "1":
                    p.box(x + i * cell, y + (4 - j) * cell, x + (i + 1) * cell, y + (5 - j) * cell, c)
        x += (len(rows[0]) + 1) * cell


def sign(p):
    for s in (-1, 1):
        p.box(s * 1.0 - 0.08, 0, s * 1.0 + 0.08, 1.6, METAL)
    p.box(-1.5, 1.4, 1.5, 3.2, WHITE)
    p.box(-1.4, 1.5, 1.4, 3.1, BLUE)
    write(p, "NICE", 0, 2.4, 0.5, WHITE)
    write(p, "32", 0, 1.7, 0.5, WHITE)


def chevron(p):
    """It points to the right, for the left side of a bend to the right."""
    for s in (-1, 1):
        p.box(s * 0.6 - 0.07, 0, s * 0.6 + 0.07, 0.6, METAL)
    p.box(-0.9, 0.5, 0.9, 1.7, RED)
    for x in (-0.62, 0.12):
        p.shape([(x - 0.12, 0.5), (x + 0.20, 0.5), (x + 0.62, 1.1), (x + 0.20, 1.7), (x - 0.12, 1.7), (x + 0.30, 1.1)], WHITE)


def picture(kind, pixels):
    p = Pen(KINDS[kind][0], pixels)
    globals()[kind](p)
    return p.pixels()
