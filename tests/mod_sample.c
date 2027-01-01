// mod_sample: a PC program that plays one sample from a MOD tune, with our own code
// (src/mod.c, src/voice.c), into a sound file (.wav) to listen to.
//
//     mod_sample tune.mod 1 out.wav
//
// It plays the sample as a scale: the eight notes from C up to the next C, each for 0.4 of
// a second. One recording, eight pitches: the whole trick of a tracker.

#include <stdio.h>
#include <stdlib.h>

#include "mod.h"
#include "voice.h"

#define MOST_BYTES (4 * 1024 * 1024)

// How many numbers a second the sound file holds: the rate proposed for the Pico.
#define RATE 22050
#define NOTE_NUMBERS (RATE * 4 / 10)

// The Amiga's periods for C, D, E, F, G, A, B and the next C (octave 2 into 3).
static const uint16_t scale[8] = {428, 381, 339, 320, 285, 254, 226, 214};

// A number of 2 or 4 bytes, low byte first: the way round a .wav file wants them.
static void put(FILE *file, uint32_t number, int bytes) {
    for (int i = 0; i < bytes; i++) {
        fputc((int)((number >> (8 * i)) & 0xFF), file);
    }
}

// The heading of a .wav file: it says what the numbers after it are (one channel, 16 bits
// each, so many a second), so that any player knows how to play them.
static void wav_heading(FILE *file, uint32_t numbers) {
    uint32_t bytes = numbers * 2;
    fputs("RIFF", file);
    put(file, 36 + bytes, 4);
    fputs("WAVEfmt ", file);
    put(file, 16, 4);         // the size of this part of the heading
    put(file, 1, 2);          // plain numbers, not squashed
    put(file, 1, 2);          // one channel
    put(file, RATE, 4);       // numbers a second
    put(file, RATE * 2, 4);   // bytes a second
    put(file, 2, 2);          // bytes for each moment
    put(file, 16, 2);         // bits in each number
    fputs("data", file);
    put(file, bytes, 4);
}

int main(int argc, char **argv) {
    if (argc < 4) {
        printf("use: mod_sample tune.mod sample-number out.wav\n");
        return 2;
    }
    FILE *file = fopen(argv[1], "rb");
    if (file == NULL) {
        printf("mod_sample: can't open %s\n", argv[1]);
        return 1;
    }
    uint8_t *bytes = malloc(MOST_BYTES);
    int32_t *mixed = calloc(NOTE_NUMBERS, sizeof *mixed);
    if (bytes == NULL || mixed == NULL) {
        fclose(file);
        free(mixed);
        free(bytes);
        return 1;
    }
    size_t size = fread(bytes, 1, MOST_BYTES, file);
    fclose(file);

    mod_t mod;
    int number = atoi(argv[2]);
    if (!mod_open(&mod, bytes, size) || number < 1 || number > MOD_SAMPLES || mod.samples[number - 1].length == 0) {
        printf("mod_sample: %s has no sample %s\n", argv[1], argv[2]);
        free(mixed);
        free(bytes);
        return 1;
    }

    FILE *wav = fopen(argv[3], "wb");
    if (wav == NULL) {
        printf("mod_sample: can't write %s\n", argv[3]);
        free(mixed);
        free(bytes);
        return 1;
    }
    wav_heading(wav, 8 * NOTE_NUMBERS);
    voice_t voice = {0};
    for (int note = 0; note < 8; note++) {
        for (int i = 0; i < NOTE_NUMBERS; i++) {
            mixed[i] = 0;
        }
        voice_start(&voice, &mod.samples[number - 1]);
        voice.volume = MOD_VOLUME;   // full volume, whatever the sample's own, to hear it well
        voice_pitch(&voice, scale[note], RATE);
        voice_mix(&voice, mixed, NOTE_NUMBERS);
        for (int i = 0; i < NOTE_NUMBERS; i++) {
            // One voice reaches 8,128 at most; times 4 fills the 16 bits a .wav number has.
            put(wav, (uint32_t)(mixed[i] * 4), 2);
        }
    }
    fclose(wav);
    printf("wrote %s: sample %d of \"%s\" as a scale, %d numbers a second\n", argv[3], number, mod.name, RATE);
    free(mixed);
    free(bytes);
    return 0;
}
