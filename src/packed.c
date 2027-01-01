// packed.c: unpacks the still pictures. See packed.h.

#include "packed.h"

#include <stdbool.h>
#include <string.h>

#include "ram.h"

// A length in the packed bytes starts as 4 bits, so 0 to 15. Fifteen means "and more": add the
// next byte, and if that byte was 255, the one after it too, and so on. Returns false if the
// packed bytes run out first.
static bool __not_in_flash_func(longer)(const uint8_t **in, const uint8_t *in_end, size_t *count) {
    if (*count != 15) {
        return true;
    }
    uint8_t more;
    do {
        if (*in == in_end) {
            return false;
        }
        more = *(*in)++;
        *count += more;
    } while (more == 255);
    return true;
}

size_t __not_in_flash_func(packed_unpack)(const uint8_t *packed, size_t packed_size, uint8_t *out, size_t room) {
    const uint8_t *in = packed, *in_end = packed + packed_size;
    uint8_t *to = out;
    const uint8_t *to_end = out + room;

    while (in < in_end) {
        // A piece starts with one byte holding two lengths, 4 bits each.
        uint8_t first = *in++;

        // The top 4 bits: how many new bytes follow. Copy them straight across.
        size_t count = first >> 4;
        if (!longer(&in, in_end, &count) || count > (size_t)(in_end - in) || count > (size_t)(to_end - to)) {
            return 0;
        }
        memcpy(to, in, count);
        in += count;
        to += count;
        if (in == in_end) {
            break;      // the last piece is new bytes only
        }

        // Then two bytes: how far back to copy from (low byte first).
        if (in_end - in < 2) {
            return 0;
        }
        size_t back = (size_t)in[0] | ((size_t)in[1] << 8);
        in += 2;
        if (back == 0 || back > (size_t)(to - out)) {
            return 0;   // from before the start of the picture: nonsense
        }

        // The bottom 4 bits: how many bytes to copy, less 4 (a copy is never shorter than 4).
        count = first & 15;
        if (!longer(&in, in_end, &count)) {
            return 0;
        }
        count += 4;
        if (count > (size_t)(to_end - to)) {
            return 0;
        }
        const uint8_t *from = to - back;
        if (back >= count) {
            memcpy(to, from, count);
            to += count;
        } else {
            // The copy runs into the bytes it is itself writing. That is allowed, and useful:
            // "go back 1 and copy 500" makes 500 of the same byte. It must go a byte at a time.
            while (count-- > 0) {
                *to++ = *from++;
            }
        }
    }
    return (size_t)(to - out);
}

void __not_in_flash_func(packed_colour_row)(const uint8_t *numbers, const uint16_t *colours, int count, uint16_t *dots) {
    for (int i = 0; i < count; i++) {
        dots[i] = colours[numbers[i]];
    }
}

void __not_in_flash_func(packed_colour_row_over)(const uint8_t *numbers, const uint16_t *colours, uint8_t key, int count,
                                          uint16_t *dots) {
    for (int i = 0; i < count; i++) {
        if (numbers[i] != key) {
            dots[i] = colours[numbers[i]];
        }
    }
}
