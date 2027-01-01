// sprites.c: sprites and their paths. See sprites.h.

#include "sprites.h"

#include "ram.h"
#include "sine.h"

void __not_in_flash_func(sprites_draw_row)(const sprites_sheet_t *sheet, int frame, int at_x, int at_y, int row,
                                      int from_x, int count, uint16_t *dots) {
    int v = row - at_y;     // which row of the sprite this is
    if (v < 0 || v >= sheet->size || frame < 0 || frame >= sheet->frames) {
        return;
    }
    // The columns where the sprite and the run of dots overlap.
    int left = at_x > from_x ? at_x : from_x;
    int right = at_x + sheet->size < from_x + count ? at_x + sheet->size : from_x + count;
    const uint8_t *numbers = sheet->numbers + v * sheet->size * sheet->frames + frame * sheet->size;
    for (int x = left; x < right; x++) {
        uint8_t number = numbers[x - at_x];
        if (number != 0) {
            dots[x - from_x] = sheet->colours[number];
        }
    }
}

// A cosine is a sine a quarter turn on.
static int __not_in_flash_func(cosine)(uint16_t angle) {
    return sine_at((uint16_t)(angle + 16384));
}

void __not_in_flash_func(sprites_path_position)(int path, int index, int count, uint32_t time, int across, int down,
                                        int size, int *x, int *y) {
    // How far the top left corner can go, and the middle of that.
    int room_x = across - size, room_y = down - size;
    int middle_x = room_x / 2, middle_y = room_y / 2;

    if (path == SPRITES_RING) {
        // Each sprite has its own place round the ring; the whole ring turns with time.
        uint16_t angle = (uint16_t)(time * 300u + (uint32_t)index * 65536u / (uint32_t)(count > 0 ? count : 1));
        int reach = middle_x < middle_y ? middle_x : middle_y;
        // The ring's size: between a half and the whole of what fits.
        int radius = reach * 3 / 4 + reach / 4 * sine_at((uint16_t)(time * 500u)) / 32767;
        *x = middle_x + radius * cosine(angle) / 32767;
        *y = middle_y + radius * sine_at(angle) / 32767;
    } else if (path == SPRITES_SNAKE) {
        // Spread evenly along a track that is the stage and one sprite more, so a sprite is
        // wholly off one edge before it comes on at the other.
        int track = across + size;
        int along = (int)(((uint32_t)index * (uint32_t)track / (uint32_t)(count > 0 ? count : 1) + time * 2u)
                          % (uint32_t)track);
        *x = along - size;
        *y = middle_y + (middle_y / 2) * sine_at((uint16_t)((uint32_t)along * 150u + time * 200u)) / 32767;
    } else {
        // Follow the leader: everyone is on the leader's path, at an earlier moment.
        uint32_t moment = time - (uint32_t)index * SPRITES_LEADER_GAP;
        *x = middle_x + middle_x * sine_at((uint16_t)(moment * 180u)) / 32767;
        *y = middle_y + middle_y * sine_at((uint16_t)(moment * 270u)) / 32767;
    }
}
