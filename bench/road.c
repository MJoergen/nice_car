// A benchmark of the road renderer: how much of a frame at 60 frames a
// second does the pseudo-3D road take? See README.md.
//
// It draws the sky, a range of mountains that scrolls with the curves, and
// a road with curves and hills, a whole picture of 320 by 256 pixels, or of
// 640 by 512 pixels when built with HIRES (common.h), into
// a frame in memory. It then copies the frame to the screen.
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

#include "common.h"

#define SCALE (W / 320) // the pixels to each of the bitmap mode's, each way
#define HORIZON (100 * SCALE) // the row of the horizon on a flat road
#define FOCAL (134 * SCALE) // the focal length in pixels, a view of 100 degrees
#define SEG 200 // the length of a segment
#define SEGS 200 // the segments drawn
#define TRACK 1024 // the segments of the track, a power of 2
#define CAMERA 1000 // the height of the camera over the road
#define ROAD 1200 // half the width of the road
#define PAN (512 * SCALE) // the width of the mountains, a power of 2
#define PANH (32 * SCALE) // their height

static uint32_t pan[PANH][PAN / PACK]; // the mountains

// The colors, span, which fills a part of a row, and sky_row
#ifdef HIRES
#include "pixels4.h"
#else
#include "pixels8.h"
#endif

// The track: the turn of each segment, in 16ths, and its height.
static int16_t curve[TRACK], height[TRACK];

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
        int a = x / SCALE;
        int top = 14 * SCALE - (wave(a) * SCALE >> 7) - (wave(a * 3) * SCALE >> 8) -
                  (wave(a * 7) * SCALE >> 9);
        for (int y = 0; y < PANH; y++)
            pan_pixel(pan[y], x, y < top ? SKY_LOW : y < top + 3 * SCALE ? SNOW : ROCK);
    }
}

// Draws a row of the road, whose middle is at x and half its width w.
static void road_row(pixel_row *row, int x, int w, int band)
{
    int l = x - w, r = x + w, e = w >> 3;
    span(row, 0, l - e, GRASS0 + band);
    span(row, l - e, l, EDGE0 + band);
    span(row, l, r, ROAD0 + band);
    span(row, r, r + e, EDGE0 + band);
    span(row, r + e, W, GRASS0 + band);
    if (band && w > 24 * SCALE) {
        int m = w / 3, t = (w >> 6) + 1;
        span(row, x - m - t, x - m + t, LINE);
        span(row, x + m - t, x + m + t, LINE);
    }
}

// Draws the view from the distance pos along the track. field is 0 or 1
// for the even or the odd rows only, or -1 for all of them.
static void draw(int pos, int field)
{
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
                road_row(ROW(y), x >> 16, w >> 16, band);
            top = row;
        }
        y0 = y1, x0 = x1, w0 = w1;
    }
    for (int y = field > 0; y < top; y += step)
        sky_row(ROW(y), y, pos * SCALE >> 7);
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
    for (int i = 0; i < COLORS; i++)
        nice_poke(NICE_PALETTE + (unsigned)i, color(i));
    show();
    if (wait > 0) {
        unsigned first = 0, last = 0;
        for (long f = 0; frames == 0 || f < frames; f++) {
            draw(pos, -1);
            last = nice_frame_wait();
            if (f == 0)
                first = last;
            copy();
            pos = (int)((pos + step) % (TRACK * SEG));
        }
        hide();
        printf("%ld frames, %ld of the display missed\n", frames,
               (long)(last - first) - (frames - 1));
        check();
        return 0;
    }
    if (frames == 0 || frames > MOST)
        frames = MOST;
    for (long f = 0; f < frames; f++) {
        PHASE(res[f].half, draw(pos, (int)(f & 1)));
        PHASE(res[f].full, draw(pos, -1));
        PHASE(res[f].copy, copy());
        res[f].hash = hash();
        pos = (int)((pos + step) % (TRACK * SEG));
    }
    hide();
    for (long f = 0; f < frames; f++)
        printf("frame %ld: draw %u, half %u, copy %u, hash %08X\n", f, res[f].full,
               res[f].half, res[f].copy, (unsigned)res[f].hash);
    check();
    return 0;
}
