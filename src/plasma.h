// plasma.h: plasma, the slow swirl of colour that every demo since 1990 has had.
//
// Hardware-free. Plasma gives every dot of the screen a number by adding up a few waves that
// run in different directions and drift at different speeds, then shows that number as a
// colour from a table of 256 that goes smoothly all the way round (colour 255 is next door
// to colour 0). Where waves meet they pile up or cancel, and as they drift the blobs of
// colour merge and part. The sum is kept to 8 bits and simply goes round past 255, and so
// do the colours: which is where the rings and bands come from.
//
// A sine for every wave at every dot would be far too slow: four waves over a whole screen is
// 600,000 sines a frame. The trick is that each of our waves depends on only one number:
//
//   across     on x alone: the same all the way down a column;
//   down       on y alone: the same all the way along a row;
//   rising     on x + y: the same along every line slanting one way;
//   falling    on x - y: the same along every line slanting the other.
//
// So each wave is worked out once a frame as a short list of heights (plasma_make_waves: about
// 2,900 sines in all), and a dot's number is three look-ups and three additions
// (plasma_row). A fifth small wave, sway, slides the "across" wave a little left or right
// from row to row, which bends the straight lines into curves.
//
// WHERE THE DETAIL IS. Below, each function has a line or two saying what it is for. What
// each parameter means and what comes back are in the comment above the function itself, in
// plasma.c.

#ifndef PLASMA_H
#define PLASMA_H

#include <stdbool.h>
#include <stdint.h>

// The biggest plasma, in dots: the whole screen, upright.
#define PLASMA_WIDTH 320
#define PLASMA_HEIGHT 480
// The most the "across" wave is slid either way, in dots.
#define PLASMA_SWAY 16

// One frame's waves, as lists of heights. Each height is kept as one byte so that adding
// them goes round past 255 by itself (plasma.c says why that works).
typedef struct {
    // The wave on x: one height for each column. A row reads 320 of them, starting up to
    // PLASMA_SWAY to the left or right of the list's middle, so the list is 320 + 2 x 16 long.
    uint8_t column_heights[PLASMA_WIDTH + 2 * PLASMA_SWAY];
    // The wave on y: one height for each row.
    uint8_t row_heights[PLASMA_HEIGHT];
    // The wave on x + y, which is 0 (top left) to 798 (bottom right): indexed by x + y.
    uint8_t rising_heights[PLASMA_WIDTH + PLASMA_HEIGHT];
    // The wave on x - y, which is -479 to 319. An index can't be below zero, so 479 is
    // added: indexed by x + 479 - y, 0 to 798.
    uint8_t falling_heights[PLASMA_WIDTH + PLASMA_HEIGHT];
    // For each row, how far its "across" wave is slid: -PLASMA_SWAY to PLASMA_SWAY dots.
    int8_t row_sway[PLASMA_HEIGHT];
} plasma_t;

// Works out every wave for one frame.
void plasma_make_waves(plasma_t *plasma, uint32_t frame_count);

// Makes a run of dots along one row of the plasma, as colours from a table of 256.
void plasma_row(const plasma_t *plasma, int x, int y, int count, const uint16_t *colours, uint16_t *dots);

// Returns the number of one dot: what plasma_row looks up. For the tests.
uint8_t plasma_at(const plasma_t *plasma, int x, int y);

// How many colour schemes plasma_make_colours has: 0 the rainbow; 1 neon (pinks, purples and
// cyans); 2 fire (black through red to yellow).
#define PLASMA_SCHEMES 3

// Fills a table of 256 colours that goes smoothly all the way round, in one of the schemes.
void plasma_make_colours(int scheme, bool wire, uint16_t *colours);

// For a plasma seen through a round window: returns how far a circle reaches to each side of
// its middle on a given row, or less than 0 when the row misses the circle altogether.
int plasma_half_width(int radius, int rows_from_middle);

#endif
