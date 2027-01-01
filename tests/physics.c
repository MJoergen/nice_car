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
static const Track flat = { plain, PLAIN };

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

    // The laps, on the game's track: the line crossed back and forth is no lap
    Game g;
    game_start(&g);
    for (int n = 0; n < 200; n++)
        game_step(&g, KEY_BRAKE);
    int back = g.car.place.seg;
    for (int n = 0; n < 600; n++)
        game_step(&g, KEY_GAS);
    check(back > track_first.count / 2 && g.car.place.seg < 100 && g.laps == 0, "back over the line and ahead is no lap", g.laps);
    return failed != 0;
}
