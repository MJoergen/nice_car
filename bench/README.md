# The road benchmark

`road.c` draws the pseudo-3D road of the game, to find out how much of a frame it takes. It draws a
whole picture of 320×256 pixels each frame: a sky, mountains that scroll, and a road of 200
projected segments with curves and hills. It draws into the RAM, and `nice_bitmap_copy` copies the
picture to the screen. There are no sprites, no physics, and no sound in it.

![The slowest frame of the lap](road.png)

## Results

These are estimates, not measurements on a board. They come from `make cycles`, which runs the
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

## On the board

`make` builds two programs:

- `build/road_mon.bin` runs from BASIC. Copy it to the folder `NICE` of the SD card, and type
  `LOAD "ROAD_MON.BIN"` and `SYS 0x40000`. It then waits for a line of input.
- `build/road.bin` runs on its own at address 0, loaded from a PC with `nicemon.py load`.

The line of input has up to four numbers, which the top of `road.c` explains:

| Line | What it does |
|---|---|
| (empty) | Measures 8 frames, and prints their cycles, to compare with the table |
| `1 0 1601 20` | Measures frame 20 of the lap, the slowest |
| `600 1 120` | Drives for 600 frames, 10 seconds, and prints how many frames of the display it missed: 0 is 60 frames a second |

In the emulator a cycle is a step, and it runs slower than the board, so there the cycles are too
few and frames are missed.

## On a PC

The Makefile needs [nice_cpu](https://github.com/MJoergen/nice_cpu), with its emulator built, in
`NICE_CPU`; its top says what else.

    make NICE_CPU=../../nice_cpu            # the two programs
    make NICE_CPU=../../nice_cpu -j4 test   # 128 pictures, the emulator's against the PC's
    make NICE_CPU=../../nice_cpu -j4 cycles # the table above
