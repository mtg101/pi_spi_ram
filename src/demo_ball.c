// demo_ball.c: a bouncing ball, sending only what changes.
//
// A ball bounces around the whole screen. For each new position, only a small rectangle is
// sent: the one that holds where the ball was and where it is now. That is about 4,000 bytes
// in place of the whole picture's 307,200, so there is time for a new position at every
// repaint of the glass (about 58 a second), not every other one.
//
// Each rectangle is sent just after the glass's painting has passed below it, so the painting
// never catches a change half-made: no tearing.

#include <stdio.h>

#include "pico/stdlib.h"

#include "demos.h"
#include "draw.h"
#include "pictures.h"
#include "ram.h"
#include "screen.h"
#include "stage.h"

// The ball: how big, and how far it moves across and down at each step.
#define BALL_RADIUS 20
#define BALL_SPEED_X 3
#define BALL_SPEED_Y 4

// The rectangle a ball at (x, y) takes up.
static rect_t __not_in_flash_func(ball_rect)(int x, int y) {
    rect_t rect = {x - BALL_RADIUS, y - BALL_RADIUS, 2 * BALL_RADIUS + 1, 2 * BALL_RADIUS + 1};
    return rect;
}

void __not_in_flash_func(demo_ball)(void) {
    const picture_t *picture = &stage_picture;

    // The whole backdrop, once.
    const rect_t all = {0, 0, STAGE_ACROSS, STAGE_DOWN};
    const uint16_t ball_colour = draw_wire_colour(draw_colour(255, 220, 0));
    pictures_backdrop(picture, all, true);
    screen_send_wire_picture(picture);

    int ball_x = STAGE_ACROSS / 2, ball_y = STAGE_DOWN / 3;
    int speed_x = BALL_SPEED_X, speed_y = BALL_SPEED_Y;
    uint32_t frames = 0, draw_us = 0, send_us = 0, sent_bytes = 0;

    while (true) {
        uint32_t start = time_us_32();

        // Move the ball, turning it round at the edges.
        rect_t was = ball_rect(ball_x, ball_y);
        ball_x += speed_x;
        ball_y += speed_y;
        if (ball_x < BALL_RADIUS || ball_x > STAGE_ACROSS - 1 - BALL_RADIUS) {
            speed_x = -speed_x;
            ball_x += 2 * speed_x;
        }
        if (ball_y < BALL_RADIUS || ball_y > STAGE_DOWN - 1 - BALL_RADIUS) {
            speed_y = -speed_y;
            ball_y += 2 * speed_y;
        }

        // In the Pico's picture: mend the backdrop where the ball was, draw it where it is.
        pictures_backdrop(picture, was, true);
        draw_disc(picture, ball_x, ball_y, BALL_RADIUS, ball_colour);

        // What changed on the screen: one rectangle holding both the old place and the new.
        rect_t changed = draw_rect_inside(picture, draw_rect_around(was, ball_rect(ball_x, ball_y)));
        uint32_t drawn = time_us_32();

        // Wait until the painting is a few lines below the rectangle (or, for one at the very
        // bottom, in the short rest after the last line), then send it. It is narrow, so it
        // is all sent long before the painting comes round to it again.
        int below = changed.y + changed.down + 4;
        screen_wait_for_line(below > SCREEN_LAST_LINE ? SCREEN_LAST_LINE : below);
        uint32_t waited = time_us_32();
        screen_send_part(picture, changed);
        draw_us += drawn - start;
        send_us += time_us_32() - waited;
        sent_bytes += (uint32_t)(changed.across * changed.down * 2);
        frames++;

        if (!stage_status_due()) {
            continue;       // not time for a status line yet: straight on to the next position
        }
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
