// All that touches a device. platform.c has a version for NICE, and one for
// the PC that keeps the sprites' words in memory and has no display.
#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdint.h>

#define SPRITES 128
#define SPRITE_IMAGES 128
#define SPRITE_MIRROR 0x100u     // the bits of a sprite's control word
#define SPRITE_WIDE 0x400u       // magnified by 2 in x, and in y
#define SPRITE_HIGH 0x800u
#define SPRITE_BEHIND 0x1000u    // the picture hides it where it is not of color 0
#define SPRITE_SHOWN 0x80000000u
// A width and a height, 1 to 127 pixels each, in place of the 32 or 64. The widths of
// the sprites on a row that have one may sum to 2048.
#define SPRITE_WIDTH 0x4000u
#define SPRITE_HEIGHT 0x200000u
#define SPRITE_MOST 127
#define SPRITE_COLUMNS 2048

// Shows the high-resolution mode with the sprites, all hidden, in the 16
// colors of palette. Returns 0, and shows nothing, if the system lacks the
// mode, the sprites, their sizes, or the keys held down.
int platform_start(const uint32_t *palette);
// Shows the text again, and forgets the keys that were typed
void platform_stop(void);

unsigned platform_frame(void);      // the count of the display's frames
unsigned platform_wait(void);       // waits for the next one, and returns its count
void platform_copy(const uint32_t *picture);

void platform_image(int image, const unsigned *words); // 128 words, 32 by 32 pixels
void platform_colors(int sprite, const unsigned *colors); // 16 colors
// The first n sprites get the words of place and control. The rest stay.
void platform_sprites(int n, const uint32_t *place, const uint32_t *control);

unsigned platform_keys(void);       // the KEY_ bits of physics.h, and KEY_QUIT
#define KEY_QUIT 0x100u

#ifndef __wasm__
// What the PC's version keeps of the sprites, for the tests
extern uint32_t platform_images[SPRITE_IMAGES][128], platform_palettes[SPRITES][16];
extern uint32_t platform_words[SPRITES][2]; // the place and the control
#endif

#endif
