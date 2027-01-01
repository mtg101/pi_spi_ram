// scene_stars.c: starfields, as a megademo scene (scenes.h, stars.h).
//
// The cheapest effect for a screen fed down a slow wire: only the stars change, a few hundred
// dots a frame out of 153,600. So it covers the whole screen at one frame for every repaint
// of the glass, which plasma can't. Two setups (cues from the tune: cues.h):
//
//   0  3D: flying through the stars, which pass BEHIND the Nullwave logo: a star is drawn
//      only where the picture is its background colour.
//   1  2D: three layers of stars sliding sideways over black, the near ones fastest.
//
// A poke from the tune changes the speed.
//
// Each frame: every star moves; the list of what changed is made (stars_list_changes: rub out where
// each was, draw where it is, a run of one or two dots at a time, in order down the screen);
// and each run is sent once the glass's painting has gone past its row. If the sending has
// fallen behind the painting, that is safe too: it simply sends as fast as it can until it
// has caught up. What must never happen is sending a row as the painting crosses it.
//
// Its room: the picture at one byte a dot (all zeros, black, for 2D) with its colours, the
//   stars, where each showed last frame and shows now, and the lists of runs.
// Pokes: the speed. 3D: 0 usual, 1 slow, 2 fast, 3 faster still. 2D: 0 usual, 1 and 2
//   faster, 3 backwards.
// The sums (stars.h): screen x = middle + x x 256 / distance, and the same for y.

#include <stdbool.h>
#include <stdio.h>

#include "pico/stdlib.h"

#include "draw.h"
#include "packed.h"
#include "scenes.h"
#include "screen.h"
#include "stage.h"
#include "stars.h"

// How many stars. Each costs up to four runs a frame, and a run costs 11 bytes on the wire
// on top of its dots.
#define STAR_COUNT 240
// Which packed picture the 3D stars fly behind.
#define BACKGROUND_PICTURE 0

// The speeds a poke chooses between: how much nearer a frame (3D), and dots a frame for the
// far layer (2D; below zero is the other way). Number 0 is the speed a scene starts at.
static int8_t SCENE_DATA(stars, fly_speeds)[4] = {8, 3, 16, 32};
static int8_t SCENE_DATA(stars, drift_speeds)[4] = {1, 2, 3, -2};

// Which setup (true: 2D), the speed chosen, the random numbers' state, and the moment the
// painting was at the top in the repaint the last frame was sent in.
static bool SCENE_DATA(stars, is_2d) = false;
static int SCENE_DATA(stars, speed) = 0;
static uint32_t SCENE_DATA(stars, random_state) = 2027;
static uint64_t SCENE_DATA(stars, last_top) = 0;

// The room: the picture at one byte a dot (all zeros, black, for the 2D field), its colours
// in the wire's byte order and which of its numbers stars show through; the stars' colours;
// the stars; where each showed last frame and shows now; and the lists stars_list_changes needs.
static uint8_t SCENE_ROOM(stars, background)[STAGE_ACROSS * STAGE_DOWN];
static uint16_t SCENE_ROOM(stars, background_colours)[256];
static uint8_t SCENE_ROOM(stars, see_through);
static uint16_t SCENE_ROOM(stars, star_colours)[STARS_SHADES + 1];
static star_t SCENE_ROOM(stars, field)[STAR_COUNT];
static stars_spot_t SCENE_ROOM(stars, old_spots)[STAR_COUNT];
static stars_spot_t SCENE_ROOM(stars, new_spots)[STAR_COUNT];
static stars_run_t SCENE_ROOM(stars, runs)[4 * STAR_COUNT];
static stars_run_t SCENE_ROOM(stars, sort_space)[4 * STAR_COUNT];
static uint16_t SCENE_ROOM(stars, runs_per_row)[STAGE_DOWN + 1];
static uint16_t SCENE_ROOM(stars, row_dots)[STAGE_ACROSS];

// Works out where every star shows now.
static void SCENE_CODE(stars, find_spots)(void) {
    for (int i = 0; i < STAR_COUNT; i++) {
        if (is_2d) {
            stars_project_2d(&field[i], &new_spots[i]);
        } else {
            stars_project_3d(&field[i], STAGE_ACROSS, STAGE_DOWN, &new_spots[i]);
        }
    }
}

