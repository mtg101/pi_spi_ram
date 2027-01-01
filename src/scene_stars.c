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
// Each frame: every star moves; the list of what changed is made (stars_list_changes: rub
// out where each was, draw where it is, a run of one or two dots at a time, in order down the
// screen); and each run is sent once the glass's painting has gone past its row. If the
// sending has fallen behind the painting, that is safe too: it simply sends as fast as it can
// until it has caught up. What must never happen is sending a row as the painting crosses it.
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
// Which packed picture the 3D stars fly behind: its place in packed_pictures, from 0.
#define BACKGROUND_PICTURE 0

// The speeds a poke chooses between. fly_speeds, for 3D: how much nearer every star comes
// each frame, in the units of a star's z (stars.h: a new star starts 1,024 away). drift_speeds,
// for 2D: dots a frame that the far layer slides to the left (the middle layer goes twice as
// fast and the near layer four times; below zero is to the right). Number 0 of each is the
// speed a scene starts at.
static int8_t SCENE_DATA(stars, fly_speeds)[4] = {8, 3, 16, 32};
static int8_t SCENE_DATA(stars, drift_speeds)[4] = {1, 2, 3, -2};

// is_2d: which setup (true: the 2D field; false: 3D). speed_number: which speed is chosen, 0
// to 3: a place in fly_speeds or drift_speeds, not a speed itself. random_state: the number
// stars_random carries from call to call (any starting value but 0; the same one gives the
// same stars every time). last_top_us: the moment the painting was at line 0 in the repaint
// the last frame was sent in, in millionths of a second on the Pico's clock.
static bool SCENE_DATA(stars, is_2d) = false;
static int SCENE_DATA(stars, speed_number) = 0;
static uint32_t SCENE_DATA(stars, random_state) = 2027;
static uint64_t SCENE_DATA(stars, last_top_us) = 0;

// The room:
//   background           the picture behind, one byte a dot: a number 0 to 255, a row at a
//                        time from the top (all zeros, black, for the 2D field)
//   background_colours   its table: the colour of each number, in the wire's byte order
//   see_through          the number that is the picture's background: a star is drawn only
//                        on dots of this number, which is how it passes behind the logo
//   star_colours         the stars' colour for each shade, 1 to STARS_SHADES, in wire order
//   field                the stars themselves (stars.h says what x, y and z are)
//   old_spots            where each star showed on the screen last frame
//   new_spots            where each shows now
//   runs                 this frame's runs of dots to send, in order down the screen: at
//                        most four for each star
//   sort_space           workspace for stars_list_changes, as big as runs
//   runs_per_row         more workspace for it: a number for each row, and one more
//   row_dots             one row of real colours, used only to send the first picture
static uint8_t SCENE_ROOM(stars, background)[STAGE_WIDTH * STAGE_HEIGHT];
static uint16_t SCENE_ROOM(stars, background_colours)[256];
static uint8_t SCENE_ROOM(stars, see_through);
static uint16_t SCENE_ROOM(stars, star_colours)[STARS_SHADES + 1];
static star_t SCENE_ROOM(stars, field)[STAR_COUNT];
static stars_spot_t SCENE_ROOM(stars, old_spots)[STAR_COUNT];
static stars_spot_t SCENE_ROOM(stars, new_spots)[STAR_COUNT];
static stars_run_t SCENE_ROOM(stars, runs)[4 * STAR_COUNT];
static stars_run_t SCENE_ROOM(stars, sort_space)[4 * STAR_COUNT];
static uint16_t SCENE_ROOM(stars, runs_per_row)[STAGE_HEIGHT + 1];
static uint16_t SCENE_ROOM(stars, row_dots)[STAGE_WIDTH];

