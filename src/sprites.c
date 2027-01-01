#include "sprites.h"

typedef struct { int16_t x, y; uint8_t image, mirror; } Tile;
#include "car_art.h"
#include "tables_ink.h"

Sprites sprites;
static int before;      // the sprites that the display shows now

// The palettes, and the one that each sprite of the hardware has now
enum { COLORS_MASK, COLORS_CAR, COLORS_BRAKING, COLORS_THING, COLORS_NONE = 0xFF };
static unsigned palettes[COLORS_THING + THING_KINDS][16];
static uint8_t has[SPRITES];

// The images: twice those of a frame of the car, the mask, and the posts that stand
// for what is beside the road, one for each height from 2 to 32 rows
enum { IMAGE_MASK = 2 * CAR_IMAGES, IMAGE_POST, IMAGES_END = IMAGE_POST + 31 };
_Static_assert(IMAGES_END <= SPRITE_IMAGES, "more images than the hardware has");
#define POST_HIGH FIX(1.5) // metres
// Two colors of the bands of each kind, and the dark side
static const unsigned post_colors[THING_KINDS][3] = {
    { 0x1E6E28, 0x2E8C36, 0x123C18 }, { 0xF0F0F0, 0xD02020, 0x707078 },
    { 0x2850C0, 0xF0F0F0, 0x182C60 }, { 0xFFD640, 0x202028, 0x8A7420 },
};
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
                if (!(n & 3) && !(bits >> 28)) { // all of a row is as above, as often
                    to[0] = to[-4], to[1] = to[-3], to[2] = to[-2], to[3] = to[-1];
                    n += 3, bits <<= 3, to += 3;
                    continue;
                }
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

// A post of some rows at the bottom of its image, a fifth as wide, in 4 bands
static void load_post(int rows)
{
    unsigned words[128] = { 0 };
    int wide = rows / 5 + 1, left = 16 - wide / 2;
    for (int y = 0; y < rows; y++)
        for (int x = left; x < left + wide; x++) {
            unsigned c = wide > 2 && x == left + wide - 1 ? 3 : 1 + (y * 4 / rows & 1);
            words[(32 - rows + y) * 4 + (x >> 3)] |= c << (28 - 4 * (x & 7));
        }
    platform_image(IMAGE_POST + rows - 2, words);
}

void sprites_setup(void)
{
    unsigned words[128];
    for (int i = 0; i < 128; i++)
        words[i] = 0x11111111u;
    platform_image(IMAGE_MASK, words);
    for (int rows = 2; rows <= 32; rows++)
        load_post(rows);
    // A mask shows where the picture has color 0, so it has that color.
    palettes[COLORS_MASK][1] = picture_palette[0];
    for (int i = 0; i < 16; i++)
        palettes[COLORS_CAR][i] = palettes[COLORS_BRAKING][i] = car_palette[i];
    for (int i = 0; i < 2; i++)
        palettes[COLORS_BRAKING][14 + i] = car_lamps_on[i];
    for (int k = 0; k < THING_KINDS; k++)
        for (int i = 0; i < 3; i++)
            palettes[COLORS_THING + k][1 + i] = post_colors[k][i];
    for (int i = 0; i < SPRITES; i++)
        has[i] = COLORS_NONE;
    held[0] = held[1] = -1, place = 0;
    before = 0;
    sprites = (Sprites){ 0 };
}

// The sprites of the objects, from near to far, before the masks are among them
typedef struct {
    int x, y;
    unsigned control;
    uint8_t colors, of, crests; // crests: how many are nearer than it
} Wanted;
static Wanted wanted[SPRITES];
static int wanted_count;

// The masks that the wanted sprites need: a bit for each 64 columns at a crest, and
// for each cell of a panel
static unsigned at_crest[CRESTS];
#define PANELS 4
static unsigned at_panel[PANELS];

// The cells of a panel, of 64 pixels and the rest of 32. Calls for each are
// numbered from 0 in rows.
static int cell_start(int i) { return i * 64; }
static int cell_size(int i, int all) { return all - i * 64 < 64 ? 32 : 64; }

static void want(const View *view, int of, int crests, int x, int y, unsigned control, int colors,
                 const Part *panels, int panel_count)
{
    int w = control & SPRITE_WIDE ? 64 : 32, h = control & SPRITE_HIGH ? 64 : 32;
    if (x <= -w || x >= PICTURE_W || y <= -h || y >= PICTURE_H)
        return;
    if (crests) {
        // The last crest before it is the highest in the picture. What is wholly
        // below it is not shown, so a mask of 64 rows is enough for the rest.
        int row = view->crests[crests - 1].row;
        if (y >= row)
            return;
        if (y + h > row)
            for (int c = x < 0 ? 0 : x >> 6; c <= (x + w - 1) >> 6 && c < 10; c++)
                at_crest[crests - 1] |= 1u << c;
    }
    sprites.asked++;
    if (wanted_count == SPRITES)
        return;
    for (int p = 0; p < panel_count; p++) {
        int px = x - panels[p].x, py = y - panels[p].y, pw = panels[p].w, ph = panels[p].h;
        if (px <= -w || px >= pw || py <= -h || py >= ph)
            continue;
        int across = (pw + 63) >> 6;
        for (int r = py < 0 ? 0 : py >> 6; r <= (py + h - 1) >> 6 && r < (ph + 63) >> 6; r++)
            for (int c = px < 0 ? 0 : px >> 6; c <= (px + w - 1) >> 6 && c < across; c++)
                at_panel[p] |= 1u << (r * across + c);
    }
    wanted[wanted_count++] = (Wanted){ x, y, control, (uint8_t)colors, (uint8_t)of, (uint8_t)crests };
}

