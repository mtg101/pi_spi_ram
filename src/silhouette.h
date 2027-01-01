// silhouette.h: a two-colour film, packed as changes only.
//
// Hardware-free: built on the PC too, and tested there. The film itself is made by
// tools/make_silhouette.py at every build, as two tables that live in flash. Each frame is
// stored only as what differs from the frame before: a list of runs, each saying "on row y,
// from column x, this many dots become ink" (or paper). To show the next frame, only those
// dots are sent to the screen.

#ifndef SILHOUETTE_H
#define SILHOUETTE_H

#include <stdbool.h>
#include <stdint.h>

#include "bits.h"

// How many frames before the film comes round to its first again.
#define SILHOUETTE_FRAMES 120

// The film is this big: the screen upright.
#define SILHOUETTE_ACROSS 320
#define SILHOUETTE_DOWN 480

// Every run of every step, one after another, each packed into one number.
extern const uint32_t silhouette_runs[];

// Where each step's runs begin in silhouette_runs. Step 0 draws frame 0 on blank paper. Step n
// (1 to SILHOUETTE_FRAMES) turns frame n-1 into frame n; frame SILHOUETTE_FRAMES is frame 0
// again, so after the last step comes step 1. One more entry marks the end of the last step.
extern const uint32_t silhouette_starts[SILHOUETTE_FRAMES + 2];

// One run, unpacked.
typedef struct {
    int x;          // the first column
    int y;          // the row
    int count;      // how many dots
    bool ink;       // what they become: ink (true) or paper
} silhouette_run_t;

// Unpacks a run: x in bits 0 to 8, y in 9 to 17, the count in 18 to 26, ink in bit 27.
silhouette_run_t silhouette_unpack_run(uint32_t packed);

// The step that follows this one: 1 after the last, so the film loops.
int silhouette_next(int step);

// Plays one step into a one-bit picture of the film's size. (The scene on the Pico keeps no
// picture at all, and sends each run straight to the screen: this is for the tests.)
void silhouette_apply_step(const bits_t *picture, int step);

#endif
