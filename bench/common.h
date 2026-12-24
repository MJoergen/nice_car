// What the benchmarks share: the picture, the phases, the console's line,
// and the bitmap mode. Each is one C file, which includes this once.

#include <stdint.h>
#include <stdio.h>

#define W 320 // the columns
#define H 256 // the rows
#define MOST 128 // the most frames of a run that measures
#define DISPLAY_OFFSET 0xFFFFFF85u // NiceMonMEGA65's doc/SYSTEM.md, The screen

#ifdef __wasm__
#include <nice.h>
#else
// The native build has no counters and no screen, and checks the pictures.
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

static uint32_t frame[W * H / 4]; // the picture, 4 pixels to a word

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
