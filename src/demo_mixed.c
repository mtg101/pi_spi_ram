// demo_mixed.c: a ball bouncing over an endless scrolling ground.
//
// The chip's own scrolling and "send only what changed", working together.
//
// The screen is in two parts. The top 48 lines are held still by the chip and show the frame
// rate. The other 432 scroll: the ground slides up, for ever, two lines every frame.
//
// How the scrolling part works. Think of the ground as a "world": a picture as wide as the
// screen and endlessly long. The chip's memory holds 432 rows of it, used as a ring: world row
// w is kept in ring row (w mod 432). The chip is told which ring row to show at the top, and
// shows the 432 from there, going round. Moving on by two world rows means: tell the chip to
// start two rows later, and draw two new world rows into the two ring rows that have just left
// the top, which are now the last two, at the bottom.
//
// The ball stays where it is on the screen while the ground moves under it. To the chip's
// memory that is a ball moving through the world, so every frame it is rubbed out (the ground
// mended) and drawn again further on.
//
// What is sent each frame, and when, so that nothing tears:
//   1. Early in the repaint: the new scroll position (three bytes). The chip takes it up when
//      its painting next starts from the top (found by experiment: screens.md).
//   2. Once the painting has passed below the ball: the two new rows of ground, then one
//      rectangle holding the ball's old place and its new one. None of it shows until the
//      next repaint, and by then the new scroll position is in force too.
//
// A hardware file. It draws in stage_picture (stage.h), in the wire's byte order.
//
// Three ways of counting rows are used below, and it matters which is meant:
//   a world row    counted from the start of the endless ground; it only ever grows
//   a ring row     where that world row is kept in the ring: the world row mod 432
//   a screen line  where it shows on the glass just now, which moves as the ground scrolls

#include <stdio.h>

#include "pico/stdlib.h"

#include "demos.h"
#include "draw.h"
#include "pictures.h"
#include "ram.h"
#include "screen.h"
#include "stage.h"
#include "text.h"

// How many rows the strip held still at the top is, and how many rows the ring below it is:
// the part that scrolls, 432 rows.
#define STRIP_HEIGHT 48
#define RING_HEIGHT (STAGE_HEIGHT - STRIP_HEIGHT)

// How many lines the ground moves each frame; and the ball: its radius in dots, and how many
// dots it moves across and down the screen each frame.
#define SCROLL_STEP 2
#define BALL_RADIUS 20
#define BALL_SPEED_X 3
#define BALL_SPEED_Y 2

// Where in a repaint the scroll position is sent: the line of the glass the painting must
// have reached. Early, while the painting is still in the strip at the top.
#define SCROLL_LINE 40

// The ring: the part of the Pico's picture below the strip, as a picture in its own right
// (320 across, 432 down, sharing stage_picture's memory from row 48 on). demo_mixed fills it
// in before anything else uses it.
static picture_t ring;

// send_world: sends a piece of the world from the Pico's picture to the screen.
//
// What it does: sends the rows from where they are kept in the ring, to the same place in
//   the chip's memory. Where the piece goes over the join in the ring (from ring row 431
//   back to 0) it is sent as two.
// Parameters:
//   x           the piece's first column: 0 to 319. Below 0, the part off the left of the
//               screen is left out.
//   width       how many dots wide. Any part off the side of the screen is left out; 0 or
//               less sends nothing.
//   first_row   the piece's first world row: 0 or more (not checked)
//   how_many    how many world rows, going down from there; 0 or less sends nothing
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static void __not_in_flash_func(send_world)(int x, int width, int first_row, int how_many) {
    while (how_many > 0) {
        // Where the first row is in the ring, and how many rows can go in one piece: all
        // that are left, or only as many as there are before the ring's last row.
        int ring_row = first_row % RING_HEIGHT;
        int piece = RING_HEIGHT - ring_row < how_many ? RING_HEIGHT - ring_row : how_many;
        rect_t part = {x, STRIP_HEIGHT + ring_row, width, piece};
        screen_send_part(&stage_picture, draw_rect_inside(&stage_picture, part));
        first_row += piece;
        how_many -= piece;
    }
}

