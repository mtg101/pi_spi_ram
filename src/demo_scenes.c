// demo_scenes.c: the scenes, turn about, each loaded from flash into the same stretch of RAM.
//
// The megademo's machinery (scenes.h) without the tune. A scene plays for a few seconds,
// then the loader cuts to the next: the first one's code is wiped from RAM and the next one's
// is copied into the same place. The newest scene goes first, then the rest in the order of
// the list in cues.h, for ever. Each status line says how big the load was,
// how long it took, and how long the screen was dark for the cut.

#include <stdint.h>

#include "pico/stdlib.h"

#include "demos.h"
#include "ram.h"
#include "scenes.h"

// How long each scene plays before the next is loaded, in seconds, in the order of the list
// in cues.h. (Logos, the sixth, gets 8 so that its four pictures have two seconds each.)
static const uint8_t seconds[SCENE_COUNT] = {6, 6, 6, 6, 6, 8, 8, 8, 8, 8};

// How long each setup of the one scene is shown by demo_one_scene, in seconds.
#define LOOK_SECONDS 20

void __not_in_flash_func(demo_one_scene)(unsigned which, int setups) {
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
        unsigned which = (turn + SCENE_COUNT - 1) % SCENE_COUNT;
        scenes_run(which, seconds[which]);
    }
}
