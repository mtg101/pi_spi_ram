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

// How many rows the strip held still at the top is, and how many the part below it that
// scrolls (432).
#define LABEL_HEIGHT 48
#define CARD_HEIGHT (STAGE_HEIGHT - LABEL_HEIGHT)

// Lines moved each frame.
#define LINES_A_FRAME 2

// The chip's memory line shown at the top of the scrolling part: LABEL_HEIGHT is "not scrolled
// at all", and the lines up to 479 are the rest of the card.
static int SCENE_DATA(scroll, top_line) = LABEL_HEIGHT;

// This scene's picture: a whole 16-bit one, though it is only needed once, to send the card.
// dots is the memory, in the wire's byte order; picture is the same memory with its width and
// height, which is what the drawing functions take (draw.h).
static uint16_t SCENE_ROOM(scroll, dots)[STAGE_WIDTH * STAGE_HEIGHT];
static const picture_t picture = {dots, STAGE_WIDTH, STAGE_HEIGHT};

// scene_scroll_start: the scene's start: sends the card and switches the chip's scrolling on.
//
// What it does: draws the label strip and the card in the room's picture, sends the whole
//   picture to the screen, and tells the chip which lines are to scroll: the top 48 rows (the
//   label) are held still and the 432 below them scroll. The setup is not used
//   (scenes_setup_given is not asked): every setup gives the same scene.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), once,
//   just after copying this scene into RAM.
// Leaves: the chip's scrolling switched on. The loader undoes that at the next cut
//   (screen_undo_tricks).
void SCENE_CODE(scroll, scene_scroll_start)(void) {
    // The card is drawn into the part of the picture below the label strip: a picture in its
    // own right, 320 across and 432 down, that starts 48 rows into the whole one.
    const picture_t card = {dots + LABEL_HEIGHT * STAGE_WIDTH, STAGE_WIDTH, CARD_HEIGHT};
    pictures_scroll_card(&card, true);
    draw_rect(&picture, 0, 0, STAGE_WIDTH, LABEL_HEIGHT, draw_wire_colour(draw_colour(0, 0, 0)));
    text_draw(&picture, 10, 10, "SCENE: SCROLL", 4, draw_wire_colour(draw_colour(255, 255, 255)));

    scenes_send_first_picture(&picture);

    // Hold the label's rows still; the rest will scroll.
    screen_scroll_area(LABEL_HEIGHT, 0);
}

// scene_scroll_frame: one frame: the card rolls up two lines.
//
// What it does: moves the card up two lines by sending the chip one short command, "show
//   your memory from this line". No dots are sent. Takes one repaint of the glass (the wait
//   for the painting sees to that).
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), over
//   and over, after scene_scroll_start.
// Leaves: top_line moved on two lines (round to 48 after 478), and the chip showing its
//   memory from that line.
void SCENE_CODE(scroll, scene_scroll_frame)(void) {
    // A count that goes round the card's lines. Taking LABEL_HEIGHT away makes it 0 to 431,
    // "how far the card has rolled"; 2 is added; the remainder after dividing by the card's
    // 432 lines brings it round; and LABEL_HEIGHT goes back on, since the chip wants the line
    // of its whole memory.
    top_line = LABEL_HEIGHT + (top_line - LABEL_HEIGHT + LINES_A_FRAME) % CARD_HEIGHT;
    // Sent near the bottom of a repaint; the chip takes it up at the top of the next.
    // Line 481 is in the short rest after the picture's last line (screen.h), so the change
    // lands between two repaints.
    screen_wait_for_line(481);
    screen_scroll_to(top_line);
}
