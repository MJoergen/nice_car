#include "hud.h"
#include "render.h"
#include "glyphs.h"
#include "gauges.h"
#include "tables_ink.h"

enum { TIMES, WHERE, SPEED };
const Part hud_panels[HUD_PANELS] = { { 208, 0, 224, 96 }, { 448, 0, 192, 96 }, { 512, 384, 128, 128 } };
#define NORTH_X (448 + 32) // the middle of the compass
#define NORTH_Y 48
#define DOT_RED 12

void hud_text(uint32_t *picture, int x, int y, const char *text, int yellow)
{
    uint32_t *to = picture + y * PICTURE_ROW + (x >> 3);
    for (; *text; text++, to += 2) {
        int g = 0;
        while (glyph_names[g] && glyph_names[g] != *text)
            g++;
        if (!glyph_names[g])
            continue;
        const uint32_t *w = &glyph_table[g * 96];
        uint32_t *p = to;
        for (int row = 0; row < 24; row++, w += 4, p += PICTURE_ROW) {
            for (int k = 0; k < 2; k++) {
                uint32_t v = w[k], m = w[2 + k];
                // White is 6 and the shadow 7, so a white pixel has bit 0 clear.
                // Yellow, 13, is white XOR 11.
                if (yellow)
                    v ^= ((m & ~v) & 0x11111111u) * 11;
                p[k] = (p[k] & ~m) | v;
            }
        }
    }
}

char *hud_number(char *at, unsigned n, int digits)
{
    do {
        *--at = (char)('0' + n % 10);
        n /= 10;
    } while (--digits > 0 || n);
    return at;
}

void hud_time(char *text, int steps)
{
    if (steps > 599 * 60)
        steps = 599 * 60; // 9:59
    unsigned hundredths = (unsigned)steps * 5 / 3;
    hud_number(text + 1, hundredths / 6000, 1);
    text[1] = ':';
    hud_number(text + 4, hundredths / 100 % 60, 2);
    text[4] = '.';
    hud_number(text + 7, hundredths % 100, 2);
    text[7] = 0;
}

// Every second pixel dark
static void darken(uint32_t *picture, const Part *p)
{
    for (int y = p->y; y < p->y + p->h; y++) {
        uint32_t keep = y & 1 ? 0xF0F0F0F0u : 0x0F0F0F0Fu, dark = COLOR_DARK * 0x11111111u & ~keep;
        uint32_t *w = picture + y * PICTURE_ROW + (p->x >> 3);
        for (int n = p->w >> 3; n; n--, w++)
            *w = (*w & keep) | dark;
    }
}

static void box(uint32_t *picture, int x, int y, int size, uint32_t color)
{
    for (int v = y; v < y + size; v++)
        for (int u = x; u < x + size; u++) {
            uint32_t *w = picture + v * PICTURE_ROW + (u >> 3);
            *w = (*w & ~(15u << (u & 7) * 4)) | color << (u & 7) * 4;
        }
}

// Some of the words of gauges.h, from first to end, in one color
static void stencil(uint32_t *to, const uint16_t *at, const uint32_t *mask, int first, int end, uint32_t color)
{
    color *= 0x11111111u;
    for (int i = first; i < end; i++)
        to[at[i]] = (to[at[i]] & ~mask[i]) | (color & mask[i]);
}

static void times(uint32_t *picture, const Game *g)
{
    char text[16] = "LAP ";
    int lap = (g->laps + 1) % 100;
    hud_number(text + (lap > 9 ? 6 : 5), (unsigned)lap, 1);
    text[lap > 9 ? 6 : 5] = 0;
    hud_text(picture, 280, 8, text, 0);
    // The time of a lap stays for 3 s, in white, when the next has begun.
    int ended = g->laps && g->time < 3 * STEPS;
    hud_time(text, ended ? g->last : g->time);
    hud_text(picture, 264, 36, text, !ended);
    hud_text(picture, 224, 64, "BEST", 0);
    if (g->best)
        hud_time(text, g->best);
    hud_text(picture, 304, 64, g->best ? text : "-:--.--", 0);
}

// What turns with the dial moves by parts of a pixel in a frame, so it is drawn so: in
// squares whose places are in 1/16 of a pixel. Each pixel sums up the part of it that
// they cover, in 1/256, and gets one of 4 colors by it, from the dark of the dial up.
#define SOFT 20 // more than the pixels that a letter covers each way
static uint16_t soft[SOFT][SOFT];
static const uint8_t soft_white[5] = { COLOR_DARK, 11, COLOR_FAR, COLOR_HAZE, COLOR_WHITE };
static const uint8_t soft_yellow[5] = { COLOR_DARK, 11, 14, 14, COLOR_YELLOW };

