// demo_scenes.c: the scenes, turn about, each loaded from flash into the same stretch of RAM.
//
// The megademo's machinery (scenes.h) without the tune. A scene plays for a few seconds,
// then the loader cuts to the next: the first one's code is wiped from RAM and the next one's
// is copied into the same place. The newest scene goes first, then the rest in the order of
// the list in cues.h, for ever. Each status line says how big the load was,
// how long it took, and how long the screen was dark for the cut.
//
// A hardware file. Also here: demo_scenes_one, which shows one scene by itself.

#include <stdint.h>

#include "pico/stdlib.h"

#include "demos.h"
#include "ram.h"
#include "scenes.h"

// How long each scene plays before the next is loaded, in seconds, in the order of the list
// in cues.h. (Logos, the sixth, gets 8 so that its four pictures have two seconds each.)
static const uint8_t play_seconds[SCENE_COUNT] = {6, 6, 6, 6, 6, 8, 8, 8, 8, 8};

// How long each setup of the one scene is shown by demo_scenes_one, in seconds.
#define LOOK_SECONDS 20

// demo_scenes_one: shows one scene alone, for a good look at it.
//
// What it does: plays each of the scene's setups in turn, LOOK_SECONDS (20 seconds) each,
//   the last setup first and then from 0 upward, round and round. No tune, no pokes.
// Parameters:
//   scene    the scene's number, one of the SCENE_ names in cues.h. A number that is no
//            scene shows nothing: the screen stays as it was.
//   setups   how many setups that scene has (its file's top comment lists them): setups 0
//            to setups - 1 are shown. Less than 1 is taken as 1, which shows setup 0 only.
//            More than the scene has is not checked here: the scene is handed the number.
// Returns: nothing (void), and it never returns: it loops for ever.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: stage_start.
// Note: nothing calls it. It is there to be put in main.c by hand, such as
//   demo_scenes_one(SCENE_STARS, 2).
void __not_in_flash_func(demo_scenes_one)(unsigned scene, int setups) {
    // The newest setup, the last, goes first. After it, "% setups" (the remainder after
    // dividing) brings the count back round to 0 once it passes the last.
    setups = setups > 0 ? setups : 1;
    for (int setup = setups - 1;; setup = (setup + 1) % setups) {
        scenes_cut(scene, setup);
        absolute_time_t time_up = make_timeout_time_ms(LOOK_SECONDS * 1000);
        while (absolute_time_diff_us(get_absolute_time(), time_up) > 0) {
            scenes_frame();
        }
    }
}

// demo_scenes: plays every megademo scene in turn by the clock.
//
// What it does: plays the newest scene (the last in the list in cues.h) first, then the rest
//   from the first, each for its number of seconds in play_seconds, for ever. Every scene is
//   started with no setup (it sees -1). No tune, no pokes.
// Parameters: none.
// Returns: nothing (void), and it never returns: it loops for ever.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: stage_start.
void __not_in_flash_func(demo_scenes)(void) {
    for (unsigned turn = 0;; turn++) {
        // The newest scene, the last in the list, goes first: turn 0 gives the last scene's
        // number, turn 1 gives 0, turn 2 gives 1, and so on round.
        unsigned scene = (turn + SCENE_COUNT - 1) % SCENE_COUNT;
        scenes_run(scene, play_seconds[scene]);
    }
}
