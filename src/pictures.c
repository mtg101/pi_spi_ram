// pictures.c: whole test pictures, drawn with draw.c. See pictures.h.

#include "pictures.h"

#include "ram.h"

void __not_in_flash_func(pictures_colour_bars)(const picture_t *picture) {
    static const uint8_t bars[8][3] = {
        {255, 255, 255}, {255, 255, 0}, {0, 255, 255}, {0, 255, 0},
        {255, 0, 255},   {255, 0, 0},   {0, 0, 255},   {0, 0, 0},
    };
    int across = picture->width, down = picture->height;
    for (int i = 0; i < 8; i++) {
        draw_rect(picture, i * across / 8, 0, across / 8, down, draw_colour(bars[i][0], bars[i][1], bars[i][2]));
    }
}

void __not_in_flash_func(pictures_rectangles)(const picture_t *picture) {
    int across = picture->width, down = picture->height;
    draw_fill(picture, draw_colour(0, 0, 64));
    draw_rect(picture, 0, 0, 40, 40, draw_colour(255, 0, 0));                      // top-left corner
    draw_rect(picture, across - 40, 0, 40, 40, draw_colour(0, 255, 0));            // top-right corner
    draw_rect(picture, 0, down - 40, 40, 40, draw_colour(0, 0, 255));              // bottom-left corner
    draw_rect(picture, across - 40, down - 40, 40, 40, draw_colour(255, 255, 0));  // bottom-right corner
    draw_rect(picture, 200, -20, 80, 40, draw_colour(255, 0, 255));                // half off the top
    draw_rect(picture, 200, down - 20, 80, 40, draw_colour(0, 255, 255));          // half off the bottom
    draw_rect(picture, -20, 140, 40, 40, draw_colour(255, 128, 0));                // half off the left
    draw_rect(picture, across - 20, 140, 40, 40, draw_colour(128, 0, 255));        // half off the right
    draw_rect(picture, 160, 100, 160, 120, draw_colour(255, 255, 255));            // a white block
    draw_rect(picture, 180, 120, 120, 80, draw_colour(0, 0, 0));                   // a black one inside it
}

void __not_in_flash_func(pictures_ramps)(const picture_t *picture) {
    int across = picture->width;
    for (int x = 0; x < across; x++) {
        uint8_t level = (uint8_t)(x * 255 / (across - 1));
        draw_rect(picture, x, 0, 1, 80, draw_colour(level, 0, 0));
        draw_rect(picture, x, 80, 1, 80, draw_colour(0, level, 0));
        draw_rect(picture, x, 160, 1, 80, draw_colour(0, 0, level));
        draw_rect(picture, x, 240, 1, 80, draw_colour(level, level, level));
    }
}

void __not_in_flash_func(pictures_which_way)(const picture_t *picture) {
    int across = picture->width, down = picture->height;
    uint16_t white = draw_colour(255, 255, 255);
    uint16_t yellow = draw_colour(255, 255, 0);

    draw_fill(picture, draw_colour(0, 0, 0));

    // A white line, one dot thick, round the very edge: all four sides should show.
    draw_rect(picture, 0, 0, across, 1, white);
    draw_rect(picture, 0, down - 1, across, 1, white);
    draw_rect(picture, 0, 0, 1, down, white);
    draw_rect(picture, across - 1, 0, 1, down, white);

    // A red square just inside the top-left corner.
    draw_rect(picture, 10, 10, 40, 40, draw_colour(255, 0, 0));

    // A big letter F: an upright, a long bar at the top and a shorter one half way down.
    draw_rect(picture, 140, 60, 40, 200, yellow);
    draw_rect(picture, 140, 60, 140, 40, yellow);
    draw_rect(picture, 140, 140, 100, 40, yellow);

    // The finest detail: upright stripes one dot wide, then a chessboard of single dots.
    for (int x = 0; x < 100; x += 2) {
        draw_rect(picture, 340 + x, 60, 1, 90, white);
    }
    for (int y = 0; y < 90; y++) {
        for (int x = y % 2; x < 100; x += 2) {
            draw_rect(picture, 340 + x, 170 + y, 1, 1, white);
        }
    }
}
