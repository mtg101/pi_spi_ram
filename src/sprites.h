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
// crosses that row (sprites_row), and sends the row. Only the rectangles where a sprite was
// or is are sent each frame, so a dozen sprites cost a few thousand dots, not a whole screen.

#ifndef SPRITES_H
#define SPRITES_H

#include <stdint.h>

// One sheet: its dots' numbers (size x frames across, size down), its table of 256 colours
// (number 0 is never looked up), how big a frame is, and how many frames there are.
typedef struct {
    const uint8_t *numbers;
    const uint16_t *colours;
    int size;
    int frames;
} sprites_sheet_t;

// Lays one row of one sprite over dots already made. The sprite's top left corner is at
// (at_x, at_y) on the screen and it shows frame number "frame". dots holds "count" dots of
// screen row "row", starting at column from_x. Where the sprite crosses them and isn't
// see-through, its colours go in. A sprite that doesn't touch the row changes nothing.
void sprites_row(const sprites_sheet_t *sheet, int frame, int at_x, int at_y, int row, int from_x, int count,
                 uint16_t *dots);

// The height of a wave at an angle: a sine. A whole turn is 65,536 steps of angle (so the
// angle can be a 16-bit number that simply goes round), and the height runs from -32,767 to
// 32,767. Looked up in a table of a quarter wave, with the gaps between entries filled in.
int sprites_sine(uint16_t angle);

// The paths. Each says where sprite number "index" of "count" is at a moment "time" (a count
// of frames), for a stage "across" by "down" and sprites "size" square: the top left corner
// goes in *x and *y, always wholly on the stage except where the path says otherwise.
//
//   SPRITES_LEADER   follow the leader: every sprite takes the same looping path (a
//                    "Lissajous" curve: one wave across while one and a half go down), each
//                    a few frames behind the one in front.
//   SPRITES_RING     a ring of sprites turning, the ring swelling and shrinking as it goes.
//   SPRITES_SNAKE    a line of sprites marching across, riding a wave that travels along
//                    them. They walk off the right edge and on again at the left.
enum {
    SPRITES_LEADER,
    SPRITES_RING,
    SPRITES_SNAKE,
    SPRITES_PATHS
};
void sprites_place(int path, int index, int count, uint32_t time, int across, int down, int size, int *x, int *y);

// How many frames each sprite follows the one in front by, on the follow-the-leader path.
#define SPRITES_LEADER_GAP 7

#endif
