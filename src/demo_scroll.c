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

#include <stdio.h>

#include "pico/stdlib.h"

#include "demos.h"
#include "pictures.h"
#include "ram.h"
#include "screen.h"
#include "stage.h"
#include "text.h"

// The strip held still at the top, and the part below it that scrolls.
#define LABEL_DOWN 48
#define CARD_DOWN (STAGE_DOWN - LABEL_DOWN)

#define WAYS 4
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

// Draws the label strip in the Pico's picture and sends it.
static void __not_in_flash_func(show_label)(const char *label) {
    const rect_t strip = {0, 0, STAGE_ACROSS, LABEL_DOWN};
    draw_rect(&stage_picture, 0, 0, STAGE_ACROSS, LABEL_DOWN, draw_wire_colour(draw_colour(0, 0, 0)));
    text_draw(&stage_picture, 10, 10, label, 4, draw_wire_colour(draw_colour(255, 255, 255)));
    // Full width, so it goes down the screen slower than the painting: send it just after the
    // painting has passed its top.
    screen_wait_for_line(4);
    screen_send_part(&stage_picture, strip);
}

void __not_in_flash_func(demo_scroll)(void) {
    // The card is drawn into the part of the picture below the label strip: a picture in its
    // own right, 320 across and 432 down, that starts 48 rows into the whole one.
    const picture_t card = {stage_picture.dots + LABEL_DOWN * STAGE_ACROSS, STAGE_ACROSS, CARD_DOWN};
    pictures_scroll_card(&card, true);
    draw_rect(&stage_picture, 0, 0, STAGE_ACROSS, LABEL_DOWN, draw_wire_colour(draw_colour(0, 0, 0)));
    screen_send_wire_picture(&stage_picture);
    screen_scroll_area(LABEL_DOWN, 0);

    // The chip's memory line shown at the top of the scrolling part: LABEL_DOWN is "not
    // scrolled at all", and the lines up to 479 are the rest of the card.
    int position = LABEL_DOWN;
    unsigned shown_way = WAYS;      // none yet
    uint32_t frames = 0;

    while (true) {
        // Six seconds (twelve status lines) of each way.
        unsigned way = (stage_lines_printed() / 12) % WAYS;
        if (way != shown_way) {
            show_label(ways[way].label);
            shown_way = way;
        }

        if (ways[way].step == 0) {
            // A still spell: two commands every repaint, the second at the line given.
            screen_wait_for_line(LABEL_DOWN + CARD_DOWN / 2);
            screen_scroll_to(LABEL_DOWN + CARD_DOWN / 2);
            screen_wait_for_line(ways[way].line);
            screen_scroll_to(LABEL_DOWN);
            position = LABEL_DOWN;
        } else {
            position = LABEL_DOWN + (position - LABEL_DOWN + ways[way].step) % CARD_DOWN;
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
