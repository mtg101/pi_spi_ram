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
//
// WHERE THE DETAIL IS. Below, each function has a line or two saying what it is for. What
// each parameter means and what comes back are in the comment above the function itself, in
// scroller.c.

#ifndef SCROLLER_H
#define SCROLLER_H

#include <stdint.h>

#include "text.h"

// The biggest size there is room for: each dot of a letter becomes size x size dots, and a
// column's 7 dots must fit in 64 bits (7 x 9 = 63).
#define SCROLLER_MOST_SIZE 9

// Returns how many dots tall the letters are at a size; and how many columns the whole
// message is before it comes round again.
int scroller_letter_height(int size);
int scroller_message_width(const char *message, int size);

// Fills in the mask of every column of the screen: which dots of the message are in it. The
// message goes round for ever: after its last letter comes its first.
void scroller_make_masks(const char *message, uint32_t scroll, int size, uint64_t *masks, int count);

// Fills in the top of every column of the screen: a resting row plus a wave, each column on
// its own, so the letters bend. Add to the wave's angle every frame and the wave travels;
// leave it alone and it stands still like a track the message flows along.
void scroller_wave_tops(int rest_row, int swing, uint16_t angle_now, uint16_t angle_per_column, int16_t *tops,
                        int count);

// The same, but every column of a letter gets the same top, so each letter keeps its shape
// and rides the wave as one piece. (Not used by the scene now: Russell preferred letters that
// bend, which is scroller_wave_tops with a wave that stands still.)
void scroller_wave_tops_by_letter(const char *message, uint32_t scroll, int size, int rest_row, int swing,
                                  uint16_t angle_now, uint16_t angle_per_column, int16_t *tops, int count);

// Lays the message over one row of the screen, using the masks and tops. Each dot of ink
// takes a colour that depends on how far down the letter it is, so letters can be striped or
// shaded from top to bottom.
void scroller_draw_row(const uint64_t *masks, const int16_t *tops, int letter_height, const uint16_t *inks, int y,
                       int count, uint16_t *dots);

#endif
