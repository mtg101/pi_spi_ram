// sine.c: the height of a wave at an angle, from a table. See sine.h.

#include "sine.h"

#include "ram.h"

// A quarter of a wave: the sine of 0, 1/256 of a turn, 2/256... up to a quarter turn, each
// times 32,767: 64 steps and both ends, so 65 numbers. The second quarter of a wave is this
// one backwards, the third is this one upside down, and the fourth is both.
static const int16_t quarter_wave[65] = {
    0, 804, 1608, 2410, 3212, 4011, 4808, 5602, 6393, 7179,
    7962, 8739, 9512, 10278, 11039, 11793, 12539, 13279, 14010, 14732,
    15446, 16151, 16846, 17530, 18204, 18868, 19519, 20159, 20787, 21403,
    22005, 22594, 23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790,
    27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956, 30273, 30571,
    30852, 31113, 31356, 31580, 31785, 31971, 32137, 32285, 32412, 32521,
    32609, 32678, 32728, 32757, 32767,
};

// at_place: gives the wave's height at one of the table's 256 places round a turn.
//
// What it does: reads the height from the table of a quarter wave, going through it forwards
//   or backwards, and the right way up or upside down, for whichever quarter the place is in.
// Parameters:
//   place   how far round, in 256ths of a turn: 0 the start (height 0), 64 a quarter turn
//           (the top), 128 half way (0 again), 192 the bottom. Any value: only its low 8 bits
//           count, so 256 is the same as 0 and the places go round and round.
// Returns: the wave's height there, -32,767 to 32,767.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static int __not_in_flash_func(at_place)(unsigned place) {
    place &= 255;
    // The four quarters of the wave, each read from the one table: forwards, backwards,
    // forwards upside down, backwards upside down.
    if (place <= 64) {
        return quarter_wave[place];
    }
    if (place <= 128) {
        return quarter_wave[128 - place];
    }
    if (place <= 192) {
        return -quarter_wave[place - 128];
    }
    return -quarter_wave[256 - place];
}

// sine_at: gives the height of the wave (the sine) at an angle.
//
// What it does: looks the angle up in the table of a quarter wave, with the gaps between its
//   entries filled in: the answer is part-way along a straight line between the two nearest
//   entries.
// Parameters:
//   angle   how far round the turn, in 65,536ths of a whole turn: 0 is the start, 16,384
//           a quarter turn (the top of the wave), 32,768 half way, 49,152 the bottom. Every
//           value a uint16_t can hold is allowed: it is a 16-bit number, so adding to it
//           simply goes round and round.
// Returns: the height, from -32,767 to 32,767, which stands for -1 to 1.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Note: for a cosine, ask for the angle a quarter turn on: sine_at(angle + 16384).
int __not_in_flash_func(sine_at)(uint16_t angle) {
    // The top 8 bits pick a place in the table; the bottom 8 say how far on toward the
    // next place, in 256ths. The answer is that far along a straight line between the
    // table's two heights.
    unsigned place = angle >> 8;
    int part_256ths = angle & 255;
    int here = at_place(place), next = at_place(place + 1);
    return here + (next - here) * part_256ths / 256;
}
