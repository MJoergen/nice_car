// The frame loop. PLAN.md, "A frame", has its order and the reasons.
//
// Built with REPORT, for the tests, it reads the state to start from on the
// console, as tests/replay.c prints it. It starts at frame 60 of the counter,
// so that a file of keys fits it, and prints a hash of the state each second,
// once it has ended.
//
// Built with DRIVEN, for make board-test, it plays the recorded drive by itself,
// over and over, for the seconds that it reads on the console, and prints the
// same. Each round has whole seconds only, so the hashes repeat with the rounds.

#include <stdio.h>

#include "game.h"
#include "tables_ink.h"

static uint32_t picture[PICTURE_ROW * PICTURE_H];
static Game game;

#ifdef REPORT
#define START 60
#define SECONDS 180
#endif
#ifdef DRIVEN
#include "drive_keys.h"
#define SECONDS 900
#define ROUND (DRIVE_STEPS / STEPS * STEPS)
#endif
#ifdef SECONDS
static uint32_t hashes[SECONDS];
#endif

int main(void)
{
    if (!platform_start(picture_palette)) {
        puts("nice_car needs a MEGA65 whose sprites have a width and a height, which NiceMon V4.1 lacks.");
        return 1;
    }
    render_setup();
    sprites_setup();
    game_start(&game);
#ifdef REPORT
    for (unsigned i = 0, v; i < GAME_WORDS && scanf("%x", &v) == 1; i++)
        ((uint32_t *)&game)[i] = v;
#endif
#ifdef DRIVEN
    unsigned seconds = 0;
    if (scanf("%u", &seconds) != 1 || seconds > SECONDS)
        seconds = SECONDS;
#endif
    game_draw(&game, picture);

#ifdef REPORT
    while (platform_frame() < START)
        ;
#endif
    unsigned last = platform_frame(), steps = 0, missed = 0;
    for (;;) {
        unsigned now = platform_wait(), passed = now - last;
        last = now;
        sprites_show();
        platform_copy(picture);
        unsigned keys = platform_keys();
#ifdef DRIVEN
        if (steps >= seconds * STEPS)
            break;
#endif
        if (keys & KEY_QUIT)
            break;
        missed += passed - 1;
        // A frame missed is made up for, but a long stop is not.
        for (unsigned i = 0; i < passed && i < 10; i++) {
#ifdef DRIVEN
            if (steps % ROUND == 0)
                game_start(&game);
            keys = keys_at((int)(steps % ROUND));
#endif
            game_step(&game, keys);
            steps++;
#ifdef SECONDS
            if (steps % STEPS == 0 && steps / STEPS <= SECONDS)
                hashes[steps / STEPS - 1] = game_hash(&game);
#endif
        }
        game_draw(&game, picture);
    }
    platform_stop();
#ifdef SECONDS
    for (unsigned i = 0; i < steps / STEPS && i < SECONDS; i++)
        printf("state %u: %08X\n", i + 1, (unsigned)hashes[i]);
#endif
    printf("%u steps, %u frames missed, at most %d sprites\n", steps, missed, sprites.most);
    return 0;
}
