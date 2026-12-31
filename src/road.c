// The pseudo-3D renderer. The road is projected from near to far, and each
// row is drawn once, by the nearest segment that covers it, so a hill hides
// what is behind it.

#include "render.h"
#include "tables_ink.h"

#define SEGMENTS 100       // the segments drawn, 400 m
#define NEAR FIX(1.5)      // metres to the nearest point that is projected
#define HORIZON 216        // the row of the horizon in a picture of 512 rows
#define PAN 1024           // the width of the mountains, half a turn, a power of 2
#define PAN_H 64           // their height
#define SKY_STEP 3         // the rows of a step of the sky

static uint32_t pan[PAN_H][PAN / 8];

// A wave of period 256 and height 1024, made of parabolas
static int wave(int a)
{
    int h = a & 127, v = h * (128 - h) >> 2;
    return a & 128 ? -v : v;
}

void render_setup(void)
{
    for (int x = 0; x < PAN; x++) {
        int a = x >> 1;
        int top = 26 - (wave(a) >> 6) - (wave(a * 3 + 40) >> 7) - (wave(a * 7) >> 8) -
                  (wave(a * 13) >> 9);
        int near = 48 - (wave(a * 2 + 90) >> 7) - (wave(a * 5) >> 8);
        for (int y = 0; y < PAN_H; y++) {
            uint32_t c = y >= near ? COLOR_ROCK : y >= top + 5 ? COLOR_FAR : y >= top ? COLOR_WHITE : COLOR_HAZE;
            uint32_t *word = &pan[y][x >> 3];
            *word = (*word & ~(15u << (x & 7) * 4)) | c << (x & 7) * 4;
        }
    }
}

// The four limits of what is drawn, in pixels of the picture. A hill moves
// the bottom one up, and a tunnel will move them all.
typedef struct { int left, right, top, bottom; } Limits;

// Fills the pixels x0 to x1 - 1 of a row, within the limits, with the 8
// pixels of c. All runs of the picture are filled here.
static inline void run(uint32_t *row, const Limits *l, int x0, int x1, uint32_t c)
{
    if (x0 < l->left)
        x0 = l->left;
    if (x1 > l->right)
        x1 = l->right;
    if (x0 >= x1)
        return;
    uint32_t *p = row + (x0 >> 3), *e = row + (x1 >> 3);
    uint32_t a = 0xFFFFFFFFu << (x0 & 7) * 4, b = ~(0xFFFFFFFFu << (x1 & 7) * 4);
    if (p == e) {
        a &= b;
        *p = (*p & ~a) | (c & a);
        return;
    }
    if (x0 & 7)
        *p = (*p & ~a) | (c & a), p++;
    for (; e - p >= 8; p += 8)
        p[0] = c, p[1] = c, p[2] = c, p[3] = c, p[4] = c, p[5] = c, p[6] = c, p[7] = c;
    while (p < e)
        *p++ = c;
    if (x1 & 7)
        *p = (*p & ~b) | (c & b);
}

// A row of the road, whose middle is at x and half its width w. ink is that
// of the level of haze, and band 0 or 1 for the stripes.
static void road_row(uint32_t *row, const Limits *l, int x, int w, const uint32_t *ink, int band,
                     int line)
{
#define INK(n) ink[(n) * 4]
    int left = x - w, right = x + w, edge = w >> 3, verge = edge + (w >> 2);
    run(row, l, l->left, left - verge, INK(INK_GRASS0 + band));
    run(row, l, left - verge, left - edge, INK(INK_VERGE0 + band));
    run(row, l, left - edge, left, INK(INK_EDGE0 + band));
    run(row, l, left, right, line ? INK(INK_LINE) : INK(INK_ROAD0 + band));
    run(row, l, right, right + edge, INK(INK_EDGE0 + band));
    run(row, l, right + edge, right + verge, INK(INK_VERGE0 + band));
    run(row, l, right + verge, l->right, INK(INK_GRASS0 + band));
    if (band && w > 24) {
        int m = w / 3, t = (w >> 6) + 1;
        run(row, l, x - m - t, x - m + t, INK(INK_LINE));
        run(row, l, x + m - t, x + m + t, INK(INK_LINE));
    }
#undef INK
}

// A row of the sky, up rows above the horizon, with the mountains scrolled
// left by scroll pixels
static void sky_row(uint32_t *row, const Limits *l, int y, int up, int scroll)
{
    if (up < PAN_H) {
        if (up < 0) {
            run(row, l, l->left, l->right, COLOR_HAZE * 0x11111111u);
            return;
        }
        const uint32_t *from = pan[PAN_H - 1 - up];
        int i = scroll >> 3 & (PAN / 8 - 1), shift = (scroll & 7) * 4;
        uint32_t a = from[i];
        for (int n = l->left >> 3; n < l->right >> 3; n++) {
            i = (i + 1) & (PAN / 8 - 1);
            uint32_t b = from[i];
            row[n] = shift ? a >> shift | b << (32 - shift) : a;
            a = b;
        }
        return;
    }
    int step = (up - PAN_H) / SKY_STEP;
    run(row, l, l->left, l->right, sky_table[(step > 64 ? 64 : step) * 4 + (y & 3)]);
}

// A 16.16 of pixels that stays far from the ends of int32_t
static Fix pixels(int64_t p) { return (Fix)(p < -(1 << 29) ? -(1 << 29) : p > 1 << 29 ? 1 << 29 : p); }

