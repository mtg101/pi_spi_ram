// pitch.c: the Amiga's notes, as periods. See pitch.h.

#include "pitch.h"

#include "ram.h"

// The 36 periods for a sample with no fine tuning: three octaves, C to B, a row here for
// each octave, lowest first. Each row is half the row above, rounded (an octave up is half
// the period).
static const uint16_t periods[PITCH_NOTES] = {
    856, 808, 762, 720, 678, 640, 604, 570, 538, 508, 480, 453,
    428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226,
    214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113,
};

// What to multiply a plain period by for each fine tuning: 2^(-tuning / 96) for tunings -8
// to 7 (pitch.h says why 96), times 65,536 so the sum can be done in whole numbers. So
// 65,536, the entry for tuning 0, means "times 1". tunings[0] is for tuning -8: a tuning's
// entry is tunings[tuning + 8].
static const uint32_t tunings[16] = {
    69433, 68933, 68438, 67945, 67456, 66971, 66489, 66011,
    65536, 65065, 64596, 64132, 63670, 63212, 62757, 62306,
};

// pitch_period_of_note: gives the period of a note for a sample with a given fine tuning.
//
// What it does: takes the note's plain period from the table above and multiplies it by the
//   tuning's ratio, rounding to the nearest whole number.
// Parameters:
//   note     0 (C-1, the lowest) to 35 (B-3, the highest). A note below 0 is taken as 0
//            and one above 35 as 35.
//   tuning   the sample's fine tuning, -8 to 7, in eighths of a semitone: above 0 is
//            sharper (a smaller period). Anything outside -8 to 7 is taken as 0.
// Returns: the period, from 107 (B-3 at tuning 7) to 907 (C-1 at tuning -8). With tuning 0 it
//   is exactly the note's entry in the table above.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
uint16_t __not_in_flash_func(pitch_period_of_note)(int note, int tuning) {
    if (note < 0) {
        note = 0;
    }
    if (note >= PITCH_NOTES) {
        note = PITCH_NOTES - 1;
    }
    if (tuning < -8 || tuning > 7) {
        tuning = 0;
    }
    // Times the ratio, then back down by 65,536 (">> 16" divides by 65,536). Adding half
    // of 65,536 first, 32,768, rounds to the nearest whole number, not always down.
    return (uint16_t)((periods[note] * tunings[tuning + 8] + 32768) >> 16);
}

// pitch_note_of_period: says which note a period is: the other way round from pitch_period_of_note.
//
// What it does: tries each note in turn, counting up from the lowest, and stops at the first
//   whose period (for this tuning, from pitch_period_of_note) is no bigger than the one given.
// Parameters:
//   period   the period to look up. Any value: it need not be exactly a note's (a slide
//            leaves the pitch between two notes). One between two notes gives the higher
//            note of the two; one bigger than C-1's (lower than any note) gives 0; one
//            smaller than B-3's (higher than any note), 0 included, gives 35.
//   tuning   the sample's fine tuning, -8 to 7, in eighths of a semitone. Anything else is
//            taken as 0.
// Returns: the note, 0 (C-1) to 35 (B-3).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
int __not_in_flash_func(pitch_note_of_period)(uint16_t period, int tuning) {
    for (int note = 0; note < PITCH_NOTES; note++) {
        if (pitch_period_of_note(note, tuning) <= period) {
            return note;
        }
    }
    return PITCH_NOTES - 1;
}

// pitch_tuned_period: gives a cell's period as a sample with a given fine tuning should play it.
//
// What it does: finds which plain note the period is (pitch_note_of_period, with tuning 0) and gives
//   that note's period for this tuning (pitch_period_of_note).
// Parameters:
//   period   the period as a pattern's cell holds it: one of the plain 36 (the table
//            above), or 0, which means "no note". One that is neither is first moved to the
//            next note above it in pitch (one higher than any note, to B-3, the highest).
//   tuning   the sample's fine tuning, -8 to 7, in eighths of a semitone. Anything else is
//            taken as 0 by pitch_period_of_note: a plain period then comes back as it was, and one
//            that is not plain comes back moved to a note.
// Returns: the period to play: 107 to 907, or period itself, unchanged, when tuning is 0 or
//   period is 0.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
uint16_t __not_in_flash_func(pitch_tuned_period)(uint16_t period, int tuning) {
    if (tuning == 0 || period == 0) {
        return period;
    }
    return pitch_period_of_note(pitch_note_of_period(period, 0), tuning);
}
