// ram.h: lets every function of ours be marked "keep me in RAM", on the Pico and on the PC.
//
// The Pico has two kinds of memory. Flash (4 MB) keeps the program with the power off, but
// code run straight from it is read through a small cache over a slow wire, so its speed is
// uneven. RAM (512 KiB) is fast and steady. An ordinary Pico program runs from flash; ours
// runs from RAM (main.c says which parts).
//
// The SDK's __not_in_flash_func(name) does it. It is a macro that wraps a function's NAME
// where the function is written (not in the header's declaration):
//
//     void __not_in_flash_func(draw_fill)(const picture_t *picture, uint16_t colour) { ... }
//
// It expands to the plain name with a label stuck on, roughly
// __attribute__((section(".time_critical.draw_fill"))) draw_fill. A "section" is a named bin
// the compiler puts the function's code in; the linker, which decides where everything
// lives, puts that bin in RAM, and the Pico copies it there from flash before main starts.
// The function is still called as plain draw_fill(...).
//
// The hardware-free files are also built on the PC for the tests, where there is no flash
// and no such marker, so there the macro is just the name.
//
// Two things it does NOT do:
//  - Tables of constants (const ...) stay in flash: the letters' shapes, the sine table, the
//    packed pictures. Only functions and ordinary variables are in RAM.
//  - A megademo scene's functions use SCENE_CODE instead (scenes.h): they are kept in flash
//    and copied into RAM only while their scene plays.
//
// The build fails if a function of ours lands in flash (tools/mem_report.py).

#ifndef RAM_H
#define RAM_H

// For measuring what the rule is worth: building with -DOUR_CODE_IN_FLASH=ON (see CMakeLists.txt)
// switches the marker off, so our functions stay in flash like any ordinary Pico program's.

// PICO_ON_DEVICE is set by the SDK when building for the board, and not in the PC's tests.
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
