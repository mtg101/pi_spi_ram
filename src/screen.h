// screen.h: the big screen (480 x 320, an ST7796S chip), over SPI.
//
// A hardware file: it drives the Pico's pins, so it is built only for the Pico.
// The wiring is in wiring.md.

#ifndef SCREEN_H
#define SCREEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "draw.h"

#define SCREEN_WIDTH 480
#define SCREEN_HEIGHT 320

// Sets up the pins and SPI, restarts the screen's chip and switches the picture on.
// speed_hz is the clock speed asked for; the answer is the speed the Pico really uses
// (the nearest it can make that isn't faster).
//
// upright false: the picture is 480 across and 320 down (the screen on its side).
// upright true: 320 across and 480 down. Then the rows of the picture are the very lines the
// chip paints the glass by, in the same order, which is what sending in step with it needs.
uint32_t screen_start(uint32_t speed_hz, bool upright);

// Changes the clock speed. The answer is the speed the Pico really uses. The Pico makes its
// SPI clock by dividing its own 150 MHz clock by an even number, so the only speeds on offer
// near the top are 75, 37.5, 25 and 18.75 MHz.
uint32_t screen_set_speed(uint32_t speed_hz);

// Asks the screen a question and reads its answer: sends one command byte, then clocks in
// count bytes on the SDO wire. Done at a slow clock (the chip answers far more slowly than
// it listens), then the clock goes back to the speed it had.
void screen_read(uint8_t command, uint8_t *answer, size_t count);

// The chip's name, read from the chip itself: 0x7796 for an ST7796.
uint16_t screen_chip(void);

// Which line of the glass the chip is painting right now. The chip repaints the glass about
// 59 times a second, line by line along its long side: 0 to 479 are the lines of the picture,
// and 480 to about 483 are a short rest before it starts again. (Measured 31 Dec 2026.)
//
// when_us, if given, is set to the moment of the answer on the Pico's clock (millionths of a
// second since it started): the answer is only useful together with when it was true.
//
// This takes two and a half thousandths of a second, because the chip needs quiet after one
// of its longer answers (screen.c says more).
uint16_t screen_line(uint64_t *when_us);

// Fills the whole screen with one colour (16-bit, as draw_colour makes).
void screen_fill(uint16_t colour);

// Sends a whole picture to the screen (it must be the screen's size, the way up it was started).
void screen_send(const picture_t *picture);

// The same, for a picture drawn only with draw_wire_colour colours: it goes out exactly as it
// sits in RAM, which saves the 10 thousandths of a second screen_send spends on byte order.
void screen_send_ready(const picture_t *picture);

#endif