// Sends one run: the picture's own dots, with the star's colour wherever the picture is
// see-through (if the run is a drawing one). Returns its bytes of dots.
static uint32_t SCENE_CODE(stars, send_run)(const stars_run_t *run) {
    uint16_t dots[4] = {0, 0, 0, 0};    // a star is two dots wide at most; room for 4 to be safe
    int count = run->count > 4 ? 4 : run->count;
    const uint8_t *under = background + run->y * STAGE_ACROSS + run->x;
    for (int i = 0; i < count; i++) {
        dots[i] = run->shade != 0 && under[i] == see_through ? star_colours[run->shade] : background_colours[under[i]];
    }
    screen_send_run(run->x, run->y, count, dots);
    return (uint32_t)count * 2;
}

void SCENE_CODE(stars, scene_stars_start)(void) {
    is_2d = scenes_setup_given() == 1;
    stars_make_colours(true, star_colours);

    if (is_2d) {
        // Black behind: the room is already all zeros, and so is colour 0.
        stars_scatter_2d(field, STAR_COUNT, STAGE_ACROSS, STAGE_DOWN, &random_state);
    } else {
        const packed_t *picture = &packed_pictures[BACKGROUND_PICTURE % packed_pictures_count];
        if (packed_unpack(picture->packed, picture->packed_size, background, sizeof background) != sizeof background) {
            printf("stars: picture %s did not unpack\n", picture->name);    // the PC tests rule this out
        }
        for (int i = 0; i < 256; i++) {
            background_colours[i] = draw_wire_colour(picture->colours[i]);
        }
        stars_scatter_3d(field, STAR_COUNT, &random_state);
    }
    see_through = background[0];    // the picture's background: the colour of its top left dot

    // The first picture: the background alone. The stars come with the first frame: old_spots is all
    // zeros, which says no star is on the screen yet.
    const rect_t all = {0, 0, STAGE_ACROSS, STAGE_DOWN};
    screen_part_begin(all);
    for (int y = 0; y < STAGE_DOWN; y++) {
        packed_colour_row(background + y * STAGE_ACROSS, background_colours, STAGE_ACROSS, row_dots);
        screen_part_dots(row_dots, STAGE_ACROSS);
    }
    screen_part_end();
}

// A poke from the tune: speed number "value" (and round again).
void SCENE_CODE(stars, scene_stars_poke)(uint8_t value) {
    speed = value % 4;
}

void SCENE_CODE(stars, scene_stars_frame)(void) {
    if (is_2d) {
        stars_move_2d(field, STAR_COUNT, drift_speeds[speed], STAGE_ACROSS);
    } else {
        stars_move_3d(field, STAR_COUNT, fly_speeds[speed], STAGE_ACROSS, STAGE_DOWN, &random_state);
    }
    find_spots();
    int n = stars_list_changes(old_spots, new_spots, STAR_COUNT, STAGE_ACROSS, STAGE_DOWN, runs, sort_space, runs_per_row);
    for (int i = 0; i < STAR_COUNT; i++) {
        old_spots[i] = new_spots[i];
    }

    // Which repaint to send in: the one going on now, unless the last frame already went in
    // it, in which case the next. So there is one frame for each repaint. "top" is the
    // moment the painting was (or will be) at line 0 in that repaint. It counts as the same
    // repaint as last time if it is less than half a repaint later: the Pico's idea of the
    // top shifts a little whenever it is corrected, so the two are never exactly equal.
    uint32_t line_ns = screen_ns_per_line();
    uint64_t repaint_us = (uint64_t)line_ns * SCREEN_LINES_PER_REPAINT / 1000;
    uint64_t top = screen_when_last_at_line(0);
    if (top < last_top + repaint_us / 2) {
        top += repaint_us;
    }
    last_top = top;

    // Each run, once the painting is two lines past its row (or at once, if it already is).
    uint64_t start = time_us_64();
    uint32_t bytes = 0;
    for (int i = 0; i < n; i++) {
        uint64_t clear_us = top + (uint64_t)(runs[i].y + 2) * line_ns / 1000;
        while (time_us_64() < clear_us) {
        }
        bytes += send_run(&runs[i]);
    }
    // Nothing changed, so nothing above waited for the painting. Wait until it is half way
    // down the glass anyway, so that one frame still takes one repaint.
    if (n == 0) {
        busy_wait_until(from_us_since_boot(top + repaint_us / 2));
    }
    scenes_count_sent((uint32_t)n, bytes, (uint32_t)(time_us_64() - start));
}
