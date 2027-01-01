#include "platform.h"
#include "physics.h"

#ifdef __wasm__
#include <nice.h>

#define DISPLAY_OFFSET 0xFFFFFF85u // NiceMonMEGA65's doc/SYSTEM.md, The screen

#ifdef MONITOR
#include <mon.h>
static unsigned offset;
#endif

int platform_start(const uint32_t *palette)
{
    if (!nice_keys_present())
        return 0;
    // A system without the sizes does not keep them.
    unsigned sizes = SPRITE_MOST * (SPRITE_WIDTH | SPRITE_HEIGHT);
    nice_poke(NICE_SPRITES + 1, sizes);
    if (nice_peek(NICE_SPRITES + 1) != sizes) {
        nice_poke(NICE_SPRITES + 1, 0);
        return 0;
    }
    for (int i = 0; i < SPRITES; i++)
        nice_sprite_hide(i);
    for (unsigned i = 0; i < 16; i++)
        nice_poke(NICE_PALETTE + i, palette[i]);
    // The mode ignores the offset, but the text of the monitor does not.
    if (!nice_sprites_on(NICE_MODE_HIRES) ||
        nice_peek(NICE_SCREEN_MODE) != (NICE_MODE_HIRES | NICE_MODE_SPRITES)) {
        nice_poke(NICE_SCREEN_MODE, 0);
        return 0;
    }
#ifdef MONITOR
    offset = nice_peek(DISPLAY_OFFSET);
#endif
    return 1;
}

void platform_stop(void)
{
    for (int i = 0; i < SPRITES; i++)
        nice_sprite_hide(i);
#ifdef MONITOR
    nice_poke(NICE_SCREEN_MODE, 0);
    nice_poke(DISPLAY_OFFSET, offset);
    mon_scr_cls(); // the text's rows hold a part of the picture
    // The keys of the drive were typed too, and are not for BASIC.
    while (nice_pollc() >= 0)
        ;
#endif
}

unsigned platform_frame(void) { return nice_peek(NICE_FRAMES); }
unsigned platform_wait(void) { return nice_frame_wait(); }
void platform_copy(const uint32_t *picture) { nice_hires_copy(picture); }
void platform_image(int image, const unsigned *words) { nice_sprite_bitmap(image, words); }
void platform_colors(int sprite, const unsigned *colors) { nice_sprite_palette(sprite, colors); }

void platform_sprites(int n, const uint32_t *place, const uint32_t *control)
{
    for (unsigned i = 0; i < (unsigned)n; i++) {
        nice_poke(NICE_SPRITES + 2 * i, place[i]);
        nice_poke(NICE_SPRITES + 2 * i + 1, control[i]);
    }
}

unsigned platform_keys(void)
{
    return (nice_key_down(NICE_KEY_LEFT) ? KEY_LEFT : 0) |
           (nice_key_down(NICE_KEY_RIGHT) ? KEY_RIGHT : 0) |
           (nice_key_down(NICE_KEY_UP) ? KEY_GAS : 0) |
           (nice_key_down(NICE_KEY_DOWN) ? KEY_BRAKE : 0) |
           (nice_key_down(NICE_KEY_SPACE) ? KEY_HAND : 0) |
           (nice_key_down(NICE_KEY_ESC) ? KEY_QUIT : 0);
}

#else
#include <string.h>

uint32_t platform_images[SPRITE_IMAGES][128], platform_palettes[SPRITES][16];
uint32_t platform_words[SPRITES][2];

int platform_start(const uint32_t *palette) { return (void)palette, 1; }
void platform_stop(void) {}
unsigned platform_frame(void) { return 0; }
unsigned platform_wait(void) { return 0; }
void platform_copy(const uint32_t *picture) { (void)picture; }
void platform_image(int image, const unsigned *words) { memcpy(platform_images[image], words, 512); }
void platform_colors(int sprite, const unsigned *colors) { memcpy(platform_palettes[sprite], colors, 64); }
void platform_sprites(int n, const uint32_t *place, const uint32_t *control)
{
    for (int i = 0; i < n; i++)
        platform_words[i][0] = place[i], platform_words[i][1] = control[i];
}
unsigned platform_keys(void) { return 0; }

#endif
