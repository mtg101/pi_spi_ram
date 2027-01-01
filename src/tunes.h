// tunes.h: the tunes kept in the program, and a way to check that two players made the same sound.
//
// Hardware-free. The Pico has no files, so tools/embed_tunes.py turns each MOD file in tunes/
// into a table of bytes at build time. They live in flash and are played straight from there.

#ifndef TUNES_H
#define TUNES_H

#include <stddef.h>
#include <stdint.h>

// One tune: its file's name (without ".mod"), and the file's bytes.
typedef struct {
    const char *name;
    const uint8_t *bytes;
    size_t size;
} tune_t;

// The tunes in the Pico's build, in the order of their names.
extern const tune_t tunes[];
extern const int tunes_count;

// A fingerprint of a stretch of sound: start with TUNES_SUM_START, then pass each piece of
// sound through this with the last answer. Two players that made exactly the same numbers get
// the same answer, and the smallest difference anywhere gives a different one. (It is the
// "FNV-1a" sum, over each number's low byte and then its high byte.)
#define TUNES_SUM_START 0x811C9DC5u
uint32_t tunes_sum(uint32_t sum, const int16_t *numbers, int count);

#endif
