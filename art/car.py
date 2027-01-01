"""The player's car: a model of polygons, and its picture from the game's camera.

frame(degrees) draws it turned to the right by some degrees, at the size that
the game shows it. x is to the right, y up, and z ahead, in metres, with the
rear bumper at z = 0.
"""
import math

import numpy as np

# The camera, as in src/render.h and src/game.c
FOCAL = 320.0      # pixels
HEIGHT = 3.1       # metres over the road
BEHIND = 6.1       # metres behind the middle of the car
MIDDLE = 2.2       # the middle of the car, from its rear bumper

# Close together where the car is most of the time: a bend that it holds turns it
# by 6 degrees at most, and a slide by more.
DEGREES = tuple(i / 2 for i in range(21)) + (11, 12, 13, 14, 15, 16, 17, 18, 19, 20.5, 22)
RED, DARK, GLASS, WHITE = (214, 32, 36), (34, 34, 42), (52, 74, 106), (226, 222, 210)
LAMPS_OFF = ((150, 16, 22), (118, 12, 18))
LAMPS_ON = ((255, 84, 60), (255, 40, 30))
# From straight behind and above, as the frames are mirrored for the other side
LIGHT = np.array((0, 1.0, -0.7)) / math.sqrt(1 + 0.49)
SIZE = (320, 264)  # the columns and rows that a frame is drawn in
OX, OY = 160, 130  # the point on the ground under the car's middle


class Frame:
    def __init__(self):
        w, h = SIZE
        self.color = np.zeros((h, w, 3), np.uint8)
        self.solid = np.zeros((h, w), bool)
        self.lamp = np.zeros((h, w), bool)
        self.lamp_kind = np.zeros((h, w), int)
        self.ox, self.oy = OX, OY


def box(x0, x1, y0, y1, z0, z1, c):
    a = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    q = [([(x, y, z) for x, y in a], c) for z in (z0, z1)]
    q += [([(x, y0, z0), (x, y0, z1), (x, y1, z1), (x, y1, z0)], c) for x in (x0, x1)]
    return q + [([(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)], c)]


def plate(x0, x1, y0, y1, z, c):
    return [([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], c)]


def wheel(side, z, r=0.34, out=0.96, wide=0.30):
    n, q = 16, []
    ring = [(z + r * math.cos(t), r + r * math.sin(t)) for t in (i * math.tau / n for i in range(n))]
    for i in range(n):
        (z0, y0), (z1, y1) = ring[i], ring[(i + 1) % n]
        q.append(([(side * out, y0, z0), (side * out, y1, z1), (side * (out - wide), y1, z1),
                   (side * (out - wide), y0, z0)], (30, 30, 36)))
    q.append(([(side * out, y, u) for u, y in ring], (30, 30, 36)))
    hub = [(side * (out + 0.01), r + (y - r) * 0.62, z + (u - z) * 0.62) for u, y in ring]
    return q + [(hub, (188, 192, 202))]


def model():
    """The polygons: corners, and a color, or "lamp0" and "lamp1"."""
    q = []
    # The body: rings along the car of its half width, its bottom, and its top
    rings = [(0.00, 0.88, 0.32, 0.84), (0.30, 0.95, 0.22, 0.92), (1.20, 0.97, 0.18, 0.90),
             (2.30, 0.92, 0.18, 0.82), (3.05, 0.95, 0.18, 0.76), (3.75, 0.92, 0.18, 0.64), (4.30, 0.78, 0.22, 0.48)]

    def ring(z, w, b, t):
        r = [(w * 0.93, b), (w, b + (t - b) * 0.4), (w * 0.99, b + (t - b) * 0.7), (w * 0.88, t), (0, t + 0.03)]
        return [(x, y, z) for x, y in r] + [(-x, y, z) for x, y in r[-2::-1]]

    rs = [ring(*r) for r in rings]
    for a, b in zip(rs, rs[1:]):
        for i in range(8):
            q.append(([a[i], a[i + 1], b[i + 1], b[i]], RED))
    q += [(rs[0], RED), (rs[-1], RED)]
    # The cabin
    def side(s, z, w, y):
        return (s * w, y, z)
    low, high = (0.80, 0.90), (0.58, 1.24)
    back, roof0, roof1, front = 0.55, 1.45, 2.15, 3.10
    q.append(([side(-1, back, *low), side(1, back, *low), side(1, roof0, *high), side(-1, roof0, *high)], GLASS))
    q.append(([side(-1, roof0, *high), side(1, roof0, *high), side(1, roof1, *high), side(-1, roof1, *high)], RED))
    q.append(([side(-1, front, 0.8, 0.8), side(1, front, 0.8, 0.8), side(1, roof1, *high),
               side(-1, roof1, *high)], GLASS))
    for s in (-1, 1):
        q.append(([side(s, back, *low), side(s, roof0, *high), side(s, roof1, *high), side(s, front, 0.8, 0.8)],
                  (40, 56, 82)))
        q.append(([(s * 0.12, 1.25, roof0), (s * 0.28, 1.25, roof0), (s * 0.28, 1.25, roof1),
                   (s * 0.12, 1.25, roof1)], WHITE))
    # The rear: the bumper, the band with the lamps, the plate, the exhausts
    q += plate(-0.82, 0.82, 0.22, 0.44, -0.03, DARK)
    q += plate(-0.86, 0.86, 0.60, 0.79, -0.02, (30, 28, 36))
    q += plate(-0.25, 0.25, 0.46, 0.58, -0.03, WHITE)
    for s in (-1, 1):
        q += plate(s * 0.84, s * 0.56, 0.615, 0.775, -0.04, "lamp0")
        q += plate(s * 0.52, s * 0.34, 0.615, 0.775, -0.04, "lamp1")
        q += plate(s * 0.56, s * 0.38, 0.25, 0.36, -0.05, (170, 172, 184))
        q += box(s * 0.72, s * 0.64, 0.86, 1.06, 0.06, 0.28, DARK)          # the wing's feet
        for z in (0.82, 3.35):
            q += wheel(s, z)
    q += box(-0.96, 0.96, 1.05, 1.11, -0.06, 0.34, RED)
    for s in (-1, 1):
        q += [([(s * 0.12, 1.12, -0.06), (s * 0.28, 1.12, -0.06), (s * 0.28, 1.12, 0.34),
                (s * 0.12, 1.12, 0.34)], WHITE)]
    return q


