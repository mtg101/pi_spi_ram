// scenes.c: loads a scene from flash into RAM and runs it. See scenes.h.

#include "scenes.h"

#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"

#include "ram.h"
#include "screen.h"
#include "stage.h"

// Names made by the linker (link/section_extra_post_data.incl). They aren't variables: each
// is an address, and the only use for one is to ask where it is.
//   __scenes_start, __scenes_end: the stretch of RAM that every scene runs from.
//   __load_start_..., __load_stop_...: where each scene is kept in flash.
//   __rooms_start: where every scene's room begins.
//   __room_size_...: not a place at all. The "address" of this name is the size of the
//                    scene's room in bytes (the only way the linker can hand over a number).
// They are declared as arrays with no size because, in C, an array's bare name is its
// address: exactly what is wanted.
extern uint8_t __scenes_start[], __scenes_end[], __rooms_start[];
extern const uint8_t __load_start_scene_ball[], __load_stop_scene_ball[], __room_size_ball[];
extern const uint8_t __load_start_scene_scroll[], __load_stop_scene_scroll[], __room_size_scroll[];
extern const uint8_t __load_start_scene_mono[], __load_stop_scene_mono[], __room_size_mono[];
extern const uint8_t __load_start_scene_silhouette[], __load_stop_scene_silhouette[], __room_size_silhouette[];
extern const uint8_t __load_start_scene_interlace[], __load_stop_scene_interlace[], __room_size_interlace[];
extern const uint8_t __load_start_scene_logos[], __load_stop_scene_logos[], __room_size_logos[];
extern const uint8_t __load_start_scene_sprites[], __load_stop_scene_sprites[], __room_size_sprites[];
extern const uint8_t __load_start_scene_scroller[], __load_stop_scene_scroller[], __room_size_scroller[];
extern const uint8_t __load_start_scene_plasma[], __load_stop_scene_plasma[], __room_size_plasma[];
extern const uint8_t __load_start_scene_stars[], __load_stop_scene_stars[], __room_size_stars[];

// What an empty part of the stretch is filled with. To the Pico's processor the two bytes
// DE DE are an instruction that means "stop: this is not code". So if anything ever jumped
// into a scene that isn't loaded, the Pico would stop dead at once, not run leftovers.
#define NOT_CODE 0xDE

static const struct {
    const char *name;
    void (*start)(void);
    void (*frame)(void);
    void (*poke)(uint8_t value);    // NULL if the scene takes no pokes
    const uint8_t *in_flash;        // the scene in flash: its first byte,
    const uint8_t *in_flash_end;    // and one past its last
    const uint8_t *room_size;   // how big its room is (see __room_size_ above)
} scenes[SCENE_COUNT] = {
    // In the order of the numbers in cues.h.
    [SCENE_BALL] = {"ball", scene_ball_start, scene_ball_frame, scene_ball_poke, __load_start_scene_ball,
                    __load_stop_scene_ball, __room_size_ball},
    [SCENE_SCROLL] = {"scroll", scene_scroll_start, scene_scroll_frame, NULL, __load_start_scene_scroll,
                      __load_stop_scene_scroll, __room_size_scroll},
    [SCENE_MONO] = {"mono", scene_mono_start, scene_mono_frame, NULL, __load_start_scene_mono,
                    __load_stop_scene_mono, __room_size_mono},
    [SCENE_SILHOUETTE] = {"silhouette", scene_silhouette_start, scene_silhouette_frame, NULL,
                          __load_start_scene_silhouette, __load_stop_scene_silhouette, __room_size_silhouette},
    [SCENE_INTERLACE] = {"interlace", scene_interlace_start, scene_interlace_frame, NULL,
                         __load_start_scene_interlace, __load_stop_scene_interlace, __room_size_interlace},
    [SCENE_LOGOS] = {"logos", scene_logos_start, scene_logos_frame, scene_logos_poke, __load_start_scene_logos,
                     __load_stop_scene_logos, __room_size_logos},
    [SCENE_SPRITES] = {"sprites", scene_sprites_start, scene_sprites_frame, scene_sprites_poke,
                       __load_start_scene_sprites, __load_stop_scene_sprites, __room_size_sprites},
    [SCENE_SCROLLER] = {"scroller", scene_scroller_start, scene_scroller_frame, scene_scroller_poke,
                        __load_start_scene_scroller, __load_stop_scene_scroller, __room_size_scroller},
    [SCENE_PLASMA] = {"plasma", scene_plasma_start, scene_plasma_frame, scene_plasma_poke,
                      __load_start_scene_plasma, __load_stop_scene_plasma, __room_size_plasma},
    [SCENE_STARS] = {"stars", scene_stars_start, scene_stars_frame, scene_stars_poke,
                     __load_start_scene_stars, __load_stop_scene_stars, __room_size_stars},
};

// The scene that is playing (-1 before the first cut), what it was started with, and what
// the status line says about its cut.
static int playing = -1;
static int setup_given = -1;
static size_t loaded_bytes, room_bytes;
static uint32_t load_us, cut_us, frames, pokes;

// A watch on a fault seen on 1 Jan 2027 and not yet explained: once, a scene's first picture
// did not arrive (the last scene's stayed on the screen). So after a cut to a scene that
// keeps a whole 16-bit picture (scenes_send_first_picture: ball, scroll, interlace), a few
// dots are read back out of the chip's memory and compared with what was sent. The other
// scenes' first pictures are not checked.
#define DOTS_CHECKED 3
static uint32_t cuts, bad_cuts;
static uint8_t bad_got[2], bad_wanted[2];

