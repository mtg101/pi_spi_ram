// text.c: block letters, drawn into a picture. See text.h.
//
// Hardware-free: built for the Pico and for the PC, where the tests run it (tests/test_draw.c).

#include "text.h"

#include <stddef.h>

#include "ram.h"

// Every character that has a shape, in the order of the shapes in the table below: the
// letter at place n in this text has shape number n.
#define LETTERS_WITH_SHAPES "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:"

// The shapes: for each one, its 7 rows from the top, one byte a row. In a row the 5 lowest
// bits are its 5 dots, the left-hand dot being the highest of them. Hex makes them easy to
// read: 0x1F is all five dots (binary 1 1111), 0x10 the left one only (1 0000), 0x01 the
// right one only, 0x0E the middle three (0 1110). A table of constants, so it stays in flash.
static const uint8_t letter_shapes[][TEXT_HEIGHT] = {
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},   // A
    {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E},   // B
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E},   // C
    {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E},   // D
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F},   // E
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},   // F
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F},   // G
    {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},   // H
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},   // I
    {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C},   // J
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},   // K
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},   // L
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11},   // M
    {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11},   // N
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},   // O
    {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},   // P
    {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D},   // Q
    {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},   // R
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E},   // S
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},   // T
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},   // U
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04},   // V
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11},   // W
    {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11},   // X
    {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04},   // Y
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F},   // Z
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E},   // 0
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},   // 1
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F},   // 2
    {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E},   // 3
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02},   // 4
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},   // 5
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E},   // 6
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},   // 7
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},   // 8
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},   // 9
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C},   // .
    {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00},   // :
};

// text_letter_column: gives one upright slice of a letter's shape.
//
// What it does: looks the letter up in the table of shapes and picks out one column of it, for
//   drawing a letter a column at a time (the scroller does). Nothing is drawn here.
// Parameters:
//   letter   the character. Capitals, digits, a full stop and a colon have shapes; a small
//            letter gives its capital's shape. Any other character (a space too) gives an
//            empty column.
//   column   which slice: 0 is the letter's left-hand one, TEXT_WIDTH - 1 (4) its right-hand.
//            Below 0 or from TEXT_WIDTH up (the gap before the next letter) gives an empty
//            column.
// Returns: the column's 7 dots in the lowest 7 bits, the top dot being the lowest bit (bit 0
//   is row 0); a set bit is a dot to draw. So 0 (an empty column) to 127 (all seven dots).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
uint8_t __not_in_flash_func(text_letter_column)(char letter, int column) {
    if (column < 0 || column >= TEXT_WIDTH) {
        return 0;
    }
    if (letter >= 'a' && letter <= 'z') {
        letter = (char)(letter - 'a' + 'A');
    }
    for (int i = 0; LETTERS_WITH_SHAPES[i] != '\0'; i++) {
        if (LETTERS_WITH_SHAPES[i] == letter) {
            // The table keeps a shape as rows; this wants one column of it. So look at the
            // same dot of each row in turn, and set that row's bit in the answer if it is on.
            // 0x10 is the left-hand dot of a row (see the table); ">> column" slides it right
            // to the column wanted.
            uint8_t dots = 0;
            for (int row = 0; row < TEXT_HEIGHT; row++) {
                if (letter_shapes[i][row] & (0x10 >> column)) {
                    dots |= (uint8_t)(1u << row);
                }
            }
            return dots;
        }
    }
    return 0;
}

// text_draw: writes a line of text into a picture.
//
// What it does: draws each letter's shape, every dot of it as a square of size by size dots
//   (with draw_rect). Only the letters' own dots are drawn: what is between and behind them is
//   left as it was. The text does not wrap: it carries on to the right in one line, and any
//   part off the edge of the picture is left out.
// Parameters:
//   picture   the picture to draw into. Must not be NULL (not checked). Only its dots are
//             written.
//   x, y      where the top-left corner of the first letter goes: column x of row y. May be
//             off the picture.
//   text      the words, ending in a zero byte as C text does. Read only. Capitals, digits, a
//             full stop and a colon have shapes; small letters are drawn as capitals; anything
//             else (a space too) leaves a letter's width of gap. NULL draws nothing.
//   size      how many dots of the picture each dot of a letter becomes, 1 to 64: at size 4 a
//             letter is 20 across and 28 down, and the next starts 24 further along. A size
//             below 1 or above 64 draws nothing at all.
//   colour    put in exactly as given, so it can be in either byte order. Any value.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(text_draw)(const picture_t *picture, int x, int y, const char *text, int size, uint16_t colour) {
    if (text == NULL || size < 1 || size > 64) {
        return;
    }
    // One letter each time round; x moves on by a letter's step whether it had a shape or not.
    for (; *text != '\0'; text++, x += TEXT_STEP * size) {
        char letter = *text;
        if (letter >= 'a' && letter <= 'z') {
            letter = (char)(letter - 'a' + 'A');
        }
        // Find the letter's shape; if there isn't one, leave a gap.
        int shape = -1;
        for (int i = 0; LETTERS_WITH_SHAPES[i] != '\0'; i++) {
            if (LETTERS_WITH_SHAPES[i] == letter) {
                shape = i;
                break;
            }
        }
        if (shape < 0) {
            continue;
        }
        // Each dot of the shape that is on becomes a square of size by size dots. (0x10 is
        // the left-hand dot of a row; ">> column" slides it right to the column wanted.)
        for (int row = 0; row < TEXT_HEIGHT; row++) {
            for (int column = 0; column < TEXT_WIDTH; column++) {
                if (letter_shapes[shape][row] & (0x10 >> column)) {
                    draw_rect(picture, x + column * size, y + row * size, size, size, colour);
                }
            }
        }
    }
}
