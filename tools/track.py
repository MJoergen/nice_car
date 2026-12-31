#!/usr/bin/env python3
"""Builds a track's tables for the game from its description, and a map of it.

    python3 track.py TRACK.txt [--header FILE.h] [--map FILE.png]

A description has a piece of the road on each line, and # starts a comment:

    straight LENGTH [climb METRES]
    left DEGREES over LENGTH [climb METRES]
    right DEGREES over LENGTH [climb METRES]

LENGTH is in metres. Two straights have the length "auto", and the tool finds
the two lengths with which the circuit ends where it starts. Without them the
lengths have to do so themselves. A bend turns gently at its ends, and a climb
is level at its ends.

It fails, with status 1, if the circuit does not end where it starts, in place,
in heading, and in height, if the road crosses itself or comes too close to
itself, and if a bend is too tight for the game.
"""
import argparse
import math
import sys

SEG = 4            # metres of a segment, as in src/track.h
HALF = 5.6         # half the width of the road, in metres
MOST = 1024        # the most segments
REST = 12.0        # metres that the rounding to segments may leave open
APART = 60.0       # metres between the middles of two parts of the road
TIGHT = 40.0       # the least radius, more than the car can be from the road


class Bad(Exception):
    pass


def parse(text):
    """The pieces: [length or None for auto, degrees to the right, climb]."""
    pieces = []
    for number, line in enumerate(text.splitlines(), 1):
        words = line.split("#")[0].split()
        if not words:
            continue
        try:
            climb = 0.0
            if len(words) >= 2 and words[-2] == "climb":
                climb, words = float(words[-1]), words[:-2]
            if words[0] == "straight" and len(words) == 2:
                length, turn = words[1], 0.0
            elif words[0] in ("left", "right") and len(words) == 4 and words[2] == "over":
                length, turn = words[3], float(words[1]) * (1 if words[0] == "right" else -1)
            else:
                raise ValueError
            if length == "auto" and turn:
                raise ValueError
            length = None if length == "auto" else float(length)
            if length is not None and length < SEG:
                raise ValueError
        except ValueError:
            raise Bad(f"line {number}: not a piece of a road: {line.strip()}") from None
        pieces.append([length, turn, climb])
    if not pieces:
        raise Bad("no pieces")
    return pieces