// find_spots: works out where every star shows on the screen now.
//
// What it does: for each star in field, works out the spot it shows at: the 2D way or the
//   3D way, as is_2d says (stars.h has the sums). Nothing is drawn or sent.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: the stars must have been scattered (scene_stars_start does it).
// Leaves: new_spots filled in, all 240.
static void SCENE_CODE(stars, find_spots)(void) {
    for (int i = 0; i < STAR_COUNT; i++) {
        if (is_2d) {
            stars_project_2d(&field[i], &new_spots[i]);
        } else {
            stars_project_3d(&field[i], STAGE_WIDTH, STAGE_HEIGHT, &new_spots[i]);
        }
    }
}

// send_run: sends one run of one to four dots along a row.
//
// What it does: sends the picture's own dots for the run, with the star's colour in place of
//   them wherever the picture is see-through, if the run is a drawing one. So a star passes
//   behind the logo. It does not wait for the painting: the caller chooses the moment.
// Parameters:
//   run   the run to send (a stars_run_t, stars.h). Only read. It may not be NULL (not
//         checked). Its parts:
//           x, y    where it starts: column x of row y. The whole run must be on the screen
//                   (not checked).
//           count   how many dots: 1 or more. More than 4 is cut to 4. 0 is not checked.
//           shade   0 rubs out (just the picture's dots). 1 to STARS_SHADES draws a star of
//                   that brightness. More than STARS_SHADES is not checked: it reads outside
//                   star_colours.
// Returns: how many bytes of dots it sent: two for each dot, so 8 at most.
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: the room must hold the background, its colours, see_through and
//   star_colours (scene_stars_start). Not between screen_part_begin and screen_part_end.
static uint32_t SCENE_CODE(stars, send_run)(const stars_run_t *run) {
    uint16_t dots[4] = {0, 0, 0, 0};    // a star is two dots wide at most; room for 4 to be safe
    int count = run->count > 4 ? 4 : run->count;
    // The picture's numbers under the run: row y starts y x 320 numbers in, then x along.
    const uint8_t *under = background + run->y * STAGE_WIDTH + run->x;
    for (int i = 0; i < count; i++) {
        dots[i] = run->shade != 0 && under[i] == see_through ? star_colours[run->shade] : background_colours[under[i]];
    }
    screen_send_run(run->x, run->y, count, dots);
    return (uint32_t)count * 2;
}

