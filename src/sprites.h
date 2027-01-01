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
    uint32_t place[SPRITES], control[SPRITES];
} Sprites;
extern Sprites sprites;

int car_image(Angle turn); // the frame that is nearest to a turn to the right
void sprites_setup(void);  // loads the colors
// Each call is for a frame of the display of its own: it loads images in place of
// those of the call before the last one.
void sprites_prepare(const Shown *shown, int count);
void sprites_show(int braking); // writes the words, right after the frame counter counts

#endif
