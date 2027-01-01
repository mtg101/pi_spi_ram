// cues.h: what the tune's marks mean to the megademo.
//
// Hardware-free. The megademo is worked from inside the tracker (decided by Russell, 1 Jan
// 2027): effect 8 in the tune, which does nothing to the sound, is a MARK, and its two-digit
// value says what the pictures should do at that moment (player.h collects the marks).
//
//   800 to 87F   a CUE: cut to a scene. The value is a line in the table of cues below,
//                and the line says which scene and with which setup: a number the scene
//                reads as it starts and takes to mean whatever it likes (which picture,
//                which sprites). So one scene's code can be many cues. Up to 128 cues.
//   880 to 8FF   a POKE: a number from 0 to 127 handed to the scene that is playing, which
//                does whatever it does with it (flash, change colour, start its next move).
//                A scene with no use for pokes ignores them.
//
// The tracker says when. The table says what.
//
// A mark's "value" below is the two hex digits after the 8: 00 to FF, so 0 to 255. Each
// function's parameters are explained above the function itself, in cues.c.

#ifndef CUES_H
#define CUES_H

#include <stdbool.h>
#include <stdint.h>

// The scenes, by number, from 0. SCENE_COUNT, the last, is how many there are. A new scene
// goes at the end (demo_scenes.c has a list of seconds in this order). scenes.c has the table
// that says what each number's scene is.
enum {
    SCENE_BALL,
    SCENE_SCROLL,
    SCENE_MONO,
    SCENE_SILHOUETTE,
    SCENE_INTERLACE,
    SCENE_LOGOS,
    SCENE_SPRITES,
    SCENE_SCROLLER,
    SCENE_PLASMA,
    SCENE_STARS,
    SCENE_COUNT
};

// One line of the table: the scene to cut to, and the setup it is given.
typedef struct {
    uint8_t scene;   // which scene: one of the SCENE_ numbers above
    uint8_t setup;   // the number handed to that scene as it starts, 0 to 255; what it means
                     // is up to the scene (its file's top comment says)
} cue_t;

// The most cues there can be: a mark's value below this (00 to 7F in hex) is a cue, and one
// from this up (80 to FF) is a poke.
#define CUES_MOST 128

// The table, and how many lines it has so far (at most CUES_MOST). Cue number n (mark 8n, n
// in hex) is cues[n].
extern const cue_t cues[];
extern const int cues_count;

// True if a mark's value is a poke (80 to FF in hex), false if it is a cue.
bool cues_is_poke(uint8_t mark_value);

// Returns the number a poke carries: 0 to 127.
uint8_t cues_poke_number(uint8_t mark_value);

// Returns the table's line for a mark's value, or NULL if the value is a poke or past the
// table's end.
const cue_t *cues_cue_of_mark(uint8_t mark_value);

#endif
