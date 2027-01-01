# nice_car
A car racing game for the NICE platform

This brings to life the good old well-known and highly appreciated car racing games for the
C64 and Amiga (see [Inspiration](#inspiration)), as well as draw inspiration from the Need For
Speed series from EA games.

The first version, [V0.1](PLAN.md#v01-the-drive), is done: one car on one circuit. Of
[V0.2](PLAN.md#v02-the-roadside) the HUD, the laps with their checkpoints, and the trees and signs beside the
road, which the car can hit, are built. They need sprites of any size, which niceemu of nice_cpu V4.2
has, and a board does not have yet. `make help` lists what there is, and `make emu` and then `make play`
drive it in a window: the cursor keys steer, accelerate, and brake, Space is the handbrake, and Esc
ends it.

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

The game runs under [NiceMonMEGA65](https://github.com/MJoergen/NiceMonMEGA65) V4.1 or later on
the MEGA65. From its [doc/SYSTEM.md](https://github.com/MJoergen/NiceMonMEGA65/blob/main/doc/SYSTEM.md):

| Resource | What it gives |
|---|---|
| High-resolution mode | 640×512 pixels, 4 bits a pixel, 40960 words a picture, in the first 16 colors of the palette |
| Bitmap mode | 320×256 pixels, one byte a pixel, 20480 words a picture |
| Palette | 256 colors, each 24 bits (`0x00RRGGBB`) |
| Sprites | 128 sprites of 32×32 pixels, 16 colors of their own or 8 bits a pixel, on the 640×512 pixels of the high-resolution mode, magnified ×2 or mirrored by the hardware |
| CPU | NICE, 32 bits, 100 MHz: about 1.67 million cycles a frame at 60 frames a second |
| FPU | binary64, `MUL` about 15 cycles, `DIV` and `SQRT` about 40, plus the accesses |
| Frame counter | `0xFFFFFF10`, about 60 a second, counted at the start of the vertical blank |
| Input | The keys held down, at `0xFFFC0000`, so more keys can be held at once. The joystick ports are not connected, which is filed as an idea ([#277](https://github.com/MJoergen/NiceMonMEGA65/issues/277)) |
| Sound | FM synthesizer and samples |

The pictures and the sprites are not on the Nexys4DDR, so the game is for the MEGA65 only.

## Graphics

### Pseudo-3D first

The road is drawn as horizontal strips, from the horizon down to the bottom of the screen. Each
strip is a slice of the road at a distance `z`, and is drawn at the height `y = horizon + h / z`,
where `h` is the height of the camera. A curve shifts each strip sideways by an amount that grows
with the distance, and a hill moves the horizon. The road is a list of segments, each with its
curvature, its slope, and what stands beside it.

This fits the platform well:

- Each row of the picture is one color for the grass, the edge of the road, the road itself, and
  the lines, so a row is a few runs of words of the same value, 8 pixels a word. Drawing the whole
  picture of 640×512 pixels takes 0.51 to 0.54 million cycles in C, 31 to 32 % of a frame, by the
  estimates of [bench](bench/README.md#the-road-in-high-resolution), which an R6 confirms.
- The stripes along the road, which give the sense of speed, cost nothing: the strips change
  color every few segments.
- The sky and distant scenery are copied from a picture in the RAM, and scroll sideways with
  the curves.
- The cars, the trees, and the signs are sprites, each with 16 colors of its own. A sprite is 32
  of the picture's 640 columns, so a near car or tree is made of several. The hardware scales a
  sprite only by 2, so each object has a few pre-drawn sizes, chosen by its distance.
  [Sprites](#sprites) has how many that takes.

Nothing in it waits for hardware that is not built: the whole game of [Features](#features) is
pseudo-3D, without the [texture port](doc/TEXTURE_PORT.md).

### True 3D later

A [prototype](bench/README.md#true-3d) draws a scene like those of the early Need For Speed games, of
some 600 triangles. By the estimates of [bench](bench/README.md), in frames a second, and with the time
that is left for the game:

| Picture | What is drawn | In software | With the [texture port](doc/TEXTURE_PORT.md) |
|---|---|---|---|
| 640×512, 16 colors | The pseudo-3D road | 60, with 58 % left | The same, or with textures |
| 640×512, 16 colors | True 3D, a color a polygon | 30, with 49 to 56 % left | The same |
| 640×512, 16 colors | True 3D, with textures | 12 to 15 | 30, with 32 to 42 % left |
| 320×256, 256 colors | True 3D, a color a polygon | 60, with 30 to 38 % left | The same |
| 320×256, 256 colors | True 3D, with textures | 30, with 10 to 25 % left | 60, with 10 to 22 % left |

- **Without the port**, the pseudo-3D game is whole, and true 3D has polygons of one color each,
  dithered. What the port alone gives is textures in perspective at 640×512: on the polygons of true
  3D, and on the road, the ground, and a tunnel's walls of the pseudo-3D picture, which are bands of
  color without it. The second is not measured.
- **True 3D is 30 frames a second at 640×512**, with the port or without it. Only the pseudo-3D road
  reaches 60 there.
- **The port is a proposal**: the processor writes the two ends of a row of a polygon, and reads back
  the pixels, in perspective. It is decided once this game plays on a board
  ([#256](https://github.com/MJoergen/NiceMonMEGA65/issues/256)), so the game comes first, and
  without it.

True 3D is then a second renderer, which the prototype starts, with pictures of its own: textures,
and scenery of polygons. The cars are polygons too, as in the prototype, or stay sprites where no
hill or wall hides a part of them. The physics, the tracks, the opponents, and the sound carry
over, by the rules below.

### What keeps true 3D and the texture port open

Neither is chosen now. Five rules of the code, from the first version, make each a change in one
place:

1. **The track is a ribbon in the world.** It is a list of segments, each with its turn, its height,
   its width, and what stands beside it. A tool on the PC adds the turns up to the place and the
   heading of each segment, and checks that a circuit ends where it starts. The road renderer reads
   the turns and the heights, as `road.c` does, and the physics and the map read the places, as
   `poly.c` does. A track of turns alone, whose circuit does not close, could not be drawn in true 3D.
   The code steps from a segment to the next through one function, and never by adding one, so a
   road that parts into two is a second answer of that function.
2. **The game knows no pixels.** The cars, the opponents, and the collisions are in the coordinates
   of the world, and along and across the track. Only the renderer knows rows and columns. A car
   keeps the segment that it is on, and is not found from its place in the world alone, and a
   collision compares the heights too. So one road may cross over another.
3. **The renderer is one call**: from the camera, the track, and the objects to a picture in the RAM
   and a list of sprites, each an image, a place, and a distance. True 3D is a second renderer
   behind the same call. A sprite manager turns the list into the sprites of the hardware: it
   chooses their numbers, loads their images, and sets the masks. The call names the part of the
   picture to draw into, so two players on a split screen are two calls.
4. **The physics step by the frame counter**, and not by the pictures drawn, so a renderer of 30
   frames a second changes nothing in the game.
5. **A run of pixels is filled in one place, in a color of the port's kind**: a number of 8 bits,
   such as one of 32 colors at 8 levels of haze, which a table turns into dithered words of the
   picture's 16 colors, as `port.h` does for a span without a texture. With the port, a texture is
   one more way to fill a run. The palette, the table, and the picture in the RAM stay as they are,
   as the port only gives words back, and a program finds the port by its signature, so one program
   runs with it and without it.

The first tracks are plain circuits, with no hairpins and no crossings.
[Bridges, crossings, and forks](#bridges-crossings-and-forks) come later. A hairpin and a turn at a
crossing stay out, as a picture of rows cannot show them: they need true 3D. All the tracks of the
pseudo-3D game work in true 3D too.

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

1. The picture has no color 0 from the crest down, so all of the hill is foreground. The sky above
   the crest may have it, so the picture keeps its 16 colors.
2. A row of solid sprites with the bit "behind the foreground" has its top at the crest.
   Magnified by two, 10 of them cover the full width and 64 rows, and they share one image.
3. The sprites are numbered by distance: first the near objects, then the mask, then the objects
   beyond the crest.

[crest3.py](doc/mockups/crest3.py) tests it in `niceemu`, in the high-resolution mode and with
sprites of 16 colors, as [crest.py](doc/mockups/crest.py) does in the bitmap mode. It also writes
the programs for a board, and on an R6 the mask works as in `niceemu`. There `crest3_blink.bin`
shows, for 2 seconds each, the mask, the picture without it, and the mask in front of the picture, a
magenta band. All three looked right on the display, by eye, and the picture, the palettes, and the
sprites read back over the link as they were loaded. The picture stands still there. In the game
the crest moves, and the mask holds on the display too, by eye.

| Without the mask | With the mask |
|---|---|
| ![Without the mask](doc/mockups/crest3_without_mask.png) | ![With the mask](doc/mockups/crest3_with_mask.png) |

It takes 10 sprites for each crest in view, or fewer with a mask only below the objects that need
it. An object that reaches more than 64 rows below the crest needs a second row of masks, and one
that is hidden completely is not shown at all.

The mask is the way. If the sprites run short, the platform gets [more sprites](#sprites), as a mask
takes many of them and one image. A bottom limit for each sprite, the row of the grid from which it
is not drawn, would do without the mask. It was considered, and is not pursued.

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
- **The light.** The entrance shows daylight and darkness at once, so the tunnel's dark colors
  come out of the picture's 16, by dithering. A car has its own palette, so it can go dark as it
  enters.
- **The cost.** In the draft, a row below the horizon has about 11 runs of one color inside the
  tunnel, and about 8 on the downhill road. This is counted in the pictures, not timed on the
  board.
- **Hiding cars.** Where the entrance and the exit are straight, the cars stay inside the opening.
  In a sharp bend the wall hides part of a car, and a mask of sprites along the edge of the wall
  can do that, as at a crest.

The masks of the walls are sprites as those of the crests, out of the same [number](#sprites). A
left, a right, and a bottom limit for each sprite were considered here too, and are not pursued.

### Bridges, crossings, and forks

Later tracks are more than a loop: a figure of eight whose road crosses over itself on a bridge,
crossings at one level, and roads that part into two and meet again. None of them is drawn or
measured yet. This is how a picture of rows can show each:

- **A bridge, from below.** It is a beam across the picture with its pillars, drawn into the
  picture at its distance, over what is behind it. A mask along the beam hides the sprites beyond
  it, as at a crest.
- **A bridge, from above.** The road has railings, and the ground beside it is far below. Its rows
  show the valley, with the lower road as a band across it.
- **A crossing at one level.** The other road is a band of asphalt across the grass, over the rows
  of its distance, and the edge lines stop there. Its traffic is sprites that move sideways. The
  band is level, so the crossing looks square in the picture, whatever its angle on the map. The
  player drives straight through.
- **A turn at a crossing needs true 3D.** A turn into the other road is as sharp as a hairpin, and
  a picture of rows shows only the road ahead, with gentle curves. So a crossing where the player
  chooses a road comes with the renderer of true 3D, or not at all.
- **A fork.** The road widens and parts into two, each with its own curve. Their rows have two
  roads, so about twice the runs, until one road has left the picture. Where two roads meet, the
  same is seen from the other end. Both roads keep one height while both are in the picture, so
  that a row still hides what is behind it.

What they need from the first version is in rules 1 and 2 of the
[five](#what-keeps-true-3d-and-the-texture-port-open): the step from a segment to the next is one
function, a car keeps its segment, and a collision compares heights. The rest comes with them:

- The track tool lets a ribbon cross itself where the description says so, over a bridge or at one
  level.
- The race orders the cars by their distance to the finish, as the two roads of a fork differ in
  length.
- The map of the HUD draws all the roads.

In true 3D all three are plain geometry, and so is a turn at a crossing.

### Sprites

A sprite has the pixels of the picture, and is 32 of its 640 columns. Magnified by two it is 64,
with pixels as coarse as those of 320×256. [sprites.py](doc/mockups/sprites.py) counts what the
three [mock-ups](#mock-ups) would take, with each object cut into sprites at its size there:

| Mock-up | Magnified by two | At the picture's size |
|---|---|---|
| Day race | 57 sprites, 50 images | 97 sprites, 102 images |
| Night pursuit | 54 sprites, 54 images | 124 sprites, 126 images |
| Split screen at dusk | 72 sprites, 37 images | 106 sprites, 65 images |

The platform has 128 sprites, and 128 images of 16 colors, and a mask at a crest takes 10 sprites
more. So magnified they fit, and at the picture's size both run short in a busy scene. The player's
car of the day race alone is 24 sprites at the picture's size, and 6 magnified.

- **More sprites, with the same images.** If the sprites run short, the platform gets more of them,
  such as 256, and keeps its 128 images. Many sprites share an image: those of a mask, the two halves
  of a car, of which one is mirrored, and the trees on both sides of the road. The addresses are
  there: the words of 256 sprites end at `0xFFFD01FF`, and their palettes at `0xFFFD1FFF`, in words
  that are reserved for video today. It is filed as an idea
  ([#276](https://github.com/MJoergen/NiceMonMEGA65/issues/276)), and waits until the game needs
  it.
- **The images are those in view.** The others wait in the RAM, 128 words each, and are loaded as
  their objects come near. By the rate of the copy of a picture, 20 images in a frame take some
  11000 cycles, under 1 % of it. This is not measured.
- **Which objects are magnified** is a choice of the art, to make with the first sprites on a
  screen.
- **Scripts draw the images**, as they draw the mock-ups: the cars, and the objects beside the road.

### Frame rate and tearing

The aim is 60 frames a second, with the physics run at a fixed step tied to the frame counter.

A picture of the high-resolution mode takes all of the screen's memory, and the mode ignores the
display offset, so the display cannot switch between two pictures. It does not need to:

1. Draw the picture in the RAM, where it takes 40960 words, a third of it.
2. Wait for the frame counter to change, at the start of the vertical blank.
3. Write the positions of the sprites, and then copy the picture to the screen.

The copy takes 1.7 ms, 10 % of a frame, and the display takes 16 ms to show the picture, so the copy
stays ahead of the beam and nothing tears. The sprites must be written within some 0.6 ms of the
count, before the display reads them, so they go first.

By the [road benchmark](bench/README.md#the-road-in-high-resolution), drawing and copying take
about 42 % of a frame, so 60 whole frames a second fit, with some 0.96 million cycles left for the
sprites, the physics, the opponents, and the sound. An R6 confirms it for the road alone: the
slowest frame is within 0.1 % of the estimate, and 600 frames of driving missed none of the
display's.

Two other ways were considered:

- **Interlacing**, which draws every second row in each frame, as many games on the PlayStation 2
  did. It would save about a fifth of a frame. The display is not interlaced, so it shows
  the rows of two moments together, and moving edges look like a comb. It may be worth another look
  for true 3D, where a picture costs far more.
- **Two pictures of the road alone**, under a sky that both share, with a write of the display
  offset at the horizon. That was for the bitmap mode. The high-resolution mode has no room for
  it, and no offset.

60 frames a second is the most that the display shows, and 640×512 the most pixels that the
platform has.

### 640×512 pixels

The game is drawn in the high-resolution mode of NiceMonMEGA65 V4.1
([#255](https://github.com/MJoergen/NiceMonMEGA65/issues/255)): 640×512 pixels with 16 colors. This is
decided. 320×256 with 256 colors is no longer an option of the game's build.

- By the [benchmark](bench/README.md#the-road-in-high-resolution), drawing and copying the road take
  about 42 % of a frame, so 60 whole frames a second fit.
- The picture has 16 colors in all, and dithers between them. The sprites bring the others: those
  with 16 colors have palettes of their own. Those with 8 bits a pixel share the first 16 colors
  with the picture, so their own start at 16.
- Best would be both modes in one frame: the sky with 256 colors at 320×256, and from the horizon down
  the road at 640×512. The words of the two parts do not overlap. That needs a write of the mode word
  at the right row, by the program's own timing or, better, by the hardware.
- True 3D runs at 30 frames a second in this mode: in software with a color a polygon, and with
  textures by the [texture port](doc/TEXTURE_PORT.md), as in [True 3D later](#true-3d-later). Both
  dither, and then 16 colors are enough for textures and haze, as the
  [pictures](bench/README.md#flat-in-high-resolution) show.

The picture's 16 colors and the sprites' palettes are also used for effects that cost no drawing:
night and dusk by changing them, and flashes when a car is hit.

## Game play

### Mock-ups

Drafts of what the player could see. They are ideas, not a design to commit to, and those in
[Hills](#hills) and [Tunnels](#tunnels) belong with them. They are drawn at 320×256 pixels, from
before the high-resolution mode. The images, also enlarged 4×, and the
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
- Music: "Storm Drive" ([#1](https://github.com/MJoergen/nice_car/issues/1)), a player in C on the
  FM synthesizer, called once a frame. It can give up two of its eight channels, for the engine and
  the tires.
- A little shaking of the picture at high speed and off the road.

### Features

To build in this order, each one a version that can be played. [PLAN.md](PLAN.md) has the stages:

1. One car, one track with hills, alone against the clock. The physics and the road renderer,
   which has the four limits for [tunnels](#tunnels) from the start, by the
   [five rules](#what-keeps-true-3d-and-the-texture-port-open).
2. Opponents, driven by the computer, that follow a line along the road, with a little
   rubber-banding so the race stays close.
3. Several cars, with clearly different handling. Made-up cars, not real models.
4. Traffic, in both directions.
5. Several tracks: circuits, and tracks from one point to another through changing scenery,
   with tunnels that have straight entrances and gentle bends.
   Day, dusk, and night by the palette.
6. A championship, with points over several races.
7. Pursuit by the police.
8. Two players on a split screen, each a call of the renderer with its half of the picture.
9. Tracks that are more than a loop: a figure of eight with a bridge, crossings at one level with
   their traffic, and roads that part into two and meet again.

## Open questions

- Does the mask stay on the crest while both move? On an R6 it works with a picture that stands
  still. In the game, the sprites and the picture change in the same frame.
- How much of a frame do many sprites take, with the choice of their sizes and the loading of their
  images?
- Which objects are magnified, and how many [sprites](#sprites) and images does a busy scene then
  take? The count of the mock-ups says that 128 of each are few at the picture's size.
- Do the program, the picture, and the images of a track fit in the 128K words of the RAM? The
  picture takes 40960 of them, and 300 images take 38400.
- Is a road with textures worth the [texture port](doc/TEXTURE_PORT.md)? It is not measured, and the
  port is decided after the game plays on a board.
