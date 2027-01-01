// The game: its state, a step of it, and the drawing of it.
#ifndef GAME_H
#define GAME_H

#include "physics.h"
#include "sprites.h"

// All of it is int32_t, as a Car is.
typedef struct {
    Car car;
    Angle view;       // the camera's heading, which lags behind the car's
    Fix pitch;        // how much the camera looks up
    Place eye;        // the camera's place on the track
    int32_t time;     // the steps of this lap
    int32_t last, best; // the laps before, or 0
    int32_t laps;
    int32_t checks;   // how many checkpoints of this lap the car passed
} Game;
#define GAME_WORDS (sizeof(Game) / 4)

void game_start(Game *game);
void game_step(Game *game, unsigned keys);
// The next picture, and the sprites of the next frame
void game_draw(const Game *game, uint32_t *picture);
uint32_t game_hash(const Game *game);
extern View game_view; // what the last picture had for the sprites

#endif
