// scene_silhouette.c: a two-colour film as a megademo scene (scenes.h, silhouette.h).
//
// The film is kept packed in flash as changes only: for each frame, the runs of dots that
// differ from the frame before. This scene keeps no picture at all. For each frame it reads
// that frame's runs from flash and sends each one straight to the screen: a few thousand
// dots, where a whole picture is 153,600.
//
// Its room is two rows of colour, one all ink and one all paper (1,280 bytes): a run of ink
// is sent as the first so-many dots of the ink row.
//
// No tearing: the runs are in order down the screen, and a row's runs are never sent until
// the glass's painting has gone past that row. So the painting runs ahead and the changes
// follow it down; both must reach the bottom before the painting comes round again.
//
// What it shows: a jointed figure dancing, black on orange, 120 frames going round for ever
//   (made by tools/make_silhouette.py when the program is built).
// Its room: two rows of colour, 1,280 bytes. No picture.
// Each frame: that frame's runs, read from flash and sent one by one behind the painting.
// Setup and pokes: not used.
// The sums: none here beyond taking each run's numbers apart (silhouette.h); the film is
//   worked out on the PC.

#include "pico/stdlib.h"

#include "draw.h"
#include "scenes.h"
#include "screen.h"
#include "silhouette.h"

// Which step of the film the next frame plays: 1 to SILHOUETTE_FRAMES. (Step 0, the whole
// first frame, is sent by the start.)
static int SCENE_DATA(silhouette, next_step) = 1;

// The room: one row all of the ink colour and one all of the paper colour, in the wire's
// byte order. A run of n dots of ink is sent as the first n dots of ink_row.
static uint16_t SCENE_ROOM(silhouette, ink_row)[SILHOUETTE_ACROSS];
static uint16_t SCENE_ROOM(silhouette, paper_row)[SILHOUETTE_ACROSS];

// send_step: sends one step of the film to the screen.
//
// What it does: sends every run of dots that differs from the frame before, read from flash
//   and sent one by one, in order down the screen. A step with no runs sends nothing. Counts
//   what it sent for the status line (scenes_count_sent), unless the step had no runs.
// Parameters:
//   step_number   which step, 0 to SILHOUETTE_FRAMES (120; silhouette.h): 0 draws the first
//                 frame on blank paper, step n turns frame n - 1 into frame n. Not checked:
//                 any other number reads outside silhouette_starts.
//   in_time       true: keep in time with the glass's painting, so nothing tears, and take
//                 at least one repaint: it starts once the painting is 2 lines past the
//                 first row that changes, and never sends a row's runs until the painting
//                 has passed that row. false: send as fast as the runs will go (for the
//                 first picture, which is sent in the dark).
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: ink_row and paper_row must have been filled (scene_silhouette_start does
//   it), and the screen must show the frame before this step's (blank paper, for step 0).
static void SCENE_CODE(silhouette, send_step)(int step_number, bool in_time) {
    // The step's runs are silhouette_runs[first_run] up to, not counting, [end_run].
    uint32_t first_run = silhouette_starts[step_number], end_run = silhouette_starts[step_number + 1];
    if (first_run == end_run) {
        if (in_time) {
            screen_wait_for_line(0);    // nothing changed: just keep to one frame a repaint
        }
        return;
    }

    // Start once the painting is just past the first row that changes.
    int first_row = silhouette_unpack_run(silhouette_runs[first_run]).y;
    if (in_time) {
        screen_wait_for_line(first_row + 2);
    }
    uint64_t start_us = time_us_64();
    uint32_t line_ns = screen_ns_per_line();
    uint32_t bytes = 0;
    int current_row = first_row;

    for (uint32_t i = first_run; i < end_run; i++) {
        silhouette_run_t run = silhouette_unpack_run(silhouette_runs[i]);
        if (in_time && run.y != current_row) {
            // A new row: if we have caught the painting up, let it get past this row first.
            // The painting was 2 lines past first_row at start_us, and takes line_ns (thousand-
            // millionths of a second) a line, so it is 2 lines past this row at clear_us
            // (millionths: hence the 1000).
            current_row = run.y;
            uint64_t clear_us = start_us + (uint64_t)(current_row - first_row) * line_ns / 1000;
            while (time_us_64() < clear_us) {
            }
        }
        screen_send_run(run.x, run.y, run.count, run.ink ? ink_row : paper_row);
        bytes += (uint32_t)run.count * 2;
    }
    scenes_count_sent(end_run - first_run, bytes, (uint32_t)(time_us_64() - start_us));
}

// scene_silhouette_start: the scene's start: shows the film's first frame.
//
// What it does: fills the two rows of colour (black ink, orange paper), fills the screen
//   with paper, and draws the film's first frame on it (step 0, sent as fast as it will go).
//   The setup is not used (scenes_setup_given is not asked): every setup gives the same scene.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), once,
//   just after copying this scene into RAM.
// Leaves: ink_row and paper_row filled, for every step sent after this.
void SCENE_CODE(silhouette, scene_silhouette_start)(void) {
    // Black ink on orange paper. These two are ordinary colours, as draw_colour makes them;
    // the two rows are filled with the same colours in the wire's byte order.
    const uint16_t ink = draw_colour(0, 0, 0), paper = draw_colour(255, 140, 0);
    for (int x = 0; x < SILHOUETTE_ACROSS; x++) {
        ink_row[x] = draw_wire_colour(ink);
        paper_row[x] = draw_wire_colour(paper);
    }
    // Blank paper, then frame 0 drawn on it. screen_fill is the one sending function used
    // here that wants an ordinary colour (it changes the bytes over itself: screen.h), so it
    // is given paper as it is, while everything sent after it comes from the two rows.
    screen_fill(paper);
    send_step(0, false);
}

// scene_silhouette_frame: one frame: the film's next step.
//
// What it does: sends the next step of the film in time with the painting, and moves on to
//   the step after (round to step 1 after the last). Takes one repaint of the glass.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), over
//   and over, after scene_silhouette_start.
// Leaves: next_step moved on.
void SCENE_CODE(silhouette, scene_silhouette_frame)(void) {
    send_step(next_step, true);
    next_step = silhouette_next(next_step);
}