static void add(int x, int y, unsigned control, int colors, int of)
{
    int n = sprites.count;
    if (n == SPRITES)
        return;
    sprites.place[n] = (uint32_t)y << 16 | (x & 0xFFFF);
    sprites.control[n] = SPRITE_SHOWN | control;
    sprites.colors[n] = (uint8_t)colors, sprites.of[n] = (uint8_t)of;
    sprites.count++;
}

static void add_mask(int x, int y, int w, int h)
{
    add(x, y, IMAGE_MASK | SPRITE_BEHIND | (w > 32 ? SPRITE_WIDE : 0) | (h > 32 ? SPRITE_HIGH : 0),
        COLORS_MASK, SPRITE_MASK);
}

// The masks of the panels come first, then the objects from near to far, and the
// mask of a crest before the first that is beyond it.
void sprites_prepare(const View *view, const Part *panels, int panel_count, int braking)
{
    int crests = 0;
    wanted_count = 0, sprites.count = 0, sprites.asked = 0;
    for (int i = 0; i < CRESTS; i++)
        at_crest[i] = 0;
    for (int i = 0; i < PANELS; i++)
        at_panel[i] = 0;
    for (int i = 0; i < view->count; i++) {
        const Shown *s = &view->shown[i];
        while (crests < view->crest_count && view->crests[crests].distance < s->distance)
            crests++;
        if (s->kind != SHOWN_CAR) {
            int rows = fix_mul(POST_HIGH, s->scale) >> 16, big = rows > 32;
            rows = big ? rows >> 1 : rows;
            rows = rows < 2 ? 2 : rows > 32 ? 32 : rows;
            want(view, i, crests, s->x - (16 << big), s->y - (32 << big),
                 (unsigned)(IMAGE_POST + rows - 2) | (big ? SPRITE_WIDE | SPRITE_HIGH : 0),
                 COLORS_THING + s->kind, panels, panel_count);
            continue;
        }
        int frame = s->image & 0xFF, left = s->image & IMAGE_LEFT, first = car_first(frame);
        for (int k = 0; k < car_counts[frame]; k++) {
            const Tile *t = &car_tiles[frame][k];
            want(view, i, 0, s->x + (left ? -t->x - 32 : t->x), s->y + t->y,
                 (unsigned)(first + t->image) | (!t->mirror != !left ? SPRITE_MIRROR : 0),
                 braking ? COLORS_BRAKING : COLORS_CAR, panels, panel_count);
        }
    }

    for (int p = 0; p < panel_count; p++)
        for (int i = 0, across = (panels[p].w + 63) >> 6; at_panel[p] >> i; i++)
            if (at_panel[p] >> i & 1)
                add_mask(panels[p].x + cell_start(i % across), panels[p].y + cell_start(i / across),
                         cell_size(i % across, panels[p].w), cell_size(i / across, panels[p].h));
    crests = 0;
    for (int i = 0; i < wanted_count; i++) {
        const Wanted *w = &wanted[i];
        for (; crests < w->crests; crests++)
            for (int c = 0; c < 10; c++)
                if (at_crest[crests] >> c & 1)
                    add_mask(c * 64, view->crests[crests].row, 64, 64);
        add(w->x, w->y, w->control, w->colors, w->of);
    }
    // What was left out is known by its count alone.
    for (int i = 0; i < PANELS; i++)
        for (unsigned b = at_panel[i]; b; b &= b - 1)
            sprites.asked++;
    for (int i = 0; i < CRESTS; i++)
        for (unsigned b = at_crest[i]; b; b &= b - 1)
            sprites.asked++;
    if (sprites.asked > sprites.most)
        sprites.most = sprites.asked;
}

void sprites_show(void)
{
    int n = sprites.count > before ? sprites.count : before;
    for (int i = sprites.count; i < n; i++)
        sprites.control[i] = 0;
    platform_sprites(n, sprites.place, sprites.control);
    before = sprites.count;
    for (int i = 0; i < sprites.count; i++)
        if (has[i] != sprites.colors[i]) {
            has[i] = sprites.colors[i];
            platform_colors(i, palettes[has[i]]);
        }
}