void render(const Part *part, const Camera *camera, const Track *track, const Object *objects,
            int count, uint32_t *picture, Shown *shown, int *shown_count, Crest *crests,
            int *crest_count)
{
    Limits l = { part->x, part->x + part->w, part->y, part->y + part->h };
    int middle = part->x + part->w / 2;
    int horizon = part->y + HORIZON * part->h / PICTURE_H + (fix_mul(camera->pitch, FIX(FOCAL)) >> 16);
    int seg = camera->place.seg, found = 0;
    const Segment *s = &track->segments[seg];

    // A camera that looks back along the track sees it the other way around.
    Angle turned = s->heading - camera->heading;
    int way = 1;
    Fix x = -camera->place.across, left = FIX(SEG) - camera->place.along;
    if (fix_cos(turned) < 0)
        way = -1, turned += 0x80000000u, x = -x, left = camera->place.along;
    Fix cosine = fix_cos(turned);
    Fix lean = fix_clamp(fix_div(fix_sin(turned), cosine < FIX(0.1) ? FIX(0.1) : cosine), -FIX(4), FIX(4));

    // The near end of the segment: the distance, and x and the height from
    // the camera, and then all of it in the picture
    Fix z = 0, h = track_height(track, &camera->place) - camera->height;
    int behind = 1, hidden = 0, y0 = 0, x0 = 0, w0 = 0, y1, x1, w1;
    Fix half = s->half;
    for (int i = 0; i < SEGMENTS; i++) {
        int next = track_step(track, seg, way);
        // Backwards, a segment's far end is its start.
        const Segment *far = &track->segments[way > 0 ? next : seg];
        Fix z2 = z + left, x2 = x + fix_mul(lean, left), h2 = far->height - camera->height;
        if (z2 > NEAR) {
            if (behind) { // its near end is where the picture can start
                Fix t = z < NEAR ? fix_div(NEAR - z, z2 - z) : 0;
                Fix zn = z < NEAR ? NEAR : z;
                Fix k = fix_div(FIX(FOCAL), zn);
                y0 = pixels((int64_t)horizon * 65536 - (((int64_t)(h + fix_mul(h2 - h, t)) * k) >> 16));
                x0 = pixels((int64_t)middle * 65536 + (((int64_t)(x + fix_mul(x2 - x, t)) * k) >> 16));
                w0 = pixels((int64_t)half * k >> 16);
                behind = 0;
            }
            Fix k = fix_div(FIX(FOCAL), z2); // pixels to a metre
            y1 = pixels((int64_t)horizon * 65536 - ((int64_t)h2 * k >> 16));
            x1 = pixels((int64_t)middle * 65536 + ((int64_t)x2 * k >> 16));
            w1 = pixels((int64_t)far->half * k >> 16);
            int row = (y1 + 0xFFFF) >> 16; // the first row that it covers
            if (row < l.top)
                row = l.top;
            if (row < l.bottom) {
                int dy = (y0 - y1) >> 8, band = seg >> 1 & 1, y = l.bottom - 1;
                if (dy <= 0)
                    dy = 1;
                int sx = (x0 - x1) / dy, sw = (w0 - w1) / dy; // for a row, in 24.8
                int d = (y * 65536 - y1) >> 8;
                Fix px = pixels(x1 + (int64_t)sx * d), pw = pixels(w1 + (int64_t)sw * d);
                sx = pixels((int64_t)sx * 256), sw = pixels((int64_t)sw * 256);
                int level = (i - 28) >> 3; // the haze starts at 112 m
                const uint32_t *ink = &ink_table[(level < 0 ? 0 : level > 7 ? 7 : level) * 128];
                uint32_t *to = picture + y * PICTURE_ROW;
                for (; y >= row; y--, to -= PICTURE_ROW, px -= sx, pw -= sw)
                    road_row(to, &l, px >> 16, pw >> 16, ink + (y & 3), band, seg == 0);
                l.bottom = row;
                hidden = 0;
            } else if (y1 > y0 && !hidden && l.bottom < part->y + part->h) {
                hidden = 1; // the road goes down behind the last row drawn
                if (found < CRESTS)
                    crests[found++] = (Crest){ l.bottom, z };
            }
            y0 = y1, x0 = x1, w0 = w1;
        }
        z = z2, x = x2, h = h2, half = far->half;
        lean += way > 0 ? track->segments[seg].turn : -track->segments[next].turn;
        seg = next;
        left = FIX(SEG);
    }
    *crest_count = found;

    int scroll = (int)(camera->heading >> 21); // 2048 pixels to a turn
    for (int y = l.top; y < l.bottom; y++)
        sky_row(picture + y * PICTURE_ROW, &l, y, horizon - 1 - y, scroll);

    // The objects near the camera, where the road is as good as straight
    Fix sn = fix_sin(camera->heading), cs = fix_cos(camera->heading);
    int n = 0;
    for (int i = 0; i < count; i++) {
        Fix dx = objects[i].x - camera->x, dy = objects[i].y - camera->y;
        Fix away = fix_mul(dx, sn) + fix_mul(dy, cs), across = fix_mul(dx, cs) - fix_mul(dy, sn);
        if (away < NEAR)
            continue;
        Fix k = fix_div(FIX(FOCAL), away);
        shown[n++] = (Shown){ objects[i].image, middle + ((fix_mul(across, k) + 0x8000) >> 16),
                              horizon - (fix_mul(objects[i].height - camera->height, k) >> 16), away };
    }
    *shown_count = n;
}
