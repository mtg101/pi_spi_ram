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

// The block: how big, and how far it moves across and down at each step.
#define BLOCK 40
#define BLOCK_SPEED_X 3
#define BLOCK_SPEED_Y 2

// Where the block's top left corner is and which way it is going.
static int SCENE_DATA(mono, block_x) = 30;
static int SCENE_DATA(mono, block_y) = 60;
static int SCENE_DATA(mono, speed_x) = BLOCK_SPEED_X;
static int SCENE_DATA(mono, speed_y) = BLOCK_SPEED_Y;

// This scene's picture, one bit a dot, and one row of real colours on its way to the screen.
static uint8_t SCENE_ROOM(mono, card_bits)[BITS_BYTES(STAGE_ACROSS, STAGE_DOWN)];
static uint16_t SCENE_ROOM(mono, row_colours)[STAGE_ACROSS];
static const bits_t card = {card_bits, STAGE_ACROSS, STAGE_DOWN};

// Sends a rectangle of the one-bit picture: each row made into colours, then sent.
static void SCENE_CODE(mono, send_part)(rect_t part) {
    const uint16_t ink = draw_wire_colour(draw_colour(255, 220, 0));
    const uint16_t paper = draw_wire_colour(draw_colour(0, 0, 72));
    screen_part_begin(part);
    for (int y = part.y; y < part.y + part.down; y++) {
        bits_row_to_colours(&card, part.x, y, part.across, ink, paper, row_colours);
        screen_part_dots(row_colours, part.across);
    }
    screen_part_end();
}

void SCENE_CODE(mono, scene_mono_start)(void) {
    pictures_mono_card(&card);
    bits_rect(&card, block_x, block_y, BLOCK, BLOCK, BITS_FLIP);
    const rect_t all = {0, 0, STAGE_ACROSS, STAGE_DOWN};
    send_part(all);
}

void SCENE_CODE(mono, scene_mono_frame)(void) {
    // Flip the block's dots back, move it (turning it round at the edges), flip them again.
    rect_t old_place = {block_x, block_y, BLOCK, BLOCK};
    bits_rect(&card, block_x, block_y, BLOCK, BLOCK, BITS_FLIP);
    block_x += speed_x;
    block_y += speed_y;
    if (block_x < 0 || block_x > STAGE_ACROSS - BLOCK) {
        speed_x = -speed_x;
        block_x += 2 * speed_x;
    }
    if (block_y < 0 || block_y > STAGE_DOWN - BLOCK) {
        speed_y = -speed_y;
        block_y += 2 * speed_y;
    }
    bits_rect(&card, block_x, block_y, BLOCK, BLOCK, BITS_FLIP);

    // One rectangle holding the old place and the new, sent once the painting is below it.
    rect_t new_place = {block_x, block_y, BLOCK, BLOCK};
    rect_t changed = draw_rect_around(old_place, new_place);
    // Send once the painting is 4 lines below the rectangle (a little slack: the Pico's idea
    // of where the painting is can be a line or two out), or on the very last line if the
    // rectangle reaches the bottom.
    int below = changed.y + changed.down + 4;
    screen_wait_for_line(below > SCREEN_LAST_LINE ? SCREEN_LAST_LINE : below);
    send_part(changed);
}
