// mod.h: reading a MOD file, the Amiga's tracker tune format.
//
// Hardware-free: nothing here touches the Pico, so the same code is built on the PC and
// tested there (tests/). This file only READS a tune: player.h plays it.
//
// What is in a MOD file. Two kinds of thing:
//
//   Samples: up to 31 short recorded sounds (a drum hit, one note of a bass). Each is a
//   run of numbers from -128 to 127, one byte each: how far the speaker cone is pushed out
//   or pulled in at each moment. Played faster, a sample sounds higher; slower, lower.
//   That is how one recording of one note plays a whole tune.
//
//   Patterns: the sheet music, as grids. A pattern is 64 rows of 4 cells, one cell for
//   each of the Amiga's 4 sound channels. A cell can say "start sample 3 at this pitch"
//   and give one effect (slide the pitch, set the volume, change the speed...). The player
//   steps down the rows, about 8 a second at the usual speed.
//
//   The song itself is a list of pattern numbers, the "order": play pattern 0, then 1,
//   then 1 again, then 2... A pattern used three times is stored once.
//
// How the file is laid out (every number over one byte has its high byte first):
//
//   bytes    0..19     the tune's name
//   bytes   20..949    31 sample headings of 30 bytes each (name, length, tuning, volume, loop)
//   byte   950         how many positions the song's order has (1 to 128)
//   byte   951         not used now
//   bytes  952..1079   the order: 128 pattern numbers
//   bytes 1080..1083   four letters that say which kind of MOD it is: "M.K." is the usual one
//   then               the patterns, 1,024 bytes each (64 rows x 4 cells x 4 bytes)
//   then               the samples' sounds, one after another
//
// The file does not say how many patterns it holds: it is the highest number anywhere in
// the 128 order entries, plus one.
//
// How it is used: mod_open once, to check the file and find where everything is; then
// mod_cell_at for each cell as the player reaches it. What each parameter means and what
// comes back are in the comment above each function, in mod.c.

#ifndef MOD_H
#define MOD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MOD_SAMPLES 31   // samples a MOD can hold, numbered 1 to 31 in the patterns
#define MOD_CHANNELS 4   // cells in a row: the Amiga had four sound channels
#define MOD_ROWS 64      // rows in a pattern
#define MOD_ORDER 128    // entries in the order list
#define MOD_VOLUME 64    // the loudest a volume can be: volumes run 0 to 64

// One sample: a recorded sound and how to play it.
typedef struct {
    char name[23];         // up to 22 letters (trackers let the composer write messages here)
    const int8_t *sound;   // the recording itself, still where it sits in the file: one byte
                           // for each number, -128 to 127
    uint32_t length;       // how many bytes of sound, up to 131,070; 0 means this sample slot
                           // is empty
    uint32_t loop_start;   // a sample can loop, to hold a note for as long as wanted: having
    uint32_t loop_length;  // played once, it goes round this part. Both are in bytes, the
                           // start counted from the sound's first byte. Length 0: no loop
    uint8_t volume;        // how loud unless a cell says otherwise, 0 to 64
    int8_t tuning;         // fine tuning, -8 to 7, in eighths of a semitone
} mod_sample_t;

// A whole tune, opened. Nothing is copied: it points into the file's bytes, which must
// stay where they are for as long as the tune is used (on the Pico they sit in flash).
typedef struct {
    char name[21];          // the tune's name: up to 20 letters, and a zero on the end
    int positions;          // how long the song is: how many entries of the order are played,
                            // 1 to 128
    const uint8_t *order;   // the pattern to play at each position: 128 bytes, in the file
    int patterns;           // how many patterns the file holds, 1 to 128
    const uint8_t *cells;   // the patterns, one after another, in the file: 1,024 bytes each
    mod_sample_t samples[MOD_SAMPLES];   // samples[0] is the one patterns call sample 1
} mod_t;

// What one cell of a pattern says.
typedef struct {
    uint8_t sample;    // which sample to start, 1 to 31; 0 means "none named here"
    uint16_t period;   // the pitch, the Amiga's way: how long to wait between one byte of the
                       // sample and the next, so a SMALLER number is a HIGHER note. 0: no note
    uint8_t effect;    // which effect, 0 to 15 (written as one hex digit, 0 to F)
    uint8_t effect_value;   // the effect's number, 0 to 255. Effect 0 with value 0: no effect
} mod_cell_t;

// Opens a MOD held in memory: checks it and fills in *mod. True if it could be opened; false
// if it isn't a 4-channel MOD or is damaged (the full list of reasons is in mod.c).
bool mod_open(mod_t *mod, const uint8_t *bytes, size_t size);

// Returns the cell at a pattern's row (0 to 63) and channel (0 to 3), or an empty cell if
// there is no such cell.
mod_cell_t mod_cell_at(const mod_t *mod, int pattern, int row, int channel);

#endif
