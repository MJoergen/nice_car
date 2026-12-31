# The texture port

A proposal for a small device in [NiceMonMEGA65](https://github.com/MJoergen/NiceMonMEGA65) that draws
textures in perspective. It is not built. An emulator has it with the patch of
[bench](../bench/README.md#with-the-texture-port), and a prototype draws through it there.

A program finds the edges of its polygons itself. For each row of a polygon, a *span*, it writes the
two ends, and then reads the pixels back as finished words of the picture, which it stores in its
picture in the RAM. The port never writes to a memory, so it is an ordinary device on the bus, as the
math unit and the FPU are: a read waits until its result is ready.

It gives pixels in both modes with a picture: 8 of 4 bits a word, dithered, for the 640×512 pixels of the
high-resolution mode ([#255](https://github.com/MJoergen/NiceMonMEGA65/issues/255)), and 4 of 8 bits
for the 320×256 of the bitmap mode.

## The words

The addresses follow the rule of nice_cpu's
[DEVICES.md §4](https://github.com/MJoergen/nice_cpu/blob/main/doc/DEVICES.md#4-reserved): words whose read
has a side effect are in the I/O range, where `0xFFFFFF11`–`1F` are kept for video, and what comes in a
count is a block outside it.

| Address | A write | A read |
|---|---|---|
| `0xFFFFFF18` | `X`: the left end in bits 15..0 and the right end in bits 31..16, both signed | The signature `0x54455831`, "TEX1" |
| `0xFFFFFF19` | `LZ`: 1/z at the left end | 0 |
| `0xFFFFFF1A` | `LU`: u/z there | 0 |
| `0xFFFFFF1B` | `LV`: v/z there | 0 |
| `0xFFFFFF1C` | `RZ`: 1/z at the right end | 0 |
| `0xFFFFFF1D` | `RU`: u/z there | 0 |
| `0xFFFFFF1E` | `RV`: v/z there | 0 |
| `0xFFFFFF1F` | `GO`: starts the span | The next word of the span |
| `0xFFFD3000`–`0xFFFD30FF` | The dither table | The same |
| `0xFFFD8000`–`0xFFFDBFFF` | The textures | The same |

A program reads `X` before it writes any of these. Without the port, the last block is the RAM again.

`GO` has these bits, and the others are 0:

| Bits | What they are |
|---|---|
| 7..0 | The shade, which is ORed to each texel |
| 11..8 | The texture, 0 to 15 |
| 13..12 | The row of the picture, modulo 4, for the dither |
| 16 | 0 for pixels of 4 bits with the dither, 1 for pixels of 8 bits without it |

**The textures** are 16 of 64×64 texels of 8 bits, 1024 words each, row by row, with the leftmost of 4
texels in bits 7..0. u goes along a row, v from row to row, and both wrap at 64.

**The dither table** has an entry for each of the 256 values of a texel with its shade: a color A in bits
3..0, a color B in bits 7..4, and a share K, 0 to 16, in bits 12..8. A pixel is B if K is more than the
number at its place in this pattern, and A if not:

| Row mod 4 | Column mod 4 = 0 | 1 | 2 | 3 |
|---|---|---|---|---|
| 0 | 0 | 8 | 2 | 10 |
| 1 | 12 | 4 | 14 | 6 |
| 2 | 3 | 11 | 1 | 9 |
| 3 | 15 | 7 | 13 | 5 |

So a shade can be haze or a shadow: with 32 colors in bits 4..0 of a texel and 8 levels in bits 7..5
of the shade, the table has each color at each level.

## A span

1. The program writes `X` first, then the six values, and then `GO`. The ends are those of the
   polygon, also where they are off the screen. A pixel belongs to the span from the left end up to,
   but not with, the right end. If the right end is not more than the left, there is none.
2. The first read of `GO` gives the word with the first pixel in column 0 or right of it, and each
   read after that the word to its right. The pixels of a word that are outside the span are 0, and
   the program merges the first and the last word with the picture.
3. After the last word, a read gives 0. The program stops where the screen ends. A write of `GO`
   starts a new span at any time. Before the first, a read of `GO` gives 0.

The values are signed numbers of 32 bits, and in the same scale: with 1/z as 2³²/z, u/z is u times
that, with u in texels. 1/z should be at least 2¹⁴.

An instruction fetch and the debug link read `GO` without taking the word.

## The arithmetic

Every result is exact, so that the hardware, the emulator, and a test on a PC agree in each pixel. All
divisions here round toward 0, of positive numbers, and `>>` rounds down.

For a span from L to R:

- `r = 2^24 / (R - L)`
- For each of 1/z, u/z, and v/z: `g = ((right - left) * r) >> 8`, and its value in column x is
  `left + ((g * (x - L)) >> 16)`

The port finds u and v at the first column and then at each multiple of 8 columns, or at R where that
comes first:

- `w = (2^32 - 1) / max(value of 1/z >> 4, 1024)`
- `u = (value of u/z * w) >> 26`, and v in the same way, in 1/1024 of a texel

Between two such columns a and b, u and v are linear: with `d = ((u(b) - u(a)) * (65536 / (b - a))) >> 16`,
u in column x is `u(a) + d * (x - a)`. Bits 15..10 give the texel.

So the perspective is right every 8 pixels, and a near wall does not bend. u and v may come out a
little too low, so a whole number of texels may give the texel before it.

## In hardware

This is a sketch. Nobody has synthesized it, and the numbers are estimates.

| Part | What it takes |
|---|---|
| Textures | 16 block RAMs |
| Dither table | 1 block RAM, or LUTs |
| 1/n for n up to 1023, as `r` | 1 block RAM. For wider spans the divider computes it |
| `w` | A divider of 22 quotient bits, pipelined, one bit a stage: some 1000 to 2000 LUTs |
| Slopes and products | Some 20 DSPs, fewer if they share, as there is one point in 8 cycles |
| Output | 4 words, so that the port works ahead of the processor |

The MEGA65 has 46.5 of its 365 block RAMs free in V4.1, with the high-resolution mode. The port takes
18, so some 28 are left.

The timing that the estimates assume:

- The first pixel comes 40 cycles after `GO`, or 64 when the span is wider than 1023 columns.
- Then there is a pixel a cycle, while fewer than 4 words wait to be read.

The delay at the start matters little: for the slowest frame at 640×512, a whole frame takes 2.23
million cycles with a delay of 0 or 20, 2.27 with 40, and 2.38 with 80. So there is room for more
pipeline stages where the 100 MHz need them.

## What it gives

From [bench](../bench/README.md#with-the-texture-port), by nice_cpu's model of the core with the timing
above, for a scene of some 600 triangles and with the copy to the screen:

| Picture | In software | With the port |
|---|---|---|
| 320×256, 256 colors | 2.49 to 3.01 million cycles: 30 frames a second | 1.30 to 1.49 million: 60, with 10 to 22 % of the time left |
| 640×512, 16 colors | Some 7 to 8 million: 12 to 15 | 1.93 to 2.27 million: 30, with 32 to 42 % left |

60 frames a second at 640×512 need more: hardware that also follows the edges of the polygons, or
writes the picture itself.

What the port adds is the textures, and not the rate. With a color a polygon, dithered, the same scene
takes 1.47 to 1.68 million cycles at 640×512 in software, which is 30 frames a second too, with 49 to
56 % of the time left. And [nice_car](../README.md#what-keeps-true-3d-and-the-texture-port-open) is
pseudo-3D first, without the port: there it would put textures on the road, which is not measured.
