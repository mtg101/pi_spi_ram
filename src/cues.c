// cues.c: the megademo's table of cues. See cues.h.

#include "cues.h"

#include <stddef.h>

#include "ram.h"

// Cue number, scene, setup. The number is the line's place in the table: add only at the end,
// or the numbers written into a tune stop meaning what they meant.
const cue_t cues[] = {
    /* 00 */ {SCENE_BALL, 0},
    /* 01 */ {SCENE_SCROLL, 0},
    /* 02 */ {SCENE_MONO, 0},
    /* 03 */ {SCENE_SILHOUETTE, 0},
    /* 04 */ {SCENE_INTERLACE, 0},
    // The logos scene four times over: its setup is which picture to show.
    /* 05 */ {SCENE_LOGOS, 0},
    /* 06 */ {SCENE_LOGOS, 1},
    /* 07 */ {SCENE_LOGOS, 2},
    /* 08 */ {SCENE_LOGOS, 3},
    // The sprites scene: its setup picks a background, a sprite sheet and a path (scene_sprites.c).
    /* 09 */ {SCENE_SPRITES, 0},
    /* 0A */ {SCENE_SPRITES, 1},
    /* 0B */ {SCENE_SPRITES, 2},
    // The sine scroller: its setup picks a background, a size, a wave and colours (scene_scroller.c).
    /* 0C */ {SCENE_SCROLLER, 0},
    /* 0D */ {SCENE_SCROLLER, 1},
    /* 0E */ {SCENE_SCROLLER, 2},
    // Plasma: through the round window in the Nullwave logo, or over the whole screen (scene_plasma.c).
    /* 0F */ {SCENE_PLASMA, 0},
    /* 10 */ {SCENE_PLASMA, 1},
    // Starfields: 3D, flying behind the Nullwave logo, or 2D, three layers sliding past (scene_stars.c).
    /* 11 */ {SCENE_STARS, 0},
    /* 12 */ {SCENE_STARS, 1},
};
const int cues_count = (int)(sizeof cues / sizeof cues[0]);

bool __not_in_flash_func(cues_is_poke)(uint8_t value) {
    return value >= CUES_MOST;
}

uint8_t __not_in_flash_func(cues_poke_number)(uint8_t value) {
    return (uint8_t)(value & (CUES_MOST - 1));
}

const cue_t *__not_in_flash_func(cues_find)(uint8_t value) {
    if (cues_is_poke(value) || value >= cues_count) {
        return NULL;
    }
    return &cues[value];
}
