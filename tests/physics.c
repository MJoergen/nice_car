// The tests of the physics, on the PC: small cases with known answers.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "game.h"

static int failed;
static void check(int ok, const char *what, double value)
{
    printf("%s %s: %.4f\n", ok ? "PASS" : "FAIL", what, value);
    failed += !ok;
}

static double real(Fix x) { return x / 65536.0; }

// A track with no bend and no hill, whose ends do not meet, but which is
// longer than any test drives
#define PLAIN 1024
static Segment plain[PLAIN];
// Nothing stands beside it, but for the tests of a hit: one thing
static Thing thing;
static uint16_t first_things[PLAIN + 1];
static const Track flat = { .segments = plain, .count = PLAIN, .things = &thing, .first_thing = first_things };

// Puts a thing at a segment, or takes it away if this is PLAIN
static void stand(int seg, Fix across, int kind)
{
    thing = (Thing){ 0, across, kind };
    for (int i = 0; i <= PLAIN; i++)
        first_things[i] = i > seg;
}

static void lay(Fix half, double climb)
{
    for (int i = 0; i < PLAIN; i++)
        plain[i] = (Segment){ .y = FIX(SEG) * i, .cos = FIX(1), .half = half,
                              .height = (Fix)(climb * SEG * i * 65536) };
}

static void drive(Car *car, unsigned keys, int steps)
{
    while (steps--)
        car_step(car, &flat, keys);
}

