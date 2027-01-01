#!/usr/bin/env python3
"""Writes the constant tables of the game as C.

    python3 tables.py math > tables_math.h    the sine and the tire
    python3 tables.py ink > tables_ink.h      the colors
    python3 tables.py glyphs > glyphs.h       the digits and the letters
    python3 tables.py gauges > gauges.h       the round parts of the HUD

An ink is a color of the picture as the renderer names it: one of 32 at one of
8 levels of haze. The table turns it into the 4 words of 8 pixels, for the rows
y mod 4, that show it with the 16 colors of the palette, dithered.
"""
import math
import sys

PALETTE = [
    0x2058B0, 0x4078C0, 0x6898D0, 0x90B8E0,   # the sky from the top down; the mask of
    0xB8D8F0, 0x586890, 0xF0F0F0, 0x202028,   # a crest needs 0 in the sky alone; haze, rock, white, dark
    0x3C9636, 0x2C7E2C, 0x68686C, 0x5C5C60,   # grass and road, light and dark
    0xD02020, 0xFFD640, 0x8A8450, 0x9098B0,   # red, yellow, verge, and far rock
]
HAZE = 4
INKS = ["GRASS0", "GRASS1", "ROAD0", "ROAD1", "EDGE0", "EDGE1", "VERGE0", "VERGE1", "LINE"]
INK_COLORS = [0x3C9636, 0x2C7E2C, 0x68686C, 0x5C5C60, 0xF0F0F0, 0xD02020, 0x8A8450, 0x7C7648, 0xF0F0F0]
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
GLYPHS = {
    "0": "01110 10001 10011 10101 11001 10001 01110", "1": "00100 01100 00100 00100 00100 00100 01110",
    "2": "01110 10001 00001 00110 01000 10000 11111", "3": "11110 00001 00001 01110 00001 00001 11110",
    "4": "00010 00110 01010 10010 11111 00010 00010", "5": "11111 10000 11110 00001 00001 10001 01110",
    "6": "01110 10000 10000 11110 10001 10001 01110", "7": "11111 00001 00010 00100 01000 01000 01000",
    "8": "01110 10001 10001 01110 10001 10001 01110", "9": "01110 10001 10001 01111 00001 00001 01110",
    ":": "00000 00100 00100 00000 00100 00100 00000", ".": "00000 00000 00000 00000 00000 00110 00110",
    "/": "00001 00001 00010 00100 01000 10000 10000", "A": "01110 10001 10001 11111 10001 10001 10001",
    "B": "11110 10001 10001 11110 10001 10001 11110", "E": "11111 10000 10000 11110 10000 10000 11111",
    "H": "10001 10001 10001 11111 10001 10001 10001", "K": "10001 10010 10100 11000 10100 10010 10001",
    "L": "10000 10000 10000 10000 10000 10000 11111", "M": "10001 11011 10101 10101 10001 10001 10001",
    "N": "10001 11001 11001 10101 10011 10011 10001", "-": "00000 00000 00000 01110 00000 00000 00000",
    "R": "11110 10001 10001 11110 10100 10010 10001",
    "P": "11110 10001 10001 11110 10000 10000 10000", "S": "01111 10000 10000 01110 00001 00001 11110",
    "T": "11111 00100 00100 00100 00100 00100 00100",
}
WHITE, DARK = 6, 7


def rgb(c):
    return c >> 16, c >> 8 & 255, c & 255


def distance(a, b):
    return sum(w * (x - y) ** 2 for w, x, y in zip((0.3, 0.59, 0.11), a, b))


def pair(color):
    """The two colors, and the 16ths of the second, that come closest. A pair
    that is far apart costs more, as it shows as a pattern."""
    best = None
    for a in range(16):
        for b in range(a, 16):
            p, q = rgb(PALETTE[a]), rgb(PALETTE[b])
            for k in range(16 if a != b else 1):
                m = [x + (y - x) * k / 16 for x, y in zip(p, q)]
                cost = distance(m, color) + (0.04 * distance(p, q) if k else 0)
                if best is None or cost < best[0]:
                    best = cost, a, b, k
    return best[1:]


def words(a, b, k):
    return [sum((b if BAYER[y][x % 4] < k else a) << 4 * x for x in range(8)) for y in range(4)]


def table(kind, name, values, form, row):
    print(f"static const {kind} {name} = {{")
    for i in range(0, len(values), row):
        print("    " + " ".join(form(v) + "," for v in values[i:i + row]))
    print("};")


def write_math():
    print("// Written by tools/tables.py.\n")
    print("// The sine of n / 1024 of a turn, in 16.16")
    table("int32_t", "sine_table[1025]", [round(65536 * math.sin(i * math.tau / 1024)) for i in range(1025)], str, 12)
    # A curve like Pacejka's: its peak is at 0.13 rad, 7.5 degrees, and it
    # keeps 0.80 of it in a full slide.
    peak = 0.13
    def grip(a):
        s = a / peak
        rise = math.sin(math.pi / 2 * min(s, 1))
        return rise if s <= 1 else 0.80 + 0.20 * math.exp(-((s - 1) / 1.6) ** 2)
    print("\n// The sideways force of a tire, as a part of its most, in 16.16, for each\n"
          "// 1/64 rad of its slip angle up to 1 rad")
    table("int32_t", "tire_table[65]", [round(65536 * grip(i / 64)) for i in range(65)], str, 12)


