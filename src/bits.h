// bits.h: pictures with one bit for every dot.
//
// Hardware-free: built on the PC too, and tested there. An ordinary picture (draw.h) keeps 16
// bits for every dot, so a whole screen is 307,200 bytes. A picture in just two colours needs
// one bit a dot: 0 for "paper", 1 for "ink". A whole screen is then 19,200 bytes, a sixteenth.
// The screen itself still wants 16 bits for every dot sent, so a row is turned into real
// colours just before it goes down the wire (bits_row_to_colours).
//
// Each function's parameters are explained above the function itself, in bits.c.

#ifndef BITS_H
#define BITS_H

#include <stdbool.h>
#include <stdint.h>

// How many bytes a picture this big takes (width and height in dots): each row is a whole
// number of bytes, so a width that isn't a multiple of 8 is rounded up. For sizing the memory
// a bits_t points at.
#define BITS_BYTES(width, height) ((((width) + 7) / 8) * (height))

// A one-bit picture. Each row starts on a new byte; in a byte the highest bit is the dot
// furthest left. The memory belongs to whoever made the bits_t.
typedef struct {
    uint8_t *bits;   // the first byte of the top row: BITS_BYTES(width, height) bytes in all
    int width;       // how many dots across a row
    int height;      // how many rows
} bits_t;

// What to do to the dots of a rectangle: make them paper (0), make them ink (1), or turn
// each into the other.
typedef enum { BITS_PAPER, BITS_INK, BITS_FLIP } bits_change_t;

// True if the dot at (x, y) is ink. Off the picture: false.
bool bits_is_ink(const bits_t *picture, int x, int y);

// Changes every dot of a rectangle: to paper, to ink, or each to the other. Parts off the
// picture are left out.
void bits_rect(const bits_t *picture, int x, int y, int width, int height, bits_change_t change);

// Turns part of one row into 16-bit colours, ready to send: one colour for ink, another for
// paper.
void bits_row_to_colours(const bits_t *picture, int x, int y, int count, uint16_t ink, uint16_t paper, uint16_t *dots);

#endif
