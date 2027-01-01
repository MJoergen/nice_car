// The renderer's call: one view into the picture, and a list of sprites.
#ifndef RENDER_H
#define RENDER_H

#include "track.h"

#define PICTURE_W 640
#define PICTURE_H 512
#define PICTURE_ROW 80 // the words of a row, of 8 pixels each
#define FOCAL 320      // the focal length in pixels, as in art/car.py

// The part of the picture to draw into: all of it, or half of it for a split
// screen. x and w are multiples of 8.
typedef struct { int x, y, w, h; } Part;

// Where the view is from: a point of the world, and its place on the track
typedef struct {
    Fix x, y, height;
    Angle heading;
    Fix pitch; // how much it looks up: the climb in a metre
    Place place;
} Camera;

// A car in the world, at a point on the ground. What stands beside the road is
// in the track.
typedef struct {
    Fix x, y, height;
    int image; // that of its turn, as car_image gives it
} Object;

// An object to show: its kind, which is a THING_ or SHOWN_CAR, the image of a car, or
// 1 for a thing at the right of the road and else 0, the place in the picture of its point on the ground, its distance, and the pixels
// of a metre there
enum { SHOWN_CAR = THING_KINDS };
typedef struct {
    int kind, image, x, y;
    Fix distance, scale;
} Shown;
#define SHOWN 128 // the most in a list

// A crest in view: its row, and its distance, for a mask
typedef struct {
    int row;
    Fix distance;
} Crest;
#define CRESTS 8 // the most in a list

// What a view has for the sprites, both from near to far
typedef struct {
    Shown shown[SHOWN];
    Crest crests[CRESTS];
    int count, crest_count;
} View;

void render_setup(void);
void render(const Part *part, const Camera *camera, const Track *track, const Object *cars,
            int count, uint32_t *picture, View *view);

#endif
