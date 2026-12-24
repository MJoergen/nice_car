// A benchmark of the road renderer: how much of a frame at 60 frames a
// second does the pseudo-3D road take? See README.md.
//
// It draws the sky, a range of mountains that scrolls with the curves, and
// a road with curves and hills, a whole picture of 320 by 256 pixels, into
// a frame in memory. nice_bitmap_copy then copies the frame to the screen.
// The road is SEGS segments, projected from near to far, and each row of
// the screen is drawn once, by the nearest segment that covers it, so a
// hill hides what is behind it. All of it is in integers, so a picture is
// the same on the board, in the emulator, and on the host ("make native").
//
// The console gives a line of up to four numbers: the frames, whether to
// wait for the frame counter before each copy, the distance to drive from
// one frame to the next, and the number of the first frame. An empty line,
// or no input, gives 8 frames far apart, and no wait.
//
// With no wait, it measures the cycles of three phases of each frame: the
// drawing of every second row only (an interlaced frame), the drawing of the
// whole picture, and the copy. It prints them at the end, with a hash of the
// picture. With a wait, it shows the frames as a game would, and prints how
// many frames of the display it missed. 0 frames then runs on and on.

#include <stdint.h>
#include <stdio.h>

#define W 320 // the columns
#define H 256 // the rows
#define HORIZON 100 // the row of the horizon on a flat road
#define FOCAL 134 // the focal length in pixels, a view of 100 degrees
#define SEG 200 // the length of a segment
#define SEGS 200 // the segments drawn
#define TRACK 1024 // the segments of the track, a power of 2
#define CAMERA 1000 // the height of the camera over the road
#define ROAD 1200 // half the width of the road
#define PAN 512 // the width of the mountains, a power of 2
#define PANH 32 // their height
#define MOST 128 // the most frames of a run that measures
#define DISPLAY_OFFSET 0xFFFFFF85u // NiceMonMEGA65's doc/SYSTEM.md, The screen

#ifdef __wasm__
#include <nice.h>
__attribute__((import_module("nice"), import_name("poke"))) void poke(unsigned addr, unsigned v);
#else
// The native build has no counters and no screen, and checks the picture.
#define NICE_SCREEN_MODE 0
#define NICE_MODE_BITMAP 2
#define NICE_PALETTE 0
#define NICE_INSTR_LO 0
static unsigned nice_peek(unsigned addr) { return (void)addr, 0; }
static void nice_poke(unsigned addr, unsigned v) { (void)addr, (void)v; }
static unsigned long long nice_cycles(void) { return 0; }
static unsigned nice_frame_wait(void) { return 0; }
static void nice_bitmap_copy(const void *f) { (void)f; }
#endif

// The colors: 0 to 15 are the sky from the top down, and the rest are here.
enum { HAZE = 16, ROCK, SNOW, GRASS0, GRASS1, ROAD0, ROAD1, EDGE0, EDGE1, LINE, COLORS };
static const uint32_t colors[COLORS - 16] = {
    0xB8D8F0, 0x586890, 0xE8F0FF, 0x309030, 0x288028,
    0x686868, 0x606060, 0xE0E0E0, 0xD02020, 0xF0F0F0,
};

static uint32_t frame[W * H / 4]; // the picture, 4 pixels to a word
static uint32_t pan[PANH][PAN / 4]; // the mountains
// The track: the turn of each segment, in 16ths, and its height.
static int16_t curve[TRACK], height[TRACK];

static uint32_t color(int i)
{
    if (i >= 16)
        return colors[i - 16];
    return (uint32_t)(0x20 + i * 9) << 16 | (uint32_t)(0x58 + i * 8) << 8 | (uint32_t)(0xB0 + i * 4);
}

// A wave of period 256 and height 1024, made of parabolas.
static int wave(int a)
{
    int h = a & 127, v = h * (128 - h) >> 2;
    return a & 128 ? -v : v;
}