def corners(points, degrees):
    """The columns, rows, and distances of points, from the middle's place on the ground."""
    a = math.radians(degrees)
    p = np.array(points, float)
    z, x = p[:, 2] - MIDDLE, p[:, 0]
    u = x * math.cos(a) + z * math.sin(a)
    d = z * math.cos(a) - x * math.sin(a) + BEHIND
    return OX + FOCAL * u / d, OY + FOCAL * ((HEIGHT - p[:, 1]) / d - HEIGHT / BEHIND), d, u


def inside(x, y, X, Y):
    """The mask of the triangles of a convex polygon, with its weights."""
    for i in range(1, len(x) - 1):
        t = [0, i, i + 1]
        (x0, x1, x2), (y0, y1, y2) = x[t], y[t]
        det = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
        if abs(det) < 1e-9:
            continue
        a = ((y1 - y2) * (X - x2) + (x2 - x1) * (Y - y2)) / det
        b = ((y2 - y0) * (X - x2) + (x0 - x2) * (Y - y2)) / det
        yield t, a, b, 1 - a - b


def frame(degrees):
    f = Frame()
    w, h = SIZE
    X, Y = np.meshgrid(np.arange(w) + 0.5, np.arange(h) + 0.5)
    depth = np.full((h, w), 1e9)
    # The shadow: every second pixel of the ground under the car, in the dark
    shade = [(-1.0, 0, 0.1), (1.0, 0, 0.1), (1.0, 0, 4.35), (-1.0, 0, 4.35)]
    x, y, _, _ = corners(shade, degrees)
    checks = (np.add.outer(np.arange(h), np.minimum(np.arange(w), w - 1 - np.arange(w))) & 1) == 0
    for _, a, b, g in inside(x, y, X, Y):
        m = (a >= 0) & (b >= 0) & (g >= 0) & checks
        f.color[m], f.solid[m] = (24, 24, 30), True
    for points, c in model():
        x, y, d, u = corners(points, degrees)
        lamp = isinstance(c, str)
        # The light, in the car's own coordinates turned with it
        p = np.stack([u, np.array(points, float)[:, 1], d], 1)
        n = np.zeros(3)
        for i in range(1, len(p) - 1):
            n += np.cross(p[i] - p[0], p[i + 1] - p[0])
        if np.linalg.norm(n) < 1e-9:
            continue
        n /= np.linalg.norm(n)
        if n @ (p.mean(0) - np.array((0, HEIGHT, 0))) > 0:
            n = -n
        k = 0.45 + 0.63 * max(0, n @ LIGHT) + 0.12 * max(0, n[1])
        col = (0, 0, 0) if lamp else tuple(min(255, int(v * k)) for v in c)
        for t, a, b, g in inside(x, y, X, Y):
            z = 1 / (a / d[t[0]] + b / d[t[1]] + g / d[t[2]] + 1e-12)
            m = (a >= -1e-6) & (b >= -1e-6) & (g >= -1e-6) & (z < depth)
            depth[m], f.color[m], f.solid[m], f.lamp[m] = z[m], col, True, lamp
            if lamp:
                f.lamp_kind[m] = int(c[-1])
    if degrees == 0:  # the same on both sides to the pixel, so half of the images do
        for a in (f.color, f.solid, f.lamp, f.lamp_kind):
            a[:, w // 2:] = a[:, w // 2 - 1::-1]
    return f
