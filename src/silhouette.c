// silhouette.c: a two-colour film, packed as changes only. See silhouette.h.

#include "silhouette.h"

#include "ram.h"

silhouette_run_t __not_in_flash_func(silhouette_unpack_run)(uint32_t packed) {
    silhouette_run_t run = {(int)(packed & 511), (int)((packed >> 9) & 511), (int)((packed >> 18) & 511),
                            ((packed >> 27) & 1) != 0};
    return run;
}

int __not_in_flash_func(silhouette_next)(int step) {
    return step >= SILHOUETTE_FRAMES ? 1 : step + 1;
}

void __not_in_flash_func(silhouette_apply_step)(const bits_t *picture, int step) {
    for (uint32_t i = silhouette_starts[step]; i < silhouette_starts[step + 1]; i++) {
        silhouette_run_t run = silhouette_unpack_run(silhouette_runs[i]);
        bits_rect(picture, run.x, run.y, run.count, 1, run.ink ? BITS_INK : BITS_PAPER);
    }
}
