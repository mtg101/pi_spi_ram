// scenes.c: loads a scene from flash into RAM and runs it. See scenes.h.
//
// A hardware file. This loader stays in RAM all the time; the scenes it loads do not. The
// order of things here: the names the linker makes, the table of scenes, what is kept about
// the scene that is playing, then the functions.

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

// The table of scenes: all the loader knows about each one. A line is picked by the scene's
// number (the SCENE_ names in cues.h). The three function pointers are addresses in the
// shared stretch of RAM, so they may be called only while that scene is the one loaded. A
// table of constants, so it stays in flash.
static const struct {
    const char *name;               // for the status line
    void (*start)(void);            // the scene's start: draws and sends its first picture
    void (*frame)(void);            // the scene's frame: makes and sends one frame
    void (*poke)(uint8_t poke_number);    // NULL if the scene takes no pokes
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

// The number of the scene that is playing: -1 before the first cut, and during a cut.
static int playing_scene = -1;

// The setup the playing scene was started with: 0 or more, or -1 for none given.
static int setup_given = -1;

// For the status line, about the last cut: how many bytes of scene were copied in from flash,
// and how many bytes its room is.
static size_t loaded_bytes, room_bytes;

// For the status line. How long the last cut's copying took and how long the whole cut took
// (the time the screen was dark), both in millionths of a second. Then how many frames the
// playing scene has made, and how many pokes it has been given, since the last status line
// (or since the cut, if that is later).
static uint32_t load_us, cut_us, frames_since_status, pokes_since_status;

// A watch on a fault seen on 1 Jan 2027 and not yet explained: once, a scene's first picture
// did not arrive (the last scene's stayed on the screen). So after a cut to a scene that
// keeps a whole 16-bit picture (scenes_send_first_picture: ball, scroll, interlace), a few
// dots are read back out of the chip's memory and compared with what was sent. The other
// scenes' first pictures are not checked. DOTS_CHECKED is how many dots are read back.
#define DOTS_CHECKED 3

// How many cuts there have been since the start, and how many of them had a first picture
// that did not read back as it was sent.
static uint32_t cuts, bad_cuts;

// The last dot that read back wrong: the two bytes the chip gave, and the two that were sent.
// All zeros if none ever has.
static uint8_t bad_dot_read[2], bad_dot_sent[2];

// dot_arrived: checks that one dot of a picture reached the chip.
//
// What it does: reads the dot back out of the chip's memory and compares its two bytes with
//   the same dot of the picture in RAM. Takes a little over five thousandths of a second
//   (screen_read_dots).
// Parameters:
//   picture   the picture that was just sent: the screen's size, in the wire's byte order.
//             Only read. Not NULL (not checked).
//   x, y      which dot: column x of row y, on the screen and in the picture (not checked)
// Returns: true if the chip holds the same two bytes for that dot as the picture does,
//   false if not.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: when it returns false, both pairs of bytes in bad_dot_read and bad_dot_sent, for
//   the status line.
static bool __not_in_flash_func(dot_arrived)(const picture_t *picture, int x, int y) {
    // The chip answers with one spare byte, then the dot's two bytes as they were sent.
    uint8_t answer[3];
    screen_read_dots(x, y, answer, sizeof answer);
    // The same dot in RAM, looked at as two bytes: in the wire's byte order they sit in
    // memory in the order they were sent.
    const uint8_t *wanted = (const uint8_t *)(picture->dots + y * picture->width + x);
    if (answer[1] == wanted[0] && answer[2] == wanted[1]) {
        return true;
    }
    bad_dot_read[0] = answer[1];
    bad_dot_read[1] = answer[2];
    bad_dot_sent[0] = wanted[0];
    bad_dot_sent[1] = wanted[1];
    return false;
}

// What the running scene says it sent since the last status line (scenes_count_sent): how
// many pieces, how many bytes, how long the sending took in all, and the longest single
// count handed in, the last two in millionths of a second.
static uint32_t sent_pieces, sent_bytes, sent_us, sent_longest_us;

// scenes_count_sent: lets a scene have its sending counted in the status line.
//
// What it does: adds to the counts kept for the status line, which then gives each as an
//   average for one frame. A scene's frame may call it once a frame or several times.
// Parameters:
//   pieces    how many separate pieces it sent (rectangles, runs or rows): any number
//   bytes     how many bytes of dots: any number
//   took_us   how long the sending took, in millionths of a second: any number. The longest
//             one handed in since the last status line is printed as well.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Note: the ball, scroll, mono and logos scenes don't call it. Their status lines say 0 sent.
void __not_in_flash_func(scenes_count_sent)(uint32_t pieces, uint32_t bytes, uint32_t took_us) {
    sent_pieces += pieces;
    sent_bytes += bytes;
    sent_us += took_us;
    if (took_us > sent_longest_us) {
        sent_longest_us = took_us;
    }
}

// scenes_send_first_picture: sends a scene's first picture and checks that it arrived.
//
// What it does: sends the whole picture, then reads DOTS_CHECKED dots back from the screen
//   (near the left edge, on rows 40, 240 and 440) to check it arrived: a watch on a fault
//   seen once (see DOTS_CHECKED above). If a dot reads back wrong, the count of bad cuts in
//   the status line goes up by one (once for a picture, however many of its dots are wrong).
//   Nothing is sent again. The reading back adds about 15 thousandths of a second to the cut
//   (three reads of five each).
// Parameters:
//   picture   the picture to send: the screen's size, 320 across and 480 down, in the
//             wire's byte order. Only read. Not NULL (not checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Note: for a scene's start, when its picture is an ordinary 16-bit one. Only the ball,
//   scroll and interlace scenes keep such a picture. The others send their own first picture
//   a row at a time, and those are not checked.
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

// scenes_setup_given: tells a scene the setup it was started with.
//
// What it does: gives the number handed to the scenes_cut that started the playing scene. A
//   scene may call it at any time while it plays.
// Parameters: none.
// Returns: the setup. A cue always gives one, 0 or more (cues.h); -1 means none was given
//   (scenes_run, demo_scenes.c), and it is also -1 before the first cut.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
int __not_in_flash_func(scenes_setup_given)(void) {
    return setup_given;
}

// scenes_cut: cuts to a scene.
//
// What it does: ends the scene that is playing, loads this one and shows its first picture.
//   The cut, the same for every scene:
//   1. the backlight goes off (if it was on), so nothing half-made is seen;
//   2. every screen trick the last scene may have left on is undone (screen_undo_tricks);
//   3. the stretch of RAM is wiped and this scene is copied into it from flash, and its room
//      is filled with zeros;
//   4. the scene's start draws its first picture and sends it;
//   5. the backlight comes back on, if it was on before.
//   Cutting to the scene that is already playing is allowed, and starts it afresh.
// Parameters:
//   scene   the scene's number, 0 to SCENE_COUNT - 1 (the SCENE_ names in cues.h). Any
//           other number does nothing at all.
//   setup   the number the scene can ask for with scenes_setup_given: a cue's setup (0 or
//           more), or -1 for "none given". Any number is handed on as it is; what a scene
//           does with one it doesn't know is up to the scene.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: call it from the main loop, between frames, and never from inside a
//   scene: the scene's own code would be wiped while it was running.
// Leaves: the new scene playing, and the counts for the status line started again from
//   nought.
void __not_in_flash_func(scenes_cut)(unsigned scene, int setup) {
    if (scene >= SCENE_COUNT) {
        return;
    }
    // Lengths, worked out from the addresses as plain numbers. (uintptr_t is a whole number
    // big enough to hold an address: taking one address from another gives the bytes between.)
    size_t stretch_bytes = (size_t)((uintptr_t)__scenes_end - (uintptr_t)__scenes_start);
    size_t scene_bytes = (size_t)((uintptr_t)scenes[scene].in_flash_end - (uintptr_t)scenes[scene].in_flash);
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
    playing_scene = -1;
    uint32_t load_start = time_us_32();
    memset(__scenes_start, NOT_CODE, stretch_bytes);
    memcpy(__scenes_start, scenes[scene].in_flash, scene_bytes);
    load_us = time_us_32() - load_start;
    loaded_bytes = scene_bytes;
    room_bytes = (size_t)(uintptr_t)scenes[scene].room_size;    // the address IS the size (see the top)
    memset(__rooms_start, 0, room_bytes);

    // 4: the scene's first picture, drawn and sent by the scene.
    setup_given = setup;
    scenes[scene].start();
    playing_scene = (int)scene;
    cuts++;

    // 5: light again, if it was lit before the cut. (If the button had it off, it stays off.
    // A press of the button during the cut itself is lost.)
    if (was_lit) {
        screen_light(true);
    }
    cut_us = time_us_32() - cut_start;

    frames_since_status = pokes_since_status = 0;
    sent_pieces = sent_bytes = sent_us = sent_longest_us = 0;   // the first picture isn't a frame
}

// scenes_poke: hands the scene that is playing a number from the tune.
//
// What it does: calls the playing scene's poke with the number, and counts the poke for the
//   status line. Nothing happens if no scene is playing yet, or if the scene takes no pokes.
// Parameters:
//   poke_number   the poke's number, 0 to 127 (cues_poke_number). What it means is up to the
//                 scene. Any other is handed on as it is (not checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: call it between frames, as scenes_cut is.
void __not_in_flash_func(scenes_poke)(uint8_t poke_number) {
    if (playing_scene >= 0 && scenes[playing_scene].poke != NULL) {
        scenes[playing_scene].poke(poke_number);
        pokes_since_status++;
    }
}

// scenes_frame: makes one frame of the scene that is playing.
//
// What it does: calls the playing scene's frame (nothing at all, if no scene has been cut
//   to yet), and prints the status line when it is due. Call it over and over. It comes back
//   when the scene's frame does: a scene usually waits for the glass inside its frame, which
//   keeps it to one frame a repaint. A call that prints the status line takes several
//   thousandths of a second longer.
// Parameters: none.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: after a status line, the counts of frames, pokes and sending started again from
//   nought.
void __not_in_flash_func(scenes_frame)(void) {
    if (playing_scene < 0) {
        return;
    }
    scenes[playing_scene].frame();
    frames_since_status++;

    if (!stage_status_due()) {
        return;     // not time for a status line yet
    }
    // The scene's part of the status line. What the scene said it sent (scenes_count_sent)
    // is divided by the frames counted, to give the figures for one frame; there is at least
    // one frame, the one just made, so the sums never divide by nought.
    uint32_t fps_x100 = stage_fps_x100(frames_since_status);
    char status[360];
    snprintf(status, sizeof status,
             "scene %s, cut %lu: setup %d, %u bytes loaded in %lu us, room %u bytes, dark for %lu us, %lu bad cuts (last read %02X%02X, sent %02X%02X): %lu frames, fps %lu.%02lu, %lu pokes, a frame sent %lu pieces, %lu bytes in %lu us (longest %lu us)",
             scenes[playing_scene].name, (unsigned long)cuts, setup_given, (unsigned)loaded_bytes,
             (unsigned long)load_us, (unsigned)room_bytes, (unsigned long)cut_us, (unsigned long)bad_cuts,
             bad_dot_read[0], bad_dot_read[1], bad_dot_sent[0], bad_dot_sent[1],
             (unsigned long)frames_since_status, (unsigned long)(fps_x100 / 100),
             (unsigned long)(fps_x100 % 100), (unsigned long)pokes_since_status,
             (unsigned long)(sent_pieces / frames_since_status),
             (unsigned long)(sent_bytes / frames_since_status),
             (unsigned long)(sent_us / frames_since_status), (unsigned long)sent_longest_us);
    stage_print_status(status);
    frames_since_status = pokes_since_status = 0;
    sent_pieces = sent_bytes = sent_us = sent_longest_us = 0;
}

// scenes_run: cuts to a scene and plays it for a while.
//
// What it does: cuts to the scene with no setup (the scene sees -1), then makes frames until
//   the time is up, and returns.
// Parameters:
//   scene     the scene's number, 0 to SCENE_COUNT - 1 (cues.h). Any other number does
//             nothing at all, and returns at once.
//   seconds   how long to play it, in whole seconds, counted from the end of the cut. The
//             frame that is being made when the time runs out is finished first. 0 makes no
//             frames. More than about 4,294,000 is not checked (the sum in thousandths of a
//             second no longer fits).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: as for scenes_cut: from the main loop, never from inside a scene.
void __not_in_flash_func(scenes_run)(unsigned scene, uint32_t seconds) {
    if (scene >= SCENE_COUNT) {
        return;
    }
    scenes_cut(scene, -1);
    absolute_time_t time_up = make_timeout_time_ms(seconds * 1000);
    while (absolute_time_diff_us(get_absolute_time(), time_up) > 0) {
        scenes_frame();
    }
}
