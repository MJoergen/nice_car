#include "physics.h"
#include "tables_math.h"

// The car. Forces are for each kilogram of it, so they are in m/s^2.
#define GRAVITY FIX(9.81)
#define FRONT FIX(1.2)       // metres from its middle to the front axle
#define REAR FIX(1.3)        // and to the rear one
#define BASE FIX(2.5)        // the wheelbase
#define GRIP_ROAD FIX(13.5)  // the most sideways force, 1.35 g, of a car that is slow
#define GRIP_GRASS FIX(6.0)
#define WING 2               // the grip grows by 0.00003 of the square of the speed: 9 % at 200 km/h
#define DRAG 34              // 0.00052 of the square of the speed, in 16.16
#define ROLL FIX(0.15)
#define ENGINE_BRAKE FIX(0.8)
#define BRAKE FIX(11.0)
#define SLOWEST FIX(5.0)     // slip angles are as at this speed below it, so the car can stand
#define BACKWARD FIX(5.0)    // the most speed in reverse
#define EDGE FIX(24.0)       // the metres from the middle of the road that the car can get to

// The weight that braking moves to the front axle, and the gas to the rear one: a
// part of it for each m/s^2, the height of the middle of the car over its wheelbase
// and the gravity. 0.2 m is lower than a real car's. With 0.3 the brakes in a fast
// turn spin the car within a second, which is too much for keys.
#define LOAD FIX(0.2 / 2.5 / 9.81)
#define HAND_GRIP FIX(0.45)  // what the handbrake leaves of the rear tires' sideways grip
#define HAND_BRAKE FIX(0.3)  // what it slows the car by, as a part of the grip

// The sides of the car from its middle, for what it runs into
#define LONG FIX(2.15)
#define WIDE FIX(0.95)
#define BOUNCE FIX(0.3)      // the part of the speed that it comes back with

// The driving aids
#define SLIP FIX(0.11)       // the slip angle that a key asks of the front tires, just under their peak
#define STEER_MOST FIX(0.45) // how far the wheels turn
#define CATCH FIX(0.85)      // how much the wheels follow a slide by themselves
#define CALM FIX(2.0)        // the damping of the spin, a second
#define REAR_GRIP FIX(1.08)  // the rear tires grip more, so the car runs wide before it spins

// The speed of each gear at 7000 revolutions a minute, in m/s, and its force
// at the most torque. The power is about 180 W for each kilogram.
static const Fix gear_speed[GEARS + 1] = { 0, FIX(18), FIX(29), FIX(41), FIX(55), FIX(73) };
static const Fix gear_force[GEARS + 1] = { 0, FIX(12.4), FIX(7.9), FIX(5.6), FIX(4.2), FIX(3.2) };
// The torque at 0, 1000, and so on to 8000 revolutions a minute, of the most
static const Fix torque[9] = {
    FIX(0.60), FIX(0.65), FIX(0.76), FIX(0.88), FIX(0.96), FIX(1.0), FIX(0.97), FIX(0.86), 0
};
#define UP FIX(6.8)          // the automatic gearbox: thousands of revolutions a minute
#define DOWN FIX(4.0)
#define SHIFT 9              // the steps that a change of gears takes

// The part of a tire's grip that it gives at a slip angle
static Fix tire(Fix slip)
{
    Fix a = fix_abs(slip);
    if (a >= FIX(1.0) - 1)
        a = FIX(1.0) - 1;
    int i = a >> 10;
    Fix f = tire_table[i] + (Fix)(((tire_table[i + 1] - tire_table[i]) * (a & 1023)) >> 10);
    return slip < 0 ? -f : f;
}

void car_start(Car *car, const Track *track, int seg, Fix across)
{
    const Segment *s = &track->segments[seg];
    *car = (Car){ .x = s->x + fix_mul(across, s->cos), .y = s->y - fix_mul(across, s->sin),
                  .heading = s->heading, .gear = 1, .place = { seg, 0, across } };
}

