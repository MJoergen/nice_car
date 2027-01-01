#include "game.h"
#include "hud.h"

#define TRACK (&track_first)
#define BEHIND FIX(6.1) // metres from the camera to the car, and its height, as in art/car.py
#define HEIGHT FIX(3.1)

View game_view;

static void eye_point(const Game *g, Fix *x, Fix *y)
{
    *x = g->car.x - fix_mul(BEHIND, fix_sin(g->view));
    *y = g->car.y - fix_mul(BEHIND, fix_cos(g->view));
}

static void camera_step(Game *g)
{
    // It turns to where the car goes, between its heading and its velocity,
    // 1/9 of the way in a step.
    const Car *car = &g->car;
    Angle to = car->heading;
    if (car->speed > FIX(5))
        to += angle_of(fix_clamp(fix_div(car->side, car->speed), -FIX(0.5), FIX(0.5)) / 2);
    g->view += (Angle)((int32_t)(to - g->view) / 9);
    Fix x, y;
    eye_point(g, &x, &y);
    track_find(TRACK, &g->eye, x, y);
    // It looks along the climb, but less, so a hill shows as one.
    const Segment *s = &TRACK->segments[g->eye.seg];
    Fix climb = fix_mul(track_slope(TRACK, &car->place), fix_cos(g->view - s->heading));
    g->pitch += (climb / 2 - g->pitch) / 16;
}

void game_start(Game *g)
{
    *g = (Game){ 0 };
    car_start(&g->car, TRACK, 0, 0);
    g->view = g->car.heading;
    g->eye = g->car.place;
    camera_step(g);
}

void game_step(Game *g, unsigned keys)
{
    int from = g->car.place.seg;
    car_step(&g->car, TRACK, keys);
    int to = g->car.place.seg;
    g->time++;
    // The segments that it came to, if it went ahead. A step is 2 of them at most.
    int n = 0;
    for (int seg = from; seg != to && n < 4; n++)
        seg = track_step(TRACK, seg, 1);
    for (int seg = from; n < 4 && seg != to;) {
        seg = track_step(TRACK, seg, 1);
        if (g->checks < TRACK->check_count && seg == TRACK->checks[g->checks])
            g->checks++;
        if (seg == 0 && g->checks == TRACK->check_count) {
            g->last = g->time;
            if (!g->best || g->last < g->best)
                g->best = g->last;
            g->time = 0, g->checks = 0, g->laps++;
        }
    }
    camera_step(g);
}

void game_draw(const Game *g, uint32_t *picture)
{
    static const Part all = { 0, 0, PICTURE_W, PICTURE_H };
    Camera camera = { .heading = g->view, .pitch = g->pitch, .place = g->eye };
    eye_point(g, &camera.x, &camera.y);
    camera.height = track_height(TRACK, &g->eye) + HEIGHT;
    // The nose shows a little of the steering before the car turns.
    Object car = { g->car.x, g->car.y, track_height(TRACK, &g->car.place),
                   car_image(g->car.heading - g->view + angle_of(g->car.steer / 4)) };
    render(&all, &camera, TRACK, &car, 1, picture, &game_view);
    hud_draw(picture, g, TRACK);
    sprites_prepare(&game_view, hud_panels, HUD_PANELS, g->car.braking);
}

uint32_t game_hash(const Game *g)
{
    const uint32_t *w = (const uint32_t *)g;
    uint32_t h = 0x811C9DC5u;
    for (unsigned i = 0; i < GAME_WORDS; i++)
        h = (h ^ w[i]) * 16777619u;
    return h;
}
