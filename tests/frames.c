// Picture tests, part one: draws whole frames with src/draw.c on the PC and saves each one
// as a file. tools/picture_check.py then turns them into PNGs and compares them, dot for
// dot, with the expected pictures in tests/expected/.
//
//     frames <folder to write into>
//
// Each file is <name>.raw: the width and height (4 bytes each, low byte first), then every
// dot's 16-bit colour (low byte first), row after row from the top.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "draw.h"

// The real screen's size.
#define ACROSS 480
#define DOWN 320

static uint16_t dots[ACROSS * DOWN];
static picture_t picture = {dots, ACROSS, DOWN};

static void put_number(FILE *file, unsigned value, int bytes) {
    for (int i = 0; i < bytes; i++) {
        fputc((int)((value >> (8 * i)) & 0xFF), file);
    }
}

static int save(const char *folder, const char *name) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.raw", folder, name);
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        fprintf(stderr, "frames: could not write %s\n", path);
        return 1;
    }
    put_number(file, ACROSS, 4);
    put_number(file, DOWN, 4);
    for (int i = 0; i < ACROSS * DOWN; i++) {
        put_number(file, dots[i], 2);
    }
    fclose(file);
    printf("frames: wrote %s\n", path);
    return 0;
}

// Eight upright bars, like a TV test card: white, yellow, cyan, green, magenta, red, blue, black.
static void colour_bars(void) {
    static const uint8_t bars[8][3] = {
        {255, 255, 255}, {255, 255, 0}, {0, 255, 255}, {0, 255, 0},
        {255, 0, 255},   {255, 0, 0},   {0, 0, 255},   {0, 0, 0},
    };
    for (int i = 0; i < 8; i++) {
        draw_rect(&picture, i * ACROSS / 8, 0, ACROSS / 8, DOWN, draw_colour(bars[i][0], bars[i][1], bars[i][2]));
    }
}

// Rectangles in the middle, in each corner, and hanging off every edge.
static void rectangles(void) {
    draw_fill(&picture, draw_colour(0, 0, 64));
    draw_rect(&picture, 0, 0, 40, 40, draw_colour(255, 0, 0));                    // top-left corner
    draw_rect(&picture, ACROSS - 40, 0, 40, 40, draw_colour(0, 255, 0));          // top-right corner
    draw_rect(&picture, 0, DOWN - 40, 40, 40, draw_colour(0, 0, 255));            // bottom-left corner
    draw_rect(&picture, ACROSS - 40, DOWN - 40, 40, 40, draw_colour(255, 255, 0));  // bottom-right corner
    draw_rect(&picture, 200, -20, 80, 40, draw_colour(255, 0, 255));              // half off the top
    draw_rect(&picture, 200, DOWN - 20, 80, 40, draw_colour(0, 255, 255));        // half off the bottom
    draw_rect(&picture, -20, 140, 40, 40, draw_colour(255, 128, 0));              // half off the left
    draw_rect(&picture, ACROSS - 20, 140, 40, 40, draw_colour(128, 0, 255));      // half off the right
    draw_rect(&picture, 160, 100, 160, 120, draw_colour(255, 255, 255));          // a white block
    draw_rect(&picture, 180, 120, 120, 80, draw_colour(0, 0, 0));                 // a black one inside it
}

// A smooth ramp of each colour and of grey, to show how many steps 16-bit colour really has.
static void ramps(void) {
    for (int x = 0; x < ACROSS; x++) {
        uint8_t level = (uint8_t)(x * 255 / (ACROSS - 1));
        draw_rect(&picture, x, 0, 1, 80, draw_colour(level, 0, 0));
        draw_rect(&picture, x, 80, 1, 80, draw_colour(0, level, 0));
        draw_rect(&picture, x, 160, 1, 80, draw_colour(0, 0, level));
        draw_rect(&picture, x, 240, 1, 80, draw_colour(level, level, level));
    }
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: frames <folder to write into>\n");
        return 2;
    }
    int failed = 0;

    memset(dots, 0, sizeof dots);
    colour_bars();
    failed |= save(argv[1], "colour_bars");

    memset(dots, 0, sizeof dots);
    rectangles();
    failed |= save(argv[1], "rectangles");

    memset(dots, 0, sizeof dots);
    ramps();
    failed |= save(argv[1], "ramps");

    return failed;
}
