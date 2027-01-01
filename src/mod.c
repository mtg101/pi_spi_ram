// mod.c: reading a MOD file. What the format is, and why: mod.h.

#include "mod.h"

#include <string.h>

#include "ram.h"

// Where things sit in the file (see the table in mod.h). A name ending _AT is a place,
// counted in bytes from the start of the file; one ending _BYTES is a length in bytes.
#define NAME_BYTES 20           // the tune's name, at the very start
#define HEADINGS_AT 20          // the first of the 31 sample headings
#define HEADING_BYTES 30        // one sample heading
#define SAMPLE_NAME_BYTES 22    // a sample's name, at the start of its heading
#define POSITIONS_AT 950        // one byte: how many positions the song's order has
#define ORDER_AT 952            // the order: 128 pattern numbers, one byte each
#define KIND_AT 1080            // four letters saying which kind of MOD this is
#define PATTERNS_AT 1084        // the first pattern; also the least a MOD file can be
#define CELL_BYTES 4            // one cell of a pattern
#define PATTERN_BYTES (MOD_ROWS * MOD_CHANNELS * CELL_BYTES)    // one pattern: 1,024

// Where things sit inside one sample heading, in bytes from the heading's start. The name
// comes first (SAMPLE_NAME_BYTES). The two-byte numbers are counted in pairs of bytes.
//   22, 23   the sound's length
//   24       the fine tuning, in its low 4 bits
//   25       the volume, 0 to 64
//   26, 27   where the loop starts
//   28, 29   how long the loop is

// two_bytes: reads a two-byte number, high byte first.
//
// What it does: joins bytes[0] and bytes[1] into one number, bytes[0] the high half. That is
//   the Amiga's way round; the Pico and the PC keep the low byte first, so it can't just be
//   read as a number.
// Parameters:
//   bytes   the two bytes, read only. It must point at 2 bytes at least, and not be NULL
//           (not checked).
// Returns: the number, 0 to 65,535.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static uint32_t __not_in_flash_func(two_bytes)(const uint8_t *bytes) {
    return ((uint32_t)bytes[0] << 8) | bytes[1];
}

// copy_name: copies a name out of the file as an ordinary C string.
//
// What it does: copies letters until the first zero, or until most_letters are copied, and
//   puts a zero on the end. Anything that isn't a plain printable letter (ASCII 32 to 126)
//   becomes a space.
// Parameters:
//   name_out       where the name goes (written). It must have room for most_letters + 1
//                  chars, and not be NULL (not checked).
//   file_name      the name as the file holds it (read only; not NULL: not checked): padded
//                  with zeros, and with no zero on the end when it is full length. At most
//                  most_letters bytes of it are read.
//   most_letters   how many bytes the file gives the name (20 for a tune's, 22 for a
//                  sample's). 0 or less gives an empty name.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static void __not_in_flash_func(copy_name)(char *name_out, const uint8_t *file_name, int most_letters) {
    int length = 0;
    for (int i = 0; i < most_letters && file_name[i] != 0; i++) {
        name_out[i] = (file_name[i] >= 32 && file_name[i] < 127) ? (char)file_name[i] : ' ';
        length = i + 1;
    }
    name_out[length] = '\0';
}

// known_kind: says whether a file's four letters mean a MOD the player can read.
//
// What it does: compares the four letters with the four that mean a MOD with 4 channels and
//   31 samples: "M.K." (the usual one), "M!K!", "FLT4", "4CHN".
// Parameters:
//   kind   the four letters at byte 1080 of a file (read only). It must point at 4 bytes at
//          least, and not be NULL (not checked); they need no zero on the end.
// Returns: true if the letters are one of the four, false if not.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static bool __not_in_flash_func(known_kind)(const uint8_t *kind) {
    static const char *const kinds[] = {"M.K.", "M!K!", "FLT4", "4CHN"};
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
        if (memcmp(kind, kinds[i], 4) == 0) {
            return true;
        }
    }
    return false;
}

