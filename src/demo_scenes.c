// demo_scenes.c: the scenes, turn about, each loaded from flash into the same stretch of RAM.
//
// The first piece of the megademo's machinery (scenes.h). The ball plays for a few seconds,
// then the loader cuts to the scroll: the ball's code is wiped from RAM and the scroll's is
// copied into the same place. And so on for ever. Each status line says how big the load was,
// how long it took, and how long the screen was dark for the cut.

#include <stdint.h>

#include "pico/stdlib.h"

#include "demos.h"
#include "ram.h"
#include "scenes.h"

// How long each scene plays before the next is loaded, in seconds. The last one shows four
// pictures for about two seconds each.
static const uint8_t seconds[SCENES] = {6, 6, 6, 6, 6, 8, 8, 8, 8, 8};

// How long each setup of the one scene is shown by demo_look, in seconds.
#define LOOK_SECONDS 20

void __not_in_flash_func(demo_look)(unsigned which, int setups) {
    // The newest setup, the last, goes first.
    setups = setups > 0 ? setups : 1;
    for (int setup = setups - 1;; setup = (setup + 1) % setups) {
        scenes_cut(which, setup);
        absolute_time_t time_up = make_timeout_time_ms(LOOK_SECONDS * 1000);
        while (absolute_time_diff_us(get_absolute_time(), time_up) > 0) {
            scenes_frame();
        }
    }
}

void __not_in_flash_func(demo_scenes)(void) {
    for (unsigned turn = 0;; turn++) {
        // The newest scene, the last in the list, goes first.
        unsigned which = (turn + SCENES - 1) % SCENES;
        scenes_run(which, seconds[which]);
    }
}
