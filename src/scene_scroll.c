// scene_scroll.c: the chip's own scrolling as a megademo scene (scenes.h).
//
// A card sits below a label strip held still at the top. Each frame the chip is told "show
// your memory from this line" (three bytes), and the card rolls up the screen with nothing
// else sent. See demo_scroll.c for the longer test this comes from.
//
// Its functions are marked SCENE_CODE(scroll, ...) and its variable SCENE_DATA(scroll, ...):
// kept in flash, and copied into the scenes' stretch of RAM only while this scene plays. It
// leaves the scrolling on when its time is up: the loader undoes that for the next scene.
//
// What it shows: a striped card rolling up the screen under a label that stays put.
// Its room: a whole picture of 16-bit dots, used once, to send the first picture.
// Each frame: no dots at all. One command to the chip, moving the card on two lines.
// Setup and pokes: not used.
// The sums: a count that goes round and round the card's lines.

#include "draw.h"
#include "pictures.h"
#include "scenes.h"
#include "screen.h"
#include "stage.h"
#include "text.h"

// The strip held still at the top, and the part below it that scrolls.
#define LABEL_DOWN 48
#define CARD_DOWN (STAGE_DOWN - LABEL_DOWN)

// Lines moved each frame.
#define LINES_A_FRAME 2

// The chip's memory line shown at the top of the scrolling part: LABEL_DOWN is "not scrolled
// at all", and the lines up to 479 are the rest of the card.
static int SCENE_DATA(scroll, top_line) = LABEL_DOWN;

// This scene's picture: a whole 16-bit one, though it is only needed once, to send the card.
static uint16_t SCENE_ROOM(scroll, dots)[STAGE_ACROSS * STAGE_DOWN];
static const picture_t picture = {dots, STAGE_ACROSS, STAGE_DOWN};

void SCENE_CODE(scroll, scene_scroll_start)(void) {
    // The card is drawn into the part of the picture below the label strip: a picture in its
    // own right, 320 across and 432 down, that starts 48 rows into the whole one.
    const picture_t card = {dots + LABEL_DOWN * STAGE_ACROSS, STAGE_ACROSS, CARD_DOWN};
    pictures_scroll_card(&card, true);
    draw_rect(&picture, 0, 0, STAGE_ACROSS, LABEL_DOWN, draw_wire_colour(draw_colour(0, 0, 0)));
    text_draw(&picture, 10, 10, "SCENE: SCROLL", 4, draw_wire_colour(draw_colour(255, 255, 255)));

    scenes_send_first_picture(&picture);

    // Hold the label's rows still; the rest will scroll.
    screen_scroll_area(LABEL_DOWN, 0);
}

void SCENE_CODE(scroll, scene_scroll_frame)(void) {
    top_line = LABEL_DOWN + (top_line - LABEL_DOWN + LINES_A_FRAME) % CARD_DOWN;
    // Sent near the bottom of a repaint; the chip takes it up at the top of the next.
    // Line 481 is in the short rest after the picture's last line (screen.h), so the change
    // lands between two repaints.
    screen_wait_for_line(481);
    screen_scroll_to(top_line);
}
