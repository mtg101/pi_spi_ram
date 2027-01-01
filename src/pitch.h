// pitch.h: the Amiga's notes, as periods.
//
// Hardware-free: sums only, built on the PC too and tested there.
//
// A tracker has three octaves of notes, twelve to an octave: 36 notes, C-1 (the lowest) to
// B-3. Each has a period (voice.h says what a period is): C-1 is 856 and the numbers fall
// as the notes rise, to 113 for B-3. An octave up is half the period. These 36 numbers are
// what a MOD file's cells hold.
//
// Fine tuning. A sample may have been recorded a little sharp or flat, so each sample has
// a tuning from -8 to 7, in eighths of a semitone (a semitone is one note to the next).
// A tuned sample's notes use slightly different periods: for tuning 1, C-2 is 425, not 428.
// The Amiga's trackers kept a table of 36 periods for each of the 16 tunings. Here they are
// worked out from the plain 36 instead: period x 2^(-tuning / 96), rounded. (96 because
// there are 12 x 8 eighths of a semitone in an octave, and an octave is a halving.)
// The Amiga's tables were rounded by hand in places, so now and then ours is one away from
// theirs (C-3 at tuning 1: 212 here, 213 there): about a twelfth of a semitone.

#ifndef PITCH_H
#define PITCH_H

#include <stdint.h>

// Notes are numbered here from 0 (C-1, the lowest) to 35 (B-3, the highest), a semitone
// at a time. What each function's parameters mean and what comes back are in the comment
// above the function itself, in pitch.c.

#define PITCH_NOTES 36      // how many notes there are: three octaves of twelve
#define PITCH_LOWEST 856    // C-1's period: slides stop here on the way down...
#define PITCH_HIGHEST 113   // ...and at B-3's on the way up

// Returns the period of a note, 0 (C-1) to 35 (B-3), for a sample with this tuning (-8 to 7).
uint16_t pitch_period_of_note(int note, int tuning);

// Returns which note a period is, 0 to 35, for a sample with this tuning: the other way
// round from pitch_period_of_note.
int pitch_note_of_period(uint16_t period, int tuning);

// Returns a cell's period (always one of the plain 36) as a sample with this tuning should
// play it.
uint16_t pitch_tuned_period(uint16_t period, int tuning);

#endif
