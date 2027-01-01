// scene_interlace.c: the whole screen moving at the glass's full rate, as a megademo scene
// (scenes.h).
//
// A whole picture is 307,200 bytes and takes two repaints of the glass to send, so anything
// that changes every dot can only show 29 new pictures a second. Old televisions had the
// same trouble and the same answer: interlacing. Send the even rows in one frame and the odd
// rows in the next. Each frame is then half the bytes, and just fits in one repaint: 58
// half-pictures a second.
//
// Measured 1 Jan 2027: 240 rows, each with its own "this is for row y" message, take 17.34
// thousandths of a second to send, and a repaint is 17.27 to 17.33. So it slips very slowly
// behind the painting and gives up one repaint every few seconds. And the sending fills the
// whole repaint: there is no time left to draw. This scene's effect needs no drawing: a still
// card wobbles like jelly. Screen row y shows card row y plus a swing that depends on y and
// on the time, so every row of the screen changes every frame, but each row sent is just a
// different row of the same card in the scene's room.
//
// What interlacing is bad at: thin horizontal lines. A line one row thick that moves an odd
// number of rows is drawn on the rows sent this frame while its old place, on the other rows,
// isn't wiped until the next: it flickers and shows double (seen by Russell, 1 Jan 2027, as
// "strobing lines"). Shapes many rows thick are fine. So this is a trick for scenes of big
// shapes and soft shading, not fine detail.
//
// No tearing: a row is never sent until the glass's painting has passed it, and a frame is
// only started if it can finish before the painting comes round to its last row again.
//
// What it shows: a striped card wobbling like jelly while it also rolls slowly upward.
// Its room: the card as a whole picture of 16-bit dots, and the wobble as a list of 256 swings.
// Each frame: 240 whole rows, the even ones or the odd ones, 153,600 bytes.
// Setup and pokes: not used.
// The sums: screen row y shows card row y + swing + frame_count, where the swing is a sine
//   wave 256 rows long that travels 3 rows a frame, and "+ frame_count" is the slow roll.
//   The swing's table is made once with the maths library's sinf, not sine_at as the other
//   scenes use.

#include <math.h>

#include "pico/stdlib.h"

#include "pictures.h"
#include "scenes.h"
#include "screen.h"
#include "stage.h"

// The wobble: one whole wave is WAVE_LENGTH rows long (and the table below has that many
// entries); the rows swing up to SWING_ROWS rows either way.
#define WAVE_LENGTH 256
#define SWING_ROWS 24

// How many frames have been sent (each is half the rows: its lowest bit says which half),
// and how long the last frame's sending took, in millionths of a second (0 until one is
// measured).
static uint32_t SCENE_DATA(interlace, frame_count) = 0;
static uint32_t SCENE_DATA(interlace, last_send_us) = 0;

// This scene's picture, a whole 16-bit one: the card, in the wire's byte order, a row at a
// time from the top. swings is the wobble as a table: one whole sine wave, swings[i] being
// how many rows (-24 to 24) to swing at step i of 256 along the wave. picture is the card's
// memory with its width and height, which is what the drawing functions take (draw.h).
static uint16_t SCENE_ROOM(interlace, dots)[STAGE_WIDTH * STAGE_HEIGHT];
static int8_t SCENE_ROOM(interlace, swings)[WAVE_LENGTH];
static const picture_t picture = {dots, STAGE_WIDTH, STAGE_HEIGHT};

// scene_interlace_start: the scene's start: sends the card and makes the wobble's table.
//
// What it does: draws the card in the room's picture (rubbing out its lines one row thick,
//   which interlacing can't show), works out the table of swings, sends the whole picture to
//   the screen, and tells the chip that full-width rows follow. The setup is not used
//   (scenes_setup_given is not asked): every setup gives the same scene.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), once,
//   just after copying this scene into RAM.
// Leaves: the card in dots and the wobble in swings, for every frame; and the chip told that
//   full-width rows follow (screen_rows_begin), as screen_send_row needs.
void SCENE_CODE(interlace, scene_interlace_start)(void) {
    // The scroll test's card: slanting stripes, a ball and a square.
    pictures_scroll_card(&picture, true);
    // The card has a pale line one row thick every 40 rows: the very thing interlacing can't
    // show. Each is rubbed out, by copying the row below over it.
    for (int y = 0; y < STAGE_HEIGHT; y += 40) {
        for (int x = 0; x < STAGE_WIDTH; x++) {
            dots[y * STAGE_WIDTH + x] = dots[(y + 1) * STAGE_WIDTH + x];
        }
    }
    // One whole sine wave, rounded to whole rows. This uses the maths library's sine (sinf,
    // which works in fractions and wants its angle in radians: 2 x pi to a whole turn). The
    // other scenes use sine_at and whole numbers (sine.h). Here it is done 256 times, once,
    // at the start, so its slowness doesn't matter.
    for (int i = 0; i < WAVE_LENGTH; i++) {
        swings[i] = (int8_t)lroundf(SWING_ROWS * sinf(2.0f * 3.14159265f * (float)i / WAVE_LENGTH));
    }
    scenes_send_first_picture(&picture);
    // Every row sent from here on is full width: said once.
    screen_rows_begin();
}