// The force of the engine, with the automatic gearbox
static Fix engine(Car *car, int gas)
{
    car->rpm = fix_mul(fix_div(car->speed < 0 ? 0 : car->speed, gear_speed[car->gear]), FIX(7.0));
    if (car->shift > 0) {
        car->shift--;
        return 0;
    }
    if (car->rpm > UP && car->gear < GEARS)
        car->gear++, car->shift = SHIFT;
    else if (car->rpm < DOWN && car->gear > 1 && car->speed < fix_mul(gear_speed[car->gear - 1], FIX(0.8)))
        car->gear--, car->shift = gas ? SHIFT / 2 : 0;
    if (!gas)
        return car->speed > 0 ? -ENGINE_BRAKE : 0;
    int i = car->rpm >> 16;
    if (i > 7)
        return 0;
    Fix t = torque[i] + fix_mul(torque[i + 1] - torque[i], car->rpm & 0xFFFF);
    return fix_mul(gear_force[car->gear], t);
}

// Runs into what stands beside the road near the car. A thing is a circle and the
// car a box. The side that is the least way into it is pushed out, the speed into
// the thing turns around and most of it is lost, and the car turns about the
// place of the hit.
static const Fix thing_radius[THING_KINDS] = {
    [THING_TREE] = FIX(0.5), [THING_PINE] = FIX(0.5), [THING_POST] = FIX(0.2), [THING_SIGN] = FIX(1.2),
    [THING_CHEVRON] = FIX(0.8),
};

static void collide(Car *car, const Track *track)
{
    int seg = track_step(track, track_step(track, car->place.seg, -1), -1), moved = 0;
    Fix sn = fix_sin(car->heading), cs = fix_cos(car->heading);
    for (int i = 0; i < 5; i++, seg = track_step(track, seg, 1)) {
        const Segment *s = &track->segments[seg];
        for (int n = track->first_thing[seg]; n < track->first_thing[seg + 1]; n++) {
            const Thing *t = &track->things[n];
            Fix dx = s->x + fix_mul(t->along, s->sin) + fix_mul(t->across, s->cos) - car->x;
            Fix dy = s->y + fix_mul(t->along, s->cos) - fix_mul(t->across, s->sin) - car->y;
            Fix ahead = fix_mul(dx, sn) + fix_mul(dy, cs), side = fix_mul(dx, cs) - fix_mul(dy, sn);
            Fix in = LONG + thing_radius[t->kind] - fix_abs(ahead);
            Fix in_side = WIDE + thing_radius[t->kind] - fix_abs(side);
            if (in <= 0 || in_side <= 0)
                continue;
            moved = 1;
            if (in < in_side) { // its front or its rear
                Fix out = ahead > 0 ? -in : in;
                car->x += fix_mul(out, sn), car->y += fix_mul(out, cs);
                if ((car->speed > 0) == (ahead > 0) && car->speed) {
                    car->hits++;
                    // A thing at its right holds the right side, so it turns there.
                    car->spin += fix_mul(fix_mul(car->speed, side), FIX(0.06));
                    car->speed = -fix_mul(car->speed, BOUNCE);
                }
            } else {
                Fix out = side > 0 ? -in_side : in_side;
                car->x += fix_mul(out, cs), car->y -= fix_mul(out, sn);
                if ((car->side > 0) == (side > 0) && car->side) {
                    car->hits++;
                    car->spin -= fix_mul(fix_mul(car->side, ahead), FIX(0.06));
                    car->side = -fix_mul(car->side, BOUNCE);
                    car->speed -= car->speed / 8; // it scrapes along
                }
            }
            car->spin = fix_clamp(car->spin, -FIX(3), FIX(3));
        }
    }
    if (moved)
        track_find(track, &car->place, car->x, car->y);
}

// The angle of the wheels. A key asks for a slip angle of the front tires, and
// the wheels follow by themselves where these go, so they never slip more
// than they grip, and turn against a slide.
static void steering(Car *car, unsigned keys)
{
    int way = !!(keys & KEY_RIGHT) - !!(keys & KEY_LEFT);
    // All the way in 1/5 s, and back a little faster
    car->ask = fix_toward(car->ask, way * SLIP, SLIP / (way ? 12 : 8));
    Fix u = fix_abs(car->speed) < SLOWEST ? SLOWEST : fix_abs(car->speed);
    Fix goes = car->speed > 0 ? fix_div(car->side + fix_mul(FRONT, car->spin), u) : 0;
    // A slow car turns as its wheels point, and not by slip.
    Fix slow = u < FIX(15) ? fix_mul(FIX(15) - u, FIX(0.25)) : 0;
    car->steer = fix_clamp(car->ask + fix_mul(car->ask, slow) + fix_mul(CATCH, goes), -STEER_MOST, STEER_MOST);
}

