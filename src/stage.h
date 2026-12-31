// stage.h: what every demo shares.
//
// A hardware file. It holds the Pico's copy of the picture, starts everything up, and prints
// the status line twice a second (which the board test reads).

#ifndef STAGE_H
#define STAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "draw.h"

// The screen upright: 320 across and 480 down.
#define STAGE_ACROSS 320
#define STAGE_DOWN 480

// The Pico's copy of what the screen shows: 307,200 bytes. Everything is drawn here first, in
// the wire's byte order (draw_wire_colour), and then the part that changed is sent.
extern const picture_t stage_picture;

// Starts the messages, the onboard LED and the screen (upright, at full speed), and measures
// how fast the glass repaints.
void stage_start(void);

// True once every half second: time for a status line. Otherwise carry straight on.
bool stage_line_due(void);

// How many status lines have been printed: demos use it to change what they do every so often.
uint32_t stage_count(void);

// Frames a second by the clock on the wall, times a hundred (5790 is 57.90): the frames
// given, over the time since the last status line.
uint32_t stage_fps_x100(uint32_t frames);

// Prints the status line with the demo's own words in it, switches the LED over, and asks the
// chip again where its painting has got to (the Pico's clock and the chip's drift apart).
void stage_line(const char *what);

#endif
