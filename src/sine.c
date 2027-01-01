// sine.c: the height of a wave at an angle, from a table. See sine.h.

#include "sine.h"

#include "ram.h"

// A quarter of a wave: the sine of 0, 1/256 of a turn, 2/256... up to a quarter turn, each
// times 32,767: 64 steps and both ends, so 65 numbers. The second quarter of a wave is this
// one backwards, the third is this one upside down, and the fourth is both.
static const int16_t quarter[65] = {
    0, 804, 1608, 2410, 3212, 4011, 4808, 5602, 6393, 7179,
    7962, 8739, 9512, 10278, 11039, 11793, 12539, 13279, 14010, 14732,
    15446, 16151, 16846, 17530, 18204, 18868, 19519, 20159, 20787, 21403,
    22005, 22594, 23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790,
    27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956, 30273, 30571,
    30852, 31113, 31356, 31580, 31785, 31971, 32137, 32285, 32412, 32521,
    32609, 32678, 32728, 32757, 32767,
};

// The wave's height at one of 256 places round the turn.
static int __not_in_flash_func(at_place)(unsigned place) {
    place &= 255;
    if (place <= 64) {
        return quarter[place];
    }
    if (place <= 128) {
        return quarter[128 - place];
    }
    if (place <= 192) {
        return -quarter[place - 128];
    }
    return -quarter[256 - place];
}

int __not_in_flash_func(sine_at)(uint16_t angle) {
    // The top 8 bits pick a place in the table; the bottom 8 say how far on toward the next.
    unsigned place = angle >> 8;
    int part = angle & 255;
    int here = at_place(place), next = at_place(place + 1);
    return here + (next - here) * part / 256;
}
