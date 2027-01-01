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

// How many setups there are.
#define SETUPS 3

// The setups, one to a line: setups[n] is setup n. Cue 0C is setup 0, cue 0D is setup 1, cue
// 0E is setup 2 (cues.c). The eight numbers of a line, in order:
//
//   [0]  which packed picture is behind: its place in packed_pictures, from 0
//   [1]  the letters' size: how many dots each dot of a letter becomes, each way (1 to
//        SCROLLER_MOST_SIZE). The letters are 7 x this tall.
//   [2]  the row the letters' tops rest at, with no wave
//   [3]  how many rows the wave swings them either way
//   [4]  how much the wave's angle grows from column to column, in hundreds. 65,536 is a
//        whole turn, so n here gives a wave 65,536 / (n x 100) columns long: 2 is about 328
//        columns, 3 about 218, 4 about 164.
//   [5]  how much the wave's angle turns each frame, in hundreds: n here makes one whole
//        wave pass every 65,536 / (n x 100) frames. 9 is every 73 frames, 14 every 47. 0
//        is a wave that stands still.
//   [6]  which colours the letters are shaded with: 0 cyan, white, pink; 1 yellow, orange, red
//   [7]  1: each letter is kept whole (every column of a letter at one height). 0: the
//        letters bend (every column on its own).
//
// Follow the leader is a wave that doesn't turn: it stands still on the screen like a track,
// and the message flows along it, each letter over the humps the one in front went over.
// Russell, 1 Jan 2027, having seen it with whole letters and with bending ones: bending
// "looks better". So setup 2 bends; whole letters are still there for a setup that wants them.
static uint16_t SCENE_DATA(scroller, setups)[SETUPS][8] = {
    {2, 6, 376, 30, 2, 9, 0, 0},    // the sunset: a long slow wave over the floor of lines
    {0, 7, 216, 26, 4, 14, 1, 0},   // Nullwave: bigger letters, a tighter quicker wave
    {3, 6, 296, 34, 3, 0, 0, 0},    // the city: follow the leader, bending along a track that stands still
};

// The message, which goes round for ever. (The font has capitals, digits, a full stop and a
// colon.) The spaces at its end are the gap before it starts again.
#define MESSAGE "PI SPI RAM: A MEGADEMO IN THE MAKING ON A RASPBERRY PI PICO 2 W.   " \
                "320 BY 480 DOTS DOWN ONE WIRE AT 75 MHZ.   MUSIC BY CITYXEN.   "

// What is showing:
//   letter_size        how many dots each dot of a letter becomes, each way
//   letter_height      how many dots tall the letters are: 7 x letter_size
//   rest_row           the row the letters' tops rest at, with no wave
//   most_swing         the most rows the wave may swing them either way: the band of rows
//                      sent each frame is sized for it
//   swing              how many rows the wave swings them now (a poke can make it less)
//   angle_per_column   how much the wave's angle grows from one column to the next (65,536
//                      is a whole turn)
//   angle_per_frame    how much the wave's angle is turned each frame
//   angle_now          the wave's angle at column 0, this frame
//   whole_letters      true: each letter rides the wave as one piece. false: they bend.
//   message_column     which column of the message is at the left edge of the screen: how
//                      far the message has moved, 0 to its width - 1
static int SCENE_DATA(scroller, letter_size) = 1;
static int SCENE_DATA(scroller, letter_height) = 7;
static int SCENE_DATA(scroller, rest_row) = 0;
static int SCENE_DATA(scroller, most_swing) = 0;
static int SCENE_DATA(scroller, swing) = 0;
static uint16_t SCENE_DATA(scroller, angle_per_column) = 300;
static uint16_t SCENE_DATA(scroller, angle_per_frame) = 900;
static uint16_t SCENE_DATA(scroller, angle_now) = 0;
static bool SCENE_DATA(scroller, whole_letters) = false;
static uint32_t SCENE_DATA(scroller, message_column) = 0;

// The room:
//   background           the picture behind, one byte a dot: a number 0 to 255, a row at a
//                        time from the top
//   background_colours   its table: the colour of each number, in the wire's byte order
//   masks                for each column of the screen, which dots of the message are in it:
//                        bit n set means the dot n down from the letters' top is ink
//   tops                 for each column of the screen, the row its slice of the message
//                        starts at
//   inks                 a colour for each dot of a letter's height, top first, in the wire's
//                        byte order: 64 is the most dots a mask can hold
//   row_dots             one row of real colours on its way to the screen
static uint8_t SCENE_ROOM(scroller, background)[STAGE_WIDTH * STAGE_HEIGHT];
static uint16_t SCENE_ROOM(scroller, background_colours)[256];
static uint64_t SCENE_ROOM(scroller, masks)[STAGE_WIDTH];
static int16_t SCENE_ROOM(scroller, tops)[STAGE_WIDTH];
static uint16_t SCENE_ROOM(scroller, inks)[64];
static uint16_t SCENE_ROOM(scroller, row_dots)[STAGE_WIDTH];