void car_step(Car *car, const Track *track, unsigned keys)
{
    const Segment *s = &track->segments[car->place.seg];
    car->grass = fix_abs(car->place.across) > s->half + FIX(0.6);
    Fix grip = car->grass ? GRIP_GRASS : GRIP_ROAD;
    grip += fix_mul(grip, fix_mul(fix_mul(car->speed, car->speed), WING));
    int gas = !!(keys & KEY_GAS), brake = !!(keys & KEY_BRAKE), hand = !!(keys & KEY_HAND);
    steering(car, keys);

    // Ahead. The brake drives the car backwards once it stands.
    Fix u = car->speed, v = car->side;
    Fix ahead = engine(car, gas && !brake), against = ROLL + fix_mul(fix_mul(u, u), DRAG);
    if (car->grass)
        against += FIX(1.0) + fix_mul(fix_abs(u), FIX(0.12));
    if (hand)
        ahead = 0, against += fix_mul(HAND_BRAKE, grip);
    car->braking = brake && u > 0;
    if (car->braking)
        ahead = 0, against += BRAKE < grip ? BRAKE : grip;
    else if (brake)
        ahead = u > -BACKWARD ? -FIX(3.0) : 0;
    ahead = fix_clamp(ahead, -grip, fix_mul(grip, FIX(0.75)));
    // The weight moves with the force of the tires, in some 1/10 s
    Fix push = u > 0 ? ahead - against : u < 0 ? ahead + against : 0;
    car->load += (fix_mul(-fix_clamp(push, -grip, grip), LOAD) - car->load) / 6;
    ahead -= fix_mul(fix_mul(GRAVITY, track_slope(track, &car->place)), fix_cos(car->heading - s->heading));

    // Sideways: the slip angles of the axles, and the forces of their tires
    Fix w = fix_abs(u) < SLOWEST ? SLOWEST : fix_abs(u);
    Fix front = fix_div(v + fix_mul(FRONT, car->spin) - fix_mul(car->steer, u), w);
    Fix rear = fix_div(v - fix_mul(REAR, car->spin), w);
    Fix rear_grip = fix_mul(grip, hand ? HAND_GRIP : REAR_GRIP);
    Fix ff = -fix_mul(fix_mul(grip, FIX(1.3 / 2.5) + car->load), tire(front));
    Fix fr = -fix_mul(fix_mul(rear_grip, FIX(1.2 / 2.5) - car->load), tire(rear));

    // The velocity is along the axes of the car, which turn with it.
    u += (ahead + fix_mul(car->spin, v)) / STEPS;
    u = fix_toward(u, 0, against / STEPS);
    v += (ff + fr - fix_mul(car->spin, u)) / STEPS;
    // The inertia of the spin is that of a mass at both axles, 1.2 * 1.3
    Fix twist = fix_div(fix_mul(FRONT, ff) - fix_mul(REAR, fr), FIX(1.56));
    car->spin += (twist - fix_mul(CALM, car->spin)) / STEPS;
    car->speed = u, car->side = v;

    car->heading += angle_of(car->spin / STEPS);
    Fix sn = fix_sin(car->heading), cs = fix_cos(car->heading);
    car->x += (fix_mul(u, sn) + fix_mul(v, cs)) / STEPS;
    car->y += (fix_mul(u, cs) - fix_mul(v, sn)) / STEPS;
    track_find(track, &car->place, car->x, car->y);

    // A car far from the road is held there and loses speed.
    Fix over = fix_abs(car->place.across) - EDGE;
    if (over > 0) {
        s = &track->segments[car->place.seg];
        if (car->place.across < 0)
            over = -over;
        car->x -= fix_mul(over, s->cos), car->y += fix_mul(over, s->sin);
        car->place.across -= over;
        car->speed -= car->speed / 16;
    }
    collide(car, track);
}