// scene_stars_start: the scene's start: scatters the stars and sends the background.
//
// What it does: asks which setup the scene was started with (scenes_setup_given), makes the
//   stars' colours, scatters the stars, and sends the background to the whole screen, with no
//   stars on it yet: they come with the first frame. What each setup means:
//     1                2D: three layers of stars sliding sideways over black
//     anything else    (0, a bigger number, or -1 for none given) 3D: flying through stars
//                      that pass behind the Nullwave logo, which is unpacked from flash
//   If the logo does not unpack (the PC tests rule this out) it prints that and carries on.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), once,
//   just after copying this scene into RAM and filling its room with zeros (the 2D field's
//   black background and the empty old_spots rely on those zeros).
// Leaves: is_2d set, and the room set up for the frames: the background, its colours,
//   see_through, star_colours and the stars in field.
void SCENE_CODE(stars, scene_stars_start)(void) {
    is_2d = scenes_setup_given() == 1;
    stars_make_colours(true, star_colours);

    if (is_2d) {
        // Black behind: the room is already all zeros, and so is colour 0.
        stars_scatter_2d(field, STAR_COUNT, STAGE_WIDTH, STAGE_HEIGHT, &random_state);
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

    // The first picture: the background alone. The stars come with the first frame:
    // old_spots is all zeros (size 0), which says no star is on the screen yet.
    const rect_t all = {0, 0, STAGE_WIDTH, STAGE_HEIGHT};
    screen_part_begin(all);
    for (int y = 0; y < STAGE_HEIGHT; y++) {
        packed_colour_row(background + y * STAGE_WIDTH, background_colours, STAGE_WIDTH, row_dots);
        screen_part_dots(row_dots, STAGE_WIDTH);
    }
    screen_part_end();
}

// scene_stars_poke: a poke from the tune changes the stars' speed.
//
// What it does: notes which speed the stars are to go at. Nothing is drawn or sent here: the
//   new speed is used from the next frame. The speeds themselves are in fly_speeds and
//   drift_speeds above.
// Parameters:
//   poke_number   the poke's number, which the loader hands on from the tune: 0 to 127. To this
//                 scene, which speed:
//                   3D: 0 usual, 1 slow, 2 fast, 3 faster still
//                   2D: 0 usual, 1 and 2 faster, 3 backwards
//                 and round again (4 is 0: the remainder after dividing by 4). Any value a uint8_t
//                 can hold is taken the same way.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), between
//   frames, while this scene plays.
// Leaves: speed_number changed.
void SCENE_CODE(stars, scene_stars_poke)(uint8_t poke_number) {
    speed_number = poke_number % 4;
}

// scene_stars_frame: one frame: every star moves.
//
// What it does: moves every star, lists the dots that changed (rub out where each was, draw
//   where it is), and sends each run once the glass's painting has gone past its row. Takes
//   one repaint of the glass, or more if there is more to send than fits. Counts what it sent
//   for the status line (scenes_count_sent).
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), over
//   and over, after scene_stars_start.
// Leaves: the stars in field moved on, old_spots holding where each shows now, and
//   last_top_us holding the repaint this frame went in.
void SCENE_CODE(stars, scene_stars_frame)(void) {
    if (is_2d) {
        stars_move_2d(field, STAR_COUNT, drift_speeds[speed_number], STAGE_WIDTH);
    } else {
        stars_move_3d(field, STAR_COUNT, fly_speeds[speed_number], STAGE_WIDTH, STAGE_HEIGHT, &random_state);
    }
    find_spots();
    // run_count: how many runs there are to send this frame, now in runs, in order down the
    // screen. Then this frame's spots are kept as "last frame's" for next time.
    int run_count = stars_list_changes(old_spots, new_spots, STAR_COUNT, STAGE_WIDTH, STAGE_HEIGHT, runs, sort_space,
                                       runs_per_row);
    for (int i = 0; i < STAR_COUNT; i++) {
        old_spots[i] = new_spots[i];
    }

    // Which repaint to send in: the one going on now, unless the last frame already went in
    // it, in which case the next. So there is one frame for each repaint. top_us is the
    // moment the painting was (or will be) at line 0 in that repaint. It counts as the same
    // repaint as last time if it is less than half a repaint later: the Pico's idea of the
    // top shifts a little whenever it is corrected, so the two are never exactly equal.
    uint32_t line_ns = screen_ns_per_line();
    uint64_t repaint_us = (uint64_t)line_ns * SCREEN_LINES_PER_REPAINT / 1000;
    uint64_t top_us = screen_when_last_at_line(0);
    if (top_us < last_top_us + repaint_us / 2) {
        top_us += repaint_us;
    }
    last_top_us = top_us;

    // Each run, once the painting is two lines past its row (or at once, if it already is).
    // The painting takes line_ns (thousand-millionths of a second) a line, so it is two lines
    // past row y at top_us plus y + 2 lines' worth (in millionths: hence the 1000).
    uint64_t start = time_us_64();
    uint32_t bytes = 0;
    for (int i = 0; i < run_count; i++) {
        uint64_t clear_us = top_us + (uint64_t)(runs[i].y + 2) * line_ns / 1000;
        while (time_us_64() < clear_us) {
        }
        bytes += send_run(&runs[i]);
    }
    // Nothing changed, so nothing above waited for the painting. Wait until it is half way
    // down the glass anyway, so that one frame still takes one repaint.
    if (run_count == 0) {
        busy_wait_until(from_us_since_boot(top_us + repaint_us / 2));
    }
    scenes_count_sent((uint32_t)run_count, bytes, (uint32_t)(time_us_64() - start));
}