// Adds a square of 2 by 2 pixels at x, y, in 1/16 of a pixel
static void soft_add(int x, int y)
{
    int fx = x & 15, fy = y & 15, across[3] = { 16 - fx, 16, fx }, down[3] = { 16 - fy, 16, fy };
    for (int v = 0; v < 3; v++) {
        uint16_t *to = &soft[(y >> 4) + v][x >> 4];
        for (int u = 0; u < 3; u++)
            to[u] = (uint16_t)(to[u] + down[v] * across[u]);
    }
}

// Draws what was added, w by h pixels, to x, y, and clears it
static void soft_draw(uint32_t *picture, int x, int y, int w, int h, const uint8_t *colors)
{
    for (int v = 0; v < h; v++)
        for (int u = 0; u < w; u++) {
            int level = (soft[v][u] + 32) >> 6;
            soft[v][u] = 0;
            if (level)
                box(picture, x + u, y + v, 1, colors[level]);
        }
}

// The needle stays and points up, to where the car drives, and the dial turns under
// it. Its letters stay upright, and north is yellow.
static void compass(uint32_t *picture, Angle heading)
{
    uint32_t *to = picture + (NORTH_Y - RING_MIDDLE) * PICTURE_ROW + (NORTH_X - RING_MIDDLE) / 8;
    stencil(to, disc_at, disc_mask, 0, DISC_WORDS, COLOR_DARK);
    stencil(to, ring_at, ring_mask, 0, RING_WORDS, COLOR_WHITE);
    for (unsigned k = 0; k < 8; k++) { // the letters, and a dot between two of them
        Angle a = k * 0x20000000u - heading;
        int out = k & 1 ? 24 : 20, wide = k & 1 ? 2 : 10, high = k & 1 ? 2 : 14;
        // The top left corner, in 1/16 of a pixel
        int x = (NORTH_X * 2 - wide) * 8 + ((fix_sin(a) * out + 0x800) >> 12);
        int y = (NORTH_Y * 2 - high) * 8 - ((fix_cos(a) * out + 0x800) >> 12);
        if (k & 1)
            soft_add(x & 15, y & 15);
        else
            for (int row = 0; row < 7; row++)
                for (int n = 0; n < 5; n++)
                    if (compass_letters[(k >> 1) * 7 + (unsigned)row] >> (4 - n) & 1)
                        soft_add((x & 15) + 32 * n, (y & 15) + 32 * row);
        soft_draw(picture, x >> 4, y >> 4, wide + 1, high + 1, k ? soft_white : soft_yellow);
    }
    for (int i = 0; i < 8; i++) // the needle, from its point down
        for (int n = 0; n <= i / 2; n++)
            box(picture, NORTH_X - i / 2 + 2 * n - 1, NORTH_Y - 9 + 2 * i, 2, DOT_RED);
}

static void where(uint32_t *picture, const Game *g, const Track *t)
{
    uint32_t *to = picture + 512 / 8;
    const uint32_t *from = t->map;
    for (int y = 0; y < MAP_H; y++, to += PICTURE_ROW)
        for (int n = 0; n < MAP_W / 8; n++) {
            uint32_t v = *from++, m = v | v >> 1;
            if (!v)
                continue;
            m = ((m | m >> 2) & 0x11111111u) * 15;
            to[n] = (to[n] & ~m) | v;
        }
    const uint8_t *dot = t->dots[g->car.place.seg];
    box(picture, 512 + dot[0] - 4, dot[1] - 4, 8, COLOR_DARK);
    box(picture, 512 + dot[0] - 3, dot[1] - 3, 6, DOT_RED);

    compass(picture, g->car.heading);
}

static void speed(uint32_t *picture, const Game *g)
{
    uint32_t *to = picture + 384 * PICTURE_ROW + 512 / 8;
    int lit = (int)((int64_t)g->car.rpm * DIAL_PARTS / FIX(8)), red = DIAL_PARTS * 7 / 8;
    lit = lit < 1 ? 1 : lit > DIAL_PARTS ? DIAL_PARTS : lit; // it idles at least
    int green = lit < red ? lit : red;
    stencil(to, dial_at, dial_mask, 0, dial_starts[green], COLOR_YELLOW);
    stencil(to, dial_at, dial_mask, dial_starts[green], dial_starts[lit], DOT_RED);
    stencil(to, dial_at, dial_mask, dial_starts[lit], dial_starts[DIAL_PARTS], COLOR_DARK);
    char text[4] = { 0 };
    char *at = hud_number(text + 3, (unsigned)(fix_mul(fix_abs(g->car.speed), FIX(3.6)) >> 16), 1);
    hud_text(picture, 576 - 8 * (int)(text + 3 - at), 424, at, 0);
    hud_text(picture, 544, 450, "KM/H", 0);
    text[0] = g->car.speed < -FIX(0.5) ? 'R' : (char)('0' + g->car.gear), text[1] = 0;
    hud_text(picture, 568, 482, text, 1);
}

void hud_draw(uint32_t *picture, const Game *game, const Track *track)
{
    for (int i = 0; i < HUD_PANELS; i++)
        darken(picture, &hud_panels[i]);
    times(picture, game);
    where(picture, game, track);
    speed(picture, game);
}
