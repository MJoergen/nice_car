// The track as the game reads it: a ribbon in the world.
#ifndef TRACK_H
#define TRACK_H

#include "fix.h"

#define SEG 4 // the metres of a segment, as in tools/track.py

// A segment at its start, all in metres. A heading is clockwise from y.
typedef struct {
    Fix x, y, height;
    Angle heading;
    Fix sin, cos;  // of the heading
    Fix turn;      // to the next segment's heading, in rad to the right
    Fix half;      // half the width of the road
} Segment;

typedef struct {
    const Segment *segments;
    int count; // a multiple of 4, as the stripes repeat so
} Track;

// A place on the track: its segment, the metres along it, 0 to SEG, and
// across it from the middle, to the right
typedef struct {
    int seg;
    Fix along, across;
} Place;

extern const Track track_first;

// The segment after seg, way 1, or before it, way -1. All that goes along
// the track goes through here, and nothing adds one to a segment, so that a
// fork can be a second answer.
static inline int track_step(const Track *t, int seg, int way)
{
    seg += way;
    return seg == t->count ? 0 : seg < 0 ? t->count - 1 : seg;
}

// Moves p from the segment that it has to the one of the point x, y, a few
// segments away at most
void track_find(const Track *t, Place *p, Fix x, Fix y);

Fix track_height(const Track *t, const Place *p);
// How much the road climbs in a metre
Fix track_slope(const Track *t, const Place *p);

#endif
