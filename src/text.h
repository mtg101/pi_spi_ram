// text.h: block letters, drawn into a picture.
//
// Hardware-free. Our own small set of shapes: capital letters, digits, a full stop and a colon,
// each 5 dots wide and 7 tall. Small letters are drawn as capitals; anything else is a gap.

#ifndef TEXT_H
#define TEXT_H

#include "draw.h"

// How many dots a letter is across and down at size 1, and how far along the next one starts.
#define TEXT_ACROSS 5
#define TEXT_DOWN 7
#define TEXT_STEP 6

// Writes the text with its top-left corner at (x, y). size is how many dots of the picture
// each dot of a letter becomes: at size 4 a letter is 20 across and 28 down. Any part off the
// edge of the picture is left out.
void text_draw(const picture_t *picture, int x, int y, const char *text, int size, uint16_t colour);

#endif
