// What the benchmarks share: the picture, the phases, the console's line,
// and the bitmap mode. Each is one C file, which includes this once.

#include <stdint.h>
#include <stdio.h>

// The picture is that of the bitmap mode, or with HIRES that of the
// high-resolution mode, mode 3 of the mode word, which is only proposed yet
// (nice_cpu's issue #259 and NiceMonMEGA65's #255): 640 by 512 pixels of 4
// bits, the leftmost pixel of a word in its low bits, and 80 words a row.
#ifdef HIRES
#define W 640 // the columns
#define H 512 // the rows
#define PACK 8 // the pixels of a word
#define MODE 3
#else
#define W 320
#define H 256
#define PACK 4
#define MODE NICE_MODE_BITMAP
#endif
#ifndef MOST
#define MOST 128 // the most frames of a run that measures
#endif
#define DISPLAY_OFFSET 0xFFFFFF85u // NiceMonMEGA65's doc/SYSTEM.md, The screen

#ifdef __wasm__
#include <nice.h>
#else
// The native build has no counters and no screen, and checks the pictures.
#define NICE_SCREEN_MODE 0
#define NICE_MODE_BITMAP 2
#define NICE_PALETTE 0
#define NICE_INSTR_LO 0
static unsigned nice_peek(unsigned addr) { return (void)addr, MODE; }
static void nice_poke(unsigned addr, unsigned v) { (void)addr, (void)v; }
static unsigned long long nice_cycles(void) { return 0; }
static unsigned nice_frame_wait(void) { return 0; }
static void nice_bitmap_copy(const void *f) { (void)f; }
#endif

static uint32_t frame[W * H / PACK]; // the picture

static uint32_t hash(void)
{
    uint32_t h = 0x811C9DC5u;
    for (int i = 0; i < W * H / PACK; i++)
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

// Shows the picture's mode. Under the monitor, which may have scrolled the
// text with the display offset, the picture needs the offset 0. shown says
// whether the system has the mode: one without it keeps another word.
static unsigned offset;
static int shown;
static void show(void)
{
#ifdef MONITOR
    offset = nice_peek(DISPLAY_OFFSET);
    nice_poke(DISPLAY_OFFSET, 0);
#endif
    nice_poke(NICE_SCREEN_MODE, MODE);
    shown = nice_peek(NICE_SCREEN_MODE) == MODE;
}

// Compares the screen with the picture, if the system has the mode. This
// comes before hide, as the text goes over the picture.
static int wrong;
static void compare(void)
{
#ifdef __wasm__
    for (unsigned i = 0; shown && i < W * H / PACK; i++)
        wrong += nice_peek(NICE_SCREEN + i) != frame[i];
#endif
}

// Shows the text again under the monitor, on a clear screen. A program on
// its own leaves the picture, for niceemu --snap.
static void hide(void)
{
    compare();
#ifdef MONITOR
    nice_poke(NICE_SCREEN_MODE, 0);
    nice_poke(DISPLAY_OFFSET, offset);
    putchar('\f');
#else
    (void)offset;
#endif
}

// Copies the picture to the screen. Without the high-resolution mode the
// words after the first 20480 may be the program's own memory, so then both
// halves go to the first, which takes as long.
#if defined(HIRES) && defined(__wasm__)
__attribute__((import_module("env"), import_name("copy_words")))
void copy_words(unsigned from, unsigned to, unsigned passes); // copy.nasm
static void copy(void)
{
    unsigned from = nice_base() + (unsigned)(uintptr_t)frame / 4;
    if (shown) {
        copy_words(from, NICE_SCREEN, W * H / PACK / 16);
    } else {
        copy_words(from, NICE_SCREEN, W * H / PACK / 32);
        copy_words(from + W * H / PACK / 2, NICE_SCREEN, W * H / PACK / 32);
    }
}
#else
static void copy(void) { nice_bitmap_copy(frame); }
#endif

// Says what compare found.
static void check(void)
{
    if (wrong)
        printf("%d words of the screen are wrong\n", wrong);
    if (!shown)
        printf("the system has no mode %d, so no picture was shown\n", MODE);
}
