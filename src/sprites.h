// The sprite manager: from the renderer's list to the hardware's sprites.
#ifndef SPRITES_H
#define SPRITES_H

#include "platform.h"
#include "render.h"

// The images of a Shown: a frame of the car, or IMAGE_LEFT + a frame turned
// to the left
enum { IMAGE_LEFT = 0x100 };

// The words of the sprites that the next frame shows, and how many are used
typedef struct {
    int count, most; // most: the most of all frames so far
    int asked;       // how many the last frame asked for, which may be too many
    uint8_t of[SPRITES];     // the number in the view of what each shows, or SPRITE_MASK
    uint8_t colors[SPRITES]; // the palette of each
    uint32_t place[SPRITES], control[SPRITES];
} Sprites;
#define SPRITE_MASK 0xFF
extern Sprites sprites;

int car_image(Angle turn); // the frame that is nearest to a turn to the right
void sprites_setup(void);  // loads the images that stay
// Each call is for a frame of the display of its own: it loads images in place of
// those of the call before the last one. The panels are parts of the picture that no
// sprite covers, of multiples of 32 pixels each way.
void sprites_prepare(const View *view, const Part *panels, int panel_count, int braking);
void sprites_show(void); // writes the words, right after the frame counter counts

#endif