// mod_open: opens a MOD held in memory.
//
// What it does: checks the file and fills in *mod: the tune's name, the song's order, where
//   the patterns are, and each sample's heading and sound. A file whose samples are cut short
//   by the end of the file (some are) is still opened, with those samples shortened to what
//   is there.
// Parameters:
//   mod     the tune to fill in (written; not NULL: not checked). It is wiped first.
//   bytes   the whole file (read only). Nothing is copied: *mod points into these bytes, so
//           they must stay where they are for as long as the tune is used (on the Pico, in
//           flash). NULL is allowed: the answer is false.
//   size    how many bytes the file is. Any number: one too small gives false.
// Returns: true if the file could be opened. False, and *mod must not be used, if:
//   - bytes is NULL, or the file is under 1,084 bytes (too short to reach its patterns);
//   - the four letters at byte 1080 are not one of the 4-channel kinds (known_kind);
//   - the song's length is not 1 to 128 positions;
//   - an entry in the order is 128 or more (patterns are numbered 0 to 127);
//   - the file ends before its patterns do.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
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
    int highest_pattern = 0;
    for (int i = 0; i < MOD_ORDER; i++) {
        if (mod->order[i] > highest_pattern) {
            highest_pattern = mod->order[i];
        }
    }
    if (highest_pattern >= 128) {
        return false;
    }
    mod->patterns = highest_pattern + 1;
    mod->cells = bytes + PATTERNS_AT;
    size_t sounds_at = PATTERNS_AT + (size_t)mod->patterns * PATTERN_BYTES;
    if (sounds_at > size) {
        return false;
    }

    // The samples' headings, and where each one's sound is: they follow the patterns, one
    // after another in the same order as the headings.
    size_t sound_at = sounds_at;   // where the next sample's sound starts, in bytes into the file
    for (int i = 0; i < MOD_SAMPLES; i++) {
        const uint8_t *heading = bytes + HEADINGS_AT + i * HEADING_BYTES;
        mod_sample_t *sample = &mod->samples[i];
        copy_name(sample->name, heading, SAMPLE_NAME_BYTES);

        // Lengths are counted in pairs of bytes ("words"), so they are doubled to give
        // bytes: at most 65,535 x 2 = 131,070. The 22, 26 and 28 (and 24 and 25 below) are
        // places inside the heading: the list is at the top of this file.
        uint32_t length = two_bytes(heading + 22) * 2;
        uint32_t loop_start = two_bytes(heading + 26) * 2;
        uint32_t loop_length = two_bytes(heading + 28) * 2;

        // Tuning is 4 bits: 0 to 7 mean sharper by that much, 8 to 15 mean -8 to -1. A
        // volume over 64 (a damaged file) is taken as 64.
        int tuning = heading[24] & 0x0F;
        sample->tuning = (int8_t)(tuning < 8 ? tuning : tuning - 16);
        sample->volume = heading[25] > MOD_VOLUME ? MOD_VOLUME : heading[25];

        // A sample cut short by the end of the file is shortened to what is there.
        size_t bytes_left = size - sound_at;
        if (length > bytes_left) {
            length = (uint32_t)bytes_left;
        }
        sample->sound = (const int8_t *)(bytes + sound_at);
        sample->length = length;
        sound_at += length;

        // A loop of one word (2 bytes) is how the file says "no loop", and a loop that
        // starts past the end of the sound is no loop either: both become start 0, length 0.
        // A loop that runs past the end of the sound is cut to fit.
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

// mod_cell_at: unpacks the cell at one row and channel of a pattern.
//
// What it does: finds the cell's four bytes in the file and unpacks them into the four fields
//   of a mod_cell_t. Changes nothing.
// Parameters:
//   mod       a tune opened by mod_open (read only; not NULL: not checked)
//   pattern   which pattern: 0 to mod->patterns - 1 (a pattern's number, as the order holds
//             it: not a position in the song)
//   row       which row of it: 0 to 63, counting from the top
//   channel   which of the row's four cells: 0 to 3
// Returns: the cell: its sample (0 for none; a MOD's samples are 1 to 31, but the cell has room
//   for up to 255), its period (0 for no note, at most 4,095), its effect (0 to 15) and the
//   effect's value (0 to 255). Asked for a cell that isn't there (pattern, row or channel out
//   of range), it gives an empty cell: no sample, no note, no effect (all four fields 0).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
mod_cell_t __not_in_flash_func(mod_cell_at)(const mod_t *mod, int pattern, int row, int channel) {
    mod_cell_t cell = {0, 0, 0, 0};
    if (pattern < 0 || pattern >= mod->patterns || row < 0 || row >= MOD_ROWS || channel < 0 ||
        channel >= MOD_CHANNELS) {
        return cell;
    }
    // Cells sit one after another: all of pattern 0, then pattern 1...; within a pattern,
    // row by row; within a row, channel by channel.
    const uint8_t *cell_bytes = mod->cells + (size_t)pattern * PATTERN_BYTES + (size_t)(row * MOD_CHANNELS + channel) * CELL_BYTES;

    // A cell is 4 bytes, 32 bits, packed like this (s = sample, p = period, e = effect,
    // v = the effect's value). The sample number was split in two when MODs grew from 15
    // samples to 31 and needed one more bit than there was room for in one place:
    //
    //     ssssPPPP pppppppp SSSSeeee vvvvvvvv      sample = ssssSSSS, period = PPPPpppppppp
    cell.sample = (uint8_t)((cell_bytes[0] & 0xF0) | (cell_bytes[2] >> 4));
    cell.period = (uint16_t)(((cell_bytes[0] & 0x0F) << 8) | cell_bytes[1]);
    cell.effect = cell_bytes[2] & 0x0F;
    cell.effect_value = cell_bytes[3];
    return cell;
}
