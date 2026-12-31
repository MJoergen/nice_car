// Fixed point of 16.16, and angles as a part of 2^32 of a turn, clockwise.
#ifndef FIX_H
#define FIX_H

#include <stdint.h>

typedef int32_t Fix;
typedef uint32_t Angle;

#define FIX(x) ((Fix)((x) * 65536.0 + ((x) < 0 ? -0.5 : 0.5))) // of a constant alone
#define ANGLE_RAD 683565276 // 2^32 / (2 pi), the angle of 1 rad

static inline Fix fix_mul(Fix a, Fix b) { return (Fix)((int64_t)a * b >> 16); }
static inline Fix fix_div(Fix a, Fix b) { return (Fix)((int64_t)a * 65536 / b); }
static inline Fix fix_clamp(Fix x, Fix low, Fix high)
{
    return x < low ? low : x > high ? high : x;
}
static inline Fix fix_abs(Fix x) { return x < 0 ? -x : x; }
// x moved towards to, by step at most
static inline Fix fix_toward(Fix x, Fix to, Fix step)
{
    return x < to ? (to - x < step ? to : x + step) : (x - to < step ? to : x - step);
}

Fix fix_sin(Angle a);
Fix fix_cos(Angle a);
// The angle of a number of radians, and back, from half a turn left to half right
static inline Angle angle_of(Fix rad) { return (Angle)((int64_t)rad * ANGLE_RAD >> 16); }
static inline Fix angle_rad(Angle a) { return (Fix)((int64_t)(int32_t)a * 411775 >> 32); }

#endif
