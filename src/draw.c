// draw.c: drawing into a picture held in RAM. See draw.h.
//
// Hardware-free: built for the Pico and for the PC, where the tests run it (tests/test_draw.c).
// Nothing here keeps anything between calls: every function works only on what it is handed.

#include "draw.h"

#include "ram.h"

// draw_colour: makes a 16-bit colour from red, green and blue.
//
// What it does: packs three strengths into one 16-bit colour, in the ordinary byte order. The
//   16 bits are shared out 5 red, 6 green, 5 blue ("RGB565"): green gets the extra bit because
//   eyes are best at telling greens apart. The lowest bits of each strength are dropped (3 of
//   red, 2 of green, 3 of blue), so 255 and 250 of red give the same colour.
// Parameters:
//   red, green, blue   how strong each is: 0 (none) to 255 (full). Every value a uint8_t can
//                      hold is allowed.
// Returns: the colour, 0 (black) to 65,535 (white), in the ordinary byte order. For a picture
//   that is sent as it sits in RAM, pass the answer through draw_wire_colour.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
uint16_t __not_in_flash_func(draw_colour)(uint8_t red, uint8_t green, uint8_t blue) {
    // Keep the top 5 bits of red, the top 6 of green and the top 5 of blue,
    // and pack them side by side: RRRRRGGG GGGBBBBB.
    return (uint16_t)(((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3));
}

// draw_fill: fills a whole picture with one colour.
//
// What it does: sets every dot of the picture to colour (with draw_rect, over the picture's
//   whole width and height).
// Parameters:
//   picture   the picture to fill. Must not be NULL (not checked). Only its dots are written.
//             One with a width or height of 0 or less has nothing drawn.
//   colour    put in exactly as given, so it can be in either byte order (draw.h). Any value.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(draw_fill)(const picture_t *picture, uint16_t colour) {
    draw_rect(picture, 0, 0, picture->width, picture->height, colour);
}

// draw_rect: fills a rectangle of a picture with one colour.
//
// What it does: sets every dot of the rectangle to colour. Any part that hangs off the edge of
//   the picture is left out, so any numbers are safe: nothing outside the picture's own memory
//   is ever written.
// Parameters:
//   picture   the picture to draw into. Must not be NULL (not checked). Only its dots are
//             written.
//   x, y      the rectangle's top-left corner: column x of row y. Any int: either may be
//             negative or past the picture's edge.
//   width     how many dots wide. Any int; 0 or less draws nothing.
//   height    how many rows tall. Any int; 0 or less draws nothing.
//   colour    put in exactly as given, so it can be in either byte order. Any value.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(draw_rect)(const picture_t *picture, int x, int y, int width, int height, uint16_t colour) {
    // Work out the edges, then pull each one in to the picture's own edges.
    // (Sums are done in a wider type so huge sizes can't overflow.)
    int64_t left = x;
    int64_t top = y;
    int64_t right = (int64_t)x + width;  // one past the last column
    int64_t bottom = (int64_t)y + height;   // one past the last row
    if (left < 0) left = 0;
    if (top < 0) top = 0;
    if (right > picture->width) right = picture->width;
    if (bottom > picture->height) bottom = picture->height;

    for (int64_t row = top; row < bottom; row++) {
        // The rows sit one after another in memory, so the dot at (left, row) is this many
        // dots in from the start: a whole row's worth for each row above, then left more.
        uint16_t *dot = picture->dots + row * picture->width + left;
        for (int64_t column = left; column < right; column++) {
            *dot++ = colour;
        }
    }
}

// draw_dots_to_bytes: turns dots into the bytes the screen wants on the wire.
//
// What it does: writes two bytes for each dot, the high half of the colour first. The dots
//   themselves are not changed.
// Parameters:
//   dots    the dots, as ordinary colours (draw_colour): count of them, read only. Must not
//           be NULL when count is 1 or more (not checked).
//   count   how many dots. 0 or less does nothing.
//   bytes   where the bytes go: written only. It needs room for twice as many bytes as there
//           are dots (not checked), and must not be NULL when count is 1 or more (not checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(draw_dots_to_bytes)(const uint16_t *dots, int count, uint8_t *bytes) {
    for (int i = 0; i < count; i++) {
        bytes[2 * i] = (uint8_t)(dots[i] >> 8);         // the high half: the top 8 of the 16 bits
        bytes[2 * i + 1] = (uint8_t)(dots[i] & 0xFF);   // the low half: "& 0xFF" keeps the bottom 8
    }
}

// draw_wire_colour: changes a colour's two bytes over, ready for the wire.
//
// What it does: swaps the high and low bytes of colour. Doing it twice gives the first colour
//   back.
// Parameters:
//   colour   the colour to change over. Any value: an ordinary colour (draw_colour) comes
//            back in the wire's order, and one in the wire's order comes back ordinary.
// Returns: colour with its two bytes changed over: the order the screen wants them on the
//   wire.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Why: a picture drawn only with colours like this can be sent to the screen exactly as it
//   sits in RAM, with no work per dot. (The Pico keeps the low byte of a number first in
//   memory; the wire wants the high byte first.)
uint16_t __not_in_flash_func(draw_wire_colour)(uint16_t colour) {
    // The low byte moves up 8 places and the high byte moves down 8.
    return (uint16_t)((colour << 8) | (colour >> 8));
}

