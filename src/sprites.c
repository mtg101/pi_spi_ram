// sprites.c: sprites and their paths. See sprites.h, which says what a sprite and a sheet
// are; the comments here say how to call each function and walk through the sums.

#include "sprites.h"

#include "ram.h"
#include "sine.h"

// sprites_draw_row: lays one row of one sprite over dots already made.
//
// What it does: where the sprite crosses the dots and isn't see-through (its number isn't 0),
//   its colours go in; the other dots are left as they were. A sprite that doesn't touch the
//   row, or the run, changes nothing.
// Parameters:
//   sheet        the sprite's sheet (read only; not NULL: not checked); its colours go in as
//                they are, so they must be in the wire's byte order if the dots are to be
//                sent
//   frame        which frame of the sheet to show: 0 to sheet->frames - 1 (any other: nothing
//                is drawn)
//   at_x, at_y   where the sprite's top left corner is on the screen. Any numbers: it may be
//                partly or wholly off any edge.
//   screen_row   which row of the screen the dots are. Any number.
//   from_x       the screen column of dots[0]
//   count        how many dots there are in dots. 0 or less draws nothing.
//   dots         the run of dots to lay the sprite over, already holding the background
//                (read and written; not NULL: not checked)
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(sprites_draw_row)(const sprites_sheet_t *sheet, int frame, int at_x, int at_y,
                                           int screen_row, int from_x, int count, uint16_t *dots) {
    int sprite_row = screen_row - at_y;     // which row of the sprite this is: 0 is its top
    if (sprite_row < 0 || sprite_row >= sheet->size || frame < 0 || frame >= sheet->frames) {
        return;
    }
    // The screen columns where the sprite and the run of dots overlap: left is the first,
    // right is one past the last. If they don't overlap, right is no more than left and the
    // loop below does nothing.
    int left = at_x > from_x ? at_x : from_x;
    int right = at_x + sheet->size < from_x + count ? at_x + sheet->size : from_x + count;
    // Where this row of this frame starts in the sheet. The frames sit side by side, so one
    // row of the sheet is size x frames numbers long: go down sprite_row of those, then
    // along to this frame's part.
    const uint8_t *numbers = sheet->numbers + sprite_row * sheet->size * sheet->frames + frame * sheet->size;
    for (int x = left; x < right; x++) {
        uint8_t number = numbers[x - at_x];
        if (number != 0) {
            dots[x - from_x] = sheet->colours[number];
        }
    }
}

// cosine: the cosine of an angle.
//
// What it does: a cosine is a sine a quarter turn on, so it asks sine_at for the angle plus
//   16,384.
// Parameters:
//   angle   the angle, 65,536 to a whole turn (sine.h). Any number.
// Returns: the cosine, from -32,767 to 32,767, as sine_at does.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static int __not_in_flash_func(cosine)(uint16_t angle) {
    return sine_at((uint16_t)(angle + 16384));
}

