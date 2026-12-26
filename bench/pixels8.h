// The pixels of the road in the bitmap mode: 320 by 256 of 8 bits.

typedef uint8_t pixel_row;
#define ROW(y) ((uint8_t *)frame + (y) * W)

// The colors: 0 to 15 are the sky from the top down, and the rest are here.
enum { HAZE = 16, ROCK, SNOW, GRASS0, GRASS1, ROAD0, ROAD1, EDGE0, EDGE1, LINE, COLORS };
static const uint32_t colors[COLORS - 16] = {
    0xB8D8F0, 0x586890, 0xE8F0FF, 0x309030, 0x288028,
    0x686868, 0x606060, 0xE0E0E0, 0xD02020, 0xF0F0F0,
};

// A pixel of the mountains' picture
static void pan_pixel(uint32_t *row, int x, int c) { ((uint8_t *)row)[x] = (uint8_t)c; }
#define SKY_LOW 15 // the color of the sky behind the mountains

static uint32_t color(int i)
{
    if (i >= 16)
        return colors[i - 16];
    return (uint32_t)(0x20 + i * 9) << 16 | (uint32_t)(0x58 + i * 8) << 8 | (uint32_t)(0xB0 + i * 4);
}

// Fills the pixels x0 to x1 - 1 of a row, of which any part may be off it.
static inline void span(uint8_t *row, int x0, int x1, uint32_t c)
{
    if (x0 < 0)
        x0 = 0;
    if (x1 > W)
        x1 = W;
    if (x0 >= x1)
        return;
    uint8_t *p = row + x0, *e = row + x1;
    while (((uintptr_t)p & 3) && p < e)
        *p++ = (uint8_t)c;
    uint32_t *q = (uint32_t *)p;
    c *= 0x01010101u;
    int n = (int)(e - p);
    for (; n >= 32; n -= 32, q += 8)
        q[0] = c, q[1] = c, q[2] = c, q[3] = c, q[4] = c, q[5] = c, q[6] = c, q[7] = c;
    for (; n >= 4; n -= 4)
        *q++ = c;
    for (p = (uint8_t *)q; n > 0; n--)
        *p++ = (uint8_t)c;
}

// Draws a row of the sky, with the mountains scrolled left by s pixels.
static void sky_row(uint8_t *row, int y, int s)
{
    int k = y - (HORIZON - PANH);
    if (k < 0 || k >= PANH) {
        span(row, 0, W, k < 0 ? y * 16 / (HORIZON - PANH) : HAZE);
        return;
    }
    const uint32_t *src = pan[k];
    uint32_t *d = (uint32_t *)row;
    int i = (s & (PAN - 1)) >> 2, sh = (s & 3) * 8;
    if (sh == 0) {
        for (int n = 0; n < W / 4; n++)
            d[n] = src[(i + n) & (PAN / 4 - 1)];
        return;
    }
    uint32_t a = src[i];
    for (int n = 0; n < W / 4; n++) {
        uint32_t b = src[(i + n + 1) & (PAN / 4 - 1)];
        d[n] = a >> sh | b << (32 - sh);
        a = b;
    }
}
