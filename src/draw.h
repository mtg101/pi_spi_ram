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
//
// WHERE THE DETAIL IS. Below, each function has a line or two saying what it is for. What
// each parameter means and what comes back are in the comment above the function itself, in
// draw.c.

#ifndef DRAW_H
#define DRAW_H

#include <stdint.h>

// A picture: where its dots are, and how many across and down. The memory for the dots
// belongs to whoever made the picture_t: nothing here sets any aside.
typedef struct {
    uint16_t *dots;   // the first dot's colour; the rest follow, row after row from the top
    int width;        // how many dots across a row
    int height;       // how many rows
} picture_t;

// Returns a 16-bit colour ("RGB565": 5 bits of red, 6 of green, 5 of blue) made from red,
// green and blue, each 0 to 255.
uint16_t draw_colour(uint8_t red, uint8_t green, uint8_t blue);

// Fills the whole picture with one colour.
void draw_fill(const picture_t *picture, uint16_t colour);

// Fills a rectangle. Any part that hangs off the edge of the picture is left out, so any
// numbers are safe.
void draw_rect(const picture_t *picture, int x, int y, int width, int height, uint16_t colour);

// Fills a disc (a filled circle). Any part off the edge of the picture is left out.
void draw_disc(const picture_t *picture, int centre_x, int centre_y, int radius, uint16_t colour);

// A rectangle: its top-left corner, then how many dots across and down.
typedef struct {
    int x;        // the column of its left-hand dots (0 is the picture's left edge)
    int y;        // the row of its top dots (0 is the picture's top row)
    int width;   // how many dots wide; 0 or less means "no rectangle at all"
    int height;     // how many rows tall; 0 or less means "no rectangle at all"
} rect_t;

// Returns the smallest rectangle that holds both of two rectangles. A sum only: nothing is
// drawn.
rect_t draw_rect_around(rect_t first, rect_t second);

// Returns the part of a rectangle that is inside the picture. A sum only: nothing is drawn.
rect_t draw_rect_inside(const picture_t *picture, rect_t rect);

// Returns a colour with its two bytes changed over: the order the screen wants them on the
// wire. A picture drawn only with colours like this can be sent exactly as it sits in RAM.
uint16_t draw_wire_colour(uint16_t colour);

// Turns dots of ordinary colours into the bytes the screen wants on the wire: two for each
// dot, the high half of the colour first.
void draw_dots_to_bytes(const uint16_t *dots, int count, uint8_t *bytes);

#endif
