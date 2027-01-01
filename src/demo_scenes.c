// demo_scenes.c: the scenes, turn about, each loaded from flash into the same stretch of RAM.
//
// The first piece of the megademo's machinery (scenes.h). The ball plays for a few seconds,
// then the loader cuts to the scroll: the ball's code is wiped from RAM and the scroll's is
// copied into the same place. And so on for ever. Each status line says how big the load was,
// how long it took, and how long the screen was dark for the cut.

#include <stdint.h>

#include "demos.h"
#include "ram.h"
#include "scenes.h"

// How long each scene plays before the next is loaded, in seconds. The last one shows four
// pictures for about two seconds each.
static const uint8_t seconds[SCENES] = {6, 6, 6, 6, 6, 8, 8};

void __not_in_flash_func(demo_scenes)(void) {
    for (unsigned turn = 0;; turn++) {
        // The newest scene, the last in the list, goes first.
        unsigned which = (turn + SCENES - 1) % SCENES;
        scenes_run(which, seconds[which]);
    }
}