def turns(count, degrees):
    """The turn of each segment, in radians, with a ramp at both ends."""
    ramp = max(1, count // 4)
    w = [min(i + 1, count - i, ramp) for i in range(count)]
    return [math.radians(degrees) * x / sum(w) for x in w]


def walk(pieces):
    """The turn and the height of each segment, and where the last one ends."""
    turn, height, h = [], [], 0.0
    for length, degrees, climb in pieces:
        n = max(1, round(length / SEG))
        turn += turns(n, degrees)
        for i in range(n):
            t = i / n
            height.append(h + climb * t * t * (3 - 2 * t))
        h += climb
    return turn, height, h


def places(turn):
    """The start of each segment and the end of the last, and the headings.
    A heading is clockwise from y. A segment turns first, by half its turn."""
    x = y = a = 0.0
    points, headings = [(0.0, 0.0)], []
    for t in turn:
        a += t / 2
        headings.append(a)
        x, y = x + SEG * math.sin(a), y + SEG * math.cos(a)
        points.append((x, y))
        a += t / 2
    return points, headings


def solve(pieces):
    """Sets the two auto lengths so that the end of the circuit is its start."""
    auto = [i for i, p in enumerate(pieces) if p[0] is None]
    if not auto:
        return
    if len(auto) != 2:
        raise Bad(f"{len(auto)} straights are auto, and it takes two or none")
    for i in auto:
        pieces[i][0] = 400.0
    points, _ = places(walk(pieces)[0])
    (ex, ey), way = points[-1], []
    for i in auto:
        a = math.radians(sum(p[1] for p in pieces[:i]))
        way.append((math.sin(a), math.cos(a)))
    (ax, ay), (bx, by) = way
    det = ax * by - ay * bx
    if abs(det) < 0.1:
        raise Bad("the two auto straights are parallel")
    for i, d in zip(auto, ((-ex * by + ey * bx) / det, (-ax * ey + ay * ex) / det)):
        pieces[i][0] += d
        if pieces[i][0] < SEG:
            raise Bad(f"the auto straight of piece {i + 1} would be {pieces[i][0]:.0f} m long")


def build(text):
    """The segments: a list of (x, y, height, heading), each at its start."""
    pieces = parse(text)
    degrees = sum(p[1] for p in pieces)
    if abs(abs(degrees) - 360) > 1e-6:
        raise Bad(f"the bends add up to {degrees:g} degrees, and not to 360 either way")
    climb = sum(p[2] for p in pieces)
    if abs(climb) > 1e-6:
        raise Bad(f"the circuit ends {climb:g} m above its start")
    solve(pieces)
    # The stripes take 4 segments, so the straight of the most length gives
    # or takes some to make a multiple of 4.
    count = sum(max(1, round(p[0] / SEG)) for p in pieces)
    longest = max((p for p in pieces if not p[1]), key=lambda p: p[0], default=pieces[0])
    longest[0] = SEG * (round(longest[0] / SEG) + (count + 2) // 4 * 4 - count)
    turn, height, _ = walk(pieces)
    n = len(turn)
    if n > MOST:
        raise Bad(f"{n} segments, and the most is {MOST}")
    for i, t in enumerate(turn):
        if abs(t) > SEG / TIGHT:
            raise Bad(f"the bend at {i * SEG} m has a radius of {SEG / abs(t):.0f} m, "
                      f"and the least is {TIGHT:.0f}")
    points, _ = places(turn)
    ex, ey = points[-1]
    if math.hypot(ex, ey) > REST:
        raise Bad(f"the circuit ends {math.hypot(ex, ey):.0f} m from its start")
    # What the rounding left is spread over all of the segments.
    points = [(x - ex * i / n, y - ey * i / n) for i, (x, y) in enumerate(points)]
    points[n] = points[0]
    near = 2 * int(APART / SEG)
    for i in range(n):
        for j in range(i + near, min(n, n + i - near)):
            if math.dist(points[i], points[j]) < APART:
                raise Bad(f"the road crosses itself, or nearly: {i * SEG} m and {j * SEG} m "
                          f"are {math.dist(points[i], points[j]):.0f} m apart")
    out = []
    for i in range(n):
        (x, y), (u, v) = points[i], points[i + 1]
        out.append((x, y, height[i], math.atan2(u - x, v - y)))
    return out


def header(name, segments):
    q = lambda v: round(v * 65536)
    low = min(s[2] for s in segments)
    lines = [f"// Written by tools/track.py from {name}.", "",
             f"#define TRACK_COUNT {len(segments)}",
             "static const Segment track_segments[TRACK_COUNT] = {"]
    for i, (x, y, h, a) in enumerate(segments):
        b = segments[(i + 1) % len(segments)][3]
        turn = (b - a + math.pi) % (2 * math.pi) - math.pi
        lines.append(f"    {{ {q(x)}, {q(y)}, {q(h - low)}, {round(a / math.tau * 2**32) % 2**32}u, "
                     f"{q(math.sin(a))}, {q(math.cos(a))}, {q(turn)}, {q(HALF)} }},")
    return "\n".join(lines + ["};", ""])


def draw(path, segments):
    from PIL import Image, ImageDraw
    xs, ys = [s[0] for s in segments], [s[1] for s in segments]
    k = 900 / max(max(xs) - min(xs), max(ys) - min(ys))
    at = lambda s: (30 + (s[0] - min(xs)) * k, 30 + (max(ys) - s[1]) * k)
    size = (int(60 + (max(xs) - min(xs)) * k), int(60 + (max(ys) - min(ys)) * k))
    im = Image.new("RGB", size, (60, 120, 50))
    d = ImageDraw.Draw(im)
    top = max(s[2] for s in segments)
    low = min(s[2] for s in segments)
    for i, s in enumerate(segments):
        c = int(90 + 165 * (s[2] - low) / max(top - low, 1))   # brighter is higher
        d.line([at(s), at(segments[(i + 1) % len(segments)])], fill=(c, c, c), width=max(2, int(11 * k)))
        if i % 25 == 0:
            d.text((at(s)[0] + 8, at(s)[1] - 5), str(i * SEG), fill=(255, 230, 90))
    d.ellipse([at(segments[0])[0] - 6, at(segments[0])[1] - 6, at(segments[0])[0] + 6,
               at(segments[0])[1] + 6], fill=(230, 40, 30))
    im.save(path)


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("track")
    p.add_argument("--header")
    p.add_argument("--map")
    o = p.parse_args()
    try:
        with open(o.track, encoding="utf-8") as f:
            segments = build(f.read())
    except Bad as e:
        sys.exit(f"{o.track}: {e}")
    if o.header:
        with open(o.header, "w", encoding="utf-8") as f:
            f.write(header(o.track, segments))
    if o.map:
        draw(o.map, segments)
    hs = [s[2] for s in segments]
    print(f"{o.track}: {len(segments) * SEG} m, {len(segments)} segments, "
          f"{max(hs) - min(hs):.0f} m from its lowest to its highest")


if __name__ == "__main__":
    main()