// draw_ball: draws the ball in the ring.
//
// What it does: draws a disc of BALL_RADIUS in the Pico's picture: nothing is sent. It is
//   drawn three times, a ring's height apart: only the one (or the two halves) inside the
//   ring show, which takes care of a ball lying across the join.
// Parameters:
//   x         the column of the ball's centre. Any part of the ball off the side of the
//             picture is left out.
//   world_y   the world row of the ball's centre: 0 or more (not checked)
//   colour    the ball's colour, in the wire's byte order. Every value is a colour.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: demo_mixed must have filled in the ring.
static void __not_in_flash_func(draw_ball)(int x, int world_y, uint16_t colour) {
    int ring_y = world_y % RING_HEIGHT;
    draw_disc(&ring, x, ring_y - RING_HEIGHT, BALL_RADIUS, colour);
    draw_disc(&ring, x, ring_y, BALL_RADIUS, colour);
    draw_disc(&ring, x, ring_y + RING_HEIGHT, BALL_RADIUS, colour);
}

// show_strip: shows words in the strip at the top of the screen.
//
// What it does: rubs out what was there (a black rectangle 300 dots by 28) and writes the
//   new words in white at size 4, in the Pico's picture, then sends that rectangle to the
//   screen. Waits for the painting to be below the strip first, so it can take up to one
//   repaint: the sending is done long before the painting is back.
// Parameters:
//   words   what to show: text ending in a zero byte, only read. At most 12 letters fit in
//           the rectangle, and what runs on past its right-hand end is not sent. NULL shows
//           the empty black rectangle.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static void __not_in_flash_func(show_strip)(const char *words) {
    const rect_t place = {10, 10, 300, 28};
    draw_rect(&stage_picture, place.x, place.y, place.width, place.height, draw_wire_colour(draw_colour(0, 0, 0)));
    text_draw(&stage_picture, place.x, place.y, words, 4, draw_wire_colour(draw_colour(255, 255, 255)));
    // Sent once the painting is below the strip: it is done long before the painting is back.
    screen_wait_for_line(STRIP_HEIGHT + 12);
    screen_send_part(&stage_picture, place);
}

