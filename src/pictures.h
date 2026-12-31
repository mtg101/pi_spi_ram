// pictures.h: whole test pictures, drawn with draw.c.
//
// Hardware-free: the same pictures are drawn on the PC (where the picture tests compare them,
// dot for dot, with the ones kept in tests/expected/) and on the Pico (where they are sent to
// the real screen). So what the screen shows can be checked by eye against a known picture.
//
// Each one draws over the whole picture it is given.

#ifndef PICTURES_H
#define PICTURES_H

#include "draw.h"

// Eight upright bars, like a TV test card: white, yellow, cyan, green, magenta, red, blue, black.
void pictures_colour_bars(const picture_t *picture);

// Rectangles in the middle, in each corner, and hanging off every edge.
void pictures_rectangles(const picture_t *picture);

// A smooth ramp of red, green, blue and grey, to show how many steps 16-bit colour really has.
void pictures_ramps(const picture_t *picture);

// Shows which way up and which way round the picture is: a white line round the very edge,
// a red square in the top-left corner, a big yellow letter F (which looks wrong if it is
// mirrored or turned), and two patches of the finest detail there is, one-dot stripes and a
// one-dot chessboard, which are the hardest thing to send cleanly down a fast wire.
void pictures_which_way(const picture_t *picture);

#endif
