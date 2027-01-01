// The tests of the sprites, on the PC. It composes what the display shows, as
// nice_cpu's DEVICES.md section 13.2 says, and compares it with what should be seen.
//
//     sprites PART PARTS     a part of the frames of the drive
//     sprites ppm STEP       writes the display at a step of the drive, as a PPM

#include <stdio.h>
#include <stdlib.h>
#include "drive_keys.h"
#include "game.h"
#include "hud.h"
#include "tables_ink.h"

#define EVERY 5 // the steps between two frames that are tried

static uint32_t picture[PICTURE_ROW * PICTURE_H];
static Game game;
static int failed;

static void check(int ok, const char *what, int value)
{
    printf("%s %s: %d\n", ok ? "PASS" : "FAIL", what, value);
    failed += !ok;
}

static int pixel(int x, int y) { return picture[y * PICTURE_ROW + (x >> 3)] >> (x & 7) * 4 & 15; }

static int panel_at(int x, int y)
{
    for (int i = 0; i < HUD_PANELS; i++) {
        const Part *p = &hud_panels[i];
        if (x >= p->x && x < p->x + p->w && y >= p->y && y < p->y + p->h)
            return 1;
    }
    return 0;
}

// What the sprites give at each pixel: the first that is not clear there, or -1, its
// color, and the first that is not a mask
static int16_t first[PICTURE_H][PICTURE_W], object[PICTURE_H][PICTURE_W];
static uint8_t color[PICTURE_H][PICTURE_W];
static int columns[PICTURE_H], most_columns; // of the sprites with a width

static void compose(void)
{
    for (int y = 0; y < PICTURE_H; y++)
        columns[y] = 0;
    for (int y = 0; y < PICTURE_H; y++)
        for (int x = 0; x < PICTURE_W; x++)
            first[y][x] = object[y][x] = -1;
    for (int n = SPRITES - 1; n >= 0; n--) {
        uint32_t c = platform_words[n][1];
        if (!(c & SPRITE_SHOWN))
            continue;
        int x0 = (int16_t)platform_words[n][0], y0 = (int16_t)(platform_words[n][0] >> 16);
        int w = c / SPRITE_WIDTH & 127, h = c / SPRITE_HEIGHT & 127;
        for (int y = y0 < 0 ? 0 : y0; w && y < y0 + (h ? h : 32) && y < PICTURE_H; y++)
            columns[y] += w;
        w = w ? w : c & SPRITE_WIDE ? 64 : 32, h = h ? h : c & SPRITE_HIGH ? 64 : 32;
        for (int y = y0 < 0 ? 0 : y0; y < y0 + h && y < PICTURE_H; y++)
            for (int x = x0 < 0 ? 0 : x0; x < x0 + w && x < PICTURE_W; x++) {
                int k = x - x0, u = (c & SPRITE_MIRROR ? w - 1 - k : k) * 32 / w, v = (y - y0) * 32 / h;
                int i = platform_images[c & 127][v * 4 + (u >> 3)] >> (28 - 4 * (u & 7)) & 15;
                if (!i)
                    continue;
                first[y][x] = (int16_t)n, color[y][x] = (uint8_t)i;
                if (sprites.of[n] != SPRITE_MASK)
                    object[y][x] = (int16_t)n;
            }
    }
}

// The row from which the hills hide an object, by its distance
static int hidden_from(const Shown *s)
{
    int row = PICTURE_H;
    for (int i = 0; s->kind != SHOWN_CAR && i < game_view.crest_count; i++)
        if (game_view.crests[i].distance < s->distance && game_view.crests[i].row < row)
            row = game_view.crests[i].row;
    return row;
}

typedef struct { int frames, leaks, holes, covered, mask, cut, over, least; } Found;

