// Text in the picture.
#ifndef HUD_H
#define HUD_H

#include <stdint.h>

// Writes text at column x, a multiple of 8, and row y, in glyphs of 16 by 24
// pixels, white or yellow. A character without a glyph is a blank.
void hud_text(uint32_t *picture, int x, int y, const char *text, int yellow);
// Writes n in decimal with its last digit before at, and returns its first digit
char *hud_number(char *at, unsigned n, int digits);
// Writes a time in 1/60 s as M:SS.CC, 7 characters and a 0
void hud_time(char *text, int steps);

#endif