static void setup(void)
{
    for (int i = 0; i < TRACK; i++) {
        curve[i] = (int16_t)((wave(i * 2) + wave(i * 3 + 40)) >> 4);
        height[i] = (int16_t)((wave(i) + (wave(i * 2 + 30) >> 1)) * 3 >> 2);
    }
    for (int x = 0; x < PAN; x++) {
        int top = 14 - (wave(x) >> 7) - (wave(x * 3) >> 8) - (wave(x * 7) >> 9);
        for (int y = 0; y < PANH; y++)
            ((uint8_t *)pan[y])[x] = (uint8_t)(y < top ? 15 : y < top + 3 ? SNOW : ROCK);
    }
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

// Draws a row of the road, whose middle is at x and half its width w.
static void road_row(uint8_t *row, int x, int w, int band)
{
    int l = x - w, r = x + w, e = w >> 3;
    span(row, 0, l - e, GRASS0 + band);
    span(row, l - e, l, EDGE0 + band);
    span(row, l, r, ROAD0 + band);
    span(row, r, r + e, EDGE0 + band);
    span(row, r + e, W, GRASS0 + band);
    if (band && w > 24) {
        int m = w / 3, t = (w >> 6) + 1;
        span(row, x - m - t, x - m + t, LINE);
        span(row, x + m - t, x + m + t, LINE);
    }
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

// Draws the view from the distance pos along the track. field is 0 or 1
// for the even or the odd rows only, or -1 for all of them.
static void draw(int pos, int field)
{
    uint8_t *pixels = (uint8_t *)frame;
    int base = pos / SEG, off = pos % SEG;
    int h0 = height[base & (TRACK - 1)], h1 = height[(base + 1) & (TRACK - 1)];
    int cam = h0 + (h1 - h0) * off / SEG + CAMERA;
    int step = field < 0 ? 1 : 2;
    int wx = 0, dx = -(curve[base & (TRACK - 1)] * off / SEG); // the curve so far, in 16ths
    int y0 = 0, x0 = 0, w0 = 0; // the near end of the segment, in Q16 pixels
    int top = H; // the rows from here down are drawn
    for (int i = 1; i <= SEGS; i++) {
        int n = (base + i) & (TRACK - 1);
        dx += curve[(n - 1) & (TRACK - 1)];
        wx += dx;
        if (i == 1)
            continue; // too near to project
        int inv = (FOCAL << 16) / (i * SEG - off);
        int y1 = (HORIZON << 16) + (cam - height[n]) * inv;
        int x1 = (W / 2 << 16) + (wx >> 4) * inv;
        int w1 = ROAD * inv;
        int row = (y1 + 0xFFFF) >> 16; // the first row that it covers
        if (row < 0)
            row = 0;
        if (i > 2 && row < top) {
            int dy = (y0 - y1) >> 8;
            int band = (base + i) / 3 & 1;
            int y = top - 1;
            if (field >= 0 && (y & 1) != field)
                y--;
            if (dy <= 0)
                dy = 1;
            int sx = (x0 - x1) / dy, sw = (w0 - w1) / dy; // for a row, in Q8
            int d = (y * 65536 - y1) >> 8;
            int x = x1 + sx * d, w = w1 + sw * d;
            sx *= 256 * step, sw *= 256 * step;
            for (; y >= row; y -= step, x -= sx, w -= sw)
                road_row(pixels + y * W, x >> 16, w >> 16, band);
            top = row;
        }
        y0 = y1, x0 = x1, w0 = w1;
    }
    for (int y = field > 0; y < top; y += step)
        sky_row(pixels + y * W, y, pos >> 7);
}

static uint32_t hash(void)
{
    uint32_t h = 0x811C9DC5u;
    for (int i = 0; i < W * H / 4; i++)
        h = (h ^ frame[i]) * 16777619u;
    return h;
}

// Reads the next number of the console's line, or returns -1 at the end of
// the line or of the input.
static long number(void)
{
    static int ended;
    int c;
    long n = 0;
    if (ended)
        return -1;
    while ((c = getchar()) == ' ')
        ;
    if (c < '0' || c > '9') {
        ended = 1;
        return -1;
    }
    for (; c >= '0' && c <= '9'; c = getchar())
        n = n * 10 + (c - '0');
    ended = c != ' ';
    return n;
}

// The cycles of a phase. The reads of the instruction counter around it
// mark the phase for nice_cpu's bench/pipecycles.py.
#define PHASE(cycles, work)                               \
    do {                                                  \
        unsigned long long c0 = nice_cycles();            \
        (void)nice_peek(NICE_INSTR_LO);                        \
        work;                                             \
        (void)nice_peek(NICE_INSTR_LO);                        \
        cycles = (unsigned)(nice_cycles() - c0);          \
    } while (0)

// Shows the bitmap mode. Under the monitor, which may have scrolled the
// text with the display offset, the picture needs the offset 0.
static unsigned offset;
static void show(void)
{
    for (int i = 0; i < COLORS; i++)
        nice_poke(NICE_PALETTE + (unsigned)i, color(i));
#ifdef MONITOR
    offset = nice_peek(DISPLAY_OFFSET);
    nice_poke(DISPLAY_OFFSET, 0);
#endif
    nice_poke(NICE_SCREEN_MODE, NICE_MODE_BITMAP);
}

// Shows the text again under the monitor, on a clear screen. A program on
// its own leaves the picture, for niceemu --snap.
static void hide(void)
{
#ifdef MONITOR
    nice_poke(NICE_SCREEN_MODE, 0);
    nice_poke(DISPLAY_OFFSET, offset);
    putchar('\f');
#else
    (void)offset;
#endif
}

int main(void)
{
    // The results, which are printed once the text is shown again
    static struct { unsigned full, half, copy, hash; } res[MOST];
    long frames = number(), wait = number(), step = number();
    long start = number(); // the first frame, so that a run can be split
    if (frames < 0)
        frames = 8;
    if (step < 0)
        step = 20011;
    int pos = start < 0 ? 0 : (int)(start * step % (TRACK * SEG));
    setup();
    show();
    if (wait > 0) {
        unsigned first = 0, last = 0;
        for (long f = 0; frames == 0 || f < frames; f++) {
            draw(pos, -1);
            last = nice_frame_wait();
            if (f == 0)
                first = last;
            nice_bitmap_copy(frame);
            pos = (int)((pos + step) % (TRACK * SEG));
        }
        hide();
        printf("%ld frames, %ld of the display missed\n", frames,
               (long)(last - first) - (frames - 1));
        return 0;
    }
    if (frames == 0 || frames > MOST)
        frames = MOST;
    for (long f = 0; f < frames; f++) {
        PHASE(res[f].half, draw(pos, (int)(f & 1)));
        PHASE(res[f].full, draw(pos, -1));
        PHASE(res[f].copy, nice_bitmap_copy(frame));
        res[f].hash = hash();
        pos = (int)((pos + step) % (TRACK * SEG));
    }
    hide();
    for (long f = 0; f < frames; f++)
        printf("frame %ld: draw %u, half %u, copy %u, hash %08X\n", f, res[f].full,
               res[f].half, res[f].copy, (unsigned)res[f].hash);
    return 0;
}
