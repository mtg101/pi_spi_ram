// mod_play: a PC program that plays a whole MOD tune, with our own player (src/player.c),
// into a sound file (.wav) to listen to.
//
//     mod_play tune.mod out.wav
//
// It plays the song once through (or for five minutes, if the song never comes to its end).

#include <stdio.h>
#include <stdlib.h>

#include "mod.h"
#include "player.h"
#include "tunes.h"

#define MOST_BYTES (4 * 1024 * 1024)

// How many numbers a second the sound file holds for each side: the rate proposed for the Pico.
#define RATE 22050
#define MOST_SECONDS 300
#define PIECE 441

// A number of 2 or 4 bytes, low byte first: the way round a .wav file wants them.
static void put(FILE *file, uint32_t number, int bytes) {
    for (int i = 0; i < bytes; i++) {
        fputc((int)((number >> (8 * i)) & 0xFF), file);
    }
}

// The heading of a .wav file: two channels (left and right), 16 bits each.
static void wav_heading(FILE *file, uint32_t pairs) {
    uint32_t bytes = pairs * 4;
    fputs("RIFF", file);
    put(file, 36 + bytes, 4);
    fputs("WAVEfmt ", file);
    put(file, 16, 4);         // the size of this part of the heading
    put(file, 1, 2);          // plain numbers, not squashed
    put(file, 2, 2);          // two channels
    put(file, RATE, 4);       // pairs a second
    put(file, RATE * 4, 4);   // bytes a second
    put(file, 4, 2);          // bytes for each moment
    put(file, 16, 2);         // bits in each number
    fputs("data", file);
    put(file, bytes, 4);
}

int main(int argc, char **argv) {
    if (argc < 3) {
        printf("use: mod_play tune.mod out.wav\n");
        return 2;
    }
    uint8_t *bytes = malloc(MOST_BYTES);
    if (bytes == NULL) {
        return 1;
    }
    FILE *file = fopen(argv[1], "rb");
    if (file == NULL) {
        printf("mod_play: can't open %s\n", argv[1]);
        free(bytes);
        return 1;
    }
    size_t size = fread(bytes, 1, MOST_BYTES, file);
    fclose(file);

    mod_t mod;
    if (!mod_open(&mod, bytes, size)) {
        printf("mod_play: %s isn't a 4-channel MOD (or is cut short)\n", argv[1]);
        free(bytes);
        return 1;
    }
    FILE *wav = fopen(argv[2], "wb");
    if (wav == NULL) {
        printf("mod_play: can't write %s\n", argv[2]);
        free(bytes);
        return 1;
    }

    // The heading needs the length, which isn't known until the tune has been played: so
    // write it once now to take up the room, and again at the end with the real number.
    wav_heading(wav, 0);
    static player_t player;
    player_start(&player, &mod, RATE);
    uint32_t pairs = 0, sum = TUNES_SUM_START;
    while (player.rounds == 0 && pairs < (uint32_t)RATE * MOST_SECONDS) {
        int16_t piece[2 * PIECE];
        player_make_sound(&player, piece, PIECE);
        sum = tunes_sum(sum, piece, 2 * PIECE);
        for (int i = 0; i < 2 * PIECE; i++) {
            put(wav, (uint16_t)piece[i], 2);
        }
        pairs += PIECE;
    }
    fseek(wav, 0, SEEK_SET);
    wav_heading(wav, pairs);
    fclose(wav);
    // The sum is a fingerprint of the sound: the Pico's demo_music prints the same one.
    printf("wrote %s: \"%s\", %u.%u seconds, sum %08lX\n", argv[2], mod.name, (unsigned)(pairs / RATE),
           (unsigned)(pairs % RATE * 10 / RATE), (unsigned long)sum);
    free(bytes);
    return 0;
}
