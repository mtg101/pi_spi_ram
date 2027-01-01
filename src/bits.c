// bits.c: pictures with one bit for every dot. See bits.h.

#include "bits.h"

#include "ram.h"

bool __not_in_flash_func(bits_get)(const bits_t *picture, int x, int y) {
    if (x < 0 || y < 0 || x >= picture->width || y >= picture->height) {
        return false;
    }
    int row_bytes = (picture->width + 7) / 8;
    return (picture->bits[y * row_bytes + x / 8] & (0x80 >> (x % 8))) != 0;
}

void __not_in_flash_func(bits_rect)(const bits_t *picture, int x, int y, int across, int down, bits_change_t change) {
    // Keep to the part that is on the picture.
    int left = x < 0 ? 0 : x, top = y < 0 ? 0 : y;
    int right = x + across > picture->width ? picture->width : x + across;
    int bottom = y + down > picture->height ? picture->height : y + down;
    int row_bytes = (picture->width + 7) / 8;

    for (int at_y = top; at_y < bottom; at_y++) {
        uint8_t *row = picture->bits + at_y * row_bytes;
        for (int at_x = left; at_x < right; at_x++) {
            uint8_t bit = (uint8_t)(0x80 >> (at_x % 8));
            if (change == BITS_INK) {
                row[at_x / 8] |= bit;
            } else if (change == BITS_PAPER) {
                row[at_x / 8] &= (uint8_t)~bit;
            } else {
                row[at_x / 8] ^= bit;
            }
        }
    }
}

void __not_in_flash_func(bits_row_to_colours)(const bits_t *picture, int x, int y, int count, uint16_t ink, uint16_t paper,
                                   uint16_t *dots) {
    for (int i = 0; i < count; i++) {
        dots[i] = bits_get(picture, x + i, y) ? ink : paper;
    }
}
