// scene_scroller.c: a message in big letters riding a wave across a still picture, as a
// megademo scene (scenes.h, scroller.h, packed.h).
//
// The sine scroller: a message crawls from right to left for ever over one of the packed
// pictures, each upright slice of it pushed up or down by a wave that travels along the line.
// The letters are shaded from top to bottom. The scene's setup (a cue from the tune: cues.h)
// picks the picture, the letters' size, where the line sits, the wave and the colours. The
// wave can travel through the message, or stand still like a track that the message flows
// along (follow the leader). A poke from the tune changes the wave.
//
// Only a band of the screen ever changes: the rows the letters can reach. Each frame:
//
//   1. the message moves on a few columns and the wave turns a little; for every column of
//      the screen, which dots of the message are in it and how high it sits are worked out;
//   2. the scene waits for the glass's painting to pass the top of the band;
//   3. every row of the band is made (the picture's dots through its table of colours, then
//      the letters laid over) and sent. The painting moves down the glass faster than the
//      rows can be sent, so having started behind it, the sending is never caught.
//
// The room holds the picture at one byte a dot, and a mask and a height for each column.
//
// Setups (cue 0C is setup 0, and so on): 0, over the sunset, a long wave travelling; 1, over
//   Nullwave, bigger letters on a tighter, quicker wave; 2, over the city, a wave that stands
//   still (follow the leader). Poke: the wave, 0 flat, 1 half height, 2 full, 3 full and
//   twice as tight.
// The sums (scroller.h): column x of the screen sits at
//   rest_row + swing x sine(angle_now + x x angle_per_column),
//   with 65,536 to a whole turn (sine.h). Adding to angle_now each frame makes the wave
//   travel; leaving it alone makes the track stand still.

#include <stdbool.h>
#include <stdio.h>

#include "pico/stdlib.h"

#include "draw.h"
#include "packed.h"
#include "scenes.h"
#include "screen.h"
#include "scroller.h"
#include "stage.h"

// Columns the message moves each frame.
#define COLUMNS_A_FRAME 3

// The setups: which packed picture is behind; the letters' size; the row their tops rest at;
// how far the wave swings them; how much the wave's angle grows from column to column (in
// hundreds: 2 is a wave about 328 columns long); how much it turns each frame (in hundreds);
// which colours; and whether each letter is kept whole (1: every column of a letter at one
// height) or bends (0: every column on its own). Cue 0C is setup 0, cue 0D is setup 1, cue
// 0E is setup 2 (cues.c).
//
// Follow the leader is a wave that doesn't turn: it stands still on the screen like a track,
// and the message flows along it, each letter over the humps the one in front went over.
// Russell, 1 Jan 2027, having seen it with whole letters and with bending ones: bending
// "looks better". So setup 2 bends; whole letters are still there for a setup that wants them.
#define SETUPS 3
static uint16_t SCENE_DATA(scroller, setups)[SETUPS][8] = {
    {2, 6, 376, 30, 2, 9, 0, 0},    // the sunset: a long slow wave over the floor of lines
    {0, 7, 216, 26, 4, 14, 1, 0},   // Nullwave: bigger letters, a tighter quicker wave
    {3, 6, 296, 34, 3, 0, 0, 0},    // the city: follow the leader, bending along a track that stands still
};

// The message goes round for ever. (The font has capitals, digits, a full stop and a colon.)
#define MESSAGE "PI SPI RAM: A MEGADEMO IN THE MAKING ON A RASPBERRY PI PICO 2 W.   " \
                "320 BY 480 DOTS DOWN ONE WIRE AT 75 MHZ.   MUSIC BY CITYXEN.   "

// What is showing: the letters' size and height, where they rest, the most the wave may swing
// (the band is sized for it), the swing now, the wave's shape, and how far everything has got.
static int SCENE_DATA(scroller, size) = 1;
static int SCENE_DATA(scroller, letter_height) = 7;
static int SCENE_DATA(scroller, rest_row) = 0;
static int SCENE_DATA(scroller, most_swing) = 0;
static int SCENE_DATA(scroller, swing) = 0;
static uint16_t SCENE_DATA(scroller, angle_per_column) = 300;
static uint16_t SCENE_DATA(scroller, angle_per_frame) = 900;
static uint16_t SCENE_DATA(scroller, angle_now) = 0;
static bool SCENE_DATA(scroller, whole_letters) = false;
static uint32_t SCENE_DATA(scroller, message_column) = 0;

// The room: the picture at one byte a dot and its colours in the wire's byte order; for each
// column of the screen its mask and its top; a colour for each dot of a letter's height; a row.
static uint8_t SCENE_ROOM(scroller, background)[STAGE_ACROSS * STAGE_DOWN];
static uint16_t SCENE_ROOM(scroller, background_colours)[256];
static uint64_t SCENE_ROOM(scroller, masks)[STAGE_ACROSS];
static int16_t SCENE_ROOM(scroller, tops)[STAGE_ACROSS];
static uint16_t SCENE_ROOM(scroller, inks)[64];
static uint16_t SCENE_ROOM(scroller, row)[STAGE_ACROSS];

