// text.h: block letters, drawn into a picture.
//
// Hardware-free. Our own small set of shapes: capital letters, digits, a full stop and a colon,
// each 5 dots wide and 7 tall. Small letters are drawn as capitals; anything else is a gap.
//
// Each function's parameters are explained above the function itself, in text.c.

#ifndef TEXT_H
#define TEXT_H

#include "draw.h"

// How many dots a letter is across and down at size 1, and how far along the next one starts
// (a letter's 5 dots and 1 of gap). At size n, all three are n times as big.
#define TEXT_WIDTH 5
#define TEXT_HEIGHT 7
#define TEXT_STEP 6

// Writes a line of text with its top-left corner at (x, y), each dot of a letter drawn as a
// square of size by size dots. It does not wrap, and any part off the picture is left out.
void text_draw(const picture_t *picture, int x, int y, const char *text, int size, uint16_t colour);

// Returns one upright slice of a letter, as 7 bits, for drawing a letter a column at a time.
uint8_t text_letter_column(char letter, int column);

#endif
