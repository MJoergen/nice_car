#include "hud.h"
#include "render.h"
#include "glyphs.h"
#include "gauges.h"
#include "tables_ink.h"

enum { TIMES, WHERE, SPEED };
const Part hud_panels[HUD_PANELS] = { { 208, 0, 224, 96 }, { 448, 0, 192, 96 }, { 512, 384, 128, 128 } };
#define NORTH_X (448 + 32) // the middle of the compass
#define NORTH_Y 58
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

    // The compass has north up, as the map has.
    hud_text(picture, NORTH_X - 8, 6, "N", 0);
    stencil(picture + (NORTH_Y - RING_MIDDLE) * PICTURE_ROW + (NORTH_X - RING_MIDDLE) / 8, ring_at,
            ring_mask, 0, RING_WORDS, COLOR_WHITE);
    Fix sn = fix_sin(g->car.heading), cs = fix_cos(g->car.heading);
    for (int i = -18; i <= 18; i += 2) { // from its tail to its point, which is red
        int x = NORTH_X + ((sn * i + 0x8000) >> 16), y = NORTH_Y - ((cs * i + 0x8000) >> 16);
        int thick = i > 12 ? 2 : i > 4 ? 3 : 4;
        box(picture, x - thick / 2, y - thick / 2, thick, i > 0 ? DOT_RED : COLOR_WHITE);
    }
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
