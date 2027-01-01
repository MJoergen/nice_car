#!/usr/bin/env python3
"""Tests tools/track.py on circuits that close, and on those that do not."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
import track  # noqa: E402

OVAL = "straight 200\nright 180 over 300\ncheckpoint\nstraight 200\ncheckpoint\nright 180 over 300\n"
# Its way back swings to the left, over the road that it came on, and back
CROSSING = """straight auto\nright 90 over 140\nstraight 200\nright 90 over 140\nstraight 200
right 90 over 140\nstraight 500\nleft 90 over 140\nstraight 100\nleft 90 over 140\nstraight 500
right 90 over 140\nstraight 200\nright 90 over 140\nstraight auto\nright 90 over 140\n"""
BAD = {
    "does not end where it starts": (OVAL.replace("straight 200", "straight 300", 1), "from its start"),
    "does not come around": (OVAL.replace("180", "170", 1), "add up"),
    "ends above its start": (OVAL.replace("straight 200", "straight 200 climb 5", 1), "above its start"),
    "crosses itself": (CROSSING, "crosses itself"),
    "has a bend too tight": (OVAL.replace("300", "100"), "radius"),
    "has one auto straight": (OVAL.replace("200", "auto", 1), "auto"),
    "has parallel auto straights": (OVAL.replace("200", "auto"), "parallel"),
    "has a line that is no piece": ("straight on\n", "line 1"),
    "has one checkpoint": (OVAL.replace("checkpoint\n", "", 1), "checkpoints"),
    "has a checkpoint at its start": ("straight 200\ncheckpoint\n" + OVAL[13:], "none at its start"),
    "has a tree on the road": (OVAL + "tree left 5\n", "from the middle"),
    "has a tree out of reach": (OVAL + "tree left 30\n", "from the middle"),
    "has a forest": (OVAL + "tree both 9 every 4\n", "in view"),
    "has a thing that is none": (OVAL + "house left 9\n", "line 7"),
    "has a thing without its place": (OVAL + "tree left\n", "line 7"),
    "is empty": ("# nothing\n", "no pieces"),
}


def main():
    failed = 0

    def check(ok, what):
        nonlocal failed
        failed += not ok
        print("PASS" if ok else "FAIL", what)

    with open(os.path.join(HERE, "..", "tracks", "first.txt"), encoding="utf-8") as f:
        first = f.read()
    for name, text in (("an oval", OVAL), ("its mirror image", OVAL.replace("right", "left")),
                       ("tracks/first.txt", first)):
        s = track.build(text)
        n = len(s)
        steps = [math.dist(s[i][:2], s[(i + 1) % n][:2]) for i in range(n)]
        check(n % 4 == 0 and max(abs(d - track.SEG) for d in steps) < 0.1,
              f"{name} closes, with all of its segments {track.SEG} m long")
        climbs = [abs(s[(i + 1) % n][2] - s[i][2]) for i in range(n)]
        check(max(climbs) < 0.2 * track.SEG, f"{name} has no step in its height")
    # The first straight gets 2 segments more, for a multiple of 4.
    _, things, checks = track.circuit(OVAL + "tree left 9 every 50 from 10\npost right 8\n")
    got = [(s * track.SEG + a, c, k) for s, a, c, k in things]
    check(got == [(708, 8, "post")] + [(x, -9, "tree") for x in range(718, 1008, 50)],
          "things stand where the description says")
    check(checks == [52, 52 + 75], f"the checkpoints are at the starts of their pieces: {checks}")
    for name, (text, says) in BAD.items():
        try:
            track.build(text)
            check(False, f"a track that {name} is refused")
        except track.Bad as e:
            check(says in str(e), f"a track that {name} is refused: {e}")
    sys.exit(failed != 0)


main()
