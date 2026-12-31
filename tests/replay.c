// Plays the recorded drive (tests/drive.keys) with no display's pace, on the PC and
// in niceemu, for the tests. A line on the console says what to do:
//
//     s                 a hash of the state at each second, and the last state
//     p FIRST N STEP    a hash of N pictures and their sprites, STEP steps apart
//     d FIRST N STEP    on the PC, the words of the state at such steps
//     c WORDS...        the state, in hex: one frame from it, whose three phases,
//                       the step, the drawing, and the sprites with the copy,
//                       are marked for nice_cpu's pipecycles.py
//     a                 on the PC, drives by itself and prints the keys

#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "game.h"
#include "tables_ink.h"
#include "drive.h"

#ifdef __wasm__
#include <nice.h>
#define MARK() ((void)nice_peek(NICE_INSTR_LO))
#else
#define MARK() ((void)0)
#endif

static uint32_t picture[PICTURE_ROW * PICTURE_H];
static Game game;

// The keys of a step: the drive is runs of steps with the same keys
static unsigned keys_at(int step)
{
    static int run, end = -1;
    if (end < 0 || step == 0)
        run = 0, end = drive_runs[0][0];
    while (step >= end && run + 1 < DRIVE_RUNS)
        end += drive_runs[++run][0];
    return step < end ? drive_runs[run][1] : 0;
}

static uint32_t mix(uint32_t h, const uint32_t *w, int n)
{
    for (int i = 0; i < n; i++)
        h = (h ^ w[i]) * 16777619u;
    return h;
}

static uint32_t next_word(void)
{
    uint32_t v = 0;
    int c;
    while ((c = getchar()) == ' ')
        ;
    for (; c > ' '; c = getchar())
        v = v << 4 | (uint32_t)(c <= '9' ? c - '0' : (c | 32) - 'a' + 10);
    return v;
}

static int next_number(void)
{
    int v = 0, c;
    while ((c = getchar()) == ' ')
        ;
    for (; c >= '0' && c <= '9'; c = getchar())
        v = v * 10 + c - '0';
    return v;
}

static void print_state(void)
{
    const uint32_t *w = (const uint32_t *)&game;
    for (unsigned i = 0; i < GAME_WORDS; i++)
        printf("%08X%c", (unsigned)w[i], i + 1 < GAME_WORDS ? ' ' : '\n');
}

#ifndef __wasm__
// A driver for the recording: it aims at a point ahead on the road, and
// brakes for the bends to come.
static unsigned pilot(void)
{
    const Track *t = &track_first;
    const Car *car = &game.car;
    double v = car->speed / 65536.0, ahead = 8 + v * 0.55;
    int seg = car->place.seg;
    for (int i = 0; i < (int)(ahead / SEG); i++)
        seg = track_step(t, seg, 1);
    const Segment *s = &t->segments[seg];
    double dx = (s->x - car->x) / 65536.0, dy = (s->y - car->y) / 65536.0;
    double sn = fix_sin(car->heading) / 65536.0, cs = fix_cos(car->heading) / 65536.0;
    double side = dx * cs - dy * sn, front = dx * sn + dy * cs;
    double bend = 2 * side / (side * side + front * front), want = bend * v; // the spin
    double spin = car->spin / 65536.0;
    unsigned keys = 0;
    if (want - spin > 0.05 + 0.02 * (car->steer > 0))
        keys |= KEY_RIGHT;
    if (want - spin < -0.05 - 0.02 * (car->steer < 0))
        keys |= KEY_LEFT;
    double most = 100;
    seg = car->place.seg;
    for (int i = 0; i < 45; i++) {
        double turn = abs(t->segments[seg].turn) / 65536.0 / SEG;
        double limit = turn > 1e-4 ? 10.2 / turn : 1e9, m = limit + 2 * 7.5 * i * SEG;
        if (m < most * most)
            most = sqrt(m);
        seg = track_step(t, seg, 1);
    }
    if (v < most - 0.5)
        keys |= KEY_GAS;
    else if (v > most + 1)
        keys |= KEY_BRAKE;
    return keys;
}

static void drive_alone(void)
{
    unsigned last = 0;
    int n = 0, total = 0;
    printf("# Steps, and the keys held: L left, R right, G gas, B brake, - none\n");
    // Two laps, and then onto the grass, a stop, and backwards
    for (;; total++) {
        unsigned k = total % 5 ? last : pilot(); // hands are not faster
        if (game.laps == 2) {
            static int after;
            k = after < 120 ? KEY_GAS | KEY_RIGHT : after < 330 ? KEY_BRAKE : KEY_GAS | KEY_LEFT;
            if (after++ == 480)
                break;
        }
        if (k != last && n) {
            printf("%d %s%s%s%s%s\n", n, last & KEY_LEFT ? "L" : "", last & KEY_RIGHT ? "R" : "",
                   last & KEY_GAS ? "G" : "", last & KEY_BRAKE ? "B" : "", last ? "" : "-");
            n = 0;
        }
        last = k, n++;
        game_step(&game, k);
        if (total > 200 * STEPS) {
            fprintf(stderr, "the driver did not finish\n");
            exit(1);
        }
    }
    printf("%d %s%s%s%s%s\n", n, last & KEY_LEFT ? "L" : "", last & KEY_RIGHT ? "R" : "",
           last & KEY_GAS ? "G" : "", last & KEY_BRAKE ? "B" : "", last ? "" : "-");
    fprintf(stderr, "%d steps, laps of %.2f s and %.2f s\n", total, game.last / 60.0, game.best / 60.0);
}
#endif

int main(void)
{
    int what = getchar();
    render_setup();
    sprites_setup();
    game_start(&game);
    if (what == 's') {
        for (int i = 0; i < DRIVE_STEPS; i++) {
            game_step(&game, keys_at(i));
            if ((i + 1) % STEPS == 0)
                printf("state %d: %08X\n", (i + 1) / STEPS, (unsigned)game_hash(&game));
        }
        print_state();
    } else if (what == 'p' || what == 'd') {
        int first = next_number(), n = next_number(), step = next_number();
        for (int i = 0; i < DRIVE_STEPS && n; i++) {
            game_step(&game, keys_at(i));
            if (i + 1 < first || (i + 1 - first) % step)
                continue;
            n--;
            if (what == 'd') {
                print_state();
                continue;
            }
            game_draw(&game, picture);
            uint32_t h = mix(0x811C9DC5u, picture, PICTURE_ROW * PICTURE_H);
            h = mix(h, sprites.place, sprites.count);
            h = mix(h, sprites.control, sprites.count);
            printf("picture %d: %08X, %d sprites, %d crests\n", i + 1, (unsigned)h, sprites.count,
                   game_crests);
        }
    } else if (what == 'c') {
        uint32_t *w = (uint32_t *)&game;
        for (unsigned i = 0; i < GAME_WORDS; i++)
            w[i] = next_word();
        platform_start(picture_palette);
        MARK();
        game_step(&game, KEY_GAS | KEY_LEFT);
        MARK();
        MARK();
        game_draw(&game, picture);
        MARK();
        MARK();
        sprites_show(game.car.braking);
        platform_copy(picture);
        MARK();
#ifndef __wasm__
    } else if (what == 'a') {
        drive_alone();
#endif
    }
    return 0;
}
