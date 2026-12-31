// The texture port of doc/TEXTURE_PORT.md, a proposed device: a span of
// pixels is started with 8 stores, and read back as words of the picture.
// Only an emulator with nice_cpu.patch has it. The native build has a model
// of it here, written from the document and not from the emulator, so the
// pictures of the two check each other.

#define TEX_X 0xFFFFFF18u // right << 16 | left; a read gives the signature
#define TEX_GO 0xFFFFFF1Fu // starts the span; a read gives its next word
#define TEX_SIGNATURE 0x54455831u
#define TEX_TABLE 0xFFFD3000u // the dither table
#define TEX_TEXELS 0xFFFD8000u // the textures
#define GO_BYTES 0x10000u // pixels of 8 bits, and no dither

static const uint8_t bayer[4][4] = {
    { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 },
};

#ifdef __wasm__

#define port_set(i, v) nice_poke(TEX_X + (i), (uint32_t)(v))
#define port_next() nice_peek(TEX_GO)
#ifdef SOLID // no span has a texture, so nothing asks for the port, or writes to it
static void port_texels(int i, uint32_t w) { (void)i, (void)w; }
static void port_dither(int i, uint32_t w) { (void)i, (void)w; }
#else
static int port_there(void) { return nice_peek(TEX_X) == TEX_SIGNATURE; }
static void port_texels(int i, uint32_t w) { nice_poke(TEX_TEXELS + (unsigned)i, w); }
#ifdef HIRES
static void port_dither(int i, uint32_t w) { nice_poke(TEX_TABLE + (unsigned)i, w); }
#endif
#endif

#else

static struct { int32_t reg[8]; int x; uint32_t table[256], texels[16384]; } port;

#ifndef SOLID
static int port_there(void) { return 1; }
#endif
static void port_texels(int i, uint32_t w) { port.texels[i] = w; }
#ifdef HIRES
static void port_dither(int i, uint32_t w) { port.table[i] = w; }
#endif

static void port_set(int i, uint32_t v)
{
    port.reg[i] = (int32_t)v;
    if (i == 7) {
        int left = (int16_t)port.reg[0];
        port.x = (left < 0 ? 0 : left) / PACK * PACK;
    }
}

// u and v in column x, in 1/1024 texels
static void port_place(int x, int64_t *u, int64_t *v)
{
    int left = (int16_t)port.reg[0], right = port.reg[0] >> 16;
    int64_t r = (1 << 24) / (right - left), at[3];
    for (int i = 0; i < 3; i++) {
        int64_t l = port.reg[1 + i], slope = (port.reg[4 + i] - l) * r >> 8;
        at[i] = l + (slope * (x - left) >> 16);
    }
    int64_t z = at[0] >> 4, w = 0xFFFFFFFF / (z < 1024 ? 1024 : z);
    *u = at[1] * w >> 26, *v = at[2] * w >> 26;
}

static uint32_t port_next(void)
{
    int left = (int16_t)port.reg[0], right = port.reg[0] >> 16;
    uint32_t go = (uint32_t)port.reg[7], word = 0;
    for (int i = 0; i < PACK; i++, port.x++) {
        int x = port.x, a = x & ~7, b = a + 8;
        if (a < left)
            a = left;
        if (b > right)
            b = right;
        if (x < a || x >= b)
            continue;
        int64_t u, v, u1, v1;
        port_place(a, &u, &v);
        port_place(b, &u1, &v1);
        u += ((u1 - u) * (65536 / (b - a)) >> 16) * (x - a);
        v += ((v1 - v) * (65536 / (b - a)) >> 16) * (x - a);
        uint32_t t = (go >> 8 & 15) * 4096 + (uint32_t)(v >> 10 & 63) * 64 + (uint32_t)(u >> 10 & 63);
        uint32_t c = (port.texels[t / 4] >> t % 4 * 8 & 255) | (go & 255);
        if (!(go & GO_BYTES)) {
            uint32_t e = port.table[c];
            c = bayer[go >> 12 & 3][x & 3] < (e >> 8 & 31) ? e >> 4 & 15 : e & 15;
        }
        word |= c << i * (32 / PACK);
    }
    return word;
}

#endif

// The words of the picture for each color, in each of 4 rows
static uint32_t tint[256][4];

static void port_setup(const uint8_t *texels, int count)
{
    for (int i = 0; i < count; i += 4)
        port_texels(i / 4, *(const uint32_t *)(const void *)(texels + i));
    for (int c = 0; c < 256; c++) {
        for (int y = 0; y < 4; y++) {
#ifdef HIRES
            uint32_t e = dither_table[c], w = 0;
            for (int x = 0; x < 8; x++)
                w |= (bayer[y][x & 3] < e >> 8 ? e >> 4 & 15 : e & 15) << 4 * x;
            tint[c][y] = w;
#else
            tint[c][y] = (uint32_t)c * 0x01010101u;
#endif
        }
#ifdef HIRES
        port_dither(c, dither_table[c]);
#endif
    }
}

// Writes the pixels x0 to x1 - 1 of a row, x0 < x1: the color c, or the
// words of the span that the port has started. The pixels of those words
// outside the span are 0.
__attribute__((always_inline)) static inline void port_span(uint32_t *row, int x0, int x1, int textured,
                                                            uint32_t c)
{
    const int bits = 32 / PACK;
    uint32_t *p = row + x0 / PACK, *e = row + x1 / PACK;
    uint32_t l = ~0u << x0 % PACK * bits, r = ~(~0u << x1 % PACK * bits); // the pixels to write
    if (p == e) {
        l &= r;
        *p = (*p & ~l) | (textured ? port_next() : c & l);
        return;
    }
    if (x0 % PACK) {
        *p = (*p & ~l) | (textured ? port_next() : c & l);
        p++;
    }
    for (; e - p >= 4; p += 4) {
        uint32_t w0 = textured ? port_next() : c, w1 = textured ? port_next() : c;
        uint32_t w2 = textured ? port_next() : c, w3 = textured ? port_next() : c;
        p[0] = w0, p[1] = w1, p[2] = w2, p[3] = w3;
    }
    while (p < e)
        *p++ = textured ? port_next() : c;
    if (x1 % PACK)
        *p = (*p & ~r) | (textured ? port_next() : c & r);
}
