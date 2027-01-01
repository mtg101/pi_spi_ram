// ram.h: lets every function of ours be marked "keep me in RAM", on the Pico and on the PC.
//
// On the Pico, the SDK's __not_in_flash_func(name) puts a function in RAM instead of flash
// (see the note at the top of main.c). The hardware-free files are also built on the PC for
// the tests, where there is no flash and no such marker, so there it does nothing.
//
// Use it on every function of ours, like this:
//
//     void __not_in_flash_func(draw_fill)(picture_t *picture, uint16_t colour) { ... }

#ifndef RAM_H
#define RAM_H

// For measuring what the rule is worth: building with -DOUR_CODE_IN_FLASH=ON (see CMakeLists.txt)
// switches the marker off, so our functions stay in flash like any ordinary Pico program's.

#if PICO_ON_DEVICE
#include "pico.h"
#if OUR_CODE_IN_FLASH
#undef __not_in_flash_func
#define __not_in_flash_func(name) name
#endif
#else
#define __not_in_flash_func(name) name
#endif

#endif
