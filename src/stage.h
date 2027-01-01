// stage.h: what every demo shares: starting everything up, and the status line.
//
// A hardware file. ("Stage" as in a theatre's: what is set up before any act comes on.)
//
// The status line is one long line of text, printed about twice a second over USB and the
// debug probe, saying how things are going: frames a second, what was sent. The board test
// reads it. It isn't printed by itself: the running demo asks "is one due?" each time round
// its loop (stage_status_due) and, if so, prints it with its own words in the middle
// (stage_print_status). The megademo's scene loader does this for every scene (scenes.c).

#ifndef STAGE_H
#define STAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "draw.h"

// The screen upright: 320 across and 480 down.
#define STAGE_ACROSS 320
#define STAGE_DOWN 480

// A whole picture of 16-bit dots, 307,200 bytes, for the early demos (demo_ball, demo_scroll,
// demo_mixed, demo_tricks): they draw here, in the wire's byte order, and send the part that
// changed. The megademo's scenes don't use it: each keeps its own picture in its room
// (scenes.h). In a build whose demo doesn't use it, the linker leaves it out.
extern const picture_t stage_picture;

// Starts the messages (printf, over USB and the debug probe), the onboard LED, the screen
// (upright, at full speed, backlight lit) and the timer that watches the push button, and
// measures how fast the glass repaints. Call once, first.
void stage_start(void);

// True if half a second has gone by since the last status line was due: time to call
// stage_print_status. It stays true until that is called.
bool stage_status_due(void);

// How many status lines have been printed: demos use it to change what they do every so often.
uint32_t stage_lines_printed(void);

// Frames a second by the clock on the wall, times a hundred (5790 is 57.90): the frames
// given, over the time since the last status line. So the caller counts its frames, and
// starts again from 0 after each stage_print_status.
uint32_t stage_fps_x100(uint32_t frames);

// Prints the status line with the demo's own words (what, with no line end) in the middle,
// flips the onboard LED, and asks the chip again where its painting has got to
// (screen_resync: the Pico's clock and the chip's drift apart). Takes several thousandths of
// a second, so a scene with no time to spare loses a frame here.
void stage_print_status(const char *what);

#endif
