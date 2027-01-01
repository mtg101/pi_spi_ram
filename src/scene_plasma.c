// scene_plasma.c: plasma, as a megademo scene (scenes.h, plasma.h).
//
// Plasma changes every dot it covers on every frame, and the wire to the screen carries only
// about 60,000 dots in one repaint of the glass: a fifth of the screen. So there are two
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
static bool SCENE_DATA(plasma, whole) = false;
static uint32_t SCENE_DATA(plasma, time) = 0;
static int SCENE_DATA(plasma, scheme) = 1;

// The room: this frame's waves; the 256 colours, in the wire's byte order; one row; and for
// the window, the picture at one byte a dot, its colours, and which of its numbers is see-through.
static plasma_t SCENE_ROOM(plasma, waves);
static uint16_t SCENE_ROOM(plasma, colours)[256];
static uint16_t SCENE_ROOM(plasma, row)[STAGE_ACROSS];
static uint8_t SCENE_ROOM(plasma, ground)[STAGE_ACROSS * STAGE_DOWN];
static uint16_t SCENE_ROOM(plasma, ground_colours)[256];
static uint8_t SCENE_ROOM(plasma, key);

// Makes one row of the round window and sends it. Returns how many bytes of dots went.
static uint32_t SCENE_CODE(plasma, send_window_row)(int y) {
    int reach = plasma_chord(WINDOW_RADIUS, y - WINDOW_Y);
    if (reach < 0) {
        return 0;
    }
    int x = WINDOW_X - reach, count = 2 * reach + 1;
    plasma_row(&waves, x, y, count, colours, row);
    packed_row_over(ground + y * STAGE_ACROSS + x, ground_colours, key, count, row);
    screen_run(x, y, count, row);
    return (uint32_t)count * 2;
}

void SCENE_CODE(plasma, scene_plasma_start)(void) {
    whole = scenes_setup() == 1;
    plasma_colours(scheme, true, colours);
    plasma_tables(&waves, time);

    const rect_t all = {0, 0, STAGE_ACROSS, STAGE_DOWN};
    if (whole) {
        // The first picture: every row of plasma. After it, rows are sent one at a time.
        screen_part_begin(all);
        for (int y = 0; y < STAGE_DOWN; y++) {
            plasma_row(&waves, 0, y, STAGE_ACROSS, colours, row);
            screen_part_dots(row, STAGE_ACROSS);
        }
        screen_part_end();
        screen_all_columns();
        return;
    }

    // The window: the picture out of flash, then the whole screen with the window filled.
    const packed_t *picture = &packed_pictures[WINDOW_PICTURE % packed_count];
    if (packed_unpack(picture->packed, picture->packed_size, ground, sizeof ground) != sizeof ground) {
        printf("plasma: picture %s did not unpack\n", picture->name);   // the PC tests rule this out
    }
    for (int i = 0; i < 256; i++) {
        ground_colours[i] = draw_wire_colour(picture->colours[i]);
    }
    key = ground[0];    // the picture's background: the colour of its top left dot
    screen_part_begin(all);
    for (int y = 0; y < STAGE_DOWN; y++) {
        packed_row(ground + y * STAGE_ACROSS, ground_colours, STAGE_ACROSS, row);
        int reach = plasma_chord(WINDOW_RADIUS, y - WINDOW_Y);
        if (reach >= 0) {
            uint16_t *part = row + WINDOW_X - reach;
            plasma_row(&waves, WINDOW_X - reach, y, 2 * reach + 1, colours, part);
            packed_row_over(ground + y * STAGE_ACROSS + WINDOW_X - reach, ground_colours, key, 2 * reach + 1, part);
        }
        screen_part_dots(row, STAGE_ACROSS);
    }
    screen_part_end();
}

// A poke from the tune: the colours change to table number "value" (and round again).
void SCENE_CODE(plasma, scene_plasma_poke)(uint8_t value) {
    scheme = value % PLASMA_SCHEMES;
    plasma_colours(scheme, true, colours);
}

void SCENE_CODE(plasma, scene_plasma_frame)(void) {
    time++;
    plasma_tables(&waves, time);
    uint32_t pieces = 0, bytes = 0;

    if (whole) {
        // Every other row, starting just behind the glass's painting. The painting is quicker
        // than the sending, and comes round to overtake it once before the bottom: for one
        // repaint the rows below that point are a frame older than those above.
        int first = (int)(time & 1);
        screen_wait_for_line(first + 2);
        uint32_t start = time_us_32();
        for (int y = first; y < STAGE_DOWN; y += 2) {
            plasma_row(&waves, 0, y, STAGE_ACROSS, colours, row);
            screen_row(y, row);
            pieces++;
        }
        scenes_sent(pieces, pieces * STAGE_ACROSS * 2, time_us_32() - start);
        return;
    }

    // The window, top to bottom, from just after the painting has passed its top.
    screen_wait_for_line(WINDOW_Y - WINDOW_RADIUS + 2);
    uint32_t start = time_us_32();
    for (int y = WINDOW_Y - WINDOW_RADIUS; y <= WINDOW_Y + WINDOW_RADIUS; y++) {
        bytes += send_window_row(y);
        pieces++;
    }
    scenes_sent(pieces, bytes, time_us_32() - start);
}
