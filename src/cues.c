// cues.c: the megademo's table of cues. See cues.h.
//
// Hardware-free: built for the Pico and for the PC, where the tests run it (tests/test_cues.c).

#include "cues.h"

#include <stddef.h>

#include "ram.h"

// The table of cues. On each line: the scene and the setup, then a note of the cue's number
// (in hex, as it is written in the tune). The number is the line's place in the table: add
// only at the end, or the numbers written into a tune stop meaning what they meant. A table
// of constants, so it stays in flash.
const cue_t cues[] = {
    {SCENE_BALL, 0},        // 00
    {SCENE_SCROLL, 0},      // 01
    {SCENE_MONO, 0},        // 02
    {SCENE_SILHOUETTE, 0},  // 03
    {SCENE_INTERLACE, 0},   // 04
    // The logos scene four times over: its setup is which picture to show.
    {SCENE_LOGOS, 0},       // 05
    {SCENE_LOGOS, 1},       // 06
    {SCENE_LOGOS, 2},       // 07
    {SCENE_LOGOS, 3},       // 08
    // The sprites scene: its setup picks a background, a sprite sheet and a path
    // (scene_sprites.c).
    {SCENE_SPRITES, 0},     // 09
    {SCENE_SPRITES, 1},     // 0A
    {SCENE_SPRITES, 2},     // 0B
    // The sine scroller: its setup picks a background, a size, a wave and colours
    // (scene_scroller.c).
    {SCENE_SCROLLER, 0},    // 0C
    {SCENE_SCROLLER, 1},    // 0D
    {SCENE_SCROLLER, 2},    // 0E
    // Plasma: through the round window in the Nullwave logo, or over the whole screen
    // (scene_plasma.c).
    {SCENE_PLASMA, 0},      // 0F
    {SCENE_PLASMA, 1},      // 10
    // Starfields: 3D, flying behind the Nullwave logo, or 2D, three layers sliding past
    // (scene_stars.c).
    {SCENE_STARS, 0},       // 11
    {SCENE_STARS, 1},       // 12
};

// How many lines the table has: the size of the whole table divided by the size of one line,
// so it keeps itself right as lines are added.
const int cues_count = (int)(sizeof cues / sizeof cues[0]);

// cues_is_poke: says whether a mark in the tune is a poke or a cue.
//
// What it does: compares the mark's value with 128 (CUES_MOST). A cue's number may still be
//   past the end of the table (cues_cue_of_mark checks).
// Parameters:
//   mark_value   a mark's value: the two hex digits after the 8 in the tune. 0 to 255, so every
//                value is allowed.
// Returns: true if it is a poke: 128 to 255, which is 80 to FF in hex. false if it is a
//   cue: 0 to 127.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
bool __not_in_flash_func(cues_is_poke)(uint8_t mark_value) {
    return mark_value >= CUES_MOST;
}

// cues_poke_number: gives the number a poke carries.
//
// What it does: takes 128 off the mark's value, by dropping its top bit.
// Parameters:
//   mark_value   a mark's value that cues_is_poke says is a poke: 128 to 255. Given a cue's
//                value (0 to 127), it returns it unchanged.
// Returns: the poke's number, 0 to 127.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
uint8_t __not_in_flash_func(cues_poke_number)(uint8_t mark_value) {
    // CUES_MOST - 1 is 127, seven 1s in binary: "&" with it keeps the lowest seven bits and
    // drops the top one, the bit that said "this is a poke".
    return (uint8_t)(mark_value & (CUES_MOST - 1));
}

// cues_cue_of_mark: finds the table's line for a mark in the tune.
//
// What it does: looks the value up in the table of cues, which says which scene to cut to
//   and with which setup.
// Parameters:
//   mark_value   a mark's value: 0 to 255, so every value is allowed
// Returns: a pointer to the cue_t on that line of the table. NULL if the value is a poke, or
//   is a cue's number past the end of the table (a cue nobody has written yet). The line is
//   in flash and is not to be changed.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
const cue_t *__not_in_flash_func(cues_cue_of_mark)(uint8_t mark_value) {
    if (cues_is_poke(mark_value) || mark_value >= cues_count) {
        return NULL;
    }
    return &cues[mark_value];
}
