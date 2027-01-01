// The car: a model in two dimensions, a step for each frame of the display.
#ifndef PHYSICS_H
#define PHYSICS_H

#include "track.h"

#define STEPS 60 // a second

// The keys that a step reads
enum { KEY_LEFT = 1, KEY_RIGHT = 2, KEY_GAS = 4, KEY_BRAKE = 8, KEY_HAND = 16 };

// All of it is int32_t, so that a test can hash it, print it, and set it.
typedef struct {
    Fix x, y;        // the place of its middle, in metres
    Angle heading;
    Fix speed, side; // the velocity ahead, and to the car's right, in m/s
    Fix spin;        // the rate of turn, in rad/s to the right
    Fix ask;         // the slip angle that the keys ask of the front tires
    Fix steer;       // the angle of the front wheels, in rad to the right
    Fix load;        // the part of the weight that moved to the front axle
    int32_t gear;    // 1 to GEARS
    int32_t shift;   // the steps until the clutch is in again
    Fix rpm;         // in thousands
    int32_t braking; // the brake lamps
    int32_t grass;   // 1 beside the road
    int32_t hits;    // how often it ran into something
    Place place;
} Car;

#define GEARS 5

void car_start(Car *car, const Track *track, int seg, Fix across);
void car_step(Car *car, const Track *track, unsigned keys);

#endif
