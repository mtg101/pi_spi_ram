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

#ifndef PLASMA_H
#define PLASMA_H

#include <stdbool.h>
#include <stdint.h>

// The biggest plasma: the whole screen, upright.
#define PLASMA_ACROSS 320
#define PLASMA_DOWN 480
// The most the "across" wave is slid either way.
#define PLASMA_SWAY 16

// One frame's waves, as lists of heights.
typedef struct {
    uint8_t across[PLASMA_ACROSS + 2 * PLASMA_SWAY];
    uint8_t down[PLASMA_DOWN];
    uint8_t rising[PLASMA_ACROSS + PLASMA_DOWN];
    uint8_t falling[PLASMA_ACROSS + PLASMA_DOWN];
    int8_t sway[PLASMA_DOWN];
} plasma_t;

// Works out every wave for the moment "time" (a count of frames).
void plasma_make_waves(plasma_t *plasma, uint32_t time);

// Makes "count" dots of row y, starting at column x: each dot's number, looked up in a table
// of 256 colours. Nothing is made for a row or columns outside the biggest plasma.
void plasma_row(const plasma_t *plasma, int x, int y, int count, const uint16_t *colours, uint16_t *dots);

// The number of one dot: what plasma_row looks up. For the tests.
uint8_t plasma_at(const plasma_t *plasma, int x, int y);

// Fills a table of 256 colours that goes smoothly all the way round. scheme picks which:
//   0  the rainbow;   1  neon: pinks, purples and cyans;   2  fire: black through red to yellow.
// wire true: the colours' bytes are changed over, ready to send (draw_wire_colour), which is
// what a scene wants. false: ordinary colours, as the PC's picture tests want.
#define PLASMA_SCHEMES 3
void plasma_make_colours(int scheme, bool wire, uint16_t *colours);

// For a plasma seen through a round window: how far a circle of the given radius reaches to
// each side of its middle on a row "dy" rows above or below the middle. Less than 0 when the
// row misses the circle altogether.
int plasma_half_width(int radius, int dy);

#endif
