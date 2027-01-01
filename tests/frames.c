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
#include "plasma.h"
#include "stars.h"
#include "scroller.h"
#include "silhouette.h"
#include "sprites.h"

// The real screen's size.
#define WIDTH 480
#define HEIGHT 320

static uint16_t dots[WIDTH * HEIGHT];
static picture_t picture = {dots, WIDTH, HEIGHT};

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
    const picture_t upright = {dots, HEIGHT, WIDTH};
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
    static uint8_t card_bits[BITS_BYTES(HEIGHT, WIDTH)];
    const bits_t card = {card_bits, HEIGHT, WIDTH};
    pictures_mono_card(&card);
    for (int y = 0; y < WIDTH; y++) {
        bits_row_to_colours(&card, 0, y, HEIGHT, draw_colour(255, 220, 0), draw_colour(0, 0, 72), dots + y * HEIGHT);
    }
    failed |= save_picture(argv[1], "mono_card", &upright);

    // The silhouette film: its first frame, and the frame a third of the way round.
    memset(card_bits, 0, sizeof card_bits);
    silhouette_apply_step(&card, 0);
    for (int shown = 0; shown < 2; shown++) {
        for (int y = 0; y < WIDTH; y++) {
            bits_row_to_colours(&card, 0, y, HEIGHT, draw_colour(0, 0, 0), draw_colour(255, 140, 0), dots + y * HEIGHT);
        }
        failed |= save_picture(argv[1], shown == 0 ? "silhouette_first" : "silhouette_third", &upright);
        for (int step = 1; step <= SILHOUETTE_FRAMES / 3; step++) {
            silhouette_apply_step(&card, step);
        }
    }

    // The packed still pictures: each unpacked, and turned into colours a row at a time.
    static uint8_t numbers[HEIGHT * WIDTH];
    for (int i = 0; i < packed_pictures_count; i++) {
        const packed_t *logo = &packed_pictures[i];
        if (packed_unpack(logo->packed, logo->packed_size, numbers, sizeof numbers) != sizeof numbers) {
            fprintf(stderr, "frames: picture %s did not unpack to a whole screen\n", logo->name);
            return 1;
        }
        for (int y = 0; y < WIDTH; y++) {
            packed_colour_row(numbers + y * HEIGHT, logo->colours, HEIGHT, dots + y * HEIGHT);
        }
        char name[64];
        snprintf(name, sizeof name, "logo_%s", logo->name);
        failed |= save_picture(argv[1], name, &upright);
    }

    // Sprites over a still picture, made a row at a time the way the sprites scene sends them:
    // gems following a leader over the city, and orbs in a ring over the sunset.
    static uint8_t sheet_numbers[16 * 32 * 32];
    for (int shown = 0; shown < 2 && packed_pictures_count >= 4 && packed_sprites_count >= 2; shown++) {
        const packed_t *ground = &packed_pictures[shown == 0 ? 3 : 2];
        const packed_t *packed_sheet = &packed_sprites[shown];
        if (packed_unpack(ground->packed, ground->packed_size, numbers, sizeof numbers) != sizeof numbers ||
            packed_unpack(packed_sheet->packed, packed_sheet->packed_size, sheet_numbers, sizeof sheet_numbers) == 0) {
            fprintf(stderr, "frames: the sprites' picture or sheet did not unpack\n");
            return 1;
        }
        const sprites_sheet_t sheet = {sheet_numbers, packed_sheet->colours, packed_sheet->height,
                                       packed_sheet->width / packed_sheet->height};
        const uint32_t time = 150;
        for (int y = 0; y < WIDTH; y++) {
            packed_colour_row(numbers + y * HEIGHT, ground->colours, HEIGHT, dots + y * HEIGHT);
            for (int i = 0; i < 12; i++) {
                int at_x, at_y;
                sprites_path_position(shown == 0 ? SPRITES_LEADER : SPRITES_RING, i, 12, time, HEIGHT, WIDTH, sheet.size,
                              &at_x, &at_y);
                sprites_draw_row(&sheet, (int)((time / 4 + (uint32_t)i) % (uint32_t)sheet.frames), at_x, at_y, y, 0, HEIGHT,
                            dots + y * HEIGHT);
            }
        }
        failed |= save_picture(argv[1], shown == 0 ? "sprites_leader" : "sprites_ring", &upright);
    }

    // The sine scroller over the sunset, as the scroller scene's first setup makes it.
    if (packed_pictures_count >= 3) {
        const packed_t *ground = &packed_pictures[2];
        if (packed_unpack(ground->packed, ground->packed_size, numbers, sizeof numbers) != sizeof numbers) {
            fprintf(stderr, "frames: the scroller's picture did not unpack\n");
            return 1;
        }
        static uint64_t masks[HEIGHT];
        static int16_t tops[HEIGHT];
        uint16_t inks[64] = {0};
        const int size = 6, tall = scroller_letter_height(size);
        for (int height = 0; height < tall; height++) {
            inks[height] = draw_colour((uint8_t)(120 + 135 * height / tall), (uint8_t)(255 - 195 * height / tall), 255);
        }
        scroller_make_masks("PI SPI RAM: A MEGADEMO", 40, size, masks, HEIGHT);
        scroller_wave_tops(376, 30, 9000, 200, tops, HEIGHT);
        for (int y = 0; y < WIDTH; y++) {
            packed_colour_row(numbers + y * HEIGHT, ground->colours, HEIGHT, dots + y * HEIGHT);
            scroller_draw_row(masks, tops, tall, inks, y, HEIGHT, dots + y * HEIGHT);
        }
        failed |= save_picture(argv[1], "scroller_wave", &upright);

        // The same message following the leader over the city: bending along a track that stands still.
        ground = &packed_pictures[packed_pictures_count >= 4 ? 3 : 2];
        if (packed_unpack(ground->packed, ground->packed_size, numbers, sizeof numbers) != sizeof numbers) {
            fprintf(stderr, "frames: the scroller's picture did not unpack\n");
            return 1;
        }
        scroller_wave_tops(296, 34, 0, 300, tops, HEIGHT);
        for (int y = 0; y < WIDTH; y++) {
            packed_colour_row(numbers + y * HEIGHT, ground->colours, HEIGHT, dots + y * HEIGHT);
            scroller_draw_row(masks, tops, tall, inks, y, HEIGHT, dots + y * HEIGHT);
        }
        failed |= save_picture(argv[1], "scroller_leader", &upright);
    }

    // Plasma over the whole screen, and through the round window in the Nullwave logo.
    static plasma_t waves;
    uint16_t plasma_table[256];
    plasma_make_waves(&waves, 100);
    plasma_make_colours(1, false, plasma_table);
    for (int y = 0; y < WIDTH; y++) {
        plasma_row(&waves, 0, y, HEIGHT, plasma_table, dots + y * HEIGHT);
    }
    failed |= save_picture(argv[1], "plasma_whole", &upright);
    if (packed_pictures_count >= 1) {
        const packed_t *ground = &packed_pictures[0];
        if (packed_unpack(ground->packed, ground->packed_size, numbers, sizeof numbers) != sizeof numbers) {
            fprintf(stderr, "frames: the plasma's picture did not unpack\n");
            return 1;
        }
        plasma_make_colours(0, false, plasma_table);
        for (int y = 0; y < WIDTH; y++) {
            packed_colour_row(numbers + y * HEIGHT, ground->colours, HEIGHT, dots + y * HEIGHT);
            int reach = plasma_half_width(92, y - 190);
            if (reach >= 0) {
                uint16_t *part = dots + y * HEIGHT + 160 - reach;
                plasma_row(&waves, 160 - reach, y, 2 * reach + 1, plasma_table, part);
                packed_colour_row_over(numbers + y * HEIGHT + 160 - reach, ground->colours, numbers[0], 2 * reach + 1, part);
            }
        }
        failed |= save_picture(argv[1], "plasma_window", &upright);

        // Stars flying at you behind the same logo, 100 frames in, as the stars scene's first
        // setup makes them: drawn only where the picture is its background colour.
        static star_t field[240];
        uint16_t star_table[STARS_SHADES + 1] = {0};
        uint32_t state = 2027;
        stars_make_colours(false, star_table);
        stars_scatter_3d(field, 240, &state);
        for (int frame = 0; frame < 100; frame++) {
            stars_move_3d(field, 240, 8, HEIGHT, WIDTH, &state);
        }
        for (int y = 0; y < WIDTH; y++) {
            packed_colour_row(numbers + y * HEIGHT, ground->colours, HEIGHT, dots + y * HEIGHT);
        }
        for (int i = 0; i < 240; i++) {
            stars_spot_t spot = {0, 0, 0, 0};
            stars_project_3d(&field[i], HEIGHT, WIDTH, &spot);
            for (int at = 0; at < spot.size * spot.size; at++) {
                int place = (spot.y + at / spot.size) * HEIGHT + spot.x + at % spot.size;
                if (numbers[place] == numbers[0]) {
                    dots[place] = star_table[spot.shade];
                }
            }
        }
        failed |= save_picture(argv[1], "stars_3d", &upright);

        // And the three layers that slide sideways, over black, after 50 frames.
        stars_scatter_2d(field, 240, HEIGHT, WIDTH, &state);
        for (int frame = 0; frame < 50; frame++) {
            stars_move_2d(field, 240, 1, HEIGHT);
        }
        for (int place = 0; place < HEIGHT * WIDTH; place++) {
            dots[place] = 0;
        }
        for (int i = 0; i < 240; i++) {
            stars_spot_t spot = {0, 0, 0, 0};
            stars_project_2d(&field[i], &spot);
            for (int at = 0; at < spot.size * spot.size; at++) {
                dots[(spot.y + at / spot.size) * HEIGHT + spot.x + at % spot.size] = star_table[spot.shade];
            }
        }
        failed |= save_picture(argv[1], "stars_2d", &upright);
    }

    return failed;
}