def write_ink():
    print("// Written by tools/tables.py.\n")
    print("enum { " + ", ".join(f"INK_{n}" for n in INKS) + ", INK_BASES };")
    print(f"enum {{ COLOR_HAZE = {HAZE}, COLOR_ROCK, COLOR_WHITE, COLOR_DARK, COLOR_YELLOW = 13, COLOR_FAR = 15 }};\n")
    hx = "0x{:06X}".format
    table("uint32_t", "picture_palette[16]", PALETTE, hx, 8)
    inks = []
    for i in range(256):
        base, level = i & 31, i >> 5
        c = rgb(INK_COLORS[base]) if base < len(INKS) else (0, 0, 0)
        m = [x + (y - x) * level / 8 for x, y in zip(c, rgb(PALETTE[HAZE]))]
        inks += words(*pair(m)) if base < len(INKS) else [0] * 4
    print("\n// The 4 words of ink n + 32 * level are at 4 times it")
    table("uint32_t", "ink_table[1024]", inks, "0x{:08X}".format, 8)
    sky = []
    for i in range(65):                       # from the horizon up
        k = 64 - i
        sky += words(min(k // 16, 3), min(k // 16, 3) + 1, k - 16 * min(k // 16, 3))
    print("\n// The sky: 4 words for each of 65 steps, from the horizon up")
    table("uint32_t", "sky_table[260]", sky, "0x{:08X}".format, 8)


def write_glyphs():
    print("// Written by tools/tables.py.\n")
    print("// The glyphs, 16 by 24 pixels: for each row the 2 words of the pixels, and\n"
          "// then the 2 of the bits that they cover. White is 6 and the shadow 7.")
    print("static const char glyph_names[] = \"" + "".join(GLYPHS) + "\";")
    out = []
    for g in GLYPHS.values():
        rows = g.split()
        on = {(3 * c + i, 3 * r + 1 + j) for r in range(7) for c in range(5)
              if rows[r][c] == "1" for i in range(3) for j in range(3)}
        shadow = {(x + 1, y + 1) for x, y in on} - on
        for y in range(24):
            v = sum((WHITE if (x, y) in on else DARK if (x, y) in shadow else 0) << 4 * x for x in range(16))
            m = sum(15 << 4 * x for x in range(16) if (x, y) in on | shadow)
            out += [v & 0xFFFFFFFF, v >> 32, m & 0xFFFFFFFF, m >> 32]
    table("uint32_t", f"glyph_table[{len(out)}]", out, "0x{:08X}".format, 8)


def stencil(pixels):
    """The words of a picture that pixels are in, as (the word from the top left
    corner, the bits), by their places."""
    found = {}
    for x, y in pixels:
        at = y * 80 + x // 8
        found[at] = found.get(at, 0) | 15 << 4 * (x % 8)
    return sorted(found.items())


def write_gauges():
    print("// Written by tools/tables.py.\n")
    parts, size, outer, inner, middle = 24, 128, 58, 48, 63.5
    words, starts = [], [0]
    rings = [[] for _ in range(parts)]
    for y in range(size):
        for x in range(size):
            u, v = x - middle, middle - y
            # Clockwise from the lower left, three quarters of a turn
            a = (math.degrees(math.atan2(u, v)) + 135) % 360 / 270 * parts
            if inner <= math.hypot(u, v) < outer and a < parts and 0.1 <= a % 1 < 0.9:
                rings[int(a)].append((x, y))
    for r in rings:
        words += stencil(r)
        starts.append(len(words))
    print(f"// The dial of the revolutions, {size} by {size} pixels, in {parts} parts: the words of each\n"
          f"// from the dial's top left corner, and their bits")
    print(f"#define DIAL_PARTS {parts}")
    table("uint16_t", f"dial_starts[{parts + 1}]", starts, str, 13)
    table("uint16_t", f"dial_at[{len(words)}]", [w[0] for w in words], str, 16)
    table("uint32_t", f"dial_mask[{len(words)}]", [w[1] for w in words], "0x{:08X}".format, 8)
    half = 32
    ring = stencil((x, y) for y in range(2 * half) for x in range(2 * half)
                   if 29.5 <= math.hypot(x - half + 0.5, y - half + 0.5) < 31.8)
    print(f"\n// The ring of the compass in the same way, and the pixels from its corner to its middle")
    print(f"#define RING_MIDDLE {half}\n#define RING_WORDS {len(ring)}")
    table("uint16_t", "ring_at[RING_WORDS]", [w[0] for w in ring], str, 16)
    table("uint32_t", "ring_mask[RING_WORDS]", [w[1] for w in ring], "0x{:08X}".format, 8)
    disc = stencil((x, y) for y in range(2 * half) for x in range(2 * half)
                   if math.hypot(x - half + 0.5, y - half + 0.5) < 29.5)
    print(f"// What is inside the ring\n#define DISC_WORDS {len(disc)}")
    table("uint16_t", "disc_at[DISC_WORDS]", [w[0] for w in disc], str, 16)
    table("uint32_t", "disc_mask[DISC_WORDS]", [w[1] for w in disc], "0x{:08X}".format, 8)
    west = "10001 10001 10001 10101 10101 11011 10001"
    print("\n// The letters of its dial, N, E, S, and W: 7 rows of 5 bits for each, the leftmost in bit 4")
    table("uint8_t", "compass_letters[28]",
          [int(r, 2) for g in (GLYPHS["N"], GLYPHS["E"], GLYPHS["S"], west) for r in g.split()], str, 7)


{"gauges": write_gauges, "math": write_math, "ink": write_ink, "glyphs": write_glyphs}[sys.argv[1]]()
