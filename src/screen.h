// screen.h: the big screen (480 x 320, an ST7796S chip), over SPI.
//
// A hardware file: it drives the Pico's pins, so it is built only for the Pico.
// The wiring is in wiring.md.

#ifndef SCREEN_H
#define SCREEN_H

#include <stdint.h>

#define SCREEN_WIDTH 480
#define SCREEN_HEIGHT 320

// Sets up the pins and SPI, restarts the screen's chip and switches the picture on.
// speed_hz is the clock speed asked for; the answer is the speed the Pico really uses
// (the nearest it can make that isn't faster).
uint32_t screen_start(uint32_t speed_hz);

// Fills the whole screen with one colour (16-bit, as draw_colour makes).
void screen_fill(uint16_t colour);

#endif
