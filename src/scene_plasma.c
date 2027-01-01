// scene_plasma.c: plasma, as a megademo scene (scenes.h, plasma.h).
//
// Plasma changes every dot it covers on every frame, and the wire to the screen carries only
// about 81,000 dots in one repaint of the glass, just over half the screen, and that is with
// no time taken to work the dots out (which adds about half as much again). So there are two
// setups (cues from the tune: cues.h), to see both ends of that bargain:
//
//   0  THROUGH A WINDOW. One of the packed pictures, the Nullwave logo, with plasma filling
//      the inside of its ring: a round window of about 26,000 dots, sent a row at a time,
//      each row just as wide as the circle is there. The logo's wave still crosses in front:
//      the plasma shows only where the picture is its background colour.
//   1  THE WHOLE SCREEN, interlaced: the even rows one frame, the odd rows the next (see
//      scene_interlace.c). Plasma is all soft shapes, which is what interlacing is good at.
//
// A poke from the tune changes the colours.
//
// Its room: this frame's five lists of wave heights, the 256 plasma colours, one row; and
//   for the window, the logo at one byte a dot with its colours.
// Pokes: the colours, 0 rainbow, 1 neon (what it starts with), 2 fire.
// The sums (plasma.h has them in full): each dot's number is four sine waves added up, one
//   on x, one on y, one on x + y and one on x - y, and the number picks a colour. How wide
//   the round window is on each row is Pythagoras: half-width = root of (radius squared -
//   rows-from-the-middle squared).
// Measured 1 Jan 2027: the window, 58.2 frames a second; the whole screen, 29.2 half-frames
//   a second (making and sending 240 rows takes 25.6 thousandths of a second, longer than
//   one repaint, so it can't reach the 58 that scene_interlace.c manages with no sums to do).

#include <stdbool.h>
#include <stdio.h>

#include "pico/stdlib.h"

#include "draw.h"
#include "packed.h"
#include "plasma.h"
#include "scenes.h"
#include "screen.h"
#include "stage.h"

// The round window: the column and row of its middle, and its radius in dots. (The Nullwave
// logo's ring is centred on 160, 190 and its inner edge is 92 dots out: tools/make_logos.py.)
#define WINDOW_X 160
#define WINDOW_Y 190
#define WINDOW_RADIUS 92
// Which packed picture the window is cut in: its place in packed_pictures, from 0.
#define WINDOW_PICTURE 0

// Which setup is showing (true: the whole screen, interlaced; false: the window); how many
// frames the scene has played, which is the moment the waves are worked out for; and which
// colours, one of plasma.h's schemes (0 rainbow, 1 neon, 2 fire).
static bool SCENE_DATA(plasma, interlaced) = false;
static uint32_t SCENE_DATA(plasma, frame_count) = 0;
static int SCENE_DATA(plasma, scheme) = 1;

// The room:
//   waves                this frame's five lists of wave heights (plasma.h)
//   plasma_colours       the plasma's table of 256 colours, in the wire's byte order
//   row_dots             one row of real colours on its way to the screen
// and, used only by the window:
//   background           the logo, one byte a dot: a number 0 to 255, a row at a time
//   background_colours   its table: the colour of each number, in the wire's byte order
//   see_through          the number that is the logo's background: plasma shows through
//                        dots of this number, and the logo covers it everywhere else
static plasma_t SCENE_ROOM(plasma, waves);
static uint16_t SCENE_ROOM(plasma, plasma_colours)[256];
static uint16_t SCENE_ROOM(plasma, row_dots)[STAGE_WIDTH];
static uint8_t SCENE_ROOM(plasma, background)[STAGE_WIDTH * STAGE_HEIGHT];
static uint16_t SCENE_ROOM(plasma, background_colours)[256];
static uint8_t SCENE_ROOM(plasma, see_through);

