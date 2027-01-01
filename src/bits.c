// bits.c: pictures with one bit for every dot. See bits.h.
//
// Hardware-free: built for the Pico and for the PC, where the tests run it (tests/test_bits.c).
//
// Finding a dot's bit, which every function here does. A row takes (width + 7) / 8 bytes: the
// width divided by 8 and rounded up. Dot x of a row is in byte x / 8 of that row (a whole
// number division, so dots 0 to 7 are in byte 0, dots 8 to 15 in byte 1). Inside the byte the
// dots go from the highest bit to the lowest: 0x80 is the byte with only its highest bit set
// (binary 1000 0000), and "0x80 >> (x % 8)" slides that bit right by the dot's place within
// its byte (x % 8 is the remainder, 0 to 7). The answer is a "mask": a byte with one bit set,
// which picks that one dot out of the eight.

#include "bits.h"

#include "ram.h"

// bits_is_ink: says whether one dot of a one-bit picture is ink.
//
// What it does: finds the dot's bit (the top of the file says how) and looks at it. Changes
//   nothing.
// Parameters:
//   picture   the one-bit picture to look in. Must not be NULL (not checked). Read only.
//   x, y      the dot: column x of row y. Any int: one off the picture gives false.
// Returns: true if the dot is ink, false if it is paper or off the picture.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
bool __not_in_flash_func(bits_is_ink)(const bits_t *picture, int x, int y) {
    if (x < 0 || y < 0 || x >= picture->width || y >= picture->height) {
        return false;
    }
    int bytes_per_row = (picture->width + 7) / 8;
    // The dot's byte, "and"ed with the dot's mask (see the top): what is left is zero unless
    // the dot's own bit is set.
    return (picture->bits[y * bytes_per_row + x / 8] & (0x80 >> (x % 8))) != 0;
}

// bits_rect: changes every dot of a rectangle of a one-bit picture.
//
// What it does: makes each dot of the rectangle paper or ink, or flips it, a dot at a time.
//   Parts off the picture are left out, so nothing outside the picture's own memory is written.
// Parameters:
//   picture   the picture to change. Must not be NULL (not checked). Only its bits are
//             written.
//   x, y      the rectangle's top-left corner: column x of row y. May be off the picture.
//   width     how many dots wide; 0 or less changes nothing. Any value.
//   height    how many rows tall; 0 or less changes nothing. Any value.
//   change    BITS_PAPER: every dot becomes paper. BITS_INK: every dot becomes ink.
//             BITS_FLIP: every dot becomes the other of the two. Any other value flips, as
//             BITS_FLIP does.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(bits_rect)(const bits_t *picture, int x, int y, int width, int height, bits_change_t change) {
    // Keep to the part that is on the picture. (right and bottom are one past the last.)
    int left = x < 0 ? 0 : x, top = y < 0 ? 0 : y;
    // (The two sums are done in 64 bits: x + width can be too big for an int.)
    int right = (int64_t)x + width > picture->width ? picture->width : (int)((int64_t)x + width);
    int bottom = (int64_t)y + height > picture->height ? picture->height : (int)((int64_t)y + height);
    int bytes_per_row = (picture->width + 7) / 8;

    for (int at_y = top; at_y < bottom; at_y++) {
        uint8_t *row_start = picture->bits + at_y * bytes_per_row;
        for (int at_x = left; at_x < right; at_x++) {
            // The dot's mask: one bit set, the dot's own (see the top of the file). Then, in
            // the dot's byte: "|=" (or) sets that bit and leaves the other seven; "&= ~bit"
            // (and with every bit but that one) clears it; "^=" (exclusive or) flips it.
            uint8_t bit = (uint8_t)(0x80 >> (at_x % 8));
            if (change == BITS_INK) {
                row_start[at_x / 8] |= bit;
            } else if (change == BITS_PAPER) {
                row_start[at_x / 8] &= (uint8_t)~bit;
            } else {
                row_start[at_x / 8] ^= bit;
            }
        }
    }
}

// bits_row_to_colours: turns part of one row of a one-bit picture into 16-bit colours.
//
// What it does: writes one colour for each dot: ink where the dot's bit is 1, paper where it
//   is 0. The picture is not changed.
// Parameters:
//   picture   the one-bit picture. Must not be NULL (not checked). Read only.
//   x, y      the first dot wanted: column x of row y. Either may be off the picture: a dot
//             off the picture comes out as paper.
//   count     how many dots, going right from there; 0 or less does nothing
//   ink       the colour to give where the bit is 1. Any value.
//   paper     the colour to give where the bit is 0, and for any dot off the picture. Any
//             value.
//   dots      where the colours go: written only. It needs room for count of them (not
//             checked), and must not be NULL when count is 1 or more (not checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Note: the two colours go out exactly as given, so give them in the wire's byte order
//   (draw_wire_colour) when the dots are to be sent.
void __not_in_flash_func(bits_row_to_colours)(const bits_t *picture, int x, int y, int count, uint16_t ink, uint16_t paper,
                                   uint16_t *dots) {
    for (int i = 0; i < count; i++) {
        dots[i] = bits_is_ink(picture, x + i, y) ? ink : paper;
    }
}
