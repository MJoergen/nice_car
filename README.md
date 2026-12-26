# nice_car
A car racing game for the NICE platform

This brings to life the good old well-known and highly appreciated car racing games for the
C64 and Amiga (see [Inspiration](#inspiration)), as well as draw inspiration from the Need For
Speed series from EA games.

Two questions to address:
1. How to make the most out of the graphical capabilities of the NICE platform (resolution and frame rate).
2. How to achieve good game play, and which features to support.

The game is original: its own name, cars, tracks, and graphics. It takes the style and the
feel of the games below, not their content.

## Inspiration

### Commodore 64

| Game | Year | Style | What to learn from it |
|---|---|---|---|
| Pitstop II (Epyx) | 1984 | Pseudo-3D | Split-screen two players, pit stops |
| Racing Destruction Set (EA) | 1985 | Isometric | Track editor, choice of vehicles |
| Revs (Firebird) | 1986 | 3D | Simulation handling on a weak machine |
| Buggy Boy (Elite) | 1987 | Pseudo-3D | Jumps, gates, a strong sense of speed |
| Super Sprint (Electric Dreams) | 1987 | Top-down | Simple and fun on one screen |
| Stunt Car Racer (MicroStyle) | 1989 | 3D polygons | Physics on bumpy, elevated tracks |
| Chase H.Q. (Ocean) | 1989 | Pseudo-3D | Pursuit as a goal |
| Lotus Esprit Turbo Challenge (Gremlin) | 1990 | Pseudo-3D | Split-screen road rendering |

### Amiga

| Game | Year | Style | What to learn from it |
|---|---|---|---|
| Indianapolis 500 (Papyrus/EA) | 1989 | 3D polygons | Early realistic handling |
| Stunt Car Racer (MicroStyle) | 1989 | 3D polygons | Physics, two linked machines |
| Super Cars II (Magnetic Fields) | 1991 | Top-down | Upgrades between races |
| Lotus Turbo Challenge 2 (Magnetic Fields) | 1991 | Pseudo-3D | Fast road, hills, weather, split screen |
| Formula One Grand Prix (MicroProse) | 1991 | 3D polygons | Handling, driving aids |
| Jaguar XJ220 (Core Design) | 1992 | Pseudo-3D | World tour, track editor |
| Micro Machines (Codemasters) | 1993 | Top-down | Multiplayer fun |
| Skidmarks (Acid Software) | 1993 | Isometric | Four players |

### Need For Speed

The early Need For Speed games (1994 onward) are true 3D: the track, the scenery, and the cars
are polygons, drawn from a camera that follows the car. Much of their feel comes from the
handling, which sits between an arcade game and a simulation: the car has weight, it slides in a
controlled way, and it is still easy to drive with keys. The tracks run through scenery, often
from one point to another, with traffic and sometimes the police.

## The platform

The game runs under [NiceMonMEGA65](https://github.com/MJoergen/NiceMonMEGA65) V4.0 or later on
the MEGA65. From its [doc/SYSTEM.md](https://github.com/MJoergen/NiceMonMEGA65/blob/main/doc/SYSTEM.md):

| Resource | What it gives |
|---|---|
| Bitmap mode | 320×256 pixels, one byte a pixel, 20480 words a picture |
| Palette | 256 colors, each 24 bits (`0x00RRGGBB`) |
| Sprites | 128 sprites of 32×32 pixels, 16 colors or 8 bits a pixel, on a grid of 640×512 over the bitmap, magnified ×2 or mirrored by the hardware |
| CPU | NICE, 32 bits, 100 MHz: about 1.67 million cycles a frame at 60 frames a second |
| FPU | binary64, `MUL` about 15 cycles, `DIV` and `SQRT` about 40, plus the accesses |
| Frame counter | `0xFFFFFF10`, about 60 a second, counted at the start of the vertical blank |
| Input | `KEY(N)` in BASIC, the keyboard's state, so more keys can be held at once |
| Sound | FM synthesizer and samples |

The bitmap mode is not on the Nexys4DDR, so the game is for the MEGA65 only.

## Graphics

### Pseudo-3D first

The road is drawn as horizontal strips, from the horizon down to the bottom of the screen. Each
strip is a slice of the road at a distance `z`, and is drawn at the height `y = horizon + h / z`,
where `h` is the height of the camera. A curve shifts each strip sideways by an amount that grows
with the distance, and a hill moves the horizon. The road is a list of segments, each with its
curvature, its slope, and what stands beside it.

This fits the platform well:

- Each row of the bitmap is one color for the grass, the edge of the road, the road itself, and
  the lines, so a row is a few runs of words of the same value. Drawing the whole picture takes
  0.24 to 0.29 million cycles, 14 to 18 % of a frame, by the estimates of [bench](bench/README.md).
- The stripes along the road, which give the sense of speed, cost nothing: the strips change
  color every few segments.
- The sky and distant scenery are copied from a picture in the RAM, and scroll sideways with
  the curves.
- The cars, the trees, and the signs are sprites. Their pixels are half the size of the
  bitmap's each way, so they carry the finest detail on the screen. The hardware scales a sprite
  only by 2, so each object has a few pre-drawn sizes, chosen by its distance.
  128 sprites are enough for the car, the opponents, the traffic, and the roadside objects.

### True 3D later

A [prototype](bench/README.md#true-3d) draws a scene like those of the early Need For Speed games, of
some 600 triangles. By its estimates, today's hardware can do one of these in software:

- with textures, at 30 frames a second, with 10 to 25 % of the time left for the game;
- flat-shaded, at 60 frames a second, with 30 to 38 % left.

Textures at 60 need hardware in NiceMonMEGA65. The proposal is a small
[texture port](doc/TEXTURE_PORT.md): the processor writes the two ends of a row of a polygon, and reads
back the pixels, in perspective. By the same estimates it gives 60 frames a second, with 10 to 22 % of
the time left. The track is best kept in world coordinates from the
start, and then the physics and the tracks carry over from pseudo-3D to true 3D.

### Hills

The road goes uphill and downhill. Each segment has a height, and a strip at the distance `z` is
drawn at `y = horizon + (h - e) / z`, where `e` is the height of the road there above the road at
the car. The strips are drawn from near to far, and a strip is drawn only where it is above those
already drawn, so a crest hides the road behind it. Two drafts of how it can look:

| Uphill to a crest | Downhill into a valley |
|---|---|
| ![Uphill to a crest](doc/mockups/4_uphill_crest.png) | ![Downhill into a valley](doc/mockups/5_downhill_valley.png) |

A row is still a few runs of one color, so the road itself costs little extra. Two things get
harder:

- **Cars and trees behind a crest.** The sprites are drawn over the bitmap, so an object just
  over the crest shows through the hill. A mask of sprites solves it, see below.
- **The horizon moves up and down.** The sky and the distant scenery are then redrawn on a hill
  too, and not only on a curve, which makes tearing more likely.

#### The mask at a crest

Where two sprites overlap, only the one in front counts, and if it is behind the foreground, the
bitmap hides both. So sprites that are not seen themselves can hide those beyond the crest:

1. The bitmap does not use color 0, so all of it is foreground.
2. A row of solid sprites with the bit "behind the foreground" has its top at the crest.
   Magnified by two, 10 of them cover the full width and 32 rows, and they share one image.
3. The sprites are numbered by distance: first the near objects, then the mask, then the objects
   beyond the crest.

[crest.py](doc/mockups/crest.py) tests it in `niceemu`. It is not tested on the board yet.

| Without the mask | With the mask |
|---|---|
| ![Without the mask](doc/mockups/crest_without_mask.png) | ![With the mask](doc/mockups/crest_with_mask.png) |

It takes 10 sprites for each crest in view, or fewer with a mask only below the objects that need
it. An object that reaches more than 32 rows below the crest needs a second row of masks, and one
that is hidden completely is not shown at all.

If the sprites run short, a small change of the platform would do without the mask: a bottom limit
for each sprite, the row of the grid from which it is not drawn. A crest is always a straight
row in this kind of picture, so one number is enough. It needs 9 of the free bits 30..14 of the
control word, with 0 for no limit, and a change of the hardware, the emulator, and nice_cpu's
`DEVICES.md`.

### Tunnels

On a hill, the renderer keeps one limit: the highest row drawn so far. A tunnel needs four, left,
right, top, and bottom: a rectangle that gets smaller with the distance, and nothing is drawn
outside it. The renderer has the four limits from the first version, also while only the hills use
them. Two drafts, drawn in this way by [tunnel.py](doc/mockups/tunnel.py):

| Tunnel entrance | Tunnel, exit ahead |
|---|---|
| ![Tunnel entrance](doc/mockups/6_tunnel_entrance.png) | ![Tunnel, exit ahead](doc/mockups/7_tunnel_exit_ahead.png) |

- **The entrance** is a hole in a flat hillside. The hillside has to grow smoothly as the car
  comes closer, which is probably the hardest part.
- **Inside**, each segment is a ring of floor, walls, and ceiling. The ceiling is at
  `y = horizon - (c - h) / z`, where `c` is its height above the road. In a bend the rings shift
  sideways as the road does, and the near wall hides what is around the corner.
- **The exit** is a small bright rectangle that grows. While it is only glare, nothing outside
  needs to be drawn.
- **The light.** The tunnel has a few dark colors of its own in the palette, since the entrance
  shows daylight and darkness at once. A car with 16 colors has its own palette, so it can go
  dark as it enters.
- **The cost.** In the draft, a row below the horizon has about 11 runs of one color inside the
  tunnel, and about 8 on the downhill road. This is counted in the pictures, not timed on the
  board.
- **Hiding cars.** Where the entrance and the exit are straight, the cars stay inside the opening.
  In a sharp bend the wall hides part of a car, and a mask of sprites along the edge of the wall
  can do that, as at a crest.

The change of the platform for the crest could cover the walls too: a left, a right, and a bottom
limit for each sprite. They take 10 + 10 + 9 = 29 bits, so one more word for each sprite, for which
the addresses from `0xFFFD0100` are reserved. This is a larger change than the bottom limit alone,
as it needs more memory for the sprites.

### Frame rate and tearing

The aim is 60 frames a second, with the physics run at a fixed step tied to the frame counter.

A picture of the bitmap mode fits only once in the 32768 words of the screen's memory, so the
display cannot switch between two whole pictures. It does not need to:

1. Draw the picture in the RAM.
2. Wait for the frame counter to change, at the start of the vertical blank.
3. Write the positions of the sprites, and then copy the picture to the screen with
   `nice_bitmap_copy`.

The copy takes 0.85 ms, 5 % of a frame, and the display takes 16 ms to show the picture, so the copy
stays ahead of the beam and nothing tears. The sprites must be written within some 0.6 ms of the
count, before the display reads them, so they go first.

By the [road benchmark](bench/README.md), drawing and copying take at most about 23 % of a frame, so
60 whole frames a second fit, with some 1.29 million cycles left for the sprites, the physics, the
opponents, and the sound. This is an estimate, still to be confirmed on a board.

Two other ways were considered:

- **Interlacing**, which draws every second row in each frame, as many games on the PlayStation 2
  did. It would save only about a tenth of a frame. The display is not interlaced, so it shows
  the rows of two moments together, and moving edges look like a comb. It may be worth another look
  for textured 3D, where the pixels cost far more.
- **Two pictures of the road alone.** The screen's memory holds 409 rows: 103 of a sky that both
  share, and two roads of 153. A write of the display offset takes effect at once, also in the
  middle of a frame, so a program could switch at the horizon. That saves the copy, but there is no
  interrupt at a row, so the program must time the write itself.

60 frames a second is the most that the display shows, and 320×256 the most that the bitmap mode
has.

### 640×512 pixels

A high-resolution mode of 640×512 pixels with 16 colors is proposed for NiceMonMEGA65, in
[#255](https://github.com/MJoergen/NiceMonMEGA65/issues/255). It is the aim for the pseudo-3D game, and
320×256 with 256 colors stays as an option of the build, until a trial build shows whether the board
meets its timing with the mode.

- By the [benchmark](bench/README.md#the-road-in-high-resolution), drawing and copying the road take
  about 42 % of a frame, so 60 whole frames a second still fit.
- The background has 16 colors in all. The sprites bring the others: those with 16 colors have
  palettes of their own. Those with 8 bits a pixel share the first 16 colors with the picture, so
  their own start at 16.
- Best would be both modes in one frame: the sky with 256 colors at 320×256, and from the horizon down
  the road at 640×512. The words of the two parts do not overlap. That needs a write of the mode word
  at the right row, by the program's own timing or, better, by the hardware.
- True 3D with textures would reach only some 12 to 15 frames a second in software. With the
  [texture port](doc/TEXTURE_PORT.md) it reaches 30, with 32 to 42 % of the time left. The port dithers,
  and then 16 colors are enough for textures and haze, as the
  [pictures](bench/README.md#with-the-texture-port) show.

The palette is 256 colors, so it is also used for effects that cost no drawing: night and dusk
by changing the palette, and flashes when a car is hit.

## Game play

### Mock-ups

Drafts of what the player could see. They are ideas, not a design to commit to, and those in
[Hills](#hills) and [Tunnels](#tunnels) belong with them. The images, also enlarged 4×, and the
scripts that draw them are in [doc/mockups](doc/mockups).

| Day race | Night pursuit | Split screen at dusk |
|---|---|---|
| ![Day race](doc/mockups/1_day_race.png) | ![Night pursuit](doc/mockups/2_night_pursuit.png) | ![Split screen at dusk](doc/mockups/3_dusk_split_screen.png) |

### The physics

The handling gives most of the feel, so the physics are a real model in two dimensions, under the
pseudo-3D picture. The car lives in world coordinates: a position, a heading, a velocity, and a
rate of turn. The road is projected from there.

The model has these parts, from the most to the least important:

1. **Tires with slip angles.** The car is a "bicycle model": one wheel for the front axle and one
   for the rear. Each tire's sideways force grows with its slip angle up to a peak, and falls off
   beyond. The peak and the fall-off are what make a slide controllable. A small table gives the
   force, in place of a tire formula.
2. **Weight transfer.** Braking moves load to the front, which gets more grip, and lightens the
   rear. Accelerating does the opposite. This gives the turn-in on the brakes, the oversteer when
   lifting off, and the powerslide.
3. **The engine and the gears.** A torque curve, the ratios of the gears, and an automatic gearbox
   (a manual one as an option). The air drag grows with the square of the speed, so the top speed
   follows from the power. On a hill, gravity slows the car on the way up and speeds it up on the
   way down.
4. **Driving aids**, which make it an arcade game and not a simulation:
   - the steering is less sensitive at high speed;
   - a damping of the rate of turn, which keeps the car stable;
   - a little help with counter-steering;
   - a handbrake, which takes grip from the rear, to swing the car into a corner.
5. **The surface.** The grass beside the road has less grip and more drag.
6. **Collisions** cost speed and turn the car, but do not end the race.

The physics are computed in fixed point, such as 16.16, and not with the FPU. Integer operations
are faster, and the result is the same in `niceemu` and on the board. The step is fixed: one or
two steps a frame.

### The sense of speed

- A field of view somewhat wide.
- Stripes and roadside objects that stream past.
- A camera that lags behind the car and swings with it in a slide.
- An engine sound whose pitch follows the revolutions, a sound for the tires when they slide.
- A little shaking of the picture at high speed and off the road.

### Features

To build in this order, each one a version that can be played:

1. One car, one track with hills, alone against the clock. The physics and the road renderer,
   which has the four limits for [tunnels](#tunnels) from the start.
2. Opponents, driven by the computer, that follow a line along the road, with a little
   rubber-banding so the race stays close.
3. Several cars, with clearly different handling. Made-up cars, not real models.
4. Traffic, in both directions.
5. Several tracks: circuits, and tracks from one point to another through changing scenery,
   with tunnels that have straight entrances and gentle bends.
   Day, dusk, and night by the palette.
6. A championship, with points over several races.
7. Pursuit by the police.
8. Two players on a split screen.

## Open questions

- Does the board confirm the estimates of the [road benchmark](bench/README.md)? By them, C is fast
  enough for the road, with no assembly.
- How much of a frame do many sprites take, with the choice of their sizes and the loading of their
  images?
- Do the sprite images fit? The sprites' memory holds 128 images of 32×32 pixels with 16 colors, or
  64 with 8 bits a pixel, for all the cars, trees, and signs in all their sizes. A large object
  takes several images. This may be a tighter limit than the 128 sprites. Ways to try: fewer sizes,
  mirrored sprites, the hardware's magnification by two, or loading images during the race.
