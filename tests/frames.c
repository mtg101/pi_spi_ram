// Picture tests, part one: draws the whole frames in src/pictures.c on the PC and saves each one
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
#include "packed.h"
#include "pictures.h"
#include "silhouette.h"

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

static int save_picture(const char *folder, const char *name, const picture_t *shown);

static int save(const char *folder, const char *name) {
    return save_picture(folder, name, &picture);
}

static int save_picture(const char *folder, const char *name, const picture_t *shown) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.raw", folder, name);
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        fprintf(stderr, "frames: could not write %s\n", path);
        return 1;
    }
    put_number(file, (unsigned)shown->width, 4);
    put_number(file, (unsigned)shown->height, 4);
    for (int i = 0; i < shown->width * shown->height; i++) {
        put_number(file, shown->dots[i], 2);
    }
    fclose(file);
    printf("frames: wrote %s\n", path);
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: frames <folder to write into>\n");
        return 2;
    }
    int failed = 0;

    memset(dots, 0, sizeof dots);
    pictures_colour_bars(&picture);
    failed |= save(argv[1], "colour_bars");

    memset(dots, 0, sizeof dots);
    pictures_rectangles(&picture);
    failed |= save(argv[1], "rectangles");

    memset(dots, 0, sizeof dots);
    pictures_ramps(&picture);
    failed |= save(argv[1], "ramps");

    memset(dots, 0, sizeof dots);
    pictures_which_way(&picture);
    failed |= save(argv[1], "which_way");

    memset(dots, 0, sizeof dots);
    pictures_letters(&picture);
    failed |= save(argv[1], "letters");

    // The screen upright, 320 across and 480 down: the same memory, the other way round.
    const picture_t upright = {dots, DOWN, ACROSS};
    memset(dots, 0, sizeof dots);
    pictures_balls(&upright);
    failed |= save_picture(argv[1], "balls", &upright);

    memset(dots, 0, sizeof dots);
    pictures_ground_card(&upright);
    failed |= save_picture(argv[1], "ground", &upright);

    memset(dots, 0, sizeof dots);
    pictures_scroll_card(&upright, false);
    failed |= save_picture(argv[1], "scroll_card", &upright);

    // A one-bit picture, turned into colours a row at a time the way a scene sends it.
    static uint8_t card_bits[BITS_BYTES(DOWN, ACROSS)];
    const bits_t card = {card_bits, DOWN, ACROSS};
    pictures_mono_card(&card);
    for (int y = 0; y < ACROSS; y++) {
        bits_row(&card, 0, y, DOWN, draw_colour(255, 220, 0), draw_colour(0, 0, 72), dots + y * DOWN);
    }
    failed |= save_picture(argv[1], "mono_card", &upright);

    // The silhouette film: its first frame, and the frame a third of the way round.
    memset(card_bits, 0, sizeof card_bits);
    silhouette_play(&card, 0);
    for (int shown = 0; shown < 2; shown++) {
        for (int y = 0; y < ACROSS; y++) {
            bits_row(&card, 0, y, DOWN, draw_colour(0, 0, 0), draw_colour(255, 140, 0), dots + y * DOWN);
        }
        failed |= save_picture(argv[1], shown == 0 ? "silhouette_first" : "silhouette_third", &upright);
        for (int step = 1; step <= SILHOUETTE_FRAMES / 3; step++) {
            silhouette_play(&card, step);
        }
    }

    // The packed still pictures: each unpacked, and turned into colours a row at a time.
    static uint8_t numbers[DOWN * ACROSS];
    for (int i = 0; i < packed_count; i++) {
        const packed_t *logo = &packed_pictures[i];
        if (packed_unpack(logo->packed, logo->packed_size, numbers, sizeof numbers) != sizeof numbers) {
            fprintf(stderr, "frames: picture %s did not unpack to a whole screen\n", logo->name);
            return 1;
        }
        for (int y = 0; y < ACROSS; y++) {
            packed_row(numbers + y * DOWN, logo->colours, DOWN, dots + y * DOWN);
        }
        char name[64];
        snprintf(name, sizeof name, "logo_%s", logo->name);
        failed |= save_picture(argv[1], name, &upright);
    }

    return failed;
}
