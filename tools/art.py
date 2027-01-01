#!/usr/bin/env python3
"""Draws the player's car, and cuts it into images of 32 by 32 pixels.

    python3 art.py [--header FILE.h] [--sheet FILE.png]

A frame is the car as the camera of the game sees it, turned by some degrees.
The header has the images, with one palette for all of them, and for each frame
its tiles, by their places from the point on the ground under the car's middle.
A frame for the other side is mirrored by the hardware. The game loads the images
of the frame that it shows, next to those that the display shows still, so it
fails if two frames have more than 128 images.

An image is packed: 4 words with a bit for each of its 128 words, the first in
bit 31, which is 1 if the word differs from the one above it, and then these, as
their numbers in a table of all the words there are. Two numbers of 16 bits make
a word, the first in the high half.
"""
import argparse
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "art"))
import car  # noqa: E402

TILE = 32
MOST = 128
LAMPS = 2   # the last two colors of the palette, which the game changes as it brakes


def palette_of(frames):
    """13 colors for all frames but the lamps', which stay as they are."""
    rest = np.concatenate([f.color[f.solid & ~f.lamp] for f in frames])
    strip = Image.fromarray(rest.reshape(1, -1, 3).astype(np.uint8))
    q = strip.quantize(15 - LAMPS, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    p = np.array(q.getpalette()[:3 * (15 - LAMPS)]).reshape(-1, 3)
    return p


def indices(frame, palette):
    d = ((frame.color[:, :, None, :].astype(int) - palette[None, None]) ** 2 * (3, 6, 1)).sum(-1)
    out = d.argmin(-1) + 1
    out[frame.lamp] = 16 - LAMPS + frame.lamp_kind[frame.lamp]
    out[~frame.solid] = 0
    return out


def cut(pixels, ox, oy, images, seen):
    """The tiles of a frame whose point on the ground is at column ox and row oy."""
    rows, cols = np.nonzero(pixels)
    x0, y0, x1, y1 = cols.min(), rows.min(), cols.max() + 1, rows.max() + 1
    x0 -= ((x0 - x1) % TILE) // 2                  # the car in the middle of its tiles
    tiles = []
    for y in range(y0, y1, TILE):
        for x in range(x0, x1, TILE):
            t = np.zeros((TILE, TILE), int)
            part = pixels[y:y + TILE, max(x, 0):x + TILE]
            t[:part.shape[0], max(-x, 0):max(-x, 0) + part.shape[1]] = part
            if not t.any():
                continue
            key, turned = t.tobytes(), t[:, ::-1].tobytes()
            if key in seen:
                n, mirror = seen[key], 0
            elif turned in seen:
                n, mirror = seen[turned], 1
            else:
                n, mirror = len(images), 0
                seen[key] = n
                images.append(t)
            tiles.append((x - ox, y - oy, n, mirror))
    return tiles


def pack(t, table):
    ws = [sum(int(t[r, c + k]) << 28 - 4 * k for k in range(8)) for r in range(TILE) for c in range(0, TILE, 8)]
    differs = [w != (ws[i - 4] if i >= 4 else 0) for i, w in enumerate(ws)]
    bits = [sum(d << 31 - k for k, d in enumerate(differs[i:i + 32])) for i in range(0, 128, 32)]
    n = [table.setdefault(w, len(table)) for w, d in zip(ws, differs) if d]
    n += [0] * (len(n) % 2)
    return bits + [a << 16 | b for a, b in zip(n[::2], n[1::2])]


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--header")
    p.add_argument("--sheet")
    o = p.parse_args()
    frames = [car.frame(d) for d in car.DEGREES]
    palette = palette_of(frames)
    packed, starts, counts, cuts, sheet, table = [], [], [], [], [], {}
    colors = np.vstack([[(255, 0, 255)], palette, car.LAMPS_OFF]).astype(np.uint8)
    for f in frames:
        i = indices(f, palette)
        images = []
        cuts.append(cut(i, f.ox, f.oy, images, {}))
        starts.append(len(packed))
        counts.append(len(images))
        packed += [w for t in images for w in pack(t, table)]
        sheet.append(colors[i])
    if 2 * max(counts) > MOST:
        sys.exit(f"2 frames of {max(counts)} images, and the hardware has {MOST}")
    if max(len(table), len(packed)) > 1 << 16:
        sys.exit("more words than a number of 16 bits counts")
    most = max(len(c) for c in cuts)
    if o.sheet:
        Image.fromarray(np.hstack(sheet)).save(o.sheet)
    if o.header:
        hexes = lambda cs: ", ".join("0x%02X%02X%02X" % tuple(int(v) for v in c) for c in cs)
        lines = ["// Written by tools/art.py.", "", f"#define CAR_FRAMES {len(frames)}",
                 f"#define CAR_IMAGES {max(counts)} // the most of a frame", f"#define CAR_TILES {most}", "",
                 "// The turn of each frame, in 2^32 of a turn",
                 "static const int32_t car_turns[CAR_FRAMES] = { "
                 + ", ".join(str(round(d / 360 * 2**32)) for d in car.DEGREES) + " };",
                 "static const unsigned car_palette[16] = { 0, " + hexes(colors[1:]) + " };",
                 "static const unsigned car_lamps_on[2] = { " + hexes(car.LAMPS_ON) + " };",
                 "static const uint8_t car_counts[CAR_FRAMES] = { "
                 + ", ".join(str(len(c)) for c in cuts) + " };",
                 "static const uint8_t car_image_counts[CAR_FRAMES] = { " + ", ".join(map(str, counts)) + " };",
                 "// Where the packed images of each frame start",
                 "static const uint16_t car_starts[CAR_FRAMES] = { " + ", ".join(map(str, starts)) + " };",
                 "static const Tile car_tiles[CAR_FRAMES][CAR_TILES] = {"]
        for c in cuts:
            lines.append("    { " + ", ".join("{ %d, %d, %d, %d }" % t for t in c) + " },")
        for name, words in ("car_words", list(table)), ("car_packed", packed):
            lines += ["};", f"static const unsigned {name}[{len(words)}] = {{"]
            for i in range(0, len(words), 8):
                lines.append("    " + " ".join("0x%08X," % w for w in words[i:i + 8]))
        with open(o.header, "w", encoding="utf-8") as f:
            f.write("\n".join(lines + ["};", ""]))
    print(f"the car: {len(frames)} frames, {sum(counts)} images in {len(packed) + len(table)} words, "
          f"at most {max(counts)} images and {most} sprites at once")


if __name__ == "__main__":
    main()