// send_window_row: makes one row of the round window and sends it.
//
// What it does: makes the part of row y that is inside the round window, just as wide as
//   the circle is there: plasma, with the logo laid over wherever the logo isn't
//   see-through. Sends it as one run. It does not wait for the painting: the caller chooses
//   the moment.
// Parameters:
//   y   which row of the screen. Rows 98 to 282 cross the window (its middle row, 190, less
//       and plus its radius, 92). Any other row sends nothing.
// Returns: how many bytes of dots went: two for each dot, 2 to 370. 0 for a row that misses
//   the window.
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: waves must hold this frame's waves (plasma_make_waves), and the room must
//   hold the logo and both tables of colours (scene_plasma_start, with the window's setup).
//   Not between screen_part_begin and screen_part_end.
// Leaves: row_dots holding the run sent.
static uint32_t SCENE_CODE(plasma, send_window_row)(int y) {
    // How far the circle reaches either side of its middle column on this row (Pythagoras:
    // plasma.c). The row's part of the window starts at column x and is count dots wide: the
    // reach either side, and the middle column.
    int half_width = plasma_half_width(WINDOW_RADIUS, y - WINDOW_Y);
    if (half_width < 0) {
        return 0;
    }
    int x = WINDOW_X - half_width, count = 2 * half_width + 1;
    plasma_row(&waves, x, y, count, plasma_colours, row_dots);
    packed_colour_row_over(background + y * STAGE_WIDTH + x, background_colours, see_through, count, row_dots);
    screen_send_run(x, y, count, row_dots);
    return (uint32_t)count * 2;
}

// scene_plasma_start: the scene's start: sends the first picture of the plasma its setup names.
//
// What it does: asks which setup the scene was started with (scenes_setup_given), makes the
//   plasma's colours and the first frame's waves, and sends the whole screen. What each setup
//   means:
//     1                the whole screen, interlaced: every row of plasma is sent, and the
//                      chip is told that full-width rows follow
//     anything else    (0, a bigger number, or -1 for none given) the round window: the
//                      Nullwave logo is unpacked from flash and sent, with plasma filling
//                      the inside of its ring wherever the logo is its background colour
//   If the logo does not unpack (the PC tests rule this out) it prints that and carries on.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), once,
//   just after copying this scene into RAM.
// Leaves: interlaced set, and the room set up for the frames: the plasma's colours and
//   waves, and for the window the logo, its colours and see_through. For the whole screen:
//   the chip told that full-width rows follow (screen_rows_begin), as screen_send_row needs.
void SCENE_CODE(plasma, scene_plasma_start)(void) {
    interlaced = scenes_setup_given() == 1;
    plasma_make_colours(scheme, true, plasma_colours);
    plasma_make_waves(&waves, frame_count);

    const rect_t all = {0, 0, STAGE_WIDTH, STAGE_HEIGHT};
    if (interlaced) {
        // The first picture: every row of plasma. After it, rows are sent one at a time.
        screen_part_begin(all);
        for (int y = 0; y < STAGE_HEIGHT; y++) {
            plasma_row(&waves, 0, y, STAGE_WIDTH, plasma_colours, row_dots);
            screen_part_dots(row_dots, STAGE_WIDTH);
        }
        screen_part_end();
        screen_rows_begin();
        return;
    }

    // The window: the picture out of flash, then the whole screen with the window filled.
    const packed_t *picture = &packed_pictures[WINDOW_PICTURE % packed_pictures_count];
    if (packed_unpack(picture->packed, picture->packed_size, background, sizeof background) != sizeof background) {
        printf("plasma: picture %s did not unpack\n", picture->name);   // the PC tests rule this out
    }
    for (int i = 0; i < 256; i++) {
        background_colours[i] = draw_wire_colour(picture->colours[i]);
    }
    see_through = background[0];    // the picture's background: the colour of its top left dot
    screen_part_begin(all);
    for (int y = 0; y < STAGE_HEIGHT; y++) {
        packed_colour_row(background + y * STAGE_WIDTH, background_colours, STAGE_WIDTH, row_dots);
        // Where the row crosses the window, plasma goes over the logo's dots, and then the
        // logo goes back over the plasma wherever it isn't see-through.
        int half_width = plasma_half_width(WINDOW_RADIUS, y - WINDOW_Y);
        if (half_width >= 0) {
            uint16_t *part = row_dots + WINDOW_X - half_width;
            plasma_row(&waves, WINDOW_X - half_width, y, 2 * half_width + 1, plasma_colours, part);
            packed_colour_row_over(background + y * STAGE_WIDTH + WINDOW_X - half_width, background_colours,
                                   see_through, 2 * half_width + 1, part);
        }
        screen_part_dots(row_dots, STAGE_WIDTH);
    }
    screen_part_end();
}

