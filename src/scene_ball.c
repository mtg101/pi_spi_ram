// scene_ball.c: the bouncing ball as a megademo scene (scenes.h).
//
// The same ball as demo_ball.c: each frame it sends only the rectangle that changed, just
// after the glass's painting has passed below it. What's different is where it lives. Its
// functions are marked SCENE_CODE(ball, ...) and its variables SCENE_DATA(ball, ...), so they
// are kept in flash and copied into the scenes' stretch of RAM only while this scene plays.

#include "draw.h"
#include "pictures.h"
#include "scenes.h"
#include "screen.h"
#include "stage.h"

// The ball: how big, and how far it moves across and down at each step.
#define BALL_RADIUS 20
#define BALL_SPEED_X 3
#define BALL_SPEED_Y 4

// Where the ball is and which way it is going. Back at these values at every load.
static int SCENE_DATA(ball, ball_x) = STAGE_ACROSS / 2;
static int SCENE_DATA(ball, ball_y) = STAGE_DOWN / 3;
static int SCENE_DATA(ball, speed_x) = BALL_SPEED_X;
static int SCENE_DATA(ball, speed_y) = BALL_SPEED_Y;

// This scene's picture: a whole 16-bit one, its copy of what the screen shows.
static uint16_t SCENE_ROOM(ball, dots)[STAGE_ACROSS * STAGE_DOWN];
static const picture_t picture = {dots, STAGE_ACROSS, STAGE_DOWN};

// The rectangle a ball at (x, y) takes up.
static rect_t SCENE_CODE(ball, ball_rect)(int x, int y) {
    rect_t rect = {x - BALL_RADIUS, y - BALL_RADIUS, 2 * BALL_RADIUS + 1, 2 * BALL_RADIUS + 1};
    return rect;
}

// Which colour the ball is: 0 to 3. A poke from the tune changes it.
static uint8_t SCENE_DATA(ball, colour) = 0;

static uint16_t SCENE_CODE(ball, ball_colour)(void) {
    switch (colour) {
    case 1:
        return draw_wire_colour(draw_colour(255, 40, 160));    // pink
    case 2:
        return draw_wire_colour(draw_colour(0, 230, 255));     // cyan
    case 3:
        return draw_wire_colour(draw_colour(255, 255, 255));   // white
    default:
        return draw_wire_colour(draw_colour(255, 220, 0));     // yellow
    }
}

// A poke from the tune: the ball takes colour number "value" (and round again after 3). It
// shows at the next frame, when the ball is drawn in its new place.
void SCENE_CODE(ball, scene_ball_poke)(uint8_t value) {
    colour = value % 4;
}

void SCENE_CODE(ball, scene_ball_start)(void) {
    // The whole backdrop, with the ball on it.
    const rect_t all = {0, 0, STAGE_ACROSS, STAGE_DOWN};
    pictures_backdrop(&picture, all, true);
    draw_disc(&picture, ball_x, ball_y, BALL_RADIUS, ball_colour());
    scenes_first_picture(&picture);
}

void SCENE_CODE(ball, scene_ball_frame)(void) {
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
    pictures_backdrop(&picture, was, true);
    draw_disc(&picture, ball_x, ball_y, BALL_RADIUS, ball_colour());

    // What changed on the screen: one rectangle holding both the old place and the new.
    rect_t changed = draw_inside(&picture, draw_around(was, ball_rect(ball_x, ball_y)));

    // Wait until the painting is a few lines below the rectangle (or, for one at the very
    // bottom, in the short rest after the last line), then send it. It is narrow, so it is
    // all sent long before the painting comes round to it again.
    int below = changed.y + changed.down + 4;
    screen_wait_for_line(below > 483 ? 483 : below);
    screen_send_part(&picture, changed);
}
