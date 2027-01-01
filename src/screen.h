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

// The backlight: the lamp behind the glass. Dark, the chip and the picture carry on just the
// same; there is only nothing to see them by. Measured 1 Jan 2027: the screen's LED pin takes
// 2.4 thousandths of an amp, which a Pico pin can give, so the pin drives it directly.
void screen_light(bool lit);
bool screen_lit(void);

// Dims the backlight: 0 is dark, 255 full. The Pico pulses the light too fast to see, so
// nothing goes down the wire to the screen. screen_light puts it back to plain on or off.
void screen_dim(uint8_t level);

// Sends the chip any command, with its data bytes (if any). For trying things out: the
// commands in everyday use have functions of their own.
void screen_command(uint8_t command, const uint8_t *data, size_t count);

// Sending a rectangle a piece at a time, for a scene that doesn't keep its picture as 16-bit
// dots: say which rectangle, hand over its dots row by row (left to right, top row first, in
// the wire's byte order), then say it's finished.
void screen_part_begin(rect_t part);
void screen_part_dots(const uint16_t *dots, int count);
void screen_part_end(void);

// Sends a run of dots along one row, starting at (x, y): the quickest way to change a few dots.
// The dots are in the wire's byte order. Every run costs 11 bytes on top of its dots (saying
// where it goes).
void screen_run(int x, int y, int count, const uint16_t *dots);

// Sending whole rows one at a time, in any order (for interlacing: every other row). Say once
// that what follows is full-width (screen_all_columns), then send each row with screen_row:
// the row's number costs 6 bytes on top of its dots. The dots are in the wire's byte order.
void screen_all_columns(void);
void screen_row(int y, const uint16_t *dots);

// The last moment the glass's painting was at this line, in millionths of a second on the
// Pico's clock, worked out from the beat measured at the start.
uint64_t screen_last_at_line(int line);

// How long the glass's painting takes to move down one line, in thousand-millionths of a
// second (about 35,000), as measured at the start.
uint32_t screen_line_ns(void);

// Undoes every trick a scene might have left on (scrolling, a strip held still, inverted
// colours, a band, eight colours, red and blue swapped, another brightness curve), so the
// chip shows its memory as a plain picture again. The picture itself and the backlight are
// left alone. About 20 bytes sent.
void screen_ordinary(void);

// Reads dots back out of the chip's own memory, starting at (x, y) and going along the row:
// the raw bytes as they arrive (what they mean is being found out: demo_tricks.c).
void screen_read_dots(int x, int y, uint8_t *answer, size_t count);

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
// This takes five thousandths of a second, because the chip needs quiet after one
// of its longer answers (screen.c says more).
uint16_t screen_line(uint64_t *when_us);

// Keeping time with the glass.
//
// The chip repaints the glass line by line, top to bottom, about 58 times a second. A change
// sent while the painting is passing through it shows half old and half new for one repaint:
// a tear. So changes are sent when the painting is somewhere else, and for that the Pico has
// to know where the painting is at any moment. Asking the chip is slow (screen_line), so the
// Pico asks now and then and keeps count in between on its own clock.
//
// screen_find_beat: measures how long one repaint takes. Call once, after screen_start (it
// takes about a third of a second).
// screen_find_top: asks the chip where the painting is, to correct the Pico's count. Call a
// couple of times a second (it takes 2.5 thousandths of a second).
// screen_repaints_x100: repaints a second as measured, times a hundred (5774 is 57.74).
// screen_wait_for_line: waits until the painting reaches the given line (0 to 483). If it is
// there or only just past, returns at once; but never twice in the same repaint for nearly the
// same line, so calling it once for each frame gives one frame for each repaint.
void screen_find_beat(void);
void screen_find_top(void);
uint32_t screen_repaints_x100(void);
void screen_wait_for_line(int line);

// Sends one rectangle of a picture to the same place on the screen. The picture must be the
// screen's size and drawn in the wire's byte order (draw_wire_colour), and the rectangle
// inside it (draw_inside).
//
// When to send, to avoid a tear: a rectangle less than half the screen wide goes down the
// screen faster than the painting does, so send it once the painting has passed its bottom.
// A wider one goes slower than the painting: send it just after the painting passes its top.
void screen_send_part(const picture_t *picture, rect_t part);

// The chip's own scrolling. It moves the picture up the glass without any dots being sent:
// the chip simply starts showing its memory from a different line.
//
// screen_scroll_area: says which part scrolls. So many lines at the top and at the bottom of
// the glass are held still (0 and 0 for the whole screen); the lines between scroll.
// screen_scroll_to: the line of the chip's memory to show at the top of the scrolling part.
// It must be one of that part's own lines. What goes off the top comes round at the bottom.
void screen_scroll_area(int still_at_top, int still_at_bottom);
void screen_scroll_to(int line);

// Fills the whole screen with one colour (16-bit, as draw_colour makes).
void screen_fill(uint16_t colour);

// Sends a whole picture to the screen (it must be the screen's size, the way up it was started).
void screen_send(const picture_t *picture);

// The same, for a picture drawn only with draw_wire_colour colours: it goes out exactly as it
// sits in RAM, which saves the 10 thousandths of a second screen_send spends on byte order.
void screen_send_ready(const picture_t *picture);

#endif
