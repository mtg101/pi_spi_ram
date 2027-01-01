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

// Which step of the film comes next.
static int SCENE_DATA(silhouette, step) = 1;

static uint16_t SCENE_ROOM(silhouette, ink_row)[SILHOUETTE_ACROSS];
static uint16_t SCENE_ROOM(silhouette, paper_row)[SILHOUETTE_ACROSS];

// Sends one step's runs. In time with the painting, or (for the first picture, in the dark)
// as fast as they will go.
static void SCENE_CODE(silhouette, send_step)(int which, bool in_time) {
    uint32_t first = silhouette_starts[which], end = silhouette_starts[which + 1];
    if (first == end) {
        if (in_time) {
            screen_wait_for_line(0);    // nothing changed: just keep to one frame a repaint
        }
        return;
    }

    // Start once the painting is just past the first row that changes.
    int first_row = silhouette_unpack_run(silhouette_runs[first]).y;
    if (in_time) {
        screen_wait_for_line(first_row + 2);
    }
    uint64_t start_us = time_us_64();
    uint32_t line_ns = screen_ns_per_line();
    uint32_t bytes = 0;
    int row = first_row;

    for (uint32_t i = first; i < end; i++) {
        silhouette_run_t run = silhouette_unpack_run(silhouette_runs[i]);
        if (in_time && run.y != row) {
            // A new row: if we have caught the painting up, let it get past this row first.
            row = run.y;
            uint64_t clear_us = start_us + (uint64_t)(row - first_row) * line_ns / 1000;
            while (time_us_64() < clear_us) {
            }
        }
        screen_send_run(run.x, run.y, run.count, run.ink ? ink_row : paper_row);
        bytes += (uint32_t)run.count * 2;
    }
    scenes_count_sent(end - first, bytes, (uint32_t)(time_us_64() - start_us));
}

void SCENE_CODE(silhouette, scene_silhouette_start)(void) {
    const uint16_t ink = draw_colour(0, 0, 0), paper = draw_colour(255, 140, 0);
    for (int x = 0; x < SILHOUETTE_ACROSS; x++) {
        ink_row[x] = draw_wire_colour(ink);
        paper_row[x] = draw_wire_colour(paper);
    }
    // Blank paper, then frame 0 drawn on it.
    screen_fill(paper);
    send_step(0, false);
}

void SCENE_CODE(silhouette, scene_silhouette_frame)(void) {
    send_step(step, true);
    step = silhouette_next(step);
}
