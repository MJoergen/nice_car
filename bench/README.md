# The benchmarks

- [The pseudo-3D road](#the-pseudo-3d-road), `road.c`: 60 frames a second fit easily.
- [The road in high resolution](#the-road-in-high-resolution), `road.c` again: so they do at 640×512
  pixels, which an R6 confirms.
- [True 3D](#true-3d), `poly.c`: with textures at 30 frames a second, and flat-shaded at 60, in
  software.
- [Flat, in high resolution](#flat-in-high-resolution), `poly.c` again: flat-shaded at 30 frames a
  second at 640×512 pixels, in software.
- [With the texture port](#with-the-texture-port), `poly.c` again: textures at 60 frames a second, or at
  30 with 640×512 pixels, with a device that is only proposed yet.

They are in C, and share `common.h`. The cycles here are estimates of nice_cpu's model, and not
measurements on a board, but where a board is named.

## The pseudo-3D road

`road.c` draws the pseudo-3D road of the game, to find out how much of a frame it takes. It draws a
whole picture of 320×256 pixels each frame: a sky, mountains that scroll, and a road of 200
projected segments with curves and hills. It draws into the RAM, and `nice_bitmap_copy` copies the
picture to the screen. There are no sprites, no physics, and no sound in it.

![The slowest frame of the lap](road.png)

### Results

The estimates come from `make cycles`, which runs the
program in the emulator and puts its trace through `pipecycles.py`, nice_cpu's model of the
pipelined core. The copy checks the model: it gives 84512 cycles, and nice_cpu's simulation of the
core about 84540. A frame at 60 frames a second is 1666667 cycles at 100 MHz.

| Frame of the lap | Draw | Copy | Draw and copy, of a frame | Draw every second row only |
|---|---|---|---|---|
| 0 | 239194 | 84512 | 19.4 % | 136658 |
| 20, the slowest | 291740 | 84512 | 22.6 % | 164929 |
| 50 | 289476 | 84512 | 22.4 % | 163100 |
| 80 | 256626 | 84512 | 20.5 % | 146626 |
| 110 | 283873 | 84512 | 22.1 % | 159679 |

Frame 20 is the slowest of the 128 frames of the lap by its instructions in the emulator; the model
ran only on the five frames above.

- **60 whole frames a second fit**, with some 77 % of the time left for the rest of the game.
- **Interlacing saves little.** Drawing every second row saves 6 to 8 % of a frame, and copying
  only those rows would save about 2.5 % more. The projection of the segments is not halved.

## The road in high resolution

nice_cpu and NiceMonMEGA65 have a high-resolution mode of 640×512 pixels with 16 colors from their V4.1
([#259](https://github.com/MJoergen/nice_cpu/issues/259),
[#255](https://github.com/MJoergen/NiceMonMEGA65/issues/255)). `hires.bin` is `road.c` built for it, with
the pixels of `pixels4.h` in place of `pixels8.h`.

![The same frame at 320×256 and at 640×512](hires.png)

`make cycles-hires` estimates the same frames of the lap:

| Frame of the lap | Draw | Copy | Draw and copy, of a frame | Draw every second row only |
|---|---|---|---|---|
| 0 | 509648 | 169003 | 40.7 % | 271785 |
| 20 | 538165 | 169003 | 42.4 % | 290692 |
| 50 | 537287 | 169003 | 42.4 % | 289526 |
| 80 | 534041 | 169003 | 42.2 % | 287409 |
| 110 | 531043 | 169003 | 42.0 % | 285301 |

- **60 whole frames a second fit**, with some 58 % of the time left. There are four times the pixels,
  but twice the words, as a word holds 8 of them, and the road is mostly runs of whole words.
- **16 colors are few.** This road takes all of them, with a sky of 7 colors and a dither. The
  sprites help: those of 4 bits a pixel have palettes of their own, on the same grid of 640×512.
- **The picture takes 40960 words of the RAM**, a third of it, beside those of the screen.
- **An R6 confirms the estimates**, with the trial build of the mode
  ([#255](https://github.com/MJoergen/NiceMonMEGA65/issues/255#issuecomment-8221493423)): frame 20 took
  537716 cycles to draw and 169029 to copy, the pictures had the hashes of a PC's, and in 600 frames
  of driving none of the display's was missed.
- On a system without the mode the program still measures the cycles, and says that it showed no
  picture.

## True 3D

`poly.c` is a prototype of true 3D, in the style of the early Need For Speed games. A frame is a road
with its shoulders and barriers, the grass, buildings, and three cars: 420 to 730 triangles after
those out of view are gone, and about 100000 pixels, 1.2 times the screen. The ground is drawn from
far to near, so there is no depth buffer. There are no physics and no sound in it.

![With textures, and flat](poly.png)

### Results

`make cycles-poly` estimates the phases of the fastest, the median, and the slowest of 64 frames
along the track, by their instructions in the emulator:

| Phase | Frame 26 | Frame 58 | Frame 14 |
|---|---|---|---|
| Transform: the corners to the screen | 181494 | 182747 | 182712 |
| Setup: the polygons culled, clipped, and listed | 301314 | 301562 | 305488 |
| Edges: the spans found, with their textures' places, but no pixel drawn | 850467 | 980007 | 1162324 |
| Textured: the edges and the pixels | 1922608 | 2128459 | 2439731 |
| Flat: the edges and the pixels, in one color a polygon | 473996 | 522346 | 595978 |
| Copy | 84512 | 84512 | 84512 |

A frame of the display is 1666667 cycles. So the ways to draw a whole frame take:

| Way | Phases | Cycles | Frames a second | Of the time at that rate |
|---|---|---|---|---|
| Textured, in software | transform, setup, textured, copy | 2.49 to 3.01 million | 30 | 75 to 90 % |
| Flat, in software | transform, setup, flat, copy | 1.04 to 1.17 million | 60 | 62 to 70 % |
| Textured, with a span engine | transform, setup, edges | 1.33 to 1.65 million | 60 | 80 to 99 % |

The last is for hardware that would draw a pixel a cycle beside the processor, straight into a second
picture of the screen, so that there is no copy.

- **Textured 3D runs at 30 frames a second with today's hardware**, but leaves only 10 to 25 % of the
  time for the game.
- **Flat-shaded 3D runs at 60**, with 30 to 38 % left.
- **A plain span engine is not enough for 60.** It takes away the pixels, but the processor still
  finds the places in the texture at both ends of each span, with divisions, and that is most of the
  edges' phase: all of the flat phase, with its edges and its pixels, takes about half as long. So
  hardware should do the perspective too, and better the whole triangle.
- The textures are exact at the ends of a span and linear between them. On the ground that is right.
  On a near wall the windows bend, as in the picture.
- The C is not tuned. The setup still takes in polygons that a coarser test could drop.

### Flat, in high resolution

`flat640.bin` is `poly.c` at 640×512 pixels with 16 colors, with every polygon in one color: what
true 3D can be in the high-resolution mode without the texture port. A color is one of the 32 at 8
levels of haze, dithered to the 16 of the picture by the table of `dither.py`, as the port would do it.
A span is then whole words of 8 pixels, as a row of the road is.

![The slowest frame: flat, and with the texture port](flat.png)

`make cycles-flat` estimates the same three frames. The draw phase is the edges and the pixels:

| Frame | Transform | Setup | Draw | Copy | All | Of a frame at 60 | At 30 |
|---|---|---|---|---|---|---|---|
| 26 | 181493 | 301355 | 822311 | 169003 | 1474162 | 88 % | 44 % |
| 58 | 182746 | 301540 | 910459 | 169003 | 1563748 | 94 % | 47 % |
| 14 | 182711 | 305487 | 1026682 | 169003 | 1683883 | 101 % | 51 % |

- **Flat-shaded 3D runs at 30 frames a second at 640×512**, with 49 to 56 % of the time left, and
  needs no port.
- **60 is out of reach as it is.** The slowest frame alone takes all of a frame of the display, with
  nothing left for the game. The drawing is 3443 spans in that frame, some 300 cycles each, so the
  edges cost more than the pixels, and the C is not tuned.
- With the port, the same frames take 1.93 to 2.27 million cycles, below: the textures cost 0.46 to
  0.59 million cycles more, and the rate is 30 either way.

### With the texture port

The [texture port](../doc/TEXTURE_PORT.md) is a proposed device that turns the two ends of a span into
its pixels, in perspective. `port320.bin` and `port640.bin` are `poly.c` built to draw through it
(`port.h`), at 320×256 pixels with 256 colors, and at 640×512 with 16.

![The slowest frame with the port, at 320×256 and at 640×512](port.png)

`make cycles-port` estimates the same three frames. The draw phase is the edges and the pixels, with the
waits for the port:

| Frame | Pixels | Transform | Setup | Draw | Copy | All | Of a frame at 60 | At 30 |
|---|---|---|---|---|---|---|---|---|
| 26 | 320×256 | 181494 | 301314 | 734611 | 84512 | 1301931 | 78 % | |
| 58 | 320×256 | 182747 | 301562 | 810100 | 84512 | 1378921 | 83 % | |
| 14 | 320×256 | 182712 | 305488 | 921985 | 84512 | 1494697 | 90 % | |
| 26 | 640×512 | 181494 | 301356 | 1277632 | 169002 | 1929484 | 116 % | 58 % |
| 58 | 640×512 | 182747 | 301541 | 1438312 | 169002 | 2091602 | 125 % | 63 % |
| 14 | 640×512 | 182712 | 305488 | 1612479 | 169002 | 2269681 | 136 % | 68 % |

- **Textures run at 60 frames a second at 320×256**, but leave only 10 to 22 % of the time for the game.
- **At 640×512 they run at 30**, with 32 to 42 % left.
- The perspective is right every 8 pixels, so the windows of the near wall do not bend, as they do in
  software.
- The 16 colors at 640×512 are those of `dither.py`, which writes `dither.h`. They want care: a color
  without a near one among the 16 turns gray.
- The timing of the port is an assumption, as there is no hardware of it yet.

`nice_cpu.patch` adds to nice_cpu the port, the high-resolution mode, and the port's timing in
`pipecycles.py`. It is an experiment for these benchmarks, made for nice_cpu's commit `452024b`, from
before V4.1 had the mode:

    git clone https://github.com/MJoergen/nice_cpu nice_cpu_port
    git -C nice_cpu_port checkout 452024b
    git -C nice_cpu_port apply ../nice_car/bench/nice_cpu.patch
    make -C nice_cpu_port/emulator build

`make test-port` compares the emulator's pictures of a lap with those of a model of the port in C,
written from the document, for both sizes.

## On the board

`make` builds two programs of each benchmark. For the road:

- `build/road_mon.bin` runs from BASIC. Copy it to the folder `NICE` of the SD card, and type
  `LOAD "ROAD_MON.BIN"` and `SYS 0x40000`. It then waits for a line of input.
- `build/road.bin` runs on its own at address 0, loaded from a PC with `nicemon.py load`.

The line of input has up to four numbers, which the top of `road.c` explains:

| Line | What it does |
|---|---|
| (empty) | Measures 8 frames, and prints their cycles, to compare with the table |
| `1 0 1601 20` | Measures frame 20 of the lap, the slowest |
| `600 1 120` | Drives for 600 frames, 10 seconds, and prints how many frames of the display it missed: 0 is 60 frames a second |

`build/hires_mon.bin` and `build/hires.bin` take the same lines as the road.

`build/flat640_mon.bin` and `build/flat640.bin` take the first four numbers of the true 3D's lines,
below: `300 1 300` drives for 300 frames, and 599 of the display are 30 frames a second. The port's
programs take them too, but need the port, and without it only say that it is not there.

For the true 3D they are `build/poly_mon.bin` and `build/poly.bin`, and the lines are:

| Line | What it does |
|---|---|
| (empty) | Measures 4 frames |
| `1 0 6337 14` | Measures the slowest frame above |
| `300 1 300` | Drives for 300 frames with textures: 599 of the display are 30 frames a second |
| `600 1 150 0 1` | Drives for 600 frames, flat: 600 of the display are 60 frames a second |

In the emulator a cycle is a step, and it runs slower than the board, so there the cycles are too
few and frames are missed.

## On a PC

The Makefile needs [nice_cpu](https://github.com/MJoergen/nice_cpu), with its emulator built, in
`NICE_CPU`; its top says what else.

    make NICE_CPU=../../nice_cpu                 # the programs
    make NICE_CPU=../../nice_cpu -j4 test        # the emulator's pictures against the PC's
    make NICE_CPU=../../nice_cpu -j4 cycles      # the table of the road
    make NICE_CPU=../../nice_cpu -j4 cycles-hires # that of the road in high resolution
    make NICE_CPU=../../nice_cpu -j3 cycles-poly # the table of true 3D, in a minute
    make NICE_CPU=../../nice_cpu -j3 cycles-flat # and that of flat640
    make NICE_CPU=../../nice_cpu_port -j4 test-port   # the pictures with the texture port
    make NICE_CPU=../../nice_cpu_port -j4 cycles-port # and the table
