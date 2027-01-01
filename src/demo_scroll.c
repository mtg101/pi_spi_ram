// demo_scroll.c: the whole picture scrolled by the screen's chip.
//
// The chip can show its memory starting from any line: tell it "start from line 100" and the
// picture appears higher up, with what went off the top coming round at the bottom. Nothing is
// sent but that one small command (three bytes), so the screen moves for almost no work.
// Upright, it scrolls up and down.
//
// The chip can also hold some lines still at the top and bottom while the rest scrolls. Here
// the top 48 lines are held still and carry a label saying which spell is running.
//
// This demo is a test of when the chip takes up a new scroll position. One still card is sent
// once. Then, six seconds each, turn about: a slow scroll (1 line a frame), and three still
// spells, A, B and C. In a still spell two commands are sent every repaint: "show from half-way
// down the card" when the painting is half-way down the screen, then "show from the card's
// top" at a later line, different in each spell (440, 481, and 4 of the next repaint).
//
// If the chip took up a new position at once, the screen would show the top half of the card
// twice. If it notes the position and takes it up at one fixed moment in each repaint, the
// screen shows the whole card, the normal way round when "the card's top" was the last command
// before that moment, and with its halves swapped when "half-way down" was.
//
// A hardware file. It draws in stage_picture (stage.h), in the wire's byte order. What was
// found is written up in screens.md.

#include <stdio.h>

#include "pico/stdlib.h"

#include "demos.h"
#include "pictures.h"
#include "ram.h"
#include "screen.h"
#include "stage.h"
#include "text.h"

// How many rows the strip held still at the top is (it carries the label), and how many rows
// the card below it is: the part that scrolls, 432 rows.
#define LABEL_HEIGHT 48
#define CARD_HEIGHT (STAGE_HEIGHT - LABEL_HEIGHT)

// How many ways of scrolling are tried, turn about: the lines of the table below.
#define WAYS 4

// The ways: the slow scroll, then the three still spells. "line" is a line of the glass, 0 to
// 483 (480 to 483 are the short rest after the picture: screen.h). In a still spell it is
// where the painting is when "show from the card's top" is sent. In the slow scroll only one
// command is sent each frame, and it is where the painting is then.
static const struct {
    const char *name;       // for the status line
    const char *label;      // for the screen
    int step;               // lines moved each frame; 0 for a still spell
    int line;               // where the painting should be when the (second) command is sent
} ways[WAYS] = {
    {"slow_1_a_frame", "SLOW SCROLL", 1, 481},
    {"still_A_second_command_at_440", "A: 440", 0, 440},
    {"still_B_second_command_at_481", "B: 481", 0, 481},
    {"still_C_second_command_at_4", "C: 4", 0, 4},
};

// show_label: shows words in the label strip at the top of the screen.
//
// What it does: draws the label strip (the top LABEL_HEIGHT rows) in the Pico's picture, black
//   with white letters, and sends it to the screen. Waits for the painting to reach line 4
//   first, so it can take up to one repaint. (The strip is full width, so it goes down the
//   screen slower than the painting: it is sent just after the painting has passed its top.)
// Parameters:
//   label   the words to show, in capitals, at size 4: text ending in a zero byte, only
//           read. At most 13 letters fit across the screen, and more are cut off at the
//           edge. NULL shows an empty black strip.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static void __not_in_flash_func(show_label)(const char *label) {
    const rect_t strip = {0, 0, STAGE_WIDTH, LABEL_HEIGHT};
    draw_rect(&stage_picture, 0, 0, STAGE_WIDTH, LABEL_HEIGHT, draw_wire_colour(draw_colour(0, 0, 0)));
    text_draw(&stage_picture, 10, 10, label, 4, draw_wire_colour(draw_colour(255, 255, 255)));
    // Full width, so it goes down the screen slower than the painting: send it just after the
    // painting has passed its top.
    screen_wait_for_line(4);
    screen_send_part(&stage_picture, strip);
}

// demo_scroll: the demo of the chip's own scrolling.
//
// What it does: sends one still card, then has the chip scroll it in four ways turn about,
//   six seconds each, for ever (the top of the file says what the ways are and what they
//   test). Twice a second it prints a status line naming the way that is running, with the
//   frames made and frames a second.
// Parameters: none.
// Returns: nothing (void), and it never returns: it loops for ever.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: stage_start.
// Leaves: the chip's scroll area set (the top 48 lines held still).
void __not_in_flash_func(demo_scroll)(void) {
    // The card is drawn into the part of the picture below the label strip: a picture in its
    // own right, 320 across and 432 down, that starts 48 rows into the whole one.
    const picture_t card = {stage_picture.dots + LABEL_HEIGHT * STAGE_WIDTH, STAGE_WIDTH, CARD_HEIGHT};
    pictures_scroll_card(&card, true);
    draw_rect(&stage_picture, 0, 0, STAGE_WIDTH, LABEL_HEIGHT, draw_wire_colour(draw_colour(0, 0, 0)));
    screen_send_wire_picture(&stage_picture);
    screen_scroll_area(LABEL_HEIGHT, 0);      // the top 48 lines held still, none at the bottom

    // The chip's memory line shown at the top of the scrolling part: LABEL_HEIGHT is "not
    // scrolled at all", and the lines up to 479 are the rest of the card.
    int position = LABEL_HEIGHT;
    unsigned shown_way = WAYS;      // the way whose label is on the screen; WAYS means none yet
    uint32_t frames = 0;            // frames made since the last status line

    while (true) {
        // Six seconds (twelve status lines) of each way: the count of status lines printed
        // is the clock. Dividing by 12 gives a number that goes up every six seconds, and
        // "% WAYS" (the remainder) brings it round to 0 again after the last way.
        unsigned way = (stage_lines_printed() / 12) % WAYS;
        if (way != shown_way) {
            show_label(ways[way].label);
            shown_way = way;
        }

        if (ways[way].step == 0) {
            // A still spell: two commands every repaint, the second at the line given.
            screen_wait_for_line(LABEL_HEIGHT + CARD_HEIGHT / 2);
            screen_scroll_to(LABEL_HEIGHT + CARD_HEIGHT / 2);
            screen_wait_for_line(ways[way].line);
            screen_scroll_to(LABEL_HEIGHT);
            position = LABEL_HEIGHT;
        } else {
            // Move on by the step. The sum is done on how far into the card the position is
            // (0 to 431), so that "% CARD_HEIGHT" takes it from the card's last line back to
            // its first; then the strip's 48 lines are added back on.
            position = LABEL_HEIGHT + (position - LABEL_HEIGHT + ways[way].step) % CARD_HEIGHT;
            screen_wait_for_line(ways[way].line);
            screen_scroll_to(position);
        }
        frames++;

        if (!stage_status_due()) {
            continue;
        }
        uint32_t fps_x100 = stage_fps_x100(frames);
        char what[120];
        snprintf(what, sizeof what, "scroll %s: %lu frames, fps %lu.%02lu", ways[way].name,
                 (unsigned long)frames, (unsigned long)(fps_x100 / 100), (unsigned long)(fps_x100 % 100));
        stage_print_status(what);
        frames = 0;
    }
}
