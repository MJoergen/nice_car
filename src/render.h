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

// A thing in the world, at a point on the ground
typedef struct {
    Fix x, y, height;
    int image;
} Object;

// A sprite to show: an image, the place of its object's point in the
// picture, and its distance
typedef struct {
    int image, x, y;
    Fix distance;
} Shown;

// A crest in view: its row, and its distance, for a mask
typedef struct {
    int row;
    Fix distance;
} Crest;
#define CRESTS 8 // the most in a list

void render_setup(void);
void render(const Part *part, const Camera *camera, const Track *track, const Object *objects,
            int count, uint32_t *picture, Shown *shown, int *shown_count, Crest *crests,
            int *crest_count);

#endif