// Works out every column's mask and top for this moment.
static void SCENE_CODE(scroller, work_out_columns)(void) {
    scroller_make_masks(MESSAGE, message_column, size, masks, STAGE_ACROSS);
    if (whole_letters) {
        scroller_wave_tops_by_letter(MESSAGE, message_column, size, rest_row, swing, angle_now, angle_per_column, tops, STAGE_ACROSS);
    } else {
        scroller_wave_tops(rest_row, swing, angle_now, angle_per_column, tops, STAGE_ACROSS);
    }
}

// Makes rows first to last (not counting last) across the whole screen and sends them. Rows
// outside the band are only the picture; the letters can't reach them.
static void SCENE_CODE(scroller, send_rows)(int first, int last) {
    const rect_t part = {0, first, STAGE_ACROSS, last - first};
    screen_part_begin(part);
    for (int y = first; y < last; y++) {
        packed_colour_row(background + y * STAGE_ACROSS, background_colours, STAGE_ACROSS, row);
        if (y >= rest_row - most_swing && y < rest_row + most_swing + letter_height) {
            scroller_draw_row(masks, tops, letter_height, inks, y, STAGE_ACROSS, row);
        }
        screen_part_dots(row, STAGE_ACROSS);
    }
    screen_part_end();
}

// A colour part of the way from one to another: "step" of "steps".
static uint16_t SCENE_CODE(scroller, mix_colours)(const uint8_t *from, const uint8_t *to, int step, int steps) {
    uint8_t mixed[3];
    for (int i = 0; i < 3; i++) {
        mixed[i] = (uint8_t)(from[i] + (to[i] - from[i]) * step / steps);
    }
    return draw_wire_colour(draw_colour(mixed[0], mixed[1], mixed[2]));
}

void SCENE_CODE(scroller, scene_scroller_start)(void) {
    int setup = scenes_setup_given();
    const uint16_t *chosen = setups[setup >= 0 ? setup % SETUPS : 0];
    const packed_t *picture = &packed_pictures[chosen[0] % packed_pictures_count];
    size = chosen[1];
    letter_height = scroller_letter_height(size);
    rest_row = chosen[2];
    most_swing = swing = chosen[3];
    angle_per_column = (uint16_t)(chosen[4] * 100);
    angle_per_frame = (uint16_t)(chosen[5] * 100);
    whole_letters = chosen[7] != 0;

    if (packed_unpack(picture->packed, picture->packed_size, background, sizeof background) != sizeof background) {
        // The PC tests check every picture, so this can't happen.
        printf("scroller: picture %s did not unpack\n", picture->name);
    }
    for (int i = 0; i < 256; i++) {
        background_colours[i] = draw_wire_colour(picture->colours[i]);
    }

    // The letters' colours: three to pass through, from their tops, by their middles, to their feet.
    static const uint8_t schemes[2][3][3] = {
        {{120, 255, 255}, {255, 255, 255}, {255, 60, 200}},     // cyan, white, pink
        {{255, 250, 120}, {255, 150, 0}, {230, 30, 60}},        // yellow, orange, red
    };
    const uint8_t (*scheme)[3] = schemes[chosen[6] % 2];
    int half = letter_height / 2;
    for (int down = 0; down < letter_height; down++) {
        inks[down] = down < half ? mix_colours(scheme[0], scheme[1], down, half)
                                 : mix_colours(scheme[1], scheme[2], down - half, letter_height - half);
    }

    // The first picture: the whole screen.
    work_out_columns();
    send_rows(0, STAGE_DOWN);
}

// A poke from the tune: the wave changes. 0 flattens it, 1 is half its swing, 2 is all of it,
// 3 is all of it and twice as tight; and round again.
void SCENE_CODE(scroller, scene_scroller_poke)(uint8_t value) {
    uint16_t usual = (uint16_t)(setups[scenes_setup_given() >= 0 ? scenes_setup_given() % SETUPS : 0][4] * 100);
    switch (value % 4) {
    case 0:
        swing = 0;
        angle_per_column = usual;
        break;
    case 1:
        swing = most_swing / 2;
        angle_per_column = usual;
        break;
    case 2:
        swing = most_swing;
        angle_per_column = usual;
        break;
    default:
        swing = most_swing;
        angle_per_column = (uint16_t)(usual * 2);
        break;
    }
}

void SCENE_CODE(scroller, scene_scroller_frame)(void) {
    // 1: on a few columns, round a little.
    message_column = (message_column + COLUMNS_A_FRAME) % (uint32_t)scroller_message_width(MESSAGE, size);
    angle_now = (uint16_t)(angle_now + angle_per_frame);
    work_out_columns();

    // 2 and 3: the band, from just after the painting has passed its top.
    int first = rest_row - most_swing, last = rest_row + most_swing + letter_height;
    screen_wait_for_line(first + 2);
    uint32_t start = time_us_32();
    send_rows(first, last);
    scenes_count_sent(1, (uint32_t)(last - first) * STAGE_ACROSS * 2, time_us_32() - start);
}
