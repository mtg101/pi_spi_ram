// scene_ball.c: the bouncing ball as a megademo scene (scenes.h).
//
// The same ball as demo_ball.c: each frame it sends only the rectangle that changed, just
// after the glass's painting has passed below it. What's different is where it lives. Its
// functions are marked SCENE_CODE(ball, ...) and its variables SCENE_DATA(ball, ...), so they
// are kept in flash and copied into the scenes' stretch of RAM only while this scene plays.
//
// What it shows: a ball bouncing round the whole screen over a blue backdrop with pale lines.
// Its room: a whole picture of 16-bit dots, 307,200 bytes, its copy of what the screen shows.
// Each frame: the backdrop is mended where the ball was, the ball is drawn in its new place,
//   and the one rectangle that holds both is sent (about 4,000 bytes).
// Setup: not used. Poke: the ball's colour, one of four.
// The sums: add the speed to the place; at an edge, turn the speed round.

#include "draw.h"
#include "pictures.h"
#include "scenes.h"
#include "screen.h"
#include "stage.h"

// The ball: its radius in dots (so it is 41 dots across, counting its middle), and how many
// dots it moves across and down each frame.
#define BALL_RADIUS 20
#define BALL_SPEED_X 3
#define BALL_SPEED_Y 4

// Where the ball's middle is (column ball_x of row ball_y), and how many dots it moves each
// frame: speed_x across (below zero is leftward), speed_y down (below zero is upward). Back
// at these values at every load.
static int SCENE_DATA(ball, ball_x) = STAGE_WIDTH / 2;
static int SCENE_DATA(ball, ball_y) = STAGE_HEIGHT / 3;
static int SCENE_DATA(ball, speed_x) = BALL_SPEED_X;
static int SCENE_DATA(ball, speed_y) = BALL_SPEED_Y;

// This scene's picture: a whole 16-bit one, its copy of what the screen shows. dots is the
// memory, in the wire's byte order, a row at a time from the top; picture is the same memory
// with its width and height, which is what the drawing functions take (draw.h).
static uint16_t SCENE_ROOM(ball, dots)[STAGE_WIDTH * STAGE_HEIGHT];
static const picture_t picture = {dots, STAGE_WIDTH, STAGE_HEIGHT};

// ball_rect: the square a ball at a given place takes up.
//
// What it does: works out the rectangle a ball with its middle at (x, y) takes up: the square
//   that just holds it, 41 dots each way. Nothing is drawn.
// Parameters:
//   x, y   the column and row of the ball's middle, in dots. Any value: nothing is checked,
//          and the square may be partly or wholly off the screen.
// Returns: the square, as a rect_t (draw.h): its top left corner is 20 dots left of and 20
//   above (x, y), and it is 41 dots across and 41 down.
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
static rect_t SCENE_CODE(ball, ball_rect)(int x, int y) {
    rect_t rect = {x - BALL_RADIUS, y - BALL_RADIUS, 2 * BALL_RADIUS + 1, 2 * BALL_RADIUS + 1};
    return rect;
}

// Which colour the ball is, as a number: 0 yellow, 1 pink, 2 cyan, 3 white. A poke from the
// tune changes it.
static uint8_t SCENE_DATA(ball, colour_number) = 0;

// ball_colour: the colour the ball is now.
//
// What it does: looks up the colour that colour_number stands for: 0 yellow, 1 pink, 2 cyan,
//   3 white. Any other number gives yellow (the poke never leaves one).
// Parameters: none.
// Returns: the colour, 16 bits, in the wire's byte order (ready to put in a picture).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
static uint16_t SCENE_CODE(ball, ball_colour)(void) {
    switch (colour_number) {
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

// scene_ball_poke: a poke from the tune changes the ball's colour.
//
// What it does: notes which colour the ball is to be. Nothing is drawn or sent here: the new
//   colour shows at the next frame, when the ball is drawn in its new place.
// Parameters:
//   poke_number   the poke's number, which the loader hands on from the tune: 0 to 127. To this
//                 scene: 0 yellow, 1 pink, 2 cyan, 3 white, and round again after 3 (4 is yellow, 5
//                 pink: the remainder after dividing by 4). Any value a uint8_t can hold is taken
//                 the same way.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), between
//   frames, while this scene plays.
// Leaves: colour_number changed.
void SCENE_CODE(ball, scene_ball_poke)(uint8_t poke_number) {
    colour_number = poke_number % 4;
}

// scene_ball_start: the scene's start: draws and sends its first picture.
//
// What it does: draws the whole backdrop with the ball on it, in the room's picture, and
//   sends the whole picture to the screen. The setup is not used (scenes_setup_given is not
//   asked): whatever setup the scene was cut to with, the ball starts at the same place,
//   going the same way.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), once,
//   just after copying this scene into RAM.
// Leaves: the room's picture holding what the screen shows.
void SCENE_CODE(ball, scene_ball_start)(void) {
    // The whole backdrop, with the ball on it.
    const rect_t all = {0, 0, STAGE_WIDTH, STAGE_HEIGHT};
    pictures_backdrop(&picture, all, true);
    draw_disc(&picture, ball_x, ball_y, BALL_RADIUS, ball_colour());
    scenes_send_first_picture(&picture);
}

// scene_ball_frame: one frame: the ball moves one step.
//
// What it does: moves the ball one step (turning it round at an edge), mends the backdrop
//   where it was and draws it where it is, in the room's picture, and sends the one rectangle
//   that changed, timed so the glass's painting is not crossing it. Takes one repaint of the
//   glass (the wait for the painting sees to that).
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), over
//   and over, after scene_ball_start.
// Leaves: ball_x, ball_y, speed_x and speed_y moved on, and the room's picture holding what
//   the screen now shows.
void SCENE_CODE(ball, scene_ball_frame)(void) {
    // Move the ball, turning it round at the edges: add the speed to the place, and if that
    // took any of the ball off the stage, change the speed's sign and step back.
    rect_t old_place = ball_rect(ball_x, ball_y);
    ball_x += speed_x;
    ball_y += speed_y;
    if (ball_x < BALL_RADIUS || ball_x > STAGE_WIDTH - 1 - BALL_RADIUS) {
        speed_x = -speed_x;
        ball_x += 2 * speed_x;      // one step undoes the move that went too far, one goes back
    }
    if (ball_y < BALL_RADIUS || ball_y > STAGE_HEIGHT - 1 - BALL_RADIUS) {
        speed_y = -speed_y;
        ball_y += 2 * speed_y;
    }

    // In the Pico's picture: mend the backdrop where the ball was, draw it where it is.
    pictures_backdrop(&picture, old_place, true);
    draw_disc(&picture, ball_x, ball_y, BALL_RADIUS, ball_colour());

    // What changed on the screen: one rectangle holding both the old place and the new.
    rect_t changed = draw_rect_inside(&picture, draw_rect_around(old_place, ball_rect(ball_x, ball_y)));

    // Send once the painting is 4 lines below the rectangle (a little slack: the Pico's idea
    // of where the painting is can be a line or two out), or, if the rectangle reaches the
    // bottom, on the very last line: in the short rest after the picture's last line. The
    // rectangle is narrow, so it is all sent long before the painting comes round to it again.
    int below = changed.y + changed.height + 4;
    screen_wait_for_line(below > SCREEN_LAST_LINE ? SCREEN_LAST_LINE : below);
    screen_send_part(&picture, changed);
}
