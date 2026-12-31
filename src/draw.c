// draw.c: drawing into a picture held in RAM. See draw.h.

#include "draw.h"

#include "ram.h"

uint16_t __not_in_flash_func(draw_colour)(uint8_t red, uint8_t green, uint8_t blue) {
    // Keep the top 5 bits of red, the top 6 of green and the top 5 of blue,
    // and pack them side by side: RRRRRGGG GGGBBBBB.
    return (uint16_t)(((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3));
}

void __not_in_flash_func(draw_fill)(const picture_t *picture, uint16_t colour) {
    draw_rect(picture, 0, 0, picture->width, picture->height, colour);
}

void __not_in_flash_func(draw_rect)(const picture_t *picture, int x, int y, int across, int down, uint16_t colour) {
    // Work out the edges, then pull each one in to the picture's own edges.
    // (Sums are done in a wider type so huge sizes can't overflow.)
    int64_t left = x;
    int64_t top = y;
    int64_t right = (int64_t)x + across;  // one past the last column
    int64_t bottom = (int64_t)y + down;   // one past the last row
    if (left < 0) left = 0;
    if (top < 0) top = 0;
    if (right > picture->width) right = picture->width;
    if (bottom > picture->height) bottom = picture->height;

    for (int64_t row = top; row < bottom; row++) {
        uint16_t *dot = picture->dots + row * picture->width + left;
        for (int64_t column = left; column < right; column++) {
            *dot++ = colour;
        }
    }
}

void __not_in_flash_func(draw_bytes)(const uint16_t *dots, int count, uint8_t *bytes) {
    for (int i = 0; i < count; i++) {
        bytes[2 * i] = (uint8_t)(dots[i] >> 8);
        bytes[2 * i + 1] = (uint8_t)(dots[i] & 0xFF);
    }
}

uint16_t __not_in_flash_func(draw_wire_colour)(uint16_t colour) {
    return (uint16_t)((colour << 8) | (colour >> 8));
}