// True if the dot at (x, y) in the chip's memory is the one in the picture.
static bool __not_in_flash_func(dot_arrived)(const picture_t *picture, int x, int y) {
    // The chip answers with one spare byte, then the dot's two bytes as they were sent.
    uint8_t answer[3];
    screen_read_dots(x, y, answer, sizeof answer);
    const uint8_t *wanted = (const uint8_t *)(picture->dots + y * picture->width + x);
    if (answer[1] == wanted[0] && answer[2] == wanted[1]) {
        return true;
    }
    bad_got[0] = answer[1];
    bad_got[1] = answer[2];
    bad_wanted[0] = wanted[0];
    bad_wanted[1] = wanted[1];
    return false;
}

// What the running scene says it sent since the last status line (scenes_count_sent).
static uint32_t sent_pieces, sent_bytes, sent_us, sent_longest_us;

void __not_in_flash_func(scenes_count_sent)(uint32_t pieces, uint32_t bytes, uint32_t took_us) {
    sent_pieces += pieces;
    sent_bytes += bytes;
    sent_us += took_us;
    if (took_us > sent_longest_us) {
        sent_longest_us = took_us;
    }
}

void __not_in_flash_func(scenes_send_first_picture)(const picture_t *picture) {
    screen_send_wire_picture(picture);
    for (int i = 0; i < DOTS_CHECKED; i++) {
        // Three dots near the left edge, on rows 40, 240 and 440.
        if (!dot_arrived(picture, 8, 40 + i * 200)) {
            bad_cuts++;
            break;
        }
    }
}

int __not_in_flash_func(scenes_setup_given)(void) {
    return setup_given;
}

void __not_in_flash_func(scenes_cut)(unsigned which, int setup) {
    if (which >= SCENE_COUNT) {
        return;
    }
    // Lengths, worked out from the addresses as plain numbers.
    size_t stretch_bytes = (size_t)((uintptr_t)__scenes_end - (uintptr_t)__scenes_start);
    size_t scene_bytes = (size_t)((uintptr_t)scenes[which].in_flash_end - (uintptr_t)scenes[which].in_flash);
    if (scene_bytes > stretch_bytes) {
        return;     // can't happen: the linker makes the stretch as long as the longest scene
    }

    // 1 and 2: dark, and the chip back to showing a plain picture.
    uint32_t cut_start = time_us_32();
    bool was_lit = screen_light_is_on();
    screen_light(false);
    screen_undo_tricks();

    // 3: the load itself. Wipe the stretch, then copy the scene in from flash. No scene is
    // running at this moment (the last one's frame has returned), so nothing is pulled out
    // from under anyone. The button's timer can still interrupt, but its code isn't in a scene.
    playing = -1;
    uint32_t load_start = time_us_32();
    memset(__scenes_start, NOT_CODE, stretch_bytes);
    memcpy(__scenes_start, scenes[which].in_flash, scene_bytes);
    load_us = time_us_32() - load_start;
    loaded_bytes = scene_bytes;
    room_bytes = (size_t)(uintptr_t)scenes[which].room_size;    // the address IS the size (see the top)
    memset(__rooms_start, 0, room_bytes);

    // 4: the scene's first picture, drawn and sent by the scene.
    setup_given = setup;
    scenes[which].start();
    playing = (int)which;
    cuts++;

    // 5: light again, if it was lit before the cut. (If the button had it off, it stays off.
    // A press of the button during the cut itself is lost.)
    if (was_lit) {
        screen_light(true);
    }
    cut_us = time_us_32() - cut_start;

    frames = pokes = 0;
    sent_pieces = sent_bytes = sent_us = sent_longest_us = 0;   // the first picture isn't a frame
}

void __not_in_flash_func(scenes_poke)(uint8_t value) {
    if (playing >= 0 && scenes[playing].poke != NULL) {
        scenes[playing].poke(value);
        pokes++;
    }
}

void __not_in_flash_func(scenes_frame)(void) {
    if (playing < 0) {
        return;
    }
    scenes[playing].frame();
    frames++;

    if (!stage_status_due()) {
        return;     // not time for a status line yet
    }
    uint32_t fps_x100 = stage_fps_x100(frames);
    char status[360];
    snprintf(status, sizeof status,
             "scene %s, cut %lu: setup %d, %u bytes loaded in %lu us, room %u bytes, dark for %lu us, %lu bad cuts (last read %02X%02X, sent %02X%02X): %lu frames, fps %lu.%02lu, %lu pokes, a frame sent %lu pieces, %lu bytes in %lu us (longest %lu us)",
             scenes[playing].name, (unsigned long)cuts, setup_given, (unsigned)loaded_bytes, (unsigned long)load_us,
             (unsigned)room_bytes, (unsigned long)cut_us, (unsigned long)bad_cuts, bad_got[0], bad_got[1],
             bad_wanted[0], bad_wanted[1], (unsigned long)frames, (unsigned long)(fps_x100 / 100),
             (unsigned long)(fps_x100 % 100), (unsigned long)pokes, (unsigned long)(sent_pieces / frames),
             (unsigned long)(sent_bytes / frames), (unsigned long)(sent_us / frames), (unsigned long)sent_longest_us);
    stage_print_status(status);
    frames = pokes = 0;
    sent_pieces = sent_bytes = sent_us = sent_longest_us = 0;
}

void __not_in_flash_func(scenes_run)(unsigned which, uint32_t seconds) {
    scenes_cut(which, -1);
    absolute_time_t time_up = make_timeout_time_ms(seconds * 1000);
    while (absolute_time_diff_us(get_absolute_time(), time_up) > 0) {
        scenes_frame();
    }
}
