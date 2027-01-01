// scroller.h: a line of big letters sliding across the screen, riding a wave.
//
// Hardware-free. The "sine scroller" is the oldest fixture of a demo: a message crawls from
// right to left for ever, and instead of sitting on a straight line each upright slice of it
// is pushed up or down by a wave that travels along it, so the letters bend like a flag.
//
// It is worked out a column at a time. For every column of the screen, two things:
//
//   its MASK: which dots of the message fall in that column, as 64 bits, the top dot the
//             lowest bit (scroller_make_masks: the letters come from text.h, made bigger);
//   its TOP:  how far down the screen that column's slice starts (scroller_wave_tops: a resting
//             height plus the wave).
//
// Then any row of the screen can be made by asking each column "is row y inside your slice,
// and is that dot of it ink?" (scroller_draw_row). Nothing keeps a picture of the whole message.

#ifndef SCROLLER_H
#define SCROLLER_H

#include <stdint.h>

#include "text.h"

// The biggest size there is room for: each dot of a letter becomes size x size dots, and a
// column's 7 dots must fit in 64 bits.
#define SCROLLER_MOST_SIZE 9

// How many dots tall the letters are at a size, and how many columns the whole message is
// before it comes round again.
int scroller_letter_height(int size);
int scroller_message_width(const char *message, int size);

// Fills masks for "count" columns of the screen. Screen column x shows column scroll + x of
// the message, which goes round for ever: after its last letter comes its first.
void scroller_make_masks(const char *message, uint32_t scroll, int size, uint64_t *masks, int count);

// Fills tops for "count" columns: each is "rest" plus the wave. amplitude is how many dots
// the wave goes either way; turn is the wave's angle at column 0 (add to it every frame and
// the wave travels); along is how much the angle grows from one column to the next (65,536
// is a whole turn: 300 gives a wave about 218 columns long).
void scroller_wave_tops(int rest, int amplitude, uint16_t turn, uint16_t along, int16_t *tops, int count);

// Whole letters (not used by the scene now: Russell preferred letters that bend, which is
// scroller_wave_tops with a wave that stands still). Fills tops so that each letter keeps its shape and rides the wave as
// one piece. Every column of a letter gets the same top: the wave's height at the middle of
// that letter, wherever on the screen the letter is just now. With turn left alone the wave
// stands still on the screen like a track, and each letter goes over exactly the humps and
// dips the letter in front went over. scroll and size must be those given to
// scroller_make_masks, and message is needed for its length.
void scroller_wave_tops_by_letter(const char *message, uint32_t scroll, int size, int rest, int amplitude, uint16_t turn,
                           uint16_t along, int16_t *tops, int count);

// Lays the message over "count" dots of screen row y, which starts at column 0. Where a
// column's slice covers the row and that dot of it is ink, the dot takes the colour
// inks[how far down the letter it is]: so inks needs one colour for each dot of height
// (scroller_letter_height), and letters can be striped or shaded from top to bottom.
void scroller_draw_row(const uint64_t *masks, const int16_t *tops, int tall, const uint16_t *inks, int y, int count,
                  uint16_t *dots);

#endif
