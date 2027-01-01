// pitch.c: the Amiga's notes, as periods. See pitch.h.

#include "pitch.h"

#include "ram.h"

// The 36 periods for a sample with no fine tuning: three octaves, C to B.
static const uint16_t periods[PITCH_NOTES] = {
    856, 808, 762, 720, 678, 640, 604, 570, 538, 508, 480, 453,
    428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226,
    214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113,
};

// 2^(-tuning / 96) for tunings -8 to 7, times 65,536 so the sum can be done in whole numbers.
static const uint32_t tunings[16] = {
    69433, 68933, 68438, 67945, 67456, 66971, 66489, 66011,
    65536, 65065, 64596, 64132, 63670, 63212, 62757, 62306,
};

uint16_t __not_in_flash_func(pitch_of_note)(int note, int tuning) {
    if (note < 0) {
        note = 0;
    }
    if (note >= PITCH_NOTES) {
        note = PITCH_NOTES - 1;
    }
    if (tuning < -8 || tuning > 7) {
        tuning = 0;
    }
    // Times the ratio, then back down by 65,536; adding half first rounds to the nearest.
    return (uint16_t)((periods[note] * tunings[tuning + 8] + 32768) >> 16);
}

int __not_in_flash_func(pitch_note)(uint16_t period, int tuning) {
    for (int note = 0; note < PITCH_NOTES; note++) {
        if (pitch_of_note(note, tuning) <= period) {
            return note;
        }
    }
    return PITCH_NOTES - 1;
}

uint16_t __not_in_flash_func(pitch_tuned)(uint16_t period, int tuning) {
    if (tuning == 0 || period == 0) {
        return period;
    }
    return pitch_of_note(pitch_note(period, 0), tuning);
}
