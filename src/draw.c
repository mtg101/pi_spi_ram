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

void __not_in_flash_func(draw_dots_to_bytes)(const uint16_t *dots, int count, uint8_t *bytes) {
    for (int i = 0; i < count; i++) {
        bytes[2 * i] = (uint8_t)(dots[i] >> 8);
        bytes[2 * i + 1] = (uint8_t)(dots[i] & 0xFF);
    }
}

uint16_t __not_in_flash_func(draw_wire_colour)(uint16_t colour) {
    return (uint16_t)((colour << 8) | (colour >> 8));
}

void __not_in_flash_func(draw_disc)(const picture_t *picture, int centre_x, int centre_y, int radius, uint16_t colour) {
    if (radius < 0 || radius > 10000) {
        return;
    }
    // One row at a time, from the top of the disc to the bottom. "half" is how far the disc
    // reaches left and right of the centre on that row: the largest whole number whose square,
    // added to the square of the row's distance from the centre, still fits inside the radius
    // squared (Pythagoras). It only ever grows towards the middle row and shrinks after it.
    int half = 0;
    for (int dy = -radius; dy <= radius; dy++) {
        int room = radius * radius - dy * dy;
        while ((half + 1) * (half + 1) <= room) {
            half++;
        }
        while (half * half > room) {
            half--;
        }
        draw_rect(picture, centre_x - half, centre_y + dy, 2 * half + 1, 1, colour);
    }
}

rect_t __not_in_flash_func(draw_rect_around)(rect_t first, rect_t second) {
    if (first.across <= 0 || first.down <= 0) {
        return second;
    }
    if (second.across <= 0 || second.down <= 0) {
        return first;
    }
    int left = first.x < second.x ? first.x : second.x;
    int top = first.y < second.y ? first.y : second.y;
    int right = first.x + first.across > second.x + second.across ? first.x + first.across : second.x + second.across;
    int bottom = first.y + first.down > second.y + second.down ? first.y + first.down : second.y + second.down;
    rect_t around = {left, top, right - left, bottom - top};
    return around;
}

rect_t __not_in_flash_func(draw_rect_inside)(const picture_t *picture, rect_t rect) {
    int left = rect.x < 0 ? 0 : rect.x;
    int top = rect.y < 0 ? 0 : rect.y;
    int right = rect.x + rect.across > picture->width ? picture->width : rect.x + rect.across;
    int bottom = rect.y + rect.down > picture->height ? picture->height : rect.y + rect.down;
    rect_t inside = {left, top, right - left, bottom - top};
    if (inside.across <= 0 || inside.down <= 0) {
        rect_t nothing = {0, 0, 0, 0};
        return nothing;
    }
    return inside;
}