int main(void)
{
    Car car, old;
    // A road so wide that no turn leaves it
    lay(FIX(1000), 0);
    car_start(&car, &flat, 0, 0);
    old = car;
    drive(&car, 0, 600);
    check(car.x == old.x && car.y == old.y && car.heading == old.heading && !car.speed && !car.side,
          "a car at rest stays at rest, m/s", real(car.speed));
    drive(&car, KEY_LEFT, 600);
    check(car.x == old.x && car.y == old.y && !car.spin, "and also with its wheels turned, rad/s", real(car.spin));

    // The top speed: where the engine's force is that of the drag
    drive(&car, KEY_GAS, 10);
    int to100 = 10;
    for (; car.speed < FIX(100 / 3.6); to100++)
        drive(&car, KEY_GAS, 1);
    check(to100 > 150 && to100 < 300, "0 to 100 km/h, s", to100 / 60.0);
    Fix top = 0;
    for (int i = 0; i < 6000; i++) {
        if (car.place.seg > PLAIN - 100) // back to the start of the road
            car.y -= FIX(SEG) * 500, car.place.seg -= 500;
        drive(&car, KEY_GAS, 1);
        top = car.speed;
    }
    drive(&car, KEY_GAS, 60);
    check(abs(car.speed - top) < FIX(0.05), "it settles, change in a second", real(car.speed - top));
    double v = real(top), rpm = v / 73 * 7, i = floor(rpm), t[] = { .60, .65, .76, .88, .96, 1.0, .97, .86, 0 };
    double push = 3.2 * (t[(int)i] + (t[(int)i + 1] - t[(int)i]) * (rpm - i)), drag = 0.15 + v * v * 34 / 65536;
    check(car.gear == GEARS && fabs(push - drag) < 0.05, "the top speed is where drag takes all, km/h", v * 3.6);

    // Coasting: slower at each step, down to a stop, and never backwards
    car.y = 0, car.place = (Place){ 0 };
    int slower = 1, steps = 0;
    for (; car.speed > 0 && steps < 20000; steps++) {
        Fix was = car.speed;
        if (car.place.seg > PLAIN - 100)
            car.y -= FIX(SEG) * 500, car.place.seg -= 500;
        drive(&car, 0, 1);
        slower &= car.speed < was;
    }
    drive(&car, 0, 60);
    check(slower && car.speed == 0, "a car that coasts slows down and stops, s", steps / 60.0);

    // Braking from 30 m/s at 11 m/s^2 takes some 41 m
    car_start(&car, &flat, 0, 0);
    car.speed = FIX(30), car.gear = 3;
    while (car.speed > 0)
        drive(&car, KEY_BRAKE, 1);
    check(real(car.y) > 36 && real(car.y) < 42, "braking from 108 km/h, m", real(car.y));
    drive(&car, KEY_BRAKE, 300);
    check(car.speed < -FIX(4) && car.speed > -FIX(6), "and then it reverses, m/s", real(car.speed));

    // A steady turn holds its radius, and its force is what the tires give
    for (int way = 0; way < 2; way++) {
        car_start(&car, &flat, 512, 0);
        car.speed = FIX(25), car.gear = 2;
        double radius[2], low = 1e9, high = 0;
        for (int n = 0; n < 360; n++) {
            car.speed = FIX(25); // held, for the test
            drive(&car, way ? KEY_RIGHT : KEY_LEFT, 1);
            if (n >= 180) {
                double r = hypot(real(car.speed), real(car.side)) / fabs(real(car.spin));
                low = r < low ? r : low, high = r > high ? r : high;
            }
        }
        radius[way] = (low + high) / 2;
        check(high - low < 0.02 * low && (car.spin > 0) == way, way ? "a right turn holds its radius, m" : "a left turn holds its radius, m", radius[way]);
        double g = 25 * 25 / radius[way];
        check(g > 0.85 * 13.8 && g < 1.08 * 13.8, "its force is within the grip, m/s^2", g);
    }

    // At 200 km/h the wing helps, so the turn is tighter than the 250 m of a car without it
    car_start(&car, &flat, 512, 0);
    for (int n = 0; n < 240; n++) {
        car.speed = FIX(55.56), car.gear = 5;
        drive(&car, KEY_RIGHT, 1);
    }
    double fast = 55.56 / real(car.spin);
    check(fast > 205 && fast < 235, "a turn at 200 km/h, its radius in m", fast);
    check(atan2(fabs(real(car.side)), 55.56) < 0.14, "and it does not slide, m/s", real(car.side));

    // Let go, at speed: the car goes straight again by itself
    drive(&car, 0, 60);
    check(abs(car.spin) < FIX(0.02) && abs(car.side) < FIX(0.3), "after the turn it runs straight, rad/s", real(car.spin));
    // Thrown sideways, it catches itself
    car_start(&car, &flat, 512, 0);
    car.speed = FIX(35), car.side = FIX(12), car.spin = FIX(1), car.gear = 3;
    drive(&car, 0, 180);
    check(abs(car.spin) < FIX(0.05) && abs(car.side) < FIX(0.5), "a slide ends within 3 s, m/s", real(car.side));

    // A hill: slower up than on the flat, and it rolls back down
    Fix speed[3];
    for (int k = 0; k < 3; k++) {
        lay(FIX(1000), (k - 1) * 0.05);
        car_start(&car, &flat, 0, 0);
        drive(&car, KEY_GAS, 300);
        speed[k] = car.speed;
    }
    check(speed[0] > speed[1] && speed[1] > speed[2], "down, flat, and up, m/s after 5 s", real(speed[2]));
    car_start(&car, &flat, 100, 0);
    drive(&car, 0, 120);
    check(car.speed < 0, "a car on a hill rolls back, m/s", real(car.speed));

    // The grass: slower, and with less grip
    lay(FIX(5.6), 0);
    car_start(&car, &flat, 0, FIX(12));
    drive(&car, KEY_GAS, 400);
    check(car.grass == 1 && car.speed < speed[1] * 3 / 4, "on the grass, m/s", real(car.speed));
    drive(&car, KEY_GAS | KEY_LEFT, 600);
    check(abs(car.place.across) <= FIX(24.1), "nothing gets far from the road, m", real(car.place.across));

    // The weight: a steady brake moves it to the front, the gas to the rear
    lay(FIX(1000), 0);
    car_start(&car, &flat, 0, 0);
    car.speed = FIX(30), car.gear = 3;
    drive(&car, KEY_BRAKE, 60);
    check(fabs(real(car.load) - 11.5 * 0.2 / 2.5 / 9.81) < 0.01, "braking moves weight to the front, its part", real(car.load));
    car_start(&car, &flat, 0, 0);
    drive(&car, KEY_GAS, 60);
    check(car.load < -FIX(0.05), "and the gas to the rear", real(car.load));
    drive(&car, 0, 6000);
    check(abs(car.load) < FIX(0.001), "and it is back at rest", real(car.load));
    // The brakes turn the car in: more spin than without them, for 1/4 s
    Fix spin[2];
    for (int k = 0; k < 2; k++) {
        car_start(&car, &flat, 512, 0);
        car.speed = FIX(30), car.gear = 3;
        drive(&car, KEY_RIGHT, 60);
        drive(&car, KEY_RIGHT | (k ? KEY_BRAKE : 0), 15);
        spin[k] = fix_div(car.spin, car.speed); // the turn in a metre
    }
    check(spin[1] > fix_mul(spin[0], FIX(1.1)), "braking in a turn tightens it, times", real(fix_div(spin[1], spin[0])));

    // The handbrake swings the car around, and it catches itself when let go
    car_start(&car, &flat, 512, 0);
    car.speed = FIX(25), car.gear = 2;
    drive(&car, KEY_RIGHT | KEY_HAND, 45);
    double slide = atan2(-real(car.side), real(car.speed));
    check(slide > 0.25 && slide < 1.2, "the handbrake in a turn swings the car, rad", slide);
    drive(&car, KEY_GAS, 180);
    check(abs(car.spin) < FIX(0.1) && abs(car.side) < FIX(1), "and it holds again within 3 s, m/s", real(car.side));

    // Things beside the road: head on, and with one corner
    for (int k = -1; k <= 1; k++) {
        stand(20, k * FIX(1), THING_TREE);
        car_start(&car, &flat, 10, 0);
        car.speed = FIX(20), car.gear = 2;
        Fix most = 0, turned = 0;
        for (int n = 0; n < 240; n++) {
            drive(&car, KEY_GAS, 1);
            if (car.hits && !turned)
                turned = car.spin;
            if (!k && car.y > most)
                most = car.y;
        }
        check(car.hits > 0 && (k ? (turned > 0) == (k > 0) && turned : turned == 0),
              k < 0 ? "a tree at the left turns the car left, rad/s" : k ? "and one at the right to the right" : "head on it does not turn", real(turned));
        if (!k)
            check(most < FIX(80 - 2.6), "and nothing gets through the tree, m", real(most));
    }
    stand(20, FIX(3), THING_TREE);
    car_start(&car, &flat, 10, 0);
    drive(&car, KEY_GAS, 300);
    check(car.hits == 0 && car.y > FIX(90), "a tree that is not in the way is not hit", car.hits);
    stand(PLAIN, 0, 0);

    // The laps, on the game's track: the line crossed back and forth is no lap
    Game g;
    game_start(&g);
    for (int n = 0; n < 200; n++)
        game_step(&g, KEY_BRAKE);
    int back = g.car.place.seg;
    for (int n = 0; n < 600; n++)
        game_step(&g, KEY_GAS);
    check(back > track_first.count / 2 && g.car.place.seg < 100 && g.laps == 0, "back over the line and ahead is no lap", g.laps);
    // A lap with every segment passed, and one that leaves a checkpoint out
    for (int skip = 0; skip < 2; skip++) {
        const Track *t = &track_first;
        game_start(&g);
        for (int seg = 0, n = 0; n <= t->count; n++, seg = track_step(t, seg, 1)) {
            if (skip && n >= t->checks[1] - 2 && n <= t->checks[1] + 20)
                continue;
            game_step(&g, 0);
            // At the end of each segment, and a step over its end
            int next = track_step(t, seg, 1);
            g.car.place = (Place){ seg, FIX(SEG) - 1, 0 };
            g.car.x = t->segments[next].x, g.car.y = t->segments[next].y;
            g.car.heading = t->segments[next].heading;
            g.car.speed = FIX(20), g.car.side = g.car.spin = 0;
        }
        check(g.laps == !skip, skip ? "a lap without one of the checkpoints does not count" : "a lap counts", g.laps);
    }
    return failed != 0;
}
