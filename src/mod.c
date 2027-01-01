// mod.c: reading a MOD file. What the format is, and why: mod.h.

#include "mod.h"

#include <string.h>

#include "ram.h"

// Where things sit in the file (see the table in mod.h).
#define NAME_BYTES 20
#define HEADINGS_AT 20
#define HEADING_BYTES 30
#define SAMPLE_NAME_BYTES 22
#define POSITIONS_AT 950
#define ORDER_AT 952
#define KIND_AT 1080
#define PATTERNS_AT 1084
#define CELL_BYTES 4
#define PATTERN_BYTES (MOD_ROWS * MOD_CHANNELS * CELL_BYTES)

// A two-byte number with its high byte first, the Amiga's way round.
static uint32_t __not_in_flash_func(two_bytes)(const uint8_t *at) {
    return ((uint32_t)at[0] << 8) | at[1];
}

// Copies a name out of the file. Names there are padded with zeros and have no zero on the
// end when full, so one is added; anything that isn't a plain letter becomes a space.
static void __not_in_flash_func(copy_name)(char *to, const uint8_t *from, int count) {
    int length = 0;
    for (int i = 0; i < count && from[i] != 0; i++) {
        to[i] = (from[i] >= 32 && from[i] < 127) ? (char)from[i] : ' ';
        length = i + 1;
    }
    to[length] = '\0';
}

// The four letters at byte 1080 for the kinds of MOD with 4 channels and 31 samples.
static bool __not_in_flash_func(known_kind)(const uint8_t *kind) {
    static const char *const kinds[] = {"M.K.", "M!K!", "FLT4", "4CHN"};
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
        if (memcmp(kind, kinds[i], 4) == 0) {
            return true;
        }
    }
    return false;
}

bool __not_in_flash_func(mod_open)(mod_t *mod, const uint8_t *bytes, size_t size) {
    memset(mod, 0, sizeof *mod);
    if (bytes == NULL || size < PATTERNS_AT || !known_kind(bytes + KIND_AT)) {
        return false;
    }

    copy_name(mod->name, bytes, NAME_BYTES);
    mod->positions = bytes[POSITIONS_AT];
    mod->order = bytes + ORDER_AT;
    if (mod->positions < 1 || mod->positions > MOD_ORDER) {
        return false;
    }

    // How many patterns: the highest number anywhere in the order, plus one. All 128
    // entries count, not just the ones the song plays: trackers save every pattern.
    int highest = 0;
    for (int i = 0; i < MOD_ORDER; i++) {
        if (mod->order[i] > highest) {
            highest = mod->order[i];
        }
    }
    if (highest >= 128) {
        return false;
    }
    mod->patterns = highest + 1;
    mod->cells = bytes + PATTERNS_AT;
    size_t sounds_at = PATTERNS_AT + (size_t)mod->patterns * PATTERN_BYTES;
    if (sounds_at > size) {
        return false;
    }

    // The samples' headings, and where each one's sound is: they follow the patterns, one
    // after another in the same order as the headings.
    size_t at = sounds_at;
    for (int i = 0; i < MOD_SAMPLES; i++) {
        const uint8_t *heading = bytes + HEADINGS_AT + i * HEADING_BYTES;
        mod_sample_t *sample = &mod->samples[i];
        copy_name(sample->name, heading, SAMPLE_NAME_BYTES);

        // Lengths are counted in pairs of bytes ("words"), so they are doubled.
        uint32_t length = two_bytes(heading + 22) * 2;
        uint32_t loop_start = two_bytes(heading + 26) * 2;
        uint32_t loop_length = two_bytes(heading + 28) * 2;

        // Tuning is 4 bits: 0 to 7 mean sharper by that much, 8 to 15 mean -8 to -1.
        int tuning = heading[24] & 0x0F;
        sample->tuning = (int8_t)(tuning < 8 ? tuning : tuning - 16);
        sample->volume = heading[25] > MOD_VOLUME ? MOD_VOLUME : heading[25];

        // A sample cut short by the end of the file is shortened to what is there.
        size_t left = size - at;
        if (length > left) {
            length = (uint32_t)left;
        }
        sample->sound = (const int8_t *)(bytes + at);
        sample->length = length;
        at += length;

        // A loop of one word (2 bytes) is how the file says "no loop". A loop that runs
        // past the end of the sound is cut to fit.
        if (loop_length <= 2 || loop_start >= length) {
            loop_start = 0;
            loop_length = 0;
        } else if (loop_start + loop_length > length) {
            loop_length = length - loop_start;
        }
        sample->loop_start = loop_start;
        sample->loop_length = loop_length;
    }
    return true;
}

mod_note_t __not_in_flash_func(mod_note)(const mod_t *mod, int pattern, int row, int channel) {
    mod_note_t note = {0, 0, 0, 0};
    if (pattern < 0 || pattern >= mod->patterns || row < 0 || row >= MOD_ROWS || channel < 0 ||
        channel >= MOD_CHANNELS) {
        return note;
    }
    const uint8_t *cell = mod->cells + (size_t)pattern * PATTERN_BYTES + (size_t)(row * MOD_CHANNELS + channel) * CELL_BYTES;

    // A cell is 4 bytes, 32 bits, packed like this (s = sample, p = period, e = effect,
    // v = the effect's value). The sample number was split in two when MODs grew from 15
    // samples to 31 and needed one more bit than there was room for in one place:
    //
    //     ssssPPPP pppppppp SSSSeeee vvvvvvvv      sample = ssssSSSS, period = PPPPpppppppp
    note.sample = (uint8_t)((cell[0] & 0xF0) | (cell[2] >> 4));
    note.period = (uint16_t)(((cell[0] & 0x0F) << 8) | cell[1]);
    note.effect = cell[2] & 0x0F;
    note.value = cell[3];
    return note;
}
