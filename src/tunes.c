// tunes.c: a fingerprint for a stretch of sound. See tunes.h.

#include "tunes.h"

#include "ram.h"

uint32_t __not_in_flash_func(tunes_sum)(uint32_t sum, const int16_t *numbers, int count) {
    for (int i = 0; i < count; i++) {
        uint16_t number = (uint16_t)numbers[i];
        sum = (sum ^ (number & 0xFF)) * 16777619u;
        sum = (sum ^ (number >> 8)) * 16777619u;
    }
    return sum;
}
