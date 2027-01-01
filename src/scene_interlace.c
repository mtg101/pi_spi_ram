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
// The sums: screen row y shows card row y + swing + frame, where the swing is a sine wave
//   256 rows long that travels 3 rows a frame, and "+ frame" is the slow roll.

#include <math.h>

#include "pico/stdlib.h"

#include "pictures.h"
#include "scenes.h"
#include "screen.h"
#include "stage.h"

// The swing: one whole wave is WAVE entries; the rows swing up to SWING rows either way.
#define WAVE 256
#define SWING 24

// Which frame this is, and how long the last frame's sending took (0 until one is measured).
static uint32_t SCENE_DATA(interlace, frame) = 0;
static uint32_t SCENE_DATA(interlace, last_send_us) = 0;

// This scene's picture, a whole 16-bit one, and the table of the swing.
static uint16_t SCENE_ROOM(interlace, dots)[STAGE_ACROSS * STAGE_DOWN];
static int8_t SCENE_ROOM(interlace, wave)[WAVE];
static const picture_t picture = {dots, STAGE_ACROSS, STAGE_DOWN};

void SCENE_CODE(interlace, scene_interlace_start)(void) {
    // The scroll test's card: slanting stripes, a ball and a square.
    pictures_scroll_card(&picture, true);
    // The card has a pale line one row thick every 40 rows: the very thing interlacing can't
    // show. Each is rubbed out, by copying the row below over it.
    for (int y = 0; y < STAGE_DOWN; y += 40) {
        for (int x = 0; x < STAGE_ACROSS; x++) {
            dots[y * STAGE_ACROSS + x] = dots[(y + 1) * STAGE_ACROSS + x];
        }
    }
    for (int i = 0; i < WAVE; i++) {
        wave[i] = (int8_t)lroundf(SWING * sinf(2.0f * 3.14159265f * (float)i / WAVE));
    }
    scenes_send_first_picture(&picture);
    // Every row sent from here on is full width: said once.
    screen_rows_begin();
}

void SCENE_CODE(interlace, scene_interlace_frame)(void) {
    uint32_t line_ns = screen_ns_per_line();
    uint32_t repaint_us = (uint32_t)((uint64_t)line_ns * SCREEN_LINES_PER_REPAINT / 1000);
    if (last_send_us == 0) {
        last_send_us = repaint_us;
    }
    int first_row = (int)(frame & 1);   // even rows one frame, odd rows the next

    // When did the painting last go past our first row, and how far behind it are we?
    uint64_t passed_us = screen_when_last_at_line(first_row);
    uint64_t behind_us = time_us_64() - passed_us;
    // By the last row we will have fallen further behind, by as much as our sending takes longer
    // than the painting takes to cover the same rows. If that would let the painting catch us up
    // from behind (a whole repaint later), wait for it to pass the top again.
    uint32_t painting_us = (uint32_t)((uint64_t)line_ns * (STAGE_DOWN - 2) / 1000);
    if (behind_us + last_send_us > (uint64_t)painting_us + repaint_us - 8 * line_ns / 1000) {
        passed_us += repaint_us;
    }

    uint64_t start_us = 0;
    for (int y = first_row; y < STAGE_DOWN; y += 2) {
        // Not before the painting has passed this row.
        uint64_t clear_us = passed_us + (uint64_t)(y - first_row + 2) * line_ns / 1000;
        while (time_us_64() < clear_us) {
        }
        if (start_us == 0) {
            start_us = time_us_64();
        }
        // The whole effect: which row of the card this row of the screen shows. The row's own
        // number, plus the swing for this row at this moment, plus the slow roll. C's % can
        // give an answer below zero, so the second line brings it into 0 to 479.
        int card_row = y + wave[(uint32_t)(y + (int)frame * 3) % WAVE] + (int)(frame % STAGE_DOWN);
        card_row = ((card_row % STAGE_DOWN) + STAGE_DOWN) % STAGE_DOWN;
        screen_send_row(y, dots + card_row * STAGE_ACROSS);
    }
    last_send_us = (uint32_t)(time_us_64() - start_us);
    scenes_count_sent(STAGE_DOWN / 2, STAGE_ACROSS * STAGE_DOWN, last_send_us);
    frame++;
}
