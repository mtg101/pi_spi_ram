// scroller.c: a line of big letters riding a wave. See scroller.h.

#include "scroller.h"

#include "ram.h"
#include "sine.h"

// A size that can be used: 1 to SCROLLER_MOST_SIZE.
static int __not_in_flash_func(sized)(int size) {
    if (size < 1) {
        return 1;
    }
    return size > SCROLLER_MOST_SIZE ? SCROLLER_MOST_SIZE : size;
}

int __not_in_flash_func(scroller_letter_height)(int size) {
    return TEXT_DOWN * sized(size);
}

int __not_in_flash_func(scroller_message_width)(const char *message, int size) {
    int letters = 0;
    while (message[letters] != '\0') {
        letters++;
    }
    return letters * TEXT_STEP * sized(size);
}

void __not_in_flash_func(scroller_make_masks)(const char *message, uint32_t scroll, int size, uint64_t *masks,
                                           int count) {
    size = sized(size);
    int length = scroller_message_width(message, size);
    if (length == 0) {
        for (int x = 0; x < count; x++) {
            masks[x] = 0;
        }
        return;
    }
    int step = TEXT_STEP * size;                    // columns from one letter to the next
    uint64_t block = (1ull << size) - 1;            // one dot of a letter, made "size" dots tall
    int at = (int)(scroll % (uint32_t)length);      // which column of the message
    int done_letter = -1, done_column = -1;         // the slice worked out last, to use again
    uint64_t mask = 0;
    for (int x = 0; x < count; x++) {
        int letter = at / step, column = (at % step) / size;
        if (letter != done_letter || column != done_column) {
            // A new slice of a letter: stretch its 7 dots to 7 x size.
            uint8_t dots = text_letter_column(message[letter], column);
            mask = 0;
            for (int row = 0; row < TEXT_DOWN; row++) {
                if (dots & (1u << row)) {
                    mask |= block << (row * size);
                }
            }
            done_letter = letter;
            done_column = column;
        }
        masks[x] = mask;
        if (++at == length) {
            at = 0;
        }
    }
}

void __not_in_flash_func(scroller_wave_tops)(int rest, int amplitude, uint16_t turn, uint16_t along, int16_t *tops,
                                        int count) {
    for (int x = 0; x < count; x++) {
        tops[x] = (int16_t)(rest + amplitude * sine_at((uint16_t)(turn + (uint32_t)x * along)) / 32767);
    }
}

void __not_in_flash_func(scroller_wave_tops_by_letter)(const char *message, uint32_t scroll, int size, int rest,
                                                int amplitude, uint16_t turn, uint16_t along, int16_t *tops,
                                                int count) {
    size = sized(size);
    int length = scroller_message_width(message, size);
    int step = TEXT_STEP * size;
    if (length == 0) {
        scroller_wave_tops(rest, amplitude, turn, along, tops, count);
        return;
    }
    // How far into its letter screen column 0 is. So that letter began this many columns off
    // the left edge of the screen.
    int into = (int)(scroll % (uint32_t)length) % step;
    int top = 0;
    for (int x = 0; x < count; x++, into++) {
        if (into == step) {
            into = 0;
        }
        if (x == 0 || into == 0) {
            // A new letter: where on the screen its middle is, and the wave's height there.
            // (The middle can be off the left edge: the angle simply goes round.)
            int middle = x - into + step / 2;
            top = rest + amplitude * sine_at((uint16_t)(turn + (uint32_t)middle * along)) / 32767;
        }
        tops[x] = (int16_t)top;
    }
}

void __not_in_flash_func(scroller_draw_row)(const uint64_t *masks, const int16_t *tops, int tall, const uint16_t *inks,
                                       int y, int count, uint16_t *dots) {
    for (int x = 0; x < count; x++) {
        // How far down this column's slice the row is. Above the slice that is below zero,
        // which as a number without a sign is huge: so one test covers "above" and "below".
        unsigned down = (unsigned)(y - tops[x]);
        if (down < (unsigned)tall && ((masks[x] >> down) & 1u)) {
            dots[x] = inks[down];
        }
    }
}