// work_out_columns: works out where the message is in every column of the screen.
//
// What it does: works out every column's mask (which dots of the message are in it) and top
//   (the row its slice starts at) for this moment, from message_column, angle_now and the
//   rest of "what is showing" above. Whole letters or bending ones, as whole_letters says.
//   Nothing is drawn or sent.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: the letters and the wave must be set up (scene_scroller_start does it).
// Leaves: masks and tops filled in, all 320 of each.
static void SCENE_CODE(scroller, work_out_columns)(void) {
    scroller_make_masks(MESSAGE, message_column, letter_size, masks, STAGE_WIDTH);
    if (whole_letters) {
        scroller_wave_tops_by_letter(MESSAGE, message_column, letter_size, rest_row, swing, angle_now, angle_per_column, tops, STAGE_WIDTH);
    } else {
        scroller_wave_tops(rest_row, swing, angle_now, angle_per_column, tops, STAGE_WIDTH);
    }
}

// send_rows: makes some whole rows of the screen and sends them.
//
// What it does: makes the rows one after another, each 320 dots wide, and sends them: the
//   picture's dots through its table of colours, with the letters laid over on the rows they
//   can reach (rest_row - most_swing up to rest_row + most_swing + letter_height). It does
//   not wait for the painting: the caller chooses the moment.
// Parameters:
//   first_row   the first row to send: 0 to 479 (not checked)
//   end_row     the row after the last to send: more than first_row, at most 480 (not
//               checked)
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: masks and tops must have been worked out (work_out_columns), and the
//   picture unpacked. Not between screen_part_begin and screen_part_end (it uses them
//   itself).
// Leaves: row_dots holding the last row sent.
static void SCENE_CODE(scroller, send_rows)(int first_row, int end_row) {
    const rect_t part = {0, first_row, STAGE_WIDTH, end_row - first_row};
    screen_part_begin(part);
    for (int y = first_row; y < end_row; y++) {
        packed_colour_row(background + y * STAGE_WIDTH, background_colours, STAGE_WIDTH, row_dots);
        // Rows outside the band are only the picture: the letters can't reach them. The band
        // is from the highest a letter's top can be to the lowest its foot can be.
        if (y >= rest_row - most_swing && y < rest_row + most_swing + letter_height) {
            scroller_draw_row(masks, tops, letter_height, inks, y, STAGE_WIDTH, row_dots);
        }
        screen_part_dots(row_dots, STAGE_WIDTH);
    }
    screen_part_end();
}

// mix_colours: a colour part of the way from one colour to another.
//
// What it does: for each of red, green and blue, goes step parts out of steps of the way
//   from the first colour's amount to the second's (whole numbers: the division rounds
//   towards nought), and makes a 16-bit colour of the three.
// Parameters:
//   from, to   the two colours, each pointing at three bytes, 0 to 255: red, green, blue.
//              Only read. Neither may be NULL (not checked).
//   step       how far along: 0 gives from, and steps would give to. 0 to steps; any other
//              value is not checked.
//   steps      how many steps the whole way is: at least 1. Not checked: 0 divides by nought.
// Returns: the colour, 16 bits, in the wire's byte order.
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
static uint16_t SCENE_CODE(scroller, mix_colours)(const uint8_t *from, const uint8_t *to, int step, int steps) {
    uint8_t mixed[3];
    for (int i = 0; i < 3; i++) {
        mixed[i] = (uint8_t)(from[i] + (to[i] - from[i]) * step / steps);
    }
    return draw_wire_colour(draw_colour(mixed[0], mixed[1], mixed[2]));
}

