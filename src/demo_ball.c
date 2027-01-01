// demo_ball.c: a bouncing ball, sending only what changes.
//
// A ball bounces around the whole screen. For each new position, only a small rectangle is
// sent: the one that holds where the ball was and where it is now. That is about 4,000 bytes
// in place of the whole picture's 307,200, so there is time for a new position at every
// repaint of the glass (about 58 a second), not every other one.
//
// Each rectangle is sent just after the glass's painting has passed below it, so the painting
// never catches a change half-made: no tearing.
//
// A hardware file. It draws in stage_picture (stage.h), in the wire's byte order.

#include <stdio.h>

#include "pico/stdlib.h"

#include "demos.h"
#include "draw.h"
#include "pictures.h"
#include "ram.h"
#include "screen.h"
#include "stage.h"

// The ball: its radius in dots (so it is 41 dots wide), and how many dots it moves across
// and down at each step (one step a frame).
#define BALL_RADIUS 20
#define BALL_SPEED_X 3
#define BALL_SPEED_Y 4

// ball_rect: works out the rectangle a ball takes up.
//
// What it does: gives a square 2 x BALL_RADIUS + 1 dots each way (41), with the centre dot
//   in the middle. A sum only: nothing is drawn.
// Parameters:
//   x, y   the ball's centre: column x of row y. Any numbers: the rectangle may hang off
//          the picture (draw_rect_inside trims it).
// Returns: the rectangle.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static rect_t __not_in_flash_func(ball_rect)(int x, int y) {
    rect_t rect = {x - BALL_RADIUS, y - BALL_RADIUS, 2 * BALL_RADIUS + 1, 2 * BALL_RADIUS + 1};
    return rect;
}

// demo_ball: the demo of a bouncing ball, sending only what changes.
//
// What it does: bounces a ball around the whole screen for ever, sending only the rectangle
//   that changed (the top of the file says how). Twice a second it prints a status line with
//   the frames made, the average time to draw one and to send one (in millionths of a
//   second), the average bytes sent, and frames a second.
// Parameters: none.
// Returns: nothing (void), and it never returns: it loops for ever.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: stage_start.
void __not_in_flash_func(demo_ball)(void) {
    const picture_t *picture = &stage_picture;

    // The whole backdrop, once. (true: drawn in the wire's byte order, ready to send.)
    const rect_t whole_screen = {0, 0, STAGE_WIDTH, STAGE_HEIGHT};
    const uint16_t ball_colour = draw_wire_colour(draw_colour(255, 220, 0));
    pictures_backdrop(picture, whole_screen, true);
    screen_send_wire_picture(picture);

    // The ball's centre, and how far it moves each frame (a speed goes negative when the
    // ball is heading left or up).
    int ball_x = STAGE_WIDTH / 2, ball_y = STAGE_HEIGHT / 3;
    int speed_x = BALL_SPEED_X, speed_y = BALL_SPEED_Y;
    // Counted since the last status line: frames made, millionths of a second spent drawing
    // and spent sending, and bytes of dots sent.
    uint32_t frames = 0, draw_us = 0, send_us = 0, sent_bytes = 0;

    while (true) {
        uint32_t start = time_us_32();

        // Move the ball, turning it round at the edges: if the step took any of it off the
        // picture, the speed is turned round and the ball put two steps back the other way
        // (one to undo the step, one to make this frame's move).
        rect_t old_place = ball_rect(ball_x, ball_y);
        ball_x += speed_x;
        ball_y += speed_y;
        if (ball_x < BALL_RADIUS || ball_x > STAGE_WIDTH - 1 - BALL_RADIUS) {
            speed_x = -speed_x;
            ball_x += 2 * speed_x;
        }
        if (ball_y < BALL_RADIUS || ball_y > STAGE_HEIGHT - 1 - BALL_RADIUS) {
            speed_y = -speed_y;
            ball_y += 2 * speed_y;
        }

        // In the Pico's picture: mend the backdrop where the ball was, draw it where it is.
        pictures_backdrop(picture, old_place, true);
        draw_disc(picture, ball_x, ball_y, BALL_RADIUS, ball_colour);

        // What changed on the screen: one rectangle holding both the old place and the new.
        rect_t changed =
            draw_rect_inside(picture, draw_rect_around(old_place, ball_rect(ball_x, ball_y)));
        uint32_t drawn = time_us_32();

        // Wait until the painting is a few lines below the rectangle (or, for one at the very
        // bottom, in the short rest after the last line), then send it. It is narrow, so it
        // is all sent long before the painting comes round to it again.
        int below = changed.y + changed.height + 4;
        screen_wait_for_line(below > SCREEN_LAST_LINE ? SCREEN_LAST_LINE : below);
        uint32_t waited = time_us_32();
        screen_send_part(picture, changed);
        draw_us += drawn - start;
        send_us += time_us_32() - waited;
        sent_bytes += (uint32_t)(changed.width * changed.height * 2);    // two bytes a dot
        frames++;

        if (!stage_status_due()) {
            continue;       // not time for a status line yet: straight on to the next position
        }
        // The status line: averages for one frame, so each total is divided by the frames.
        // fps_x100 is frames a second times a hundred, printed as whole part and hundredths.
        uint32_t fps_x100 = stage_fps_x100(frames);
        char what[160];
        snprintf(what, sizeof what, "ball: %lu frames, each drawn in %lu us, %lu bytes sent in %lu us, fps %lu.%02lu",
                 (unsigned long)frames, (unsigned long)(draw_us / frames), (unsigned long)(sent_bytes / frames),
                 (unsigned long)(send_us / frames), (unsigned long)(fps_x100 / 100), (unsigned long)(fps_x100 % 100));
        stage_print_status(what);
        frames = 0;
        draw_us = 0;
        send_us = 0;
        sent_bytes = 0;
    }
}
