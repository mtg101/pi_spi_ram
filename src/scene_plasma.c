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

// The round window: its middle and how far it reaches. (The Nullwave logo's ring is centred
// on 160, 190 and its inner edge is 92 dots out: tools/make_logos.py.)
#define WINDOW_X 160
#define WINDOW_Y 190
#define WINDOW_RADIUS 92
// Which packed picture the window is cut in.
#define WINDOW_PICTURE 0

// Which setup is showing (true: the whole screen), the count of frames, and the colours.
static bool SCENE_DATA(plasma, interlaced) = false;
static uint32_t SCENE_DATA(plasma, frame_count) = 0;
static int SCENE_DATA(plasma, scheme) = 1;

// The room: this frame's waves; the 256 colours, in the wire's byte order; one row; and for
// the window, the picture at one byte a dot, its colours, and which of its numbers is see-through.
static plasma_t SCENE_ROOM(plasma, waves);
static uint16_t SCENE_ROOM(plasma, plasma_colours)[256];
static uint16_t SCENE_ROOM(plasma, row_dots)[STAGE_ACROSS];
static uint8_t SCENE_ROOM(plasma, background)[STAGE_ACROSS * STAGE_DOWN];
static uint16_t SCENE_ROOM(plasma, background_colours)[256];
static uint8_t SCENE_ROOM(plasma, see_through);

// Makes one row of the round window and sends it. Returns how many bytes of dots went.
static uint32_t SCENE_CODE(plasma, send_window_row)(int y) {
    int reach = plasma_half_width(WINDOW_RADIUS, y - WINDOW_Y);
    if (reach < 0) {
        return 0;
    }
    int x = WINDOW_X - reach, count = 2 * reach + 1;
    plasma_row(&waves, x, y, count, plasma_colours, row_dots);
    packed_colour_row_over(background + y * STAGE_ACROSS + x, background_colours, see_through, count, row_dots);
    screen_send_run(x, y, count, row_dots);
    return (uint32_t)count * 2;
}

void SCENE_CODE(plasma, scene_plasma_start)(void) {
    interlaced = scenes_setup_given() == 1;
    plasma_make_colours(scheme, true, plasma_colours);
    plasma_make_waves(&waves, frame_count);

    const rect_t all = {0, 0, STAGE_ACROSS, STAGE_DOWN};
    if (interlaced) {
        // The first picture: every row of plasma. After it, rows are sent one at a time.
        screen_part_begin(all);
        for (int y = 0; y < STAGE_DOWN; y++) {
            plasma_row(&waves, 0, y, STAGE_ACROSS, plasma_colours, row_dots);
            screen_part_dots(row_dots, STAGE_ACROSS);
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
    for (int y = 0; y < STAGE_DOWN; y++) {
        packed_colour_row(background + y * STAGE_ACROSS, background_colours, STAGE_ACROSS, row_dots);
        int reach = plasma_half_width(WINDOW_RADIUS, y - WINDOW_Y);
        if (reach >= 0) {
            uint16_t *part = row_dots + WINDOW_X - reach;
            plasma_row(&waves, WINDOW_X - reach, y, 2 * reach + 1, plasma_colours, part);
            packed_colour_row_over(background + y * STAGE_ACROSS + WINDOW_X - reach, background_colours, see_through, 2 * reach + 1, part);
        }
        screen_part_dots(row_dots, STAGE_ACROSS);
    }
    screen_part_end();
}

// A poke from the tune: the colours change to table number "value" (and round again).
void SCENE_CODE(plasma, scene_plasma_poke)(uint8_t value) {
    scheme = value % PLASMA_SCHEMES;
    plasma_make_colours(scheme, true, plasma_colours);
}

void SCENE_CODE(plasma, scene_plasma_frame)(void) {
    frame_count++;
    plasma_make_waves(&waves, frame_count);
    uint32_t pieces = 0, bytes = 0;

    if (interlaced) {
        // Every other row, starting just behind the glass's painting. The painting is quicker
        // than the sending, and comes round to overtake it once before the bottom: for one
        // repaint the rows below that point are a frame older than those above.
        int first = (int)(frame_count & 1);
        screen_wait_for_line(first + 2);
        uint32_t start = time_us_32();
        for (int y = first; y < STAGE_DOWN; y += 2) {
            plasma_row(&waves, 0, y, STAGE_ACROSS, plasma_colours, row_dots);
            screen_send_row(y, row_dots);
            pieces++;
        }
        scenes_count_sent(pieces, pieces * STAGE_ACROSS * 2, time_us_32() - start);
        return;
    }

    // The window, top to bottom, from just after the painting has passed its top.
    screen_wait_for_line(WINDOW_Y - WINDOW_RADIUS + 2);
    uint32_t start = time_us_32();
    for (int y = WINDOW_Y - WINDOW_RADIUS; y <= WINDOW_Y + WINDOW_RADIUS; y++) {
        bytes += send_window_row(y);
        pieces++;
    }
    scenes_count_sent(pieces, bytes, time_us_32() - start);
}
