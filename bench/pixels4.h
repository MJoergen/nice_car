// The pixels of the road in the high-resolution mode: 640 by 512 of 4 bits.

typedef uint32_t pixel_row;
#define ROW(y) (frame + (y) * (W / PACK))

// All 16 colors: 0 to 6 are the sky from the top down
enum { HAZE = 7, ROCK, SNOW, GRASS0, GRASS1, ROAD0, ROAD1, EDGE0, EDGE1, COLORS, LINE = EDGE0 };
static const uint32_t colors[COLORS] = {
    0x2058B0, 0x3868B8, 0x5078C0, 0x6888C8, 0x8098D0, 0x98B0D8, 0xA8C4E4,
    0xB8D8F0, 0x586890, 0xE8F0FF, 0x309030, 0x288028, 0x686868, 0x606060, 0xF0F0F0, 0xD02020,
};

// A pixel of the mountains' picture, which starts as zeros
static void pan_pixel(uint32_t *row, int x, int c) { row[x / 8] |= (uint32_t)c << x % 8 * 4; }
#define SKY_LOW (HAZE - 1) // the color of the sky behind the mountains

static uint32_t color(int i) { return colors[i]; }

// Fills the pixels x0 to x1 - 1 of a row, of which any part may be off it,
// with the 8 pixels of c, over and over. The words at the ends keep their
// other pixels.
static inline void span8(pixel_row *row, int x0, int x1, uint32_t c)
{
    if (x0 < 0)
        x0 = 0;
    if (x1 > W)
        x1 = W;
    if (x0 >= x1)
        return;
    uint32_t *p = row + (x0 >> 3), *e = row + (x1 >> 3);
    uint32_t l = 0xFFFFFFFFu << (x0 & 7) * 4, r = ~(0xFFFFFFFFu << (x1 & 7) * 4);
    if (p == e) {
        l &= r;
        *p = (*p & ~l) | (c & l);
        return;
    }
    if (x0 & 7)
        *p = (*p & ~l) | (c & l), p++;
    for (; e - p >= 8; p += 8)
        p[0] = c, p[1] = c, p[2] = c, p[3] = c, p[4] = c, p[5] = c, p[6] = c, p[7] = c;
    while (p < e)
        *p++ = c;
    if (x1 & 7)
        *p = (*p & ~r) | (c & r);
}

static inline void span(pixel_row *row, int x0, int x1, uint32_t c)
{
    span8(row, x0, x1, c * 0x11111111u);
}

// Draws a row of the sky, with the mountains scrolled left by s pixels.
static void sky_row(pixel_row *row, int y, int s)
{
    int k = y - (HORIZON - PANH);
    if (k < 0) { // a gradient of 7 colors, dithered in 4 steps
        int g = y * 24 / (HORIZON - PANH), a = g >> 2;
        static const uint32_t mask[4][2] = {
            { 0, 0 }, { 0x000F000F, 0x0F000F00 }, { 0x0F0F0F0F, 0xF0F0F0F0 }, { 0xFFF0FFF0, 0xF0FFF0FF }
        };
        uint32_t m = mask[g & 3][y & 1], c = (uint32_t)a * 0x11111111u;
        span8(row, 0, W, (c & ~m) | ((c + 0x11111111u) & m));
        return;
    }
    if (k >= PANH) {
        span(row, 0, W, HAZE);
        return;
    }
    const uint32_t *src = pan[k];
    int i = (s & (PAN - 1)) >> 3, sh = (s & 7) * 4;
    uint32_t a = src[i];
    for (int n = 0; n < W / 8; n++) {
        uint32_t b = src[(i + n + 1) & (PAN / 8 - 1)];
        row[n] = sh ? a >> sh | b << (32 - sh) : a;
        a = b;
    }
}
