// pictures.c: whole test pictures, drawn with draw.c. See pictures.h.

#include "pictures.h"

#include "ram.h"
#include "text.h"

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

void __not_in_flash_func(pictures_backdrop)(const picture_t *picture, rect_t rect, bool wire) {
    rect = draw_rect_inside(picture, rect);
    for (int y = rect.y; y < rect.y + rect.down; y++) {
        int depth = y * 255 / (picture->height - 1);      // 0 at the top row, 255 at the bottom
        uint16_t colour = (y % 40 == 0) ? draw_colour(120, 140, 200)
                                        : draw_colour((uint8_t)(depth / 4), 0, (uint8_t)(48 + depth / 2));
        draw_rect(picture, rect.x, y, rect.across, 1, wire ? draw_wire_colour(colour) : colour);
    }
}

void __not_in_flash_func(pictures_balls)(const picture_t *picture) {
    rect_t all = {0, 0, picture->width, picture->height};
    pictures_backdrop(picture, all, false);
    draw_disc(picture, 80, 100, 20, draw_colour(255, 220, 0));
    draw_disc(picture, 200, 300, 20, draw_colour(255, 220, 0));
    draw_disc(picture, picture->width - 5, 400, 20, draw_colour(255, 220, 0));    // hanging off the right edge
}

void __not_in_flash_func(pictures_scroll_card)(const picture_t *picture, bool wire) {
    int across = picture->width, down = picture->height;
    uint16_t white = draw_colour(255, 255, 255);
    uint16_t orange = draw_colour(255, 128, 0);
    uint16_t yellow = draw_colour(255, 220, 0);
    uint16_t red = draw_colour(255, 0, 0);
    if (wire) {
        white = draw_wire_colour(white);
        orange = draw_wire_colour(orange);
        yellow = draw_wire_colour(yellow);
        red = draw_wire_colour(red);
    }
    rect_t all = {0, 0, across, down};
    pictures_backdrop(picture, all, wire);

    // Two stripes 8 dots wide, one from the top-left corner to the bottom-right, the other
    // from the top-right to the bottom-left, drawn a row at a time.
    for (int y = 0; y < down; y++) {
        int x = y * (across - 8) / (down - 1);
        draw_rect(picture, x, y, 8, 1, white);
        draw_rect(picture, across - 8 - x, y, 8, 1, orange);
    }
    draw_disc(picture, across / 2, 50, 24, yellow);
    draw_rect(picture, across / 2 - 24, down - 74, 48, 48, red);
}

void __not_in_flash_func(pictures_letters)(const picture_t *picture) {
    uint16_t white = draw_colour(255, 255, 255);
    draw_fill(picture, draw_colour(0, 0, 0));
    text_draw(picture, 20, 20, "ABCDEFGHIJKLM", 4, white);
    text_draw(picture, 20, 70, "NOPQRSTUVWXYZ", 4, white);
    text_draw(picture, 20, 120, "0123456789 .:", 4, white);
    text_draw(picture, 20, 190, "small letters come out as capitals", 2, draw_colour(255, 220, 0));
    text_draw(picture, 20, 230, "58.02 FRAMES A SECOND: NO TEARING", 2, draw_colour(0, 255, 0));
    text_draw(picture, 20, 270, "SIZE 1: THE QUICK BROWN FOX JUMPS OVER THE LAZY DOG 0123456789", 1, white);
}

void __not_in_flash_func(pictures_ground)(const picture_t *ring, int x, int across, int first_row, int how_many, bool wire) {
    if (first_row < 0 || ring->height <= 0) {
        return;
    }
    if (x < 0) {
        across += x;
        x = 0;
    }
    if (x + across > ring->width) {
        across = ring->width - x;
    }
    uint16_t blues[2] = {draw_colour(0, 0, 72), draw_colour(0, 28, 120)};
    uint16_t pale = draw_colour(120, 140, 200);
    if (wire) {
        blues[0] = draw_wire_colour(blues[0]);
        blues[1] = draw_wire_colour(blues[1]);
        pale = draw_wire_colour(pale);
    }
    for (int row = first_row; row < first_row + how_many; row++) {
        int y = row % ring->height;
        if (row % 200 < 4) {
            draw_rect(ring, x, y, across, 1, pale);
            continue;
        }
        // Along the row, one run of dots for each chessboard square it crosses.
        for (int left = x; left < x + across;) {
            int square = left / 40;
            int right = (square + 1) * 40;
            if (right > x + across) {
                right = x + across;
            }
            draw_rect(ring, left, y, right - left, 1, blues[(square + row / 40) & 1]);
            left = right;
        }
    }
}

void __not_in_flash_func(pictures_ground_card)(const picture_t *picture) {
    pictures_ground(picture, 0, picture->width, 0, picture->height, false);
    draw_disc(picture, picture->width / 2, picture->height / 3, 20, draw_colour(255, 220, 0));
}

void __not_in_flash_func(pictures_mono_card)(const bits_t *picture) {
    int width = picture->width, height = picture->height;
    bits_rect(picture, 0, 0, width, height, BITS_PAPER);

    // Rings: each rectangle flips everything inside it, so ink and paper take turns inwards.
    for (int inset = 0; inset < 120 && 2 * inset < width && 2 * inset < height; inset += 20) {
        bits_rect(picture, inset, inset, width - 2 * inset, height - 2 * inset, BITS_FLIP);
    }

    // In the middle: a chessboard of 20-dot squares above, thin stripes below.
    int left = 120, top = 120, across = width - 240, down = height - 240;
    bits_rect(picture, left, top, across, down, BITS_PAPER);
    for (int y = 0; y < down / 2; y += 20) {
        for (int x = (y / 20 % 2) * 20; x < across; x += 40) {
            bits_rect(picture, left + x, top + y, 20, 20, BITS_INK);
        }
    }
    for (int y = down / 2; y < down; y += 4) {
        bits_rect(picture, left, top + y, across, 2, BITS_INK);
    }
}
