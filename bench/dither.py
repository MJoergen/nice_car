#!/usr/bin/env python3
"""Writes dither.h: the 16 colors of the prototype of true 3D at 640 by 512
pixels, and the entry of the texture port's dither table (doc/TEXTURE_PORT.md)
for each of the 256 colors of poly.c. An entry is the pair of the 16 colors,
and the share of the second, that come closest to the color, with a cost for
a pair that is far apart, as it shows as a pattern.

    python3 dither.py poly.c > dither.h
"""
import re
import sys

COLORS = [0x181818, 0x2258BC, 0x78A0D0, 0xB8D0E8, 0x246A22, 0x3C9636, 0x505054, 0x707074,
          0xA0A09C, 0xF0F0F0, 0x981418, 0xE03030, 0x9C5038, 0xC8B8A0, 0x304058, 0xE8D880]
WEIGHTS = (0.3, 0.59, 0.11)
FAR = 0.04


def rgb(c):
    return (c >> 16, c >> 8 & 255, c & 255)


def distance(a, b):
    return sum(w * (x - y) ** 2 for w, x, y in zip(WEIGHTS, a, b))


def entry(color):
    best = None
    for a in range(16):
        for b in range(a, 16):
            p, q = rgb(COLORS[a]), rgb(COLORS[b])
            for k in range(0, 16 if a != b else 1):
                m = [x + (y - x) * k / 16 for x, y in zip(p, q)]
                cost = distance(m, color) + (FAR * distance(p, q) if k else 0)
                if best is None or cost < best[0]:
                    best = (cost, k << 8 | b << 4 | a)
    return best[1]


def main():
    text = open(sys.argv[1]).read()
    names = re.search(r"base_colors\[BASES\] = \{(.*?)\};", text, re.S).group(1)
    base = [int(x, 16) for x in re.findall(r"0x([0-9A-F]{6})", names)]
    haze = int(re.search(r"#define HAZE_COLOR 0x([0-9A-F]{6})", text).group(1), 16)
    assert len(base) == 32
    table = []
    for i in range(256):
        a, h = rgb(base[i & 31]), rgb(haze)
        table.append(entry([x + (y - x) * (i >> 5) / 7 for x, y in zip(a, h)]))
    print("// Written by dither.py.\n\nstatic const uint32_t dither_colors[16] = {")
    for i in range(0, 16, 8):
        print("    " + " ".join(f"0x{c:06X}," for c in COLORS[i:i + 8]))
    print("};\nstatic const uint16_t dither_table[256] = {")
    for i in range(0, 256, 12):
        print("    " + " ".join(f"0x{e:03X}," for e in table[i:i + 12]))
    print("};")


main()
