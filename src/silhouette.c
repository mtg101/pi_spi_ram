// silhouette.c: a two-colour film, packed as changes only. See silhouette.h.
//
// Hardware-free: built for the Pico and for the PC, where the tests run it
// (tests/test_silhouette.c). The film's two tables, silhouette_runs and silhouette_starts, are
// made at build time and are in build/silhouette_data.c.

#include "silhouette.h"

#include "ram.h"

// silhouette_unpack_run: takes one packed run of the film apart.
//
// What it does: pulls the four things a run holds out of its one 32-bit number. They sit side
//   by side: x in bits 0 to 8, y in bits 9 to 17, the count in bits 18 to 26, and ink in bit
//   27 (1 for ink, 0 for paper). Nine bits each is enough for 0 to 511, which covers the
//   film's 320 columns and 480 rows.
// Parameters:
//   packed   one of the numbers in silhouette_runs. Any value is taken apart the same way:
//            its top four bits (28 to 31) are not looked at.
// Returns: the run: x, y and count each 0 to 511, and ink true or false.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
silhouette_run_t __not_in_flash_func(silhouette_unpack_run)(uint32_t packed) {
    // ">> 9" slides the number right until the wanted bits are at the bottom; "& 511" then
    // keeps just the bottom nine (511 is nine 1s in binary) and "& 1" just the bottom one.
    silhouette_run_t run = {(int)(packed & 511), (int)((packed >> 9) & 511), (int)((packed >> 18) & 511),
                            ((packed >> 27) & 1) != 0};
    return run;
}

// silhouette_next: says which step of the film follows a given one.
//
// What it does: adds one, but gives 1 after the last step, so the film loops.
// Parameters:
//   step   the step just played: 0 to SILHOUETTE_FRAMES. SILHOUETTE_FRAMES or anything above
//          it gives 1. A step below 0 is not checked: it comes back one bigger.
// Returns: the step to play next: 1 to SILHOUETTE_FRAMES, for a step in range.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Why: it goes back to 1 and not 0 because step 0 draws the first frame on blank paper, while
//   step 1 turns the first frame into the second.
int __not_in_flash_func(silhouette_next)(int step) {
    return step >= SILHOUETTE_FRAMES ? 1 : step + 1;
}

// silhouette_apply_step: plays one step of the film into a one-bit picture.
//
// What it does: draws every run of that step as ink or paper (with bits_rect, one row tall).
// Parameters:
//   picture   a one-bit picture of the film's size, SILHOUETTE_WIDTH by SILHOUETTE_HEIGHT.
//             Must not be NULL (not checked). On a smaller one, the parts of runs that are
//             off it are left out.
//   step      which step, 0 to SILHOUETTE_FRAMES. Not checked: any other number reads
//             outside the table.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: the picture must already hold the frame before (blank paper, for step 0).
// Leaves: the picture holding the frame this step makes.
// Note: the scene on the Pico keeps no picture at all, and sends each run straight to the
//   screen: this is for the tests.
void __not_in_flash_func(silhouette_apply_step)(const bits_t *picture, int step) {
    for (uint32_t i = silhouette_starts[step]; i < silhouette_starts[step + 1]; i++) {
        silhouette_run_t run = silhouette_unpack_run(silhouette_runs[i]);
        bits_rect(picture, run.x, run.y, run.count, 1, run.ink ? BITS_INK : BITS_PAPER);
    }
}
