// pi_spi_ram: starts everything up and runs one demo.

#include "demos.h"
#include "ram.h"
#include "stage.h"

// Where the code lives:
//
// Our own code runs from RAM, not from the flash chip. Every function of ours is wrapped in
// __not_in_flash_func(...), which tells the build to keep it in RAM (the Pico copies it there
// from flash at power-on, before main starts).
//
// The Pico SDK's code and the wireless chip's driver stay in flash: the wireless chip's
// firmware alone is about 223 KiB, which would not fit in RAM beside the picture.
int __not_in_flash_func(main)(void) {
    stage_start();

    // The demo to run: one of those in demos.h. It never comes back.
    demo_scroll();
}