// draw_disc: fills a disc (a filled circle) in a picture.
//
// What it does: draws the disc a row at a time with draw_rect, each row as wide as the circle
//   is there. Any part off the edge of the picture is left out.
// Parameters:
//   picture              the picture to draw into. Must not be NULL (not checked). Only its
//                        dots are written.
//   centre_x, centre_y   the dot at the disc's centre: column centre_x of row centre_y. It
//                        may be off the picture. One within 10,000 of the largest or smallest
//                        number an int can hold is not checked (the sums could overflow).
//   radius               how many dots from the centre to the edge, 0 to 10,000: the disc is
//                        2 x radius + 1 dots wide and tall, so radius 0 is a single dot.
//                        Below 0 or above 10,000 draws nothing (so that the sums fit in an int).
//   colour               put in exactly as given, so it can be in either byte order. Any value.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(draw_disc)(const picture_t *picture, int centre_x, int centre_y, int radius, uint16_t colour) {
    if (radius < 0 || radius > 10000) {
        return;
    }
    // One row at a time, from the top of the disc to the bottom. dy is how far the row is
    // below the centre (negative above it). half_width is how far the disc reaches left and
    // right of the centre on that row: the largest whole number whose square, added to the
    // square of dy, still fits inside the radius squared (Pythagoras). It only ever grows
    // towards the middle row and shrinks after it, so each row starts from the last row's
    // answer and steps it up or down: no square roots needed.
    int half_width = 0;
    for (int dy = -radius; dy <= radius; dy++) {
        // What is left of the radius squared once this row's distance squared is taken off:
        // the most that half_width squared can be.
        int most_squared = radius * radius - dy * dy;
        while ((half_width + 1) * (half_width + 1) <= most_squared) {
            half_width++;
        }
        while (half_width * half_width > most_squared) {
            half_width--;
        }
        draw_rect(picture, centre_x - half_width, centre_y + dy, 2 * half_width + 1, 1, colour);
    }
}

// draw_rect_around: works out the smallest rectangle that holds two others.
//
// What it does: takes the left and top edges furthest out and the right and bottom edges
//   furthest out. A sum only: nothing is drawn.
// Parameters:
//   first, second   the two rectangles, in either order. One with no size (width or height of
//                   0 or less) doesn't count. Numbers so big that x + width or y + height does
//                   not fit in an int are not checked.
// Returns: the smallest rectangle that holds both. If one has no size, the other is returned
//   just as it was given (so if neither has a size, the answer has none either).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
rect_t __not_in_flash_func(draw_rect_around)(rect_t first, rect_t second) {
    if (first.width <= 0 || first.height <= 0) {
        return second;
    }
    if (second.width <= 0 || second.height <= 0) {
        return first;
    }
    // The left and top edges furthest out, and the right and bottom edges furthest out
    // (right and bottom are one past the last column and row).
    int left = first.x < second.x ? first.x : second.x;
    int top = first.y < second.y ? first.y : second.y;
    int right = first.x + first.width > second.x + second.width ? first.x + first.width : second.x + second.width;
    int bottom = first.y + first.height > second.y + second.height ? first.y + first.height : second.y + second.height;
    rect_t around = {left, top, right - left, bottom - top};
    return around;
}

// draw_rect_inside: works out the part of a rectangle that is inside a picture.
//
// What it does: pulls each edge of rect in to the picture's own edge. A sum only: nothing is
//   drawn, and the picture's dots are not looked at.
// Parameters:
//   picture   the picture whose width and height are the limits. Must not be NULL (not
//             checked). Read only.
//   rect      the rectangle to trim. It may be partly or wholly off the picture, or have no
//             size. Any numbers.
// Returns: the part of rect that is inside the picture. If none of it is inside (or rect has
//   no size), a rectangle of no size at all: (0, 0, 0, 0).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Why: screen_send_part needs a rectangle made safe this way.
rect_t __not_in_flash_func(draw_rect_inside)(const picture_t *picture, rect_t rect) {
    int left = rect.x < 0 ? 0 : rect.x;
    int top = rect.y < 0 ? 0 : rect.y;
    // (The two sums are done in 64 bits: x + width can be too big for an int.)
    int right = (int64_t)rect.x + rect.width > picture->width ? picture->width : (int)((int64_t)rect.x + rect.width);
    int bottom = (int64_t)rect.y + rect.height > picture->height ? picture->height : (int)((int64_t)rect.y + rect.height);
    rect_t inside = {left, top, right - left, bottom - top};
    if (inside.width <= 0 || inside.height <= 0) {
        rect_t nothing = {0, 0, 0, 0};
        return nothing;
    }
    return inside;
}
