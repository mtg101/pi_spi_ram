// pi_spi_ram: starts everything up and runs one demo. Which one is the single call at the
// bottom: change it, build and flash, and the board does something else (demos.h lists them).
// How all the code fits together: code.md.

#include "demos.h"
#include "ram.h"
#include "stage.h"

// Where the code lives:
//
// Our own code runs from RAM, not from the flash chip. Every function of ours is wrapped in
// __not_in_flash_func(...), which tells the build to keep it in RAM (the Pico copies it there
// from flash at power-on, before main starts): ram.h says how. The megademo's scenes are the
// exception: each is kept in flash and copied into RAM only while it plays (scenes.h).
//
// The Pico SDK's code and the wireless chip's driver stay in flash: the wireless chip's
// firmware alone is about 223 KiB, which would not fit in RAM beside the picture.
int __not_in_flash_func(main)(void) {
    stage_start();

    // The demo to run: one of those in demos.h. It loops for ever, so main never returns.
    demo_cues();
}