// sprites_path_position: works out where one sprite is on a path at a moment.
//
// What it does: the sums for each of the three paths, all made of sine waves: follow the
//   leader, a ring, and a snake. The same numbers always give the same place.
// Parameters:
//   path           which path: SPRITES_LEADER, SPRITES_RING or SPRITES_SNAKE (sprites.h says
//                  what each looks like). Any other number is taken as SPRITES_LEADER.
//   index          which sprite: 0 to sprite_count - 1 (not checked)
//   sprite_count   how many sprites share the path (0 or less is taken as 1)
//   frame_count    the moment, as a count of frames. Any number: add 1 each frame.
//   across, down   the stage's width and height in dots: each at least size, for the sprite
//                  to fit (not checked)
//   size           how many dots the sprite is each way (not checked). On the snake, across +
//                  size must not be 0: it is divided by.
//   x, y           set to the screen column and row of the sprite's top left corner (written;
//                  not NULL: not checked). Always wholly on the stage, except on the snake,
//                  where x runs from -size (just off the left edge) to across - 1 (all but
//                  off the right).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(sprites_path_position)(int path, int index, int sprite_count, uint32_t frame_count,
                                                int across, int down, int size, int *x, int *y) {
    // How far the top left corner can go with the sprite still wholly on the stage, and the
    // middle of that. A wave that swings middle_x either side of middle_x just reaches both
    // edges. (On a 320 x 480 stage with 32-dot sprites: room 288 by 448, middle 144 and 224.)
    int room_x = across - size, room_y = down - size;
    int middle_x = room_x / 2, middle_y = room_y / 2;

    // How to read the numbers below: an angle of 65,536 is one whole turn (sine.h). So
    // frame_count multiplied by n goes round once every 65,536 / n frames, and a place
    // multiplied by n gives a wave 65,536 / n dots long.
    if (path == SPRITES_RING) {
        // Each sprite has its own place round the ring; the whole ring turns with time.
        //   frame_count x 300        the ring turns once every 65,536 / 300 = 218 frames
        //   index x 65,536 / count   shares the whole turn out evenly: with 12 sprites each
        //                            is a twelfth of a turn (5,461) on from the one before
        uint16_t angle = (uint16_t)(frame_count * 300u +
                                    (uint32_t)index * 65536u / (uint32_t)(sprite_count > 0 ? sprite_count : 1));
        // The biggest ring that fits: the smaller of the two middles.
        int reach = middle_x < middle_y ? middle_x : middle_y;
        // The ring's size: between a half and the whole of what fits. Three quarters of it,
        // plus or minus a quarter, on a wave that swells and shrinks once every
        // 65,536 / 500 = 131 frames.
        int radius = reach * 3 / 4 + reach / 4 * sine_at((uint16_t)(frame_count * 500u)) / 32767;
        // A point on a circle: cosine for how far across, sine for how far down. Dividing by
        // 32,767 turns the table's answer into "from -radius to radius".
        *x = middle_x + radius * cosine(angle) / 32767;
        *y = middle_y + radius * sine_at(angle) / 32767;
    } else if (path == SPRITES_SNAKE) {
        // Spread evenly along a track that is the stage and one sprite more, so a sprite is
        // wholly off one edge before it comes on at the other. "along" is how far along the
        // track this sprite is: its even share of the track, plus 2 dots for every frame, and
        // the remainder brings it round to the start when it passes the end.
        int track = across + size;
        int along = (int)(((uint32_t)index * (uint32_t)track / (uint32_t)(sprite_count > 0 ? sprite_count : 1) +
                           frame_count * 2u) % (uint32_t)track);
        *x = along - size;
        // The wave they ride, swinging half of middle_y either way:
        //   along x 150         the wave is 65,536 / 150 = 437 dots long
        //   frame_count x 200   and travels along the line, one whole wave every
        //                       65,536 / 200 = 328 frames
        *y = middle_y + (middle_y / 2) * sine_at((uint16_t)((uint32_t)along * 150u + frame_count * 200u)) / 32767;
    } else {
        // Follow the leader: everyone is on the leader's path, at an earlier moment. Sprite 0
        // is the leader; sprite 1 is where the leader was SPRITES_LEADER_GAP frames ago, and
        // so on. (In the first frames the moment goes below zero and round to a huge number:
        // harmless, since only the angle matters and that goes round too.)
        uint32_t moment = frame_count - (uint32_t)index * SPRITES_LEADER_GAP;
        // One wave for x and a quicker one for y, each reaching both edges:
        //   moment x 180   x goes across and back once every 65,536 / 180 = 364 frames
        //   moment x 270   y goes down and back once every 65,536 / 270 = 243 frames
        // 270 is one and a half times 180, so the path is a looping figure that joins up
        // with itself after two trips across and three down.
        *x = middle_x + middle_x * sine_at((uint16_t)(moment * 180u)) / 32767;
        *y = middle_y + middle_y * sine_at((uint16_t)(moment * 270u)) / 32767;
    }
}
