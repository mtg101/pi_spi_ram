// voice.h: one voice, playing one sample at one pitch.
//
// Hardware-free: it turns a sample into a stream of numbers, so the same code is built on
// the PC (where the numbers go into a sound file) and tested there.
//
// A tracker tune is four of these voices added together, one for each channel.
//
// How one recording plays every note. A sample is a list of numbers: where the speaker cone
// should be at each moment. Hand them out quickly and the sound is high; slowly, and it is
// low. Twice as fast is one octave up. So a "note" is only a speed for walking through the
// sample.
//
// The Amiga's sound chip had a counter for each channel that counted down from a number
// called the PERIOD, and each time it reached zero the next byte of the sample went to the
// speaker. So a bigger period is a longer wait: a lower note. Tunes are written in periods
// (428 is the C in the middle), and the counter ticked 3,546,895 times a second, so:
//
//     bytes of the sample played each second = 3,546,895 / period        (428 gives 8,287)
//
// We don't have that chip. Our sound goes out at one fixed pace, the "rate" (22,050 numbers
// a second, say), so for each number sent the voice moves through its sample by
//
//     step = (3,546,895 / period) / rate        (428 at 22,050 gives 0.376 of a byte)
//
// That is hardly ever a whole number, so the voice keeps its place with a fraction, and
// each time hands out whichever byte its place has reached. (Nothing smoother: the Amiga
// did the same, and the slight roughness is part of the sound.)

#ifndef VOICE_H
#define VOICE_H

#include <stdbool.h>
#include <stdint.h>

#include "mod.h"

// How many times a second the Amiga's period counter ticked (on a European, "PAL" machine).
#define VOICE_CLOCK 3546895

// The place in a sample is kept as a whole number of bytes and a fraction in 65,536ths:
// "fixed point". So a place of 65,536 means byte 1 exactly, 98,304 means byte one and a
// half, and dividing a place by 65,536 (dropping the remainder) gives the byte it is in.
// Whole-number sums only, which is what a small processor is quick at.
//
// The fraction takes 16 bits. The whole part needs 17, because a sample can be as long as
// 131,070 bytes: together more than a 32-bit number holds, so a place is kept in 64 bits.
#define VOICE_ONE 65536

// One voice: what it is playing and how. Start it as all zeros (silent), then voice_start.
typedef struct {
    const mod_sample_t *sample;   // what is playing; NULL when silent
    uint64_t place;               // where in the sample, in 65,536ths of a byte
    uint32_t step;                // how far to move for each number sent out, the same way
    uint8_t volume;               // 0 to 64
    bool looping;                 // false on the first time through: see voice_start
} voice_t;

// How it is used: voice_start when a note is struck, voice_pitch whenever its pitch changes,
// set voice->volume directly, and voice_mix over and over to make the sound. What each
// parameter means and what comes back are in the comment above each function, in voice.c.

// Returns how far through a sample to move for each number sent out, in 65,536ths of a
// byte, for a note of this period at this output rate.
uint32_t voice_step(uint16_t period, uint32_t rate);

// Starts a sample from its beginning, at the sample's own volume. The pitch is left as it
// was. A NULL or empty sample silences the voice.
void voice_start(voice_t *voice, const mod_sample_t *sample);

// Sets the pitch, without starting the sample again (which is how a slide works).
void voice_pitch(voice_t *voice, uint16_t period, uint32_t rate);

// Plays on for count numbers, ADDING each to what is already in out (so four voices can be
// mixed into the same place).
void voice_mix(voice_t *voice, int32_t *out, int count);

#endif