// scene_scroller_start: the scene's start: sets up what its setup names and sends the screen.
//
// What it does: asks which setup the scene was started with (scenes_setup_given), unpacks
//   that setup's picture from flash into the room, sets the letters and the wave up, makes
//   the letters' colours (shaded from top to bottom through three colours), and sends the
//   whole screen. What each setup means (a line of the setups table above):
//     0                 over the sunset, a long slow wave travelling
//     1                 over Nullwave, bigger letters on a tighter, quicker wave
//     2                 over the city, a wave that stands still (follow the leader)
//     3 or more         goes round (3 is 0 again: the remainder after dividing by 3)
//     -1 (none given)   taken as setup 0
//   If the picture does not unpack (the PC tests check them all, so this can't happen) it
//   prints that and carries on.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), once,
//   just after copying this scene into RAM.
// Leaves: the whole room and "what is showing" set up for the frames.
void SCENE_CODE(scroller, scene_scroller_start)(void) {
    int setup = scenes_setup_given();
    // chosen is the setup's line of the table: eight numbers (the table's comment says which).
    const uint16_t *chosen = setups[setup >= 0 ? setup % SETUPS : 0];
    const packed_t *picture = &packed_pictures[chosen[0] % packed_pictures_count];  // [0] the picture
    letter_size = chosen[1];                            // [1] the letters' size
    letter_height = scroller_letter_height(letter_size);
    rest_row = chosen[2];                               // [2] the row their tops rest at
    most_swing = swing = chosen[3];                     // [3] the wave's swing, in rows
    angle_per_column = (uint16_t)(chosen[4] * 100);     // [4] angle a column, kept in hundreds
    angle_per_frame = (uint16_t)(chosen[5] * 100);      // [5] angle a frame, kept in hundreds
    whole_letters = chosen[7] != 0;                     // [7] whole letters, or bending

    if (packed_unpack(picture->packed, picture->packed_size, background, sizeof background) != sizeof background) {
        // The PC tests check every picture, so this can't happen.
        printf("scroller: picture %s did not unpack\n", picture->name);
    }
    for (int i = 0; i < 256; i++) {
        background_colours[i] = draw_wire_colour(picture->colours[i]);
    }

    // The letters' colours: three to pass through, from their tops, by their middles, to their
    // feet.
    static const uint8_t schemes[2][3][3] = {
        {{120, 255, 255}, {255, 255, 255}, {255, 60, 200}},     // cyan, white, pink
        {{255, 250, 120}, {255, 150, 0}, {230, 30, 60}},        // yellow, orange, red
    };
    const uint8_t (*scheme)[3] = schemes[chosen[6] % 2];    // [6] which colours
    // inks[n] is the colour of a letter's dots n down from its top. The top half goes evenly
    // from the first colour to the second, the bottom half from the second to the third.
    int half = letter_height / 2;
    for (int dots_down = 0; dots_down < letter_height; dots_down++) {
        inks[dots_down] = dots_down < half
                              ? mix_colours(scheme[0], scheme[1], dots_down, half)
                              : mix_colours(scheme[1], scheme[2], dots_down - half, letter_height - half);
    }

    // The first picture: the whole screen.
    work_out_columns();
    send_rows(0, STAGE_HEIGHT);
}

// scene_scroller_poke: a poke from the tune changes the wave.
//
// What it does: changes how far the wave swings the letters and how tight it is. Nothing is
//   drawn or sent here: the change shows from the next frame. The band of rows sent each
//   frame stays the same size.
// Parameters:
//   poke_number   the poke's number, which the loader hands on from the tune: 0 to 127. To this
//                 scene, which wave:
//                   0   flat: no swing
//                   1   half the setup's swing
//                   2   all of the setup's swing
//                   3   all of it, and twice as tight (a wave half as long)
//                 and round again (4 is 0: the remainder after dividing by 4). In 0, 1 and 2 the
//                 wave is as long as the setup made it. Any value a uint8_t can hold is taken the
//                 same way.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), between
//   frames, while this scene plays.
// Leaves: swing and angle_per_column changed.
void SCENE_CODE(scroller, scene_scroller_poke)(uint8_t poke_number) {
    // The setup's own angle a column: number [4] of its line of the table, kept in hundreds.
    uint16_t usual = (uint16_t)(setups[scenes_setup_given() >= 0 ? scenes_setup_given() % SETUPS : 0][4] * 100);
    switch (poke_number % 4) {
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

// scene_scroller_frame: one frame: the message moves on and the wave turns.
//
// What it does: moves the message on 3 columns, turns the wave, and sends the band of rows
//   the letters can reach, starting just after the glass's painting has passed the band's top
//   (steps 1 to 3 at the top of this file). Counts what it sent for the status line
//   (scenes_count_sent).
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), over
//   and over, after scene_scroller_start.
// Leaves: message_column and angle_now moved on, and masks and tops worked out for them.
void SCENE_CODE(scroller, scene_scroller_frame)(void) {
    // 1: on a few columns, round a little. The remainder brings the message round to its
    // start; the angle is 16 bits and goes round by itself (65,536 is a whole turn).
    message_column = (message_column + COLUMNS_A_FRAME) % (uint32_t)scroller_message_width(MESSAGE, letter_size);
    angle_now = (uint16_t)(angle_now + angle_per_frame);
    work_out_columns();

    // 2 and 3: the band, from just after the painting has passed its top. The band is one
    // piece, whole rows: its bytes are rows x 320 dots x 2 bytes a dot.
    int first_row = rest_row - most_swing, end_row = rest_row + most_swing + letter_height;
    screen_wait_for_line(first_row + 2);
    uint32_t start = time_us_32();
    send_rows(first_row, end_row);
    scenes_count_sent(1, (uint32_t)(end_row - first_row) * STAGE_WIDTH * 2, time_us_32() - start);
}
