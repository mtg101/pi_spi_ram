// tunes.c: a fingerprint for a stretch of sound. See tunes.h.

#include "tunes.h"

#include "ram.h"

// tunes_sum: carries a fingerprint of some sound on through one more piece of it.
//
// What it does: mixes each number of the piece into the sum. The sum is "FNV-1a", a
//   well-known quick one: for each byte, mix the byte into the sum (^ is "exclusive or": it
//   flips the sum's bits where the byte has a 1), then multiply by 16,777,619, the number this
//   sum always uses, which stirs the bits about. What spills past 32 bits is simply lost. Each
//   number goes in as two bytes, the low one first, so the answer is the same on the Pico and
//   the PC.
// Parameters:
//   sum       the fingerprint so far: TUNES_SUM_START for the first piece, then whatever
//             this returned for the piece before. Any value.
//   numbers   the piece of sound: 16-bit numbers, as player_make_sound writes them. count of
//             them, read only. Must not be NULL when count is 1 or more (not checked).
//   count     how many numbers (not pairs: a piece of 441 pairs is 882). 0 or less reads
//             nothing, and sum comes back unchanged.
// Returns: the new fingerprint: any 32-bit number. Cutting the same sound into different
//   pieces makes no difference to the final answer.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
uint32_t __not_in_flash_func(tunes_sum)(uint32_t sum, const int16_t *numbers, int count) {
    for (int i = 0; i < count; i++) {
        uint16_t number = (uint16_t)numbers[i];
        sum = (sum ^ (number & 0xFF)) * 16777619u;
        sum = (sum ^ (number >> 8)) * 16777619u;
    }
    return sum;
}
