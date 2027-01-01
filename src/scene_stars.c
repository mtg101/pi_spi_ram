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
// Each frame: every star moves; the list of what changed is made (stars_runs: rub out where
// each was, draw where it is, a run of one or two dots at a time, in order down the screen);
// and each run is sent once the glass's painting has gone past its row. If the sending has
// fallen behind the painting, that is safe too: it simply sends as fast as it can until it
// has caught up. What must never happen is sending a row as the painting crosses it.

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
#define COUNT 240
// Which packed picture the 3D stars fly behind.
#define PICTURE 0
// The lines the glass's painting goes through in one repaint: 480 that show and 4 of rest.
#define LINES 484

// The speeds a poke chooses between: how much nearer a frame (3D), and dots a frame for the
// far layer (2D; below zero is the other way).
static int8_t SCENE_DATA(stars, fly_speeds)[4] = {8, 3, 16, 32};
static int8_t SCENE_DATA(stars, drift_speeds)[4] = {1, 2, 3, -2};

// Which setup (true: 2D), the speed chosen, the random numbers' state, and the moment the
// painting was at the top in the repaint the last frame was sent in.
static bool SCENE_DATA(stars, flat) = false;
static int SCENE_DATA(stars, speed) = 0;
static uint32_t SCENE_DATA(stars, state) = 2027;
static uint64_t SCENE_DATA(stars, last_top) = 0;

// The room: the picture at one byte a dot (all zeros, black, for the 2D field), its colours
// in the wire's byte order and which of its numbers stars show through; the stars' colours;
// the stars; where each showed last frame and shows now; and the lists stars_runs needs.
static uint8_t SCENE_ROOM(stars, ground)[STAGE_ACROSS * STAGE_DOWN];
static uint16_t SCENE_ROOM(stars, ground_colours)[256];
static uint8_t SCENE_ROOM(stars, key);
static uint16_t SCENE_ROOM(stars, star_colours)[STARS_SHADES + 1];
static star_t SCENE_ROOM(stars, field)[COUNT];
static stars_spot_t SCENE_ROOM(stars, was)[COUNT];
static stars_spot_t SCENE_ROOM(stars, now)[COUNT];
static stars_run_t SCENE_ROOM(stars, runs)[4 * COUNT];
static stars_run_t SCENE_ROOM(stars, spare)[4 * COUNT];
static uint16_t SCENE_ROOM(stars, rows)[STAGE_DOWN + 1];
static uint16_t SCENE_ROOM(stars, row)[STAGE_ACROSS];

// Works out where every star shows now.
static void SCENE_CODE(stars, spot_all)(void) {
    for (int i = 0; i < COUNT; i++) {
        if (flat) {
            stars_spot_2d(&field[i], &now[i]);
        } else {
            stars_spot_3d(&field[i], STAGE_ACROSS, STAGE_DOWN, &now[i]);
        }
    }
}

// Sends one run: the picture's own dots, with the star's colour wherever the picture is
// see-through (if the run is a drawing one). Returns its bytes of dots.
static uint32_t SCENE_CODE(stars, send_run)(const stars_run_t *run) {
    uint16_t dots[4] = {0, 0, 0, 0};    // a star is two dots wide at most
    int count = run->count > 4 ? 4 : run->count;
    const uint8_t *under = ground + run->y * STAGE_ACROSS + run->x;
    for (int i = 0; i < count; i++) {
        dots[i] = run->shade != 0 && under[i] == key ? star_colours[run->shade] : ground_colours[under[i]];
    }
    screen_run(run->x, run->y, count, dots);
    return (uint32_t)count * 2;
}

void SCENE_CODE(stars, scene_stars_start)(void) {
    flat = scenes_setup() == 1;
    stars_colours(true, star_colours);

    if (flat) {
        // Black behind: the room is already all zeros, and so is colour 0.
        stars_scatter_2d(field, COUNT, STAGE_ACROSS, STAGE_DOWN, &state);
    } else {
        const packed_t *picture = &packed_pictures[PICTURE % packed_count];
        if (packed_unpack(picture->packed, picture->packed_size, ground, sizeof ground) != sizeof ground) {
            printf("stars: picture %s did not unpack\n", picture->name);    // the PC tests rule this out
        }
        for (int i = 0; i < 256; i++) {
            ground_colours[i] = draw_wire_colour(picture->colours[i]);
        }
        stars_scatter_3d(field, COUNT, &state);
    }
    key = ground[0];    // the picture's background: the colour of its top left dot

    // The first picture: the ground alone. The stars come with the first frame: "was" is all
    // zeros, which says no star is on the screen yet.
    const rect_t all = {0, 0, STAGE_ACROSS, STAGE_DOWN};
    screen_part_begin(all);
    for (int y = 0; y < STAGE_DOWN; y++) {
        packed_row(ground + y * STAGE_ACROSS, ground_colours, STAGE_ACROSS, row);
        screen_part_dots(row, STAGE_ACROSS);
    }
    screen_part_end();
}

// A poke from the tune: speed number "value" (and round again).
void SCENE_CODE(stars, scene_stars_poke)(uint8_t value) {
    speed = value % 4;
}

void SCENE_CODE(stars, scene_stars_frame)(void) {
    if (flat) {
        stars_drift(field, COUNT, drift_speeds[speed], STAGE_ACROSS);
    } else {
        stars_fly(field, COUNT, fly_speeds[speed], STAGE_ACROSS, STAGE_DOWN, &state);
    }
    spot_all();
    int n = stars_runs(was, now, COUNT, STAGE_ACROSS, STAGE_DOWN, runs, spare, rows);
    for (int i = 0; i < COUNT; i++) {
        was[i] = now[i];
    }

    // Which repaint to send in: the one going on now, unless the last frame already went in
    // it, in which case the next. So there is one frame for each repaint.
    uint32_t line_ns = screen_line_ns();
    uint64_t repaint_us = (uint64_t)line_ns * LINES / 1000;
    uint64_t top = screen_last_at_line(0);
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
    // With nothing low on the screen to wait for, wait for the painting to reach the bottom
    // anyway: else the next frame would be worked out early, and shown a repaint late.
    if (n == 0) {
        busy_wait_until(from_us_since_boot(top + repaint_us / 2));
    }
    scenes_sent((uint32_t)n, bytes, (uint32_t)(time_us_64() - start));
}
