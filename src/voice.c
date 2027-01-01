// voice.c: one voice, playing one sample at one pitch. See voice.h.

#include "voice.h"

#include <stddef.h>

#include "ram.h"

uint32_t __not_in_flash_func(voice_step)(uint16_t period, uint32_t rate) {
    if (period == 0 || rate == 0) {
        return 0;
    }
    // (clock / period) / rate, times 65,536. Multiplying first keeps the fraction, and
    // needs 64 bits for a moment: the top line is about 232 thousand million.
    return (uint32_t)(((uint64_t)VOICE_CLOCK * VOICE_ONE) / ((uint64_t)period * rate));
}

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

void __not_in_flash_func(voice_pitch)(voice_t *voice, uint16_t period, uint32_t rate) {
    voice->step = voice_step(period, rate);
}

void __not_in_flash_func(voice_mix)(voice_t *voice, int32_t *out, int count) {
    const mod_sample_t *sample = voice->sample;
    if (sample == NULL) {
        return;
    }

    // Where this time through the sample ends: the end of the whole sound the first time,
    // the end of the loop after that.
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
        out[i] += sample->sound[voice->place / VOICE_ONE] * voice->volume;
        voice->place += voice->step;
    }
}
