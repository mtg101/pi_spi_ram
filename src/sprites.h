// sprites.h: small pictures that move about over a bigger one, and the paths they move on.
//
// Hardware-free. A SPRITE is a small picture with see-through parts, drawn over a background
// and moved every frame. (The name is from the home computers of the 1980s, whose video
// chips could float a few small pictures over the screen by themselves. Ours are drawn by
// the Pico.) An animated sprite has several FRAMES and shows them in turn.
//
// A sprite SHEET holds every frame of one sprite, side by side: each frame is a square, and
// the sheet is one frame tall and "frames" frames wide. Like a packed still picture it has
// one byte a dot and a table of 256 colours (packed.h), and number 0 means see-through.
//
// Nothing here keeps a picture of the whole screen. A scene works a row at a time: it makes
// the background's dots for part of a row, then lays over them the part of each sprite that
// crosses that row (sprites_draw_row), and sends the row. Only the rectangles where a sprite was
// or is are sent each frame, so a dozen sprites cost a few thousand dots, not a whole screen.
//
// WHERE THE DETAIL IS. Below, each function has a line or two saying what it is for. What
// each parameter means is in the comment above the function itself, in sprites.c.

#ifndef SPRITES_H
#define SPRITES_H

#include <stdint.h>

// One sheet: every frame of one sprite.
typedef struct {
    const uint8_t *numbers;     // the dots' numbers, a row at a time: each row is size x frames
                                // numbers long (frame 0's, then frame 1's...), and there are
                                // size rows. Number 0 is see-through.
    const uint16_t *colours;    // the table of 256 colours the numbers are looked up in
                                // (colours[0] is never looked up)
    int size;                   // how many dots a frame is, across and down alike
    int frames;                 // how many frames there are
} sprites_sheet_t;

// Lays one row of one sprite over dots already made: where the sprite crosses them and isn't
// see-through, its colours go in. A sprite that doesn't touch the row changes nothing.
void sprites_draw_row(const sprites_sheet_t *sheet, int frame, int at_x, int at_y, int screen_row, int from_x,
                      int count, uint16_t *dots);

// The paths. Each says where every sprite is at a moment. The sprites are numbered from 0,
// and the same moment always gives the same places.
//
//   SPRITES_LEADER   follow the leader: every sprite takes the same looping path (a
//                    "Lissajous" curve: one wave across while one and a half go down), each
//                    a few frames behind the one in front.
//   SPRITES_RING     a ring of sprites turning, the ring swelling and shrinking as it goes.
//   SPRITES_SNAKE    a line of sprites marching across, riding a wave that travels along
//                    them. They walk off the right edge and on again at the left.
//
// SPRITES_PATH_COUNT is how many paths there are.
enum {
    SPRITES_LEADER,
    SPRITES_RING,
    SPRITES_SNAKE,
    SPRITES_PATH_COUNT
};

// Works out where one sprite is on a path at a moment: its top left corner, always wholly on
// the stage except where the path says otherwise (the snake).
void sprites_path_position(int path, int index, int sprite_count, uint32_t frame_count, int width, int height,
                           int size, int *x, int *y);

// How many frames each sprite follows the one in front by, on the follow-the-leader path.
#define SPRITES_LEADER_GAP 7

#endif
