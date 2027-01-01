// scene_mono.c: a megademo scene that keeps its picture at one bit a dot (scenes.h, bits.h).
//
// Two colours only, so the scene's whole picture is 19,200 bytes, not 307,200. A block slides
// about over a card, flipping the dots under it (ink to paper, paper to ink). Each frame only
// the rectangle that changed is sent, and since the screen wants 16 bits for every dot, each
// row of it is turned into real colours just before it goes: through one row's worth of
// memory, 640 bytes.
//
// Its functions are marked SCENE_CODE(mono, ...), its small variables SCENE_DATA(mono, ...)
// and its picture SCENE_ROOM(mono, ...).
//
// What it shows: a square block sliding over a card of rings, chessboard and stripes, yellow
//   on dark blue, with the two colours changed over wherever the block is.
// Its room: the picture at one bit a dot (19,200 bytes) and one row of colours.
// Each frame: the block's old place is flipped back, its new place flipped, and the one
//   rectangle that holds both is sent.
// Setup and pokes: not used.
// The sums: flipping the same dots twice puts them back, so the block rubs itself out and
//   no copy of the card without the block is needed.

#include "bits.h"
#include "draw.h"
#include "pictures.h"
#include "scenes.h"
#include "screen.h"
#include "stage.h"

// The block: how many dots it is each way (a square), and how many dots it moves across and
// down each frame.
#define BLOCK_SIDE 40
#define BLOCK_SPEED_X 3
#define BLOCK_SPEED_Y 2

// Where the block's top left corner is (column block_x of row block_y), and how many dots it
// moves each frame: speed_x across (below zero is leftward), speed_y down (below zero is
// upward).
static int SCENE_DATA(mono, block_x) = 30;
static int SCENE_DATA(mono, block_y) = 60;
static int SCENE_DATA(mono, speed_x) = BLOCK_SPEED_X;
static int SCENE_DATA(mono, speed_y) = BLOCK_SPEED_Y;

// This scene's picture, one bit a dot (1 is ink, 0 is paper), and one row of real colours on
// its way to the screen, in the wire's byte order. card is the picture's memory with its
// width and height, which is what the one-bit drawing functions take (bits.h).
static uint8_t SCENE_ROOM(mono, card_bits)[BITS_BYTES(STAGE_WIDTH, STAGE_HEIGHT)];
static uint16_t SCENE_ROOM(mono, row_colours)[STAGE_WIDTH];
static const bits_t card = {card_bits, STAGE_WIDTH, STAGE_HEIGHT};

// send_part: sends a rectangle of the one-bit picture to the screen.
//
// What it does: sends a rectangle of the one-bit picture (card) to the same place on the
//   screen. The screen wants 16 bits for every dot, so each row of the rectangle is made into
//   colours (yellow for ink, dark blue for paper) in row_colours, then sent. It does not wait
//   for the painting: the caller chooses the moment.
// Parameters:
//   part   the rectangle, in dots (a rect_t, draw.h: x and y its top left corner, across and
//          down its size). It must be wholly on the screen (320 across, 480 down) and not
//          empty (not checked).
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: card holds the picture to send. Not between screen_part_begin and
//   screen_part_end (it uses them itself).
// Leaves: row_colours holding the last row sent.
static void SCENE_CODE(mono, send_part)(rect_t part) {
    const uint16_t ink = draw_wire_colour(draw_colour(255, 220, 0));
    const uint16_t paper = draw_wire_colour(draw_colour(0, 0, 72));
    screen_part_begin(part);
    for (int y = part.y; y < part.y + part.height; y++) {
        bits_row_to_colours(&card, part.x, y, part.width, ink, paper, row_colours);
        screen_part_dots(row_colours, part.width);
    }
    screen_part_end();
}

// scene_mono_start: the scene's start: draws and sends its first picture.
//
// What it does: draws the card in the room's one-bit picture, flips the dots under the block
//   (ink to paper, paper to ink), and sends the whole picture to the screen. The setup is not
//   used (scenes_setup_given is not asked): every setup gives the same scene.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), once,
//   just after copying this scene into RAM.
// Leaves: the room's picture holding what the screen shows, block and all.
void SCENE_CODE(mono, scene_mono_start)(void) {
    pictures_mono_card(&card);
    bits_rect(&card, block_x, block_y, BLOCK_SIDE, BLOCK_SIDE, BITS_FLIP);
    const rect_t all = {0, 0, STAGE_WIDTH, STAGE_HEIGHT};
    send_part(all);
}

// scene_mono_frame: one frame: the block moves one step.
//
// What it does: flips the block's dots back, moves the block one step (turning it round at
//   an edge), flips the dots under its new place, and sends the one rectangle that holds its
//   old place and its new, once the painting has passed below it. Takes one repaint of the
//   glass.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), over
//   and over, after scene_mono_start.
// Leaves: block_x, block_y, speed_x and speed_y moved on, and the room's picture holding what
//   the screen now shows.
void SCENE_CODE(mono, scene_mono_frame)(void) {
    // Flip the block's dots back, move it (turning it round at the edges), flip them again.
    // Flipping the same dots twice puts them back as they were, so the first flip rubs the
    // block out and leaves the card whole.
    rect_t old_place = {block_x, block_y, BLOCK_SIDE, BLOCK_SIDE};
    bits_rect(&card, block_x, block_y, BLOCK_SIDE, BLOCK_SIDE, BITS_FLIP);
    block_x += speed_x;
    block_y += speed_y;
    if (block_x < 0 || block_x > STAGE_WIDTH - BLOCK_SIDE) {
        speed_x = -speed_x;
        block_x += 2 * speed_x;
    }
    if (block_y < 0 || block_y > STAGE_HEIGHT - BLOCK_SIDE) {
        speed_y = -speed_y;
        block_y += 2 * speed_y;
    }
    bits_rect(&card, block_x, block_y, BLOCK_SIDE, BLOCK_SIDE, BITS_FLIP);

    // One rectangle holding the old place and the new, sent once the painting is below it.
    rect_t new_place = {block_x, block_y, BLOCK_SIDE, BLOCK_SIDE};
    rect_t changed = draw_rect_around(old_place, new_place);
    // Send once the painting is 4 lines below the rectangle (a little slack: the Pico's idea
    // of where the painting is can be a line or two out), or on the very last line if the
    // rectangle reaches the bottom.
    int below = changed.y + changed.height + 4;
    screen_wait_for_line(below > SCREEN_LAST_LINE ? SCREEN_LAST_LINE : below);
    send_part(changed);
}
