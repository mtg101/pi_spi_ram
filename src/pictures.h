// pictures.h: whole test pictures, drawn with draw.c.
//
// Hardware-free: the same pictures are drawn on the PC (where the picture tests compare them,
// dot for dot, with the ones kept in tests/expected/) and on the Pico (where they are sent to
// the real screen). So what the screen shows can be checked by eye against a known picture.
//
// Each one draws over the whole picture it is given.

#ifndef PICTURES_H
#define PICTURES_H

#include <stdbool.h>

#include "bits.h"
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

// A backdrop that can be put back a piece at a time: fills the given rectangle of the picture
// with what the backdrop has there (a blue that deepens down the picture, with a pale line
// every 40 rows). Each dot's colour depends only on where it is, so the ground behind a moving
// thing can be mended without keeping a second copy of the picture.
//
// wire true: colours go in with their bytes changed over, ready to send (draw_wire_colour).
void pictures_backdrop(const picture_t *picture, rect_t rect, bool wire);

// The backdrop with three balls on it (one hanging off an edge), as the bouncing-ball demo
// draws them: for the picture tests.
void pictures_balls(const picture_t *picture);

// A card for testing scrolling: the backdrop, two slanting stripes from corner to corner (a
// break in a slanting stripe shows up at once if the picture is ever shown in two halves that
// don't line up), a yellow ball near the top and a red square near the bottom, so top and
// bottom can be told apart when it wraps round.
//
// wire true: colours go in with their bytes changed over, ready to send.
void pictures_scroll_card(const picture_t *picture, bool wire);

// An endless ground for scrolling over: a chessboard of two blues, 40 dots to a square, with a
// pale band every 200 rows. Like the backdrop it is worked out, not stored: each dot's colour
// depends only on where it is in the "world", a picture as wide as the screen and as long as
// you like.
//
// Draws world rows first_row, first_row + 1, ... (how_many of them, first_row 0 or more), from
// column x for across dots, into a picture used as a ring: world row w goes in the picture's
// row (w mod the picture's height). So as the world scrolls by, each new world row lands on
// the picture row that the oldest one has just left, which is how the screen's chip scrolls.
//
// wire true: colours go in with their bytes changed over, ready to send.
void pictures_ground(const picture_t *ring, int x, int across, int first_row, int how_many, bool wire);

// The first rows of the ground with a ball on it, for the picture tests.
void pictures_ground_card(const picture_t *picture);

// Every letter shape there is (text.c), at size 4, with a smaller line below: white on black.
void pictures_letters(const picture_t *picture);

// A card for one-bit pictures (bits.h): rings, a chessboard and stripes, in ink and paper.
// Every dot of the picture is set, so it needn't be cleared first.
void pictures_mono_card(const bits_t *picture);

#endif
