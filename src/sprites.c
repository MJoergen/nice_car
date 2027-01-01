#include "sprites.h"

typedef struct { int16_t x, y; uint8_t image, mirror; } Tile;
#include "car_art.h"

Sprites sprites;
static int before;      // the sprites that the display shows now
static int lamps = -1;
// The car has two places for the images of a frame. The display shows the one
// that was used last, so a new frame goes to the other.
static int held[2], place;

int car_image(Angle turn)
{
    int32_t t = (int32_t)turn, a = t < 0 ? -(t + 1) : t;
    int best = 0;
    while (best + 1 < CAR_FRAMES && a > (car_turns[best] + car_turns[best + 1]) / 2)
        best++;
    return best && t < 0 ? best | IMAGE_LEFT : best;
}

static void load(int frame, int first)
{
    const unsigned *from = car_packed + car_starts[frame];
    for (int i = 0; i < car_image_counts[frame]; i++) {
        unsigned words[4 + 128] = { 0 }, *to = words + 4; // a row of 0 above
        const unsigned *differs = from;
        unsigned numbers = 0;
        int odd = 0;
        from += 4;
        for (int k = 0; k < 4; k++)
            for (unsigned bits = differs[k], n = 0; n < 32; n++, bits <<= 1, to++) {
                if (!(bits >> 31)) {
                    *to = to[-4];
                    continue;
                }
                numbers = odd ? numbers << 16 : *from++;
                odd ^= 1;
                *to = car_words[numbers >> 16];
            }
        platform_image(first + i, words + 4);
    }
}

// The first image of a frame of the car, which is loaded if need be
static int car_first(int frame)
{
    if (held[place] != frame) {
        place ^= 1;
        if (held[place] != frame)
            load(frame, place * CAR_IMAGES);
        held[place] = frame;
    }
    return place * CAR_IMAGES;
}

void sprites_setup(void)
{
    held[0] = held[1] = -1, place = 0;
    for (int i = 0; i < SPRITES; i++)
        platform_colors(i, car_palette);
    before = 0, lamps = -1;
    sprites = (Sprites){ 0 };
}

// The list has the player's car alone yet, so there is nothing to sort.
void sprites_prepare(const Shown *shown, int count)
{
    int n = 0;
    sprites.asked = 0;
    for (int i = 0; i < count; i++) {
        int frame = shown[i].image & 0xFF, left = shown[i].image & IMAGE_LEFT;
        int first = car_first(frame);
        for (int k = 0; k < car_counts[frame]; k++) {
            const Tile *t = &car_tiles[frame][k];
            int x = shown[i].x + (left ? -t->x - 32 : t->x), y = shown[i].y + t->y;
            sprites.asked++;
            if (n == SPRITES)
                continue;
            sprites.place[n] = (uint32_t)y << 16 | (x & 0xFFFF);
            sprites.control[n++] = SPRITE_SHOWN | (uint32_t)(first + t->image) |
                                   (!t->mirror != !left ? SPRITE_MIRROR : 0);
        }
    }
    sprites.count = n;
    if (n > sprites.most)
        sprites.most = n;
}

void sprites_show(int braking)
{
    int n = sprites.count > before ? sprites.count : before;
    for (int i = sprites.count; i < n; i++)
        sprites.control[i] = 0;
    platform_sprites(n, sprites.place, sprites.control);
    before = sprites.count;
    if (braking != lamps) {
        for (int i = 0; i < CAR_TILES; i++)
            for (int k = 0; k < 2; k++)
                platform_color(i, 14 + k, braking ? car_lamps_on[k] : car_palette[14 + k]);
        lamps = braking;
    }
}
