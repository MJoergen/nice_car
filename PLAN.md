# Plan

How nice_car, a car racing game for the MEGA65 under NiceMonMEGA65, is to be built: the decisions,
the architecture, and the stages. [README.md](README.md) has the design, with its measurements and
its reasons, which this plan does not repeat.

This is a draft of 2026-12-31. [V0.1](#v01-the-drive) is done, on 2027-01-01: its tests pass on the
PC, in niceemu, and on an R6, where a person has driven it. Of [V0.2](#v02-the-roadside), parts 1 to 5 are
built, and pass on the PC, in niceemu, and on the R6. They wait for a person's eyes and hands.

## Decisions

Taken by 2026-12-31, but where a row has its date.

| Question | Decision | Why |
|---|---|---|
| Screen | The high-resolution mode, 640×512 pixels with 16 colors, with the sprites over it. | The sharpest picture of the platform, and the road fits 60 frames a second in it ([README](README.md#640512-pixels)). |
| Renderer | Pseudo-3D, behind one call. True 3D may follow behind the same call. | Only the pseudo-3D road reaches 60 frames a second at 640×512, and [five rules](README.md#what-keeps-true-3d-and-the-texture-port-open) keep the rest open. |
| Texture port | Not used. | It is a proposal, decided once the game plays on a board ([#256](https://github.com/MJoergen/NiceMonMEGA65/issues/256)). |
| Crests and walls | Masks of sprites hide what is behind them. | It works on an R6 with a picture that stands still. If the sprites run short, the platform gets more ([#276](https://github.com/MJoergen/NiceMonMEGA65/issues/276)). |
| Frame rate | 60 a second. The picture is drawn in the RAM, and copied in the vertical blank. | The high-resolution mode has one picture, and the copy stays ahead of the beam ([README](README.md#frame-rate-and-tearing)). |
| Language | C, with assembly where a measurement asks for it. | The benchmarks are C, so their cycles are known, and one source runs on the PC, in niceemu, and on the board. |
| Program | One program under the monitor, started from the SD card. It is also built on its own, for niceemu and the cycle model. | A player starts it from BASIC, and the monitor has the files of the card. |
| Physics | A model in two dimensions, in fixed point of 16.16, one step for each frame of the display. | The same result everywhere, and a slower renderer changes nothing in the game. |
| Controls | The keys held down. Joysticks once the platform has them. | The ports are not connected yet ([#277](https://github.com/MJoergen/NiceMonMEGA65/issues/277)). |
| Sound | The music is "Storm Drive" ([#1](https://github.com/MJoergen/nice_car/issues/1)), a player on the FM synthesizer. The engine and the tires take two of its eight channels. | It exists, in C, and leaves the sample player free. |
| Art | Scripts in Python draw every image, as they draw the mock-ups. | One description gives each size of an object, and a change of the palette or of a size is a new run. |
| Split screen | It stays a feature. The renderer's call names its part of the picture from the first version. | Cheap now, and a change of every drawing routine later. |
| HUD | The place, the lap and the times, the speed, a compass, and a small map of the whole circuit, as in the [mock-up](README.md#mock-ups) of the day race. It is drawn into the picture, and not made of sprites. | The images of the sprites are the scarce resource, and the pixels of a HUD cost little ([The HUD](#the-hud)). |
| Tracks | Made up, and built by a tool on the PC from a description. A circuit closes. Plain circuits first, and [bridges, crossings, and forks](README.md#bridges-crossings-and-forks) later, which the code allows for from the first version. | Rule 1 of the five: a track that closes can be drawn in true 3D too. A step along the track through one function costs nothing now, and a change of every loop later. |
| The sizes of the objects | By the sprites of any size ([nice_cpu#267](https://github.com/MJoergen/nice_cpu/issues/267)), from two images of each object. Of 2027-01-01. | An object grows smoothly as it comes near, and its two images are loaded once, in place of one for each size. So the objects are the last part of [V0.2](#v02-the-roadside), and get a few sizes each only if the board does not get those sprites. |
| Tuning | The handling is tuned in the window of niceemu, by `make play`, and confirmed on the R6. | From nice_cpu V4.2 the window shows the game in real time ([nice_cpu#263](https://github.com/MJoergen/nice_cpu/issues/263)), and the R6 is shared with other work. |

The rows Language and Program, and how the HUD is drawn, are suggestions of this draft. They stand
until they are changed.

## The platform

| NiceMon | What the game uses |
|---|---|
| V4.1 | All that V0.1 to V0.3 need, but the sprites of any size for the objects of V0.2. The high-resolution mode ([#255](https://github.com/MJoergen/NiceMonMEGA65/issues/255)), the 128 sprites with their magnifying, mirroring, and the bit "behind the foreground", the keys held down, the frame counter, the FM synthesizer, and the monitor's entries for the files of the card. From nice_cpu's runtime: `nice_frame_wait`, `nice_hires_copy`, `nice_sprite_*`, and `nice_key_down`. |

The game is for the MEGA65 alone, as the Nexys4DDR has no pictures and no sprites.

`make play` needs a nice_cpu of V4.2, on its branch `dev-V4.2` until it is released, whose window is
fast enough ([nice_cpu#263](https://github.com/MJoergen/nice_cpu/issues/263)). `make emu` builds that
window into `build/`. All else works with V4.1.

What the game asks of the platform beyond V4.1. Two of these are accepted for nice_cpu's V4.2, by
its review of 2027-01-01, and nothing of them is built yet. Only the last part of
[V0.2](#v02-the-roadside) waits, for the sprites of any size:

| Issue | What | State | When it matters |
|---|---|---|---|
| [nice_cpu#267](https://github.com/MJoergen/nice_cpu/issues/267) | Sprites of any size from 1 to 127 pixels | Accepted for V4.2. A trial build of the board sets how many columns of them a row may have | The objects of V0.2, which then grow smoothly as they come near |
| [nice_cpu#266](https://github.com/MJoergen/nice_cpu/issues/266) | A palette for each row of the picture, as in the mock-up [bench/row_palettes.png](bench/row_palettes.png) | Accepted for V4.2 | For the look of the sky, the haze, and a sunset, in any stage. No stage waits for it |
| [NiceMonMEGA65#276](https://github.com/MJoergen/NiceMonMEGA65/issues/276) | 256 sprites, with the same 128 images | An idea, which waits for what the sprites of any size give | If V0.2 shows that 128 run short |
| [NiceMonMEGA65#277](https://github.com/MJoergen/NiceMonMEGA65/issues/277) | The two joystick ports | An idea | Nicer from V0.1 on, and for two players |
| [NiceMonMEGA65#256](https://github.com/MJoergen/NiceMonMEGA65/issues/256) | The texture port | A proposal | After V1.0, if at all |

The PC needs:

- `NICE_CPU`, `../nice_cpu` by default: a checkout of nice_cpu of V4.1 or later, with its emulator
  built. From it come `niceemu`, `translator/nicebuild.py`, and `bench/pipecycles.py`.
- `NICEMON`, `../NiceMonMEGA65` by default: a checkout of V4.1 or later. From it come
  `monitor/mon.h` and `monitor/mon.nasm` for a program under the monitor, the ROM of the tests, and
  `tools/nicemon.py`, which loads a program into the board.
- clang with the wasm32 target, wasm-ld, a C compiler for the PC, and Python 3 with Pillow.

## The repo

    README.md           the design: the graphics, the physics, the features, with the measurements
    PLAN.md             this plan
    src/                the game, in C
      main.c            the frame loop, and the states of the game
      platform.h        all that touches a device: one version for NICE, one for the PC
      fix.h             fixed point of 16.16
      track.c           the track as the game reads it
      physics.c         the car
      render.h          the renderer's call
      road.c            the pseudo-3D renderer behind it
      sprites.c         the sprite manager: numbers, images, masks
      hud.c             digits and bars in the picture
      game.c            the state of the game, the camera, and the laps
      sound.c           the engine and the tires, with storm_drive.h of #1
    tracks/             the descriptions of the tracks, as text
    art/                the scripts that draw the cars and the objects
    tools/track.py      a description -> the track's tables, and its map, also for the HUD
    tools/art.py        the scripts' pictures -> images of 32×32 pixels, palettes, and their table
    tools/tables.py     the sine, the tire, the colors with their dither, the glyphs, and the HUD's dials
    tools/drive.py      a recorded drive -> C, or a file of keys for niceemu
    tests/              tests in Python, and the recorded drives that they play
    bench/              the benchmarks, as they are
    doc/                the texture port's specification, and the mock-ups
    Makefile            test, cycles, emu, play, load, board-test, record; card is to come

## Architecture

### A frame

The game does this for each frame of the display:

1. Wait for the frame counter to change, at the start of the vertical blank.
2. Write the words of the sprites, which the last frame prepared. The display reads them 0.6 ms
   after the count, so they go first.
3. Copy the picture from the RAM to the screen, 1.7 ms.
4. Read the keys held down.
5. Step the physics and the sound once for each frame that the counter counted since the last
   pass: once, or more if a frame was missed.
6. Call the renderer, which draws the next picture in the RAM and lists the sprites.
7. Draw the HUD into the picture, and let the sprite manager prepare the words of the sprites.

So a key shows in the picture one frame after it is read.

The time of a frame at 60 a second is 1.67 million cycles. By the
[benchmarks](bench/README.md#the-road-in-high-resolution):

| Part | Cycles | Of a frame |
|---|---|---|
| Drawing the road, the sky, and the mountains | 0.51 to 0.54 million | 31 to 32 % |
| Copying the picture | 0.17 million | 10 % |
| Left for the sprites, the physics, the opponents, and the sound | 0.96 million | 58 % |

### Layers

Each layer calls only those below it, and the
[five rules](README.md#what-keeps-true-3d-and-the-texture-port-open) say what each may know.

| Layer | What it knows | What it does not know |
|---|---|---|
| The game: `main.c`, `physics.c`, `track.c` | The world, in metres, and the places along and across the track | Pixels, sprites, addresses |
| The renderer: `road.c` behind `render.h` | Rows and columns, and the track's turns and heights | The hardware's sprites, the keys, the rules of a race |
| The sprite manager: `sprites.c` | The 128 sprites and their images, and the masks | The track, the physics |
| The platform: `platform.h` | The addresses of the devices, and the monitor's entries | All above it |

`platform.h` is the only file with an address. Its version for the PC keeps the picture and the
sprites' words in memory, reads the keys from a file, and writes the sound's registers to a log. So
the game is built for the PC with no other change, as the benchmarks are.

### The renderer's call

One call draws one view. In short, and `src/render.h` has it in full:

```c
// The part of the picture to draw into, in pixels: all of it, or half of it for a split screen
typedef struct { int x, y, w, h; } Part;

// An object to show: its kind, the image of a car, its point on the ground in the picture,
// its distance, and the pixels of a metre there
typedef struct { int kind, image, x, y; Fix distance, scale; } Shown;

// A crest in view: its row, and its distance, for a mask
typedef struct { int row; Fix distance; } Crest;

// What a view has for the sprites, both from near to far
typedef struct { Shown shown[SHOWN]; Crest crests[CRESTS]; int count, crest_count; } View;

void render(const Part *part, const Camera *camera, const Track *track,
            const Object *cars, int count,      // what stands beside the road is in the track
            uint32_t *picture,                  // 80 words a row, in the RAM
            View *view);
```

- **It draws all of its part**, the sky too, so the picture needs no clearing.
- **It keeps four limits**, left, right, top, and bottom, also while only the hills use them, for
  the [tunnels](README.md#tunnels).
- **It fills a run of pixels in one place**, in a color of 8 bits that a table turns into dithered
  words, by rule 5.
- **True 3D** would be a second function with the same arguments.
- **A `Shown` has a scale**, the pixels of a metre at its distance, and names the kind of
  its object, and not an image. The sprite manager chooses the images and the tiles, so the sizes
  of the sprites are a matter of `sprites.c` alone.

### The track

A track is pieces of ribbon, joined at their ends. In the first versions it is one piece that joins
itself, a plain circuit. A piece is a list of segments of one length. Each has its turn, its
height, its width, and what stands beside it. `tools/track.py` builds it from a description, such
as a straight of 300 m, and then a right turn of 90 degrees over 200 m that climbs 10 m:

- It adds the turns up to the place and the heading of each segment.
- It fails if a circuit does not end where it starts, in place, in heading, and in height.
- It fails if the ribbon crosses itself, until a description can say that it does, over a bridge
  or at one level.
- It writes the tables for the game, the small map of the [HUD](#the-hud), and a map as a
  picture.

The renderer reads the turns and the heights, and the physics reads the places. In V0.1 the tables
are C that is built into the program. From V0.7 they are a file on the card.

Two habits of the code, from V0.1, keep the later tracks open, by rules 1 and 2 of the
[five](README.md#what-keeps-true-3d-and-the-texture-port-open):

- **One function steps along the track**, from a segment to the next. No loop adds one to a
  segment's number. A fork is then a second answer of that function.
- **A car keeps the segment that it is on.** It is not found from its place in the world alone,
  which two roads share where they cross, and a collision compares the heights too.

### The sprites

The renderer gives a list of what to show, and the sprite manager turns it into the hardware's
sprites:

- **The numbers.** A lower number is in front. First come the masks of the [HUD](#the-hud), and
  then the list, sorted by distance: the near objects, then the mask of a crest, then the objects
  beyond it.
- **The images.** The hardware has 128 images, of which the player's car takes 64. With the
  sprites of any size ([nice_cpu#267](https://github.com/MJoergen/nice_cpu/issues/267)), an object
  has an image at full size and one at half size, each cut into images of 32×32 pixels by
  `tools/art.py`, and loaded once. The manager shows their tiles at the widths and the heights of
  the object's scale. A tile's width is the difference of its two edges, each rounded, so the
  tiles have no gaps.
- **Without those sprites**, an object has a few sizes, and the manager loads those of the objects
  that come near, into images that no shown sprite uses.
- **The masks.** A crest in view gets a row of 10 magnified sprites of one solid image, behind the
  foreground ([README](README.md#the-mask-at-a-crest)). They keep the magnifying in x and have no
  width, so by the text of nice_cpu#267 they are outside its limit of a row. 64 rows are enough, as
  a sprite that is wholly below the crest is left out. An object of part 6 has tiles of up to 127
  rows, and then the masks need the height of 127, which is outside the limit too.
- **Too many.** If a frame asks for more than 128 sprites, the farthest objects are left out, and
  the count is kept, so a test can fail on it. niceemu is to report the most columns of sprites on
  a row, which nice_cpu#267 limits, so a test can fail on them too.

### The HUD

The HUD is what the [mock-up](README.md#mock-ups) of the day race shows, on panels that
darken the picture by dithering:

| Part | Where | From |
|---|---|---|
| The lap, the time, and the best time | Top, in the middle | V0.2 |
| The speed, the gear, and the revolutions | Bottom right | V0.2 |
| A small map of the whole circuit, with a dot at the place of the car | Top right | V0.2 |
| A compass, whose needle stays and points up, to where the car drives, while the dial with its letters turns under it. It is not in the mock-up | Left of the map, which has north up and does not turn | V0.2 |
| The place in the race, and the dots of the other cars on the map | Top left, and on the map | V0.4 |

- **It is drawn into the picture**, after the renderer, in each frame, as the renderer draws all of
  its part anew. Its colors are of the picture's 16. They are few, and named in one place, so that
  they keep their values in every palette once the rows have palettes
  ([nice_cpu#266](https://github.com/MJoergen/nice_cpu/issues/266)).
- **The map** is drawn once, by `tools/track.py`, from the places of the segments: the outline of
  the circuit as words of the picture, 128×96 pixels, and a table from the place along the
  track to the pixel of its dot. The game copies the outline and draws the dots. By the rate of the
  copy of a picture, that is under 1 % of a frame. The whole HUD is measured with the frame, in
  [V0.2](#v02-the-roadside).
- **The sprites are in front of the picture**, so a tree at the edge of the road would pass over a
  panel. A mask hides it there, as at a crest: magnified sprites behind the foreground, over the
  panel, numbered before every object. They share the one image of the masks, which has the color
  of the picture's color 0, so that a mask does not show where the sky under a panel has that
  color. With a palette for each row, color 0 differs from row to row. The rows under a panel then
  have no pixel of value 0, as a hill has none below its crest: a palette has room for the sky's
  color at another value. The three panels take 18 sprites if all of them are covered.
  `tests/sprites.c` tests it with posts all over the picture.
- **V0.1 needs no mask**, as nothing stands beside its road.

### The physics

The car is in the coordinates of the world: a place, a heading, a velocity, and a rate of turn. The
[README](README.md#the-physics) has the model and the order of its parts. All of it is in integers,
with a step of 1/60 s. A table gives the sideways force of a tire from its slip angle.

The physics also gives the place of the car along and across the track, which the renderer, the
laps, and later the opponents use.

### The sound

`music_frame()` of [#1](https://github.com/MJoergen/nice_car/issues/1) is called once a frame.
The game takes channels 6 and 5 from the music with `music_take`: one for the engine, whose pitch
follows the revolutions, and one for the tires. The sample player stays free.

### One source, three places

| Where | Built by | What it is for |
|---|---|---|
| The PC | The PC's C compiler | The tests of the physics and of the pictures, in milliseconds |
| niceemu | `nicebuild.py`, on its own at address 0 | The same pictures and states as on the PC, the cycles by `pipecycles.py`, and videos |
| The board | `nicebuild.py --monitor`, at `0x40000` | Playing. The R6 is where the handling is tuned and the frames are counted |

All of the game is in integers, so a recorded drive gives the same state and the same pictures in
all three. The tests rest on that.

## The files on the card

V0.1 and V0.2 are one file, with the track and the images built in. A PC loads it with
`tools/nicemon.py load --monitor`, or it is copied to the folder `NICE` of the card and started
with `RUN "CAR.BIN"`.

| File | From | What |
|---|---|---|
| `CAR.BIN` | V0.1 | The game |
| `CAR.TIM` | V0.3 | The best times |
| A file for each track | V0.7 | Its tables, and the images of its scenery |

The names and the folder are settled in V0.3, with the first file that the game writes.

## Stages

Each can be played, has its tests, and gets a tag. V0.1 to V0.3 together are feature 1 of the
[README](README.md#features): one car, one track with hills, alone against the clock.

### V0.1: the drive

One car on one circuit, with nothing beside the road. The goal is that driving alone feels right.

| Key | What it does |
|---|---|
| Cursor left, cursor right | Steers |
| Cursor up | Accelerates |
| Cursor down | Brakes |
| Esc | Ends the game, back to BASIC |

In it:

- **The frame loop** of [A frame](#a-frame), with the platform layer for NICE and for the PC.
- **The renderer** behind its call: the road with curves and hills, its stripes, the grass, the
  sky, and the mountains that scroll. It starts from `bench/road.c`.
- **One circuit**, from `tools/track.py`, with curves of several kinds and at least one crest.
- **The player's car**, drawn by a script, as sprites: seen from behind, straight and turning, with
  the other side mirrored.
- **The physics:** the tires with their slip angles, the engine with an automatic gearbox, the
  drag, gravity on a hill, the driving aids for the steering, and the grass, which grips less and
  slows the car. These are parts 1, 3, 4, and 5 of the README's list.
- **The speed and the lap time**, as digits in the picture.

Not in it: objects beside the road, masks, a designed HUD, sound, opponents, files.

Its tests:

- The physics on the PC: a car at rest stays at rest, one that coasts slows down, the top speed
  follows from the power and the drag, and a steady turn holds its radius.
- A recorded drive of a lap gives the same state on the PC and in niceemu, at each second.
- Its pictures are the same on the PC and in niceemu, by their hashes, as in `bench`.
- The slowest frames of the drive take at most 80 % of a frame, by `pipecycles.py`.
- `tools/track.py` refuses a circuit that does not close, and one that crosses itself.
- On the R6: the recorded drive ends in the same state, and 10 minutes of it miss no frame.

It is done when those pass, and the car is fun to drive on the R6, by a person.

It records, on 2026-12-31:

| What | Value |
|---|---|
| The slowest of 223 frames along the drive, by `make cycles` | 64.2 % of a frame: 0.896 million cycles for the drawing, with the loading of the car's images, 0.171 million for the sprites and the copy, and 3100 for the physics |
| The program and its memory, under the monitor | 96186 words, of which the picture takes 40960 and the mountains 8192. A program has 120K |
| The car | 32 frames, each half degree from 0 to 10 and then some each degree to 22, at the picture's size: 836 images, packed into 20643 words. Two frames, of up to 32 images and 32 sprites, are loaded |
| The handling | 0 to 100 km/h in 3.5 s, a top speed of 257 km/h, 39 m to stop from 108 km/h, 1.3 g in a turn at 90 km/h and 1.4 g at 200 |
| The circuit | 2528 m, with 16 m of height and two crests. The driver of the recording takes 1:08.6 |

- **The car's images are loaded as it turns**, into the half of 64 images that the display does not
  show. A first version had 4 frames, all loaded, and on the R6 the car was seen to jump between
  them: in a bend it is turned by 6 degrees at most, so the small angles need the most frames. 64
  images are left for what stands beside the road.
- **A key asks for a slip angle** of the front tires, just under the peak of their grip, and the
  wheels follow a slide by themselves. A first version, where a key set the angle of the wheels,
  spun at 130 km/h and did not recover.
- **The grip grows with the speed**, as if the wing pressed the car down: 9 % at 200 km/h. Without it
  the first person who drove found tight corners at high speed slightly too hard. The wheels
  were at the peak of the tires' grip already, so more steering would not have helped.
- **The drive is recorded by a driver in the program** (`make record`): two laps, then onto the
  grass, a stop, and back. A person's drive can take its place.

On the R6, on 2027-01-01, by `make board-test`: the drive, over and over for 10 minutes, was in the
state of the PC at each of the 600 seconds, and none of the 36000 frames was missed.

### V0.2: the roadside

What stands beside the road, and what shows the race. Its parts are built in this order, of
2027-01-01, so that only the last one waits for the sprites of any size
([nice_cpu#267](https://github.com/MJoergen/nice_cpu/issues/267)), which are accepted for
nice_cpu's V4.2 and not built:

1. **The [HUD](#the-hud):** the lap and the times, the speed, the gear, and the revolutions, and the
   small map of the circuit with the car's dot, and the compass, each under its mask.
2. **The laps:** a start line, and checkpoints, so that a lap counts only if it is driven.
3. **The rest of the physics:** weight transfer, and the handbrake on Space.
4. **The objects in the world.** The track's description says what stands beside the road, and a
   collision with an object costs speed and turns the car. Until the last part, each object shows
   as a plain post of one sprite, at the picture's size or magnified.
5. **The mask** at a crest, with a crest that moves, tested with the posts. An R6 and a person's
   eyes decide that it holds.
6. **The objects' pictures**, and the **sprite manager** that shows them at any size: trees, posts,
   signs, and chevrons in the curves, drawn by scripts. This part starts once niceemu has the
   sprites of any size.

Of the last part:

- **Two images of each object**, at full size and at half size, with no dither: a pattern does
  not hold when it is scaled, as the car's shadow showed in the trial of nice_cpu#267.
- **How coarse.** An image may be shown at up to four times its size. At up to twice, its pixels
  are those of today's magnifying. The choice is made by eye on the R6, and sets how many sprites
  and images a scene takes.
- **The look in motion** is not tried: the objects beside the road, an image at half size next to
  the one at full size, and thin lines, which may flicker. niceemu shows it first.
- **If the board does not get those sprites**, as its trial build is not done, the objects get a
  few sizes each, drawn both magnified and not, with the loading of images as they come near.
  None of that is built before.

It records here: the sprites and the images of the busiest frame, the most columns of sprites on
a row, its cycles, and the words of the RAM that are used. From these it is decided whether
[#276](https://github.com/MJoergen/NiceMonMEGA65/issues/276) is asked for.

Parts 1 to 5 are built, on 2027-01-01, and pass on the PC and in niceemu. On an R6 with V4.1, by
`make board-test`, the drive was in the state of the PC at each of 600 seconds, and none of the
36000 frames was missed. That was before the dial of the compass turned and the lanes reached 120 m,
which change the picture alone. Part 6 waits for the
sprites of any size, which niceemu does not have yet. Still open of parts 1 to 5:

- **A person's eyes:** that the mask holds at a crest that moves, and that the HUD reads well, also
  over the white of the start line.
- **A person's hands:** the weight transfer and the handbrake. A change of them needs `make record`
  and `make board-test` again.

What parts 1 to 5 measure, with posts in place of the objects' pictures:

| What | Value |
|---|---|
| The slowest of 234 frames along the drive, by `make cycles` | 64.2 % of a frame: 0.89 million cycles for the drawing, 0.177 million for the sprites and the copy, and 3800 for the physics |
| The most sprites of a frame | 69 of 128, with those of the masks. An object is one sprite here |
| The program and its memory, under the monitor | 102351 words of 120K, so some 20000 are left for the images of part 6 and the stack |
| The images of the hardware | 64 for the car, 1 for the masks, and 31 for the posts, which part 6 takes back: 63 are free for the objects |
| The circuit | 199 things beside it, and 3 checkpoints |

- **The builds for NICE have no bounds checks** (`--no-bounds-checks`). With them the slowest frame
  took 76.5 %, and `make play` missed 555 of 2400 frames. The PC's builds, which run the same drive,
  have the address sanitizer in their place.
- **The brakes in a turn.** The weight moves as if the middle of the car were 0.2 m high. With 0.3 m,
  the brakes held in a turn at 126 km/h spun the car around in 1.5 s.
- **A mask of one row of sprites is enough at each crest**, also without a height of 127 rows: a
  sprite that is wholly below the crest is left out, and any other reaches at most 63 rows below it.
  Only the columns with an object get a mask, and a panel of the HUD gets one only where a sprite
  is over it.
- **What is beside the road belongs to the track**, and not to the list of cars of the renderer's
  call, as it bends with the road in the picture. The world's coordinates serve the collisions.
- **The dial of the compass moves by parts of a pixel.** In a bend its letters go some sixth of a
  pixel in a frame, and on whole pixels they were seen to jerk. Now their places are in 1/16 of a
  pixel, and their edges have shades between the dark of the dial and their color.
- **A hit** pushes the car out, turns most of its speed into a small bounce, and turns the car about
  the side that was hit. Each thing is a circle with a radius of its kind.

### V0.3: against the clock

- **The sound:** the music, the engine, and the tires.
- **A title**, a countdown at the start, and a pause.
- **The best times**, kept on the card.
- **A release:** the files for the card, and how to start the game, in the README.

With it, feature 1 is whole, and the game can be given to others.

### The later stages

Each is planned in detail when the one before it is done.

| Stage | Feature of the README | What it adds |
|---|---|---|
| V0.4 | 2 | Opponents that follow a line, with a little rubber-banding, the places in a race, their dots on the map, and collisions between cars |
| V0.5 | 3 | Several cars with clearly different handling, and their choice |
| V0.6 | 4 | Traffic, in both directions |
| V0.7 | 5 | Several tracks, as files on the card, with tunnels, and day, dusk, and night by the palette |
| V0.8 | 6 | A championship, with points over several races |
| V0.9 | 7 | Pursuit by the police |
| V0.10 | 8 | Two players on a split screen, best with two joysticks |
| V0.11 | 9 | Tracks that are more than a loop: a figure of eight with a bridge, crossings at one level with their traffic, which the player drives straight through, and roads that part into two and meet again |
| V1.0 | | The look: the menus, the options, the credits, and what the stages before left rough |

V0.11 rests on the walls and the masks of V0.7 and on the traffic of V0.6, so it may come right
after V0.7.

### Ideas with no stage

- True 3D, as a second renderer, and the texture port with it. Only it can show a turn at a
  crossing, and a hairpin.
- The paddles as a steering wheel, if the platform gets them.
- A manual gearbox.
- A ghost car of the best lap.
- Two boards that race each other over the network.
- Rain, which would fit the music.

## Tests

`make test` runs on the PC and in niceemu, with no board:

| Test | How |
|---|---|
| The physics | Small cases with known answers, on the PC |
| A recorded drive | A file of keys by frame, played on the PC and in niceemu with `--keys` and `--step-rate`. Both print a hash of the state each second, and the hashes must be equal |
| The pictures | The hashes of the pictures of the same drive, equal on the PC and in niceemu |
| The sprites | `tests/sprites.c` composes every fifth frame of the drive on the PC: no object shows below the crest before it, or on a panel of the HUD, and no mask hides what should show |
| The cycles | `make cycles`: the slowest frames of the drive through `pipecycles.py`, against a limit |
| The track | `tools/track.py` on tracks that close and on tracks that do not |
| The art | `tools/art.py`: each image has at most 15 colors, and the busiest frame of the drive has at most 128 sprites and 128 images |

`make board-test ETH=IP` runs on the R6. A build of the game that has the recorded drive in it
plays it over and over for 10 minutes, and prints the state of each second and the count of frames
missed. The link could not hold the keys of the drive: it changes them only while the core is
paused, which misses frames. It holds them for a second test, in which the game itself starts,
drives, and goes back to BASIC.

`make play` loads the game into the board for a person. What only eyes and ears can judge has a
list in each stage: the handling, the mask, the look of the sprites, and the sound.

A recorded drive is a test only while the physics stay as they are. A change of the handling makes
a new recording, which is then the expected one.

## Risks and open questions

- **The window has little room.** With the sprites, niceemu of V4.2 keeps 79 % of a board's steps a
  second on the PC of the measurements. `make play` runs 40 million a second in place of 57, which
  is real time as long as a frame of the game takes less than some 70 % of a board's.
- **Steering with keys.** A key is all or nothing, so the driving aids must make the steering
  smooth. V0.1 answers whether they do. Joysticks have the same switches, so
  [#277](https://github.com/MJoergen/NiceMonMEGA65/issues/277) changes the comfort, not this.
- **The mask with a crest that moves** (V0.2). The sprites and the picture change in the same
  frame, and each frame is right on the PC. On an R6 only a picture that stands still was tried.
- **The sprites and the images of a busy scene** (V0.2). The mock-ups take 54 to 72 sprites where
  the objects are magnified, and 97 to 124 at the picture's size, of 128
  ([README](README.md#sprites)). With the sprites of any size they take the count of the magnified
  ones where an image is shown at up to twice its size, and 33 to 64 at up to four times.
- **The columns of sprites on a row** (V0.2). nice_cpu#267 limits them, at 2048 by its estimate.
  The busiest row is the one of the horizon, which every object beside the road covers. In the
  mock-ups it has 374 to 746 columns, by [sprites.py](doc/mockups/sprites.py). An avenue of trees
  6 m wide, every 16 m on both sides, would have some 1400, and every 8 m some 2400: the sum of
  320 × 6 / z over their distances z, an estimate. So the limit bounds how densely a track is
  planted.
- **The sprites of any size are not built** (V0.2). Whether the board draws them at 108 MHz needs
  its trial build, which also sets the limit of a row. So the last part of V0.2 may wait, or fall
  back to a few sizes of each object.
- **Sprites are not cut at an edge.** They show over all of the picture, so what must stay in
  front of them needs a mask: the panels of the HUD, up to 18 sprites (V0.2), and the line between
  the two halves of a split screen, 10 more (V0.10). The first is tested on the PC, and both are the
  mask of a crest in another place.
- **Bridges, crossings, and forks** (V0.11) are not drawn and not measured: two roads in a row of
  the picture, a beam over the road, and traffic that crosses. The README has how a picture of
  rows can show them. A turn at a crossing and a hairpin stay out: they need true 3D.
- **The RAM.** A program under the monitor has 120K words. The picture takes 40960 of them. The
  benchmark of the road is 8370 words, with a memory of 65536 words that holds the picture. How
  much the game and its images take is measured in V0.1 and V0.2.
- **The art.** Whether scripts draw a car that looks right at 640×512, in each size, is answered
  by the car of V0.1.
- **The sound has not been heard.** The arrangement of
  [#1](https://github.com/MJoergen/nice_car/issues/1) has not run in niceemu or on a board, and
  the processor's time for it is not measured. V0.3 does both.
- **The time of the sprites.** How much of a frame the sorting, the choice of the sizes, and the
  loading of the images take is not measured. The loading is estimated at under 1 % of a frame.
