// mod_show: a PC program that opens a MOD tune with our own reader (src/mod.c) and prints
// what is inside: its samples, the order its patterns play in, and every row of one pattern
// the way a tracker shows it.
//
//     mod_show tune.mod            the tune's samples and order
//     mod_show tune.mod 2          the same, then pattern 2, row by row

#include <stdio.h>
#include <stdlib.h>

#include "mod.h"

// The biggest file read: far more than any 4-channel MOD.
#define MOST_BYTES (4 * 1024 * 1024)

// The periods of the Amiga's three octaves of notes, C-1 (the lowest) to B-3, for a sample
// with no fine tuning: what a tracker turns back into note names on the screen.
static const uint16_t periods[36] = {
    856, 808, 762, 720, 678, 640, 604, 570, 538, 508, 480, 453,
    428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226,
    214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113,
};
static const char *const names[12] = {"C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"};

// Writes a cell the way a tracker does: note, sample, effect. "C-2 03 C20", or dots.
static void show_cell(mod_cell_t cell) {
    char pitch[8] = "...";
    if (cell.period != 0) {
        snprintf(pitch, sizeof pitch, "%3d", cell.period % 1000);   // not a standard note: show the number
        for (int i = 0; i < 36; i++) {
            if (periods[i] == cell.period) {
                snprintf(pitch, sizeof pitch, "%s%d", names[i % 12], i / 12 + 1);
            }
        }
    }
    char sample[8] = "..";
    if (cell.sample != 0) {
        snprintf(sample, sizeof sample, "%02d", cell.sample % 100);
    }
    char effect[8] = "...";
    if (cell.effect != 0 || cell.effect_value != 0) {
        snprintf(effect, sizeof effect, "%X%02X", cell.effect, cell.effect_value);
    }
    printf(" | %s %s %s", pitch, sample, effect);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("use: mod_show tune.mod [pattern]\n");
        return 2;
    }
    FILE *file = fopen(argv[1], "rb");
    if (file == NULL) {
        printf("mod_show: can't open %s\n", argv[1]);
        return 1;
    }
    uint8_t *bytes = malloc(MOST_BYTES);
    if (bytes == NULL) {
        fclose(file);
        return 1;
    }
    size_t size = fread(bytes, 1, MOST_BYTES, file);
    fclose(file);

    mod_t mod;
    if (!mod_open(&mod, bytes, size)) {
        printf("mod_show: %s isn't a 4-channel MOD (or is cut short)\n", argv[1]);
        free(bytes);
        return 1;
    }

    printf("\"%s\": %u bytes, %d patterns, song of %d positions\n", mod.name, (unsigned)size, mod.patterns, mod.positions);
    printf("order:");
    for (int i = 0; i < mod.positions; i++) {
        printf(" %d", mod.order[i]);
    }
    printf("\n");
    for (int i = 0; i < MOD_SAMPLES; i++) {
        const mod_sample_t *sample = &mod.samples[i];
        if (sample->length == 0) {
            continue;
        }
        printf("sample %2d: %5u bytes, volume %2d, tuning %2d, ", i + 1, (unsigned)sample->length, sample->volume, sample->tuning);
        if (sample->loop_length != 0) {
            printf("loops from %u for %u", (unsigned)sample->loop_start, (unsigned)sample->loop_length);
        } else {
            printf("plays once");
        }
        printf("  \"%s\"\n", sample->name);
    }

    if (argc >= 3) {
        int pattern = atoi(argv[2]);
        printf("pattern %d:\n", pattern);
        for (int row = 0; row < MOD_ROWS; row++) {
            printf("%02d", row);
            for (int channel = 0; channel < MOD_CHANNELS; channel++) {
                show_cell(mod_cell_at(&mod, pattern, row, channel));
            }
            printf(" |\n");
        }
    }
    free(bytes);
    return 0;
}
