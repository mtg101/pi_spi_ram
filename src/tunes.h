// tunes.h: the tunes kept in the program, and a way to check that two players made the same sound.
//
// Hardware-free. The Pico has no files, so tools/embed_tunes.py turns each MOD file in tunes/
// into a table of bytes at build time. They live in flash and are played straight from there.

#ifndef TUNES_H
#define TUNES_H

#include <stddef.h>
#include <stdint.h>

// One tune: a MOD file, as mod_open wants it.
typedef struct {
    const char *name;       // its file's name, without ".mod"
    const uint8_t *bytes;   // the file's bytes, in flash
    size_t size;            // how many bytes
} tune_t;

// The tunes in the Pico's build, in the order of their names, and how many there are.
// (The table itself is written by tools/embed_tunes.py at build time, not in tunes.c.)
extern const tune_t tunes[];
extern const int tunes_count;

// A fingerprint of a stretch of sound: start with TUNES_SUM_START, then pass each piece of
// sound through tunes_sum with the last answer. Two players that made exactly the same
// numbers get the same answer, and any difference anywhere almost certainly gives a
// different one (there are only about four thousand million fingerprints, so two different
// sounds can share one, but it is very unlikely). It is the "FNV-1a" sum, over each
// number's low byte and then its high byte; the details are in tunes.c.
#define TUNES_SUM_START 0x811C9DC5u

// Returns the fingerprint so far, carried on through count more numbers of sound.
uint32_t tunes_sum(uint32_t sum, const int16_t *numbers, int count);

#endif
