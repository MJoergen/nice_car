#include "hud.h"
#include "render.h"
#include "glyphs.h"

void hud_text(uint32_t *picture, int x, int y, const char *text, int yellow)
{
    uint32_t *to = picture + y * PICTURE_ROW + (x >> 3);
    for (; *text; text++, to += 2) {
        int g = 0;
        while (glyph_names[g] && glyph_names[g] != *text)
            g++;
        if (!glyph_names[g])
            continue;
        const uint32_t *w = &glyph_table[g * 96];
        uint32_t *p = to;
        for (int row = 0; row < 24; row++, w += 4, p += PICTURE_ROW) {
            for (int k = 0; k < 2; k++) {
                uint32_t v = w[k], m = w[2 + k];
                // White is 6 and the shadow 7, so a white pixel has bit 0 clear.
                // Yellow, 13, is white XOR 11.
                if (yellow)
                    v ^= ((m & ~v) & 0x11111111u) * 11;
                p[k] = (p[k] & ~m) | v;
            }
        }
    }
}

char *hud_number(char *at, unsigned n, int digits)
{
    do {
        *--at = (char)('0' + n % 10);
        n /= 10;
    } while (--digits > 0 || n);
    return at;
}

void hud_time(char *text, int steps)
{
    if (steps > 599 * 60)
        steps = 599 * 60; // 9:59
    unsigned hundredths = (unsigned)steps * 5 / 3;
    hud_number(text + 1, hundredths / 6000, 1);
    text[1] = ':';
    hud_number(text + 4, hundredths / 100 % 60, 2);
    text[4] = '.';
    hud_number(text + 7, hundredths % 100, 2);
    text[7] = 0;
}