// scene_interlace_frame: one frame: half the screen's rows, wobbled.
//
// What it does: sends every other row of the screen (the even rows one frame, the odd rows
//   the next: 240 rows), each showing whichever row of the card the wobble puts there at this
//   moment. Nothing is drawn: each row sent is a row of the card as it stands. It keeps each
//   row behind the glass's painting, and puts the frame off for a repaint if it could not
//   finish before the painting came round again. Counts what it sent for the status line
//   (scenes_count_sent).
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), over
//   and over, after scene_interlace_start.
// Leaves: frame_count one more, and last_send_us holding how long this frame's sending took.
void SCENE_CODE(interlace, scene_interlace_frame)(void) {
    // How long the painting takes for one line (in thousand-millionths of a second) and for
    // a whole repaint (in millionths). Until a frame has been timed, the sending is guessed
    // to take one repaint.
    uint32_t line_ns = screen_ns_per_line();
    uint32_t repaint_us = (uint32_t)((uint64_t)line_ns * SCREEN_LINES_PER_REPAINT / 1000);
    if (last_send_us == 0) {
        last_send_us = repaint_us;
    }
    int first_row = (int)(frame_count & 1);   // 0 or 1: even rows one frame, odd rows the next

    // When did the painting last go past our first row, and how far behind it are we?
    uint64_t passed_us = screen_when_last_at_line(first_row);
    uint64_t behind_us = time_us_64() - passed_us;
    // By the last row we will have fallen further behind, by as much as our sending takes longer
    // than the painting takes to cover the same rows. If that would let the painting catch us up
    // from behind (a whole repaint later), wait for it to pass the top again.
    //
    // painting_us is how long the painting takes from our first row to our last (478 lines).
    // It next reaches our last row a repaint after that: painting_us + repaint_us after it
    // passed our first. We reach our last row about behind_us + last_send_us after it passed
    // our first. That must be the sooner, by 8 lines to be safe.
    uint32_t painting_us = (uint32_t)((uint64_t)line_ns * (STAGE_HEIGHT - 2) / 1000);
    if (behind_us + last_send_us > (uint64_t)painting_us + repaint_us - 8 * line_ns / 1000) {
        passed_us += repaint_us;
    }

    uint64_t start_us = 0;
    for (int y = first_row; y < STAGE_HEIGHT; y += 2) {
        // Not before the painting has passed this row: 2 lines past it.
        uint64_t clear_us = passed_us + (uint64_t)(y - first_row + 2) * line_ns / 1000;
        while (time_us_64() < clear_us) {
        }
        if (start_us == 0) {
            start_us = time_us_64();
        }
        // The whole effect: which row of the card this row of the screen shows. The row's own
        // number, plus the swing for this row at this moment, plus the slow roll.
        //
        // The swing is read from the table at y + 3 x frame_count, going round every 256: so
        // the wave is 256 rows long, and each frame it has moved 3 rows up the screen. The
        // roll adds one more row of the card each frame, so the card climbs a row a frame.
        //
        // C's % can give an answer below zero, so the second line brings it into 0 to 479.
        int card_row = y + swings[(uint32_t)(y + (int)frame_count * 3) % WAVE_LENGTH] + (int)(frame_count % STAGE_HEIGHT);
        card_row = ((card_row % STAGE_HEIGHT) + STAGE_HEIGHT) % STAGE_HEIGHT;
        screen_send_row(y, dots + card_row * STAGE_WIDTH);
    }
    last_send_us = (uint32_t)(time_us_64() - start_us);
    // 240 rows were sent. The bytes are 240 rows x 320 dots x 2 bytes a dot, and the half and
    // the two cancel: that is the only reason "dots across x rows down" is the right number.
    scenes_count_sent(STAGE_HEIGHT / 2, STAGE_WIDTH * STAGE_HEIGHT, last_send_us);
    frame_count++;
}
