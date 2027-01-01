#!/usr/bin/env python3
"""Turns a recorded drive (tests/drive.keys) into what plays it.

    python3 drive.py header DRIVE.keys > drive.h       for tests/replay.c
    python3 drive.py keys DRIVE.keys START STEPS > FILE
                                                       for niceemu --keys

A line of a drive is a number of steps and the keys that are held in them: L
left, R right, G gas, B brake, H handbrake, or - for none. The file for niceemu has
STEPS steps from START on. They begin at frame 61, as the game built with
REPORT does, and Esc is held at their end.
"""
import sys

KEYS = {"L": ("LEFT", 1), "R": ("RIGHT", 2), "G": ("UP", 4), "B": ("DOWN", 8),
        "H": ("SPACE", 16)}
FIRST = 61


def main():
    with open(sys.argv[2], encoding="utf-8") as f:
        runs = [line.split() for line in f if line.split("#")[0].strip()]
    runs = [(int(n), set(k) - {"-"}) for n, k in runs]
    if sys.argv[1] == "header":
        print("// Written by tools/drive.py.\n")
        print(f"#define DRIVE_STEPS {sum(n for n, _ in runs)}\n#define DRIVE_RUNS {len(runs)}")
        print("static const int16_t drive_runs[DRIVE_RUNS][2] = {")
        for n, k in runs:
            print(f"    {{ {n}, {sum(KEYS[c][1] for c in k)} }},")
        print("};")
        return
    start, count = int(sys.argv[3]), int(sys.argv[4])
    each = [k for n, k in runs for _ in range(n)][start:start + count]
    held = set()
    for at, k in enumerate(each + [set()]):
        for c in sorted(held - k):
            print(FIRST + at, KEYS[c][0], "up")
        for c in sorted(k - held):
            print(FIRST + at, KEYS[c][0], "down")
        held = k
    print(FIRST + len(each), "ESC", "down")


main()
