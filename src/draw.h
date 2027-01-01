// draw.h: drawing into a picture held in RAM.
//
// Hardware-free: nothing here touches the Pico, the screen or SPI, so the same code is
// built on the PC and tested there (tests/).
//
// A picture is a block of memory with one 16-bit colour for every dot, row after row from
// the top, each row left to right. Everything that draws uses this; screen.c sends the
// result. Not every function here draws: some make colours or do sums on rectangles.
//
// A colour can be in either of two byte orders, ordinary (draw_colour) or the wire's
// (draw_wire_colour), and nothing here knows or cares which a picture holds: it is whatever
// colours were drawn into it. screen.h says which order each sending function wants.

#ifndef DRAW_H
#define DRAW_H

#include <stdint.h>

// A picture: where its dots are, and how many across and down.
typedef struct {
    uint16_t *dots;
    int width;
    int height;
} picture_t;

// A 16-bit colour from red, green and blue, each 0 to 255.
//
// The 16 bits are shared out 5 red, 6 green, 5 blue ("RGB565"): green gets the extra bit
// because eyes are best at telling greens apart. The lowest bits of each are dropped.
uint16_t draw_colour(uint8_t red, uint8_t green, uint8_t blue);

// Fills the whole picture with one colour.
void draw_fill(const picture_t *picture, uint16_t colour);

// Fills a rectangle: its top-left corner at (x, y), then how many dots across and down.
// Any part that hangs off the edge of the picture is left out, so any numbers are safe.
void draw_rect(const picture_t *picture, int x, int y, int across, int down, uint16_t colour);

// Fills a disc (a filled circle): its centre, and how many dots from the centre to the edge.
// Any part off the edge of the picture is left out. A radius below 0 or above 10,000 draws
// nothing (so that the sums fit in an int).
void draw_disc(const picture_t *picture, int centre_x, int centre_y, int radius, uint16_t colour);

// A rectangle: its top-left corner, then how many dots across and down.
typedef struct {
    int x;
    int y;
    int across;
    int down;
} rect_t;

// The smallest rectangle that holds both of two rectangles. One with no size doesn't count.
// A sum only: nothing is drawn.
rect_t draw_rect_around(rect_t first, rect_t second);

// The part of a rectangle that is inside the picture (no size at all if none of it is).
// A sum only: nothing is drawn.
rect_t draw_rect_inside(const picture_t *picture, rect_t rect);

// A colour with its two bytes changed over: the order the screen wants them on the wire. A
// picture drawn only with colours like this can be sent to the screen exactly as it sits in
// RAM, with no work per dot. (The Pico keeps the low byte of a number first; the wire wants
// the high byte first.)
uint16_t draw_wire_colour(uint16_t colour);

// Turns dots into the bytes the screen wants on the wire: two for each dot, the high half of
// the colour first. bytes needs room for twice as many bytes as there are dots.
void draw_dots_to_bytes(const uint16_t *dots, int count, uint8_t *bytes);

#endif