// demo_mixed: the demo of a ball bouncing over an endless scrolling ground.
//
// What it does: scrolls the ground with the chip's own scrolling and bounces a ball over it,
//   for ever (the top of the file says how). Twice a second it prints a status line with the
//   frames made, the average time to draw one and to send one (in millionths of a second),
//   the average bytes sent, and frames a second; and it shows the frames a second in the
//   strip at the top of the screen.
// Parameters: none.
// Returns: nothing (void), and it never returns: it loops for ever.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: stage_start.
// Leaves: the chip's scroll area set (the top 48 lines held still).
void __not_in_flash_func(demo_mixed)(void) {
    ring.dots = stage_picture.dots + STRIP_HEIGHT * STAGE_WIDTH;
    ring.width = STAGE_WIDTH;
    ring.height = RING_HEIGHT;

    const uint16_t ball_colour = draw_wire_colour(draw_colour(255, 220, 0));

    // The world row at the top of the scrolling part. It starts a few rounds of the ring in,
    // so that sums on it never go below zero.
    int top_row = 4 * RING_HEIGHT;

    // The ball: where it is on the screen (y counted from the top of the scrolling part).
    int ball_x = STAGE_WIDTH / 2, ball_y = RING_HEIGHT / 3;
    int speed_x = BALL_SPEED_X, speed_y = BALL_SPEED_Y;

    // To begin: an empty strip, the first 432 rows of ground, and the ball.
    draw_rect(&stage_picture, 0, 0, STAGE_WIDTH, STRIP_HEIGHT, draw_wire_colour(draw_colour(0, 0, 0)));
    pictures_ground(&ring, 0, STAGE_WIDTH, top_row, RING_HEIGHT, true);
    draw_ball(ball_x, top_row + ball_y, ball_colour);
    // The chip is told: hold the top 48 lines still (and none at the bottom), and show the
    // scrolling part starting from the line of its memory where world row top_row is kept
    // (its ring row, plus the strip's 48 lines above the ring).
    screen_scroll_area(STRIP_HEIGHT, 0);
    screen_scroll_to(STRIP_HEIGHT + top_row % RING_HEIGHT);
    screen_send_wire_picture(&stage_picture);

    // Counted since the last status line: frames made, millionths of a second spent drawing
    // and spent sending, and bytes sent.
    uint32_t frames = 0, draw_us = 0, send_us = 0, sent_bytes = 0;

    while (true) {
        uint32_t start = time_us_32();

        // 1. Rub the ball out: mend the ground where it was (the square that held it). was_row
        //    is the world row its centre was on: the top of the view plus how far down it.
        int was_x = ball_x, was_row = top_row + ball_y;
        pictures_ground(&ring, was_x - BALL_RADIUS, 2 * BALL_RADIUS + 1, was_row - BALL_RADIUS, 2 * BALL_RADIUS + 1, true);

        // 2. Move the world on, and draw the new rows of ground that come into view at the
        //    bottom (into the ring rows that have just left the top).
        int was_top = top_row;
        top_row += SCROLL_STEP;
        pictures_ground(&ring, 0, STAGE_WIDTH, top_row + RING_HEIGHT - SCROLL_STEP, SCROLL_STEP, true);

        // 3. Move the ball on the screen, turning it round at the edges (the speed is turned
        //    round and the ball put two steps back: one to undo the step, one to make this
        //    frame's move), and draw it at its new place in the world.
        ball_x += speed_x;
        ball_y += speed_y;
        if (ball_x < BALL_RADIUS || ball_x > STAGE_WIDTH - 1 - BALL_RADIUS) {
            speed_x = -speed_x;
            ball_x += 2 * speed_x;
        }
        if (ball_y < BALL_RADIUS || ball_y > RING_HEIGHT - 1 - BALL_RADIUS) {
            speed_y = -speed_y;
            ball_y += 2 * speed_y;
        }
        int now_row = top_row + ball_y;
        draw_ball(ball_x, now_row, ball_colour);

        // What changed around the ball, in the world: from the higher of the two places to the
        // lower, and from the leftmost to the rightmost.
        int first_row = (was_row < now_row ? was_row : now_row) - BALL_RADIUS;
        int last_row = (was_row > now_row ? was_row : now_row) + BALL_RADIUS;
        int left = (was_x < ball_x ? was_x : ball_x) - BALL_RADIUS;
        int right = (was_x > ball_x ? was_x : ball_x) + BALL_RADIUS;
        uint32_t drawn = time_us_32();

        // Early in the repaint: the new scroll position.
        screen_wait_for_line(SCROLL_LINE);
        uint32_t sending = time_us_32();
        screen_scroll_to(STRIP_HEIGHT + top_row % RING_HEIGHT);
        uint32_t scroll_sent = time_us_32();

        // Then wait until the painting is a few lines below everything about to change, as
        // the screen stands in this repaint (the old scroll position still holds), and send.
        // last_row - was_top is how far down the scrolling part the lowest changed row shows
        // just now; the strip's 48 lines are above that; then one more to be past it, and 4
        // to spare.
        int below = STRIP_HEIGHT + (last_row - was_top) + 1 + 4;
        screen_wait_for_line(below > SCREEN_LAST_LINE ? SCREEN_LAST_LINE : below);
        uint32_t waited = time_us_32();
        send_world(0, STAGE_WIDTH, top_row + RING_HEIGHT - SCROLL_STEP, SCROLL_STEP);
        send_world(left, right - left + 1, first_row, last_row - first_row + 1);
        draw_us += drawn - start;
        send_us += (scroll_sent - sending) + (time_us_32() - waited);
        // Bytes: 3 for the scroll command, two a dot for the new rows of ground, two a dot
        // for the rectangle round the ball.
        sent_bytes += 3 + (uint32_t)(SCROLL_STEP * STAGE_WIDTH * 2) + (uint32_t)((right - left + 1) * (last_row - first_row + 1) * 2);
        frames++;

        if (!stage_status_due()) {
            continue;
        }
        uint32_t fps_x100 = stage_fps_x100(frames);
        char what[160];
        snprintf(what, sizeof what, "mixed: %lu frames, each drawn in %lu us, %lu bytes sent in %lu us, fps %lu.%02lu",
                 (unsigned long)frames, (unsigned long)(draw_us / frames), (unsigned long)(sent_bytes / frames),
                 (unsigned long)(send_us / frames), (unsigned long)(fps_x100 / 100), (unsigned long)(fps_x100 % 100));
        stage_print_status(what);
        snprintf(what, sizeof what, "%lu.%02lu FPS", (unsigned long)(fps_x100 / 100), (unsigned long)(fps_x100 % 100));
        show_strip(what);
        frames = 0;
        draw_us = 0;
        send_us = 0;
        sent_bytes = 0;
    }
}