// scene_plasma_poke: a poke from the tune changes the plasma's colours.
//
// What it does: makes the plasma's table of 256 colours again, in the scheme the poke names.
//   Nothing is sent here: the new colours show from the next frame.
// Parameters:
//   poke_number   the poke's number, which the loader hands on from the tune: 0 to 127. To this
//                 scene, which colours: 0 rainbow, 1 neon, 2 fire, and round again (3 is 0: the
//                 remainder after dividing by 3). Any value a uint8_t can hold is taken the same
//                 way.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), between
//   frames, while this scene plays.
// Leaves: scheme and plasma_colours changed.
void SCENE_CODE(plasma, scene_plasma_poke)(uint8_t poke_number) {
    scheme = poke_number % PLASMA_SCHEMES;
    plasma_make_colours(scheme, true, plasma_colours);
}

// scene_plasma_frame: one frame: the plasma moves on.
//
// What it does: works out the waves for the next moment, then makes and sends the plasma a
//   row at a time. The window: every row of it, in one repaint of the glass. The whole
//   screen: every other row (the even rows one frame, the odd rows the next), which takes
//   about two repaints. Counts what it sent for the status line (scenes_count_sent).
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), over
//   and over, after scene_plasma_start.
// Leaves: frame_count one more, and waves holding that moment's waves.
void SCENE_CODE(plasma, scene_plasma_frame)(void) {
    frame_count++;
    plasma_make_waves(&waves, frame_count);
    uint32_t pieces = 0, bytes = 0;

    if (interlaced) {
        // Every other row, starting just behind the glass's painting. The painting is quicker
        // than the sending, and comes round to overtake it once before the bottom: for one
        // repaint the rows below that point are a frame older than those above.
        int first_row = (int)(frame_count & 1);     // 1 or 0: odd rows one frame, even the next
        screen_wait_for_line(first_row + 2);
        uint32_t start = time_us_32();
        for (int y = first_row; y < STAGE_HEIGHT; y += 2) {
            plasma_row(&waves, 0, y, STAGE_WIDTH, plasma_colours, row_dots);
            screen_send_row(y, row_dots);
            pieces++;
        }
        scenes_count_sent(pieces, pieces * STAGE_WIDTH * 2, time_us_32() - start);
        return;
    }

    // The window, top to bottom, from just after the painting has passed its top.
    //
    // It waits for the painting once, here, and then sends all 185 rows without checking
    // where the painting is again (the stars and silhouette scenes check before every row).
    // The window's top rows are only a few dots wide, so they may be made and sent faster
    // than the painting moves down, and the sending could catch the painting up there (not
    // seen on the board). PLAN.md lists this as a thing to put right.
    screen_wait_for_line(WINDOW_Y - WINDOW_RADIUS + 2);
    uint32_t start = time_us_32();
    for (int y = WINDOW_Y - WINDOW_RADIUS; y <= WINDOW_Y + WINDOW_RADIUS; y++) {
        bytes += send_window_row(y);
        pieces++;
    }
    scenes_count_sent(pieces, bytes, time_us_32() - start);
}