// Every pixel of a frame: no object shows below the crest before it or on a panel, and
// else each shows that is in front
static void look(Found *f)
{
    compose();
    f->frames++;
    for (int y = 0; y < PICTURE_H; y++)
        most_columns = columns[y] > most_columns ? columns[y] : most_columns;
    for (int y = 0; y < PICTURE_H; y++)
        for (int x = 0; x < PICTURE_W; x++) {
            int n = first[y][x];
            if (n < 0)
                continue;
            int masked = sprites.of[n] == SPRITE_MASK, on_panel = panel_at(x, y);
            if (!masked) {
                f->leaks += y >= hidden_from(&game_view.shown[sprites.of[n]]);
                f->covered += on_panel;
                continue;
            }
            f->mask += pixel(x, y) != 0;
            if (pixel(x, y) == 0)
                f->holes += !on_panel; // the mask itself shows, in the color of the sky
            int o = object[y][x];
            if (o >= 0 && !on_panel)
                f->cut += y < hidden_from(&game_view.shown[sprites.of[o]]);
        }
}

static void frame(Found *f)
{
    game_draw(&game, picture);
    sprites_show();
    f->over += sprites.asked > SPRITES;
    look(f);
}

static void ppm(void)
{
    compose();
    printf("P6 %d %d 255\n", PICTURE_W, PICTURE_H);
    for (int y = 0; y < PICTURE_H; y++)
        for (int x = 0; x < PICTURE_W; x++) {
            int n = first[y][x];
            uint32_t c = picture_palette[pixel(x, y)];
            if (n >= 0 && !(platform_words[n][1] & SPRITE_BEHIND && pixel(x, y)))
                c = platform_palettes[n][color[y][x]];
            putchar(c >> 16 & 255), putchar(c >> 8 & 255), putchar(c & 255);
        }
}

int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;
    render_setup();
    sprites_setup();
    game_start(&game);
    if (argv[1][0] == 'p') {
        int end = atoi(argv[2]);
        for (int i = 0; i < end; i++)
            game_step(&game, keys_at(i));
        game_draw(&game, picture);
        sprites_show();
        ppm();
        return 0;
    }
    int part = atoi(argv[1]), parts = atoi(argv[2]);
    Found f = { 0 };
    for (int i = 0; i < DRIVE_STEPS; i++) {
        game_step(&game, keys_at(i));
        if (i % EVERY == 0 && i / EVERY % parts == part)
            frame(&f);
    }
    check(f.frames > 100, "frames of the drive", f.frames);
    check(f.leaks == 0, "pixels of an object that show through a hill", f.leaks);
    check(f.holes == 0, "pixels where a mask itself shows", f.holes);
    check(f.cut == 0, "pixels of an object that a mask hides and should not", f.cut);
    check(f.covered == 0, "pixels of an object over a panel of the HUD", f.covered);
    check(f.mask > 1000, "pixels that a mask covers", f.mask);
    check(f.over == 0, "frames with too many sprites", f.over);
    check(sprites.most <= SPRITES, "the most sprites of a frame", sprites.most);
    check(most_columns > 0 && most_columns <= SPRITE_COLUMNS, "the most columns of sprites on a row", most_columns);

    // The panels: objects all over the picture, and none shows on one
    Found p = { 0 };
    for (int k = 0; k < 20; k++) {
        game_draw(&game, picture);
        game_view.count = 0, game_view.crest_count = 0;
        for (int i = 0; i < 24; i++)
            game_view.shown[game_view.count++] =
                (Shown){ i % THING_KINDS, i & 1, (i * 131 + k * 37) % 700 - 30, (i * 71 + k * 53) % 560, FIX(10) + i, FIX(14 + k) };
        sprites_prepare(&game_view, hud_panels, HUD_PANELS, 0);
        sprites_show();
        look(&p);
        p.over += sprites.asked > SPRITES;
    }
    check(p.covered == 0 && p.cut == 0 && p.holes == 0 && p.over == 0 && p.mask > 1000,
          "objects all over: pixels that the panels' masks hide", p.mask);
    // Too many: the farthest are left out, and the count says so
    for (int i = 0; i < SHOWN; i++)
        game_view.shown[i] = (Shown){ THING_POST, 0, i * 5, 300, FIX(10) + i, FIX(20) };
    game_view.count = SHOWN;
    game_view.shown[0].y = 40, game_view.shown[0].x = 320; // takes a mask
    sprites_prepare(&game_view, hud_panels, HUD_PANELS, 0);
    check(sprites.asked > SPRITES && sprites.count == SPRITES && sprites.of[SPRITES - 1] < SHOWN - 1,
          "of too many sprites the farthest are left out, asked for", sprites.asked);
    return failed != 0;
}
