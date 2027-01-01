// voice.c: one voice, playing one sample at one pitch. See voice.h.

#include "voice.h"

#include <stddef.h>

#include "ram.h"

// voice_step: works out how fast a voice must walk through its sample to play a note.
//
// What it does: the sum (VOICE_CLOCK / period) / rate, times 65,536 (voice.h says where it
//   comes from). Nothing is changed: a sum only.
// Parameters:
//   period   the note, as the Amiga's period: 113 (high) to 856 (low) for the plain notes.
//            0 gives 0.
//   rate     how many numbers a second are sent out, for each side (22,050, say). 0 gives 0.
//            The answer fits its 32 bits as long as period x rate is 55 or more, which any
//            real note and rate are by a long way. Below that it is not checked: only the low
//            32 bits of the answer come back.
// Returns: the "step": how far through a sample to move for each number sent out, in
//   65,536ths of a byte (VOICE_ONE). 0 means stand still. Period 428 at 22,050 gives 24,630:
//   0.376 of a byte.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
uint32_t __not_in_flash_func(voice_step)(uint16_t period, uint32_t rate) {
    if (period == 0 || rate == 0) {
        return 0;
    }
    // (clock / period) / rate, times 65,536. Multiplying first keeps the fraction, and
    // needs 64 bits for a moment: the top line is about 232 thousand million. Any fraction
    // of a 65,536th left over is dropped.
    return (uint32_t)(((uint64_t)VOICE_CLOCK * VOICE_ONE) / ((uint64_t)period * rate));
}

// voice_start: starts a sample from its beginning.
//
// What it does: points the voice at the sample, puts its place back to the first byte and
//   sets its volume to the sample's own. A looping sample is played the Amiga's way: right
//   through to its end the first time, and only then round and round its loop. voice->looping
//   says which of the two it is doing, and starts here as false.
// Parameters:
//   voice    the voice to start. Must not be NULL (not checked).
//   sample   the sample to play. It is not copied, so it must stay where it is while the
//            voice plays. NULL, or a sample with no sound (length 0), silences the voice
//            and changes nothing else.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: the voice's sample, place, volume and looping set. The pitch (voice->step) is left
//   as it was: set it with voice_pitch.
void __not_in_flash_func(voice_start)(voice_t *voice, const mod_sample_t *sample) {
    if (sample == NULL || sample->length == 0) {
        voice->sample = NULL;
        return;
    }
    voice->sample = sample;
    voice->place = 0;
    voice->volume = sample->volume;
    voice->looping = false;
}

// voice_pitch: sets a voice's pitch without starting its sample again.
//
// What it does: works out the step for the note (voice_step) and puts it in voice->step. The
//   voice's place in its sample is not touched, which is how a slide works.
// Parameters:
//   voice    the voice to change. Must not be NULL (not checked).
//   period   the note, as the Amiga's period, exactly as for voice_step. 0 makes the voice
//            stand still: voice_mix then repeats the byte it has reached, a steady level,
//            which is not heard as sound.
//   rate     how many numbers a second are sent out, exactly as for voice_step. 0 makes the
//            voice stand still too.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: voice->step changed; nothing else.
void __not_in_flash_func(voice_pitch)(voice_t *voice, uint16_t period, uint32_t rate) {
    voice->step = voice_step(period, rate);
}

// voice_mix: plays a voice on, adding its sound into a mix.
//
// What it does: makes count numbers of sound. Each is the byte of the sample that the voice's
//   place has reached, -128 to 127, times the volume, 0 to 64: from -8,192 up to 8,128. So
//   four voices together run from -32,768 to 32,512, which just fits in 16 bits. A silent
//   voice (sample NULL) adds nothing. A sample that reaches its end and has no loop silences
//   the voice, and the rest of out is left alone.
// Parameters:
//   voice   the voice. Must not be NULL (not checked). Its place moves on by its step for
//           each number made.
//   out     where the sound goes: each number is ADDED to what is already there, so that
//           several voices can be mixed into the same place. It must hold count numbers (not
//           checked), already set to something (zeros, for the first voice).
//   count   how many numbers to make. 0 or less makes none.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: the voice started as all zeros or set by voice_start, and its step set by
//   voice_pitch. A sample's loop must lie inside its sound (not checked here).
// Leaves: the voice's place moved on; looping true once it has gone round; sample NULL if it
//   played out.
void __not_in_flash_func(voice_mix)(voice_t *voice, int32_t *out, int count) {
    const mod_sample_t *sample = voice->sample;
    if (sample == NULL) {
        return;
    }

    // Where this time through the sample ends: the end of the whole sound the first time,
    // the end of the loop after that. The sample's places are in bytes; times VOICE_ONE
    // puts them in 65,536ths of a byte, the same as voice->place, so they can be compared.
    uint64_t loop_start = (uint64_t)sample->loop_start * VOICE_ONE;
    uint64_t loop_length = (uint64_t)sample->loop_length * VOICE_ONE;
    uint64_t end = voice->looping ? loop_start + loop_length : (uint64_t)sample->length * VOICE_ONE;

    for (int i = 0; i < count; i++) {
        if (voice->place >= end) {
            if (loop_length == 0) {
                voice->sample = NULL;   // played out, and nothing to go round
                return;
            }
            // Back to the loop, keeping however far past the end the place had got, so the
            // pitch stays exact. (More than once round, if the loop is tiny and the note high.)
            voice->place = loop_start + (voice->place - end) % loop_length;
            voice->looping = true;
            end = loop_start + loop_length;
        }
        // Dividing the place by 65,536 drops its fraction: the byte the place is in.
        out[i] += sample->sound[voice->place / VOICE_ONE] * voice->volume;
        voice->place += voice->step;
    }
}
