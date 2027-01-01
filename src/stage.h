// stage.h: what every demo shares: starting everything up, and the status line.
//
// A hardware file. ("Stage" as in a theatre's: what is set up before any act comes on.)
//
// The status line is one long line of text, printed about twice a second over USB and the
// debug probe, saying how things are going: frames a second, what was sent. The board test
// reads it. It isn't printed by itself: the running demo asks "is one due?" each time round
// its loop (stage_status_due) and, if so, prints it with its own words in the middle
// (stage_print_status). The megademo's scene loader does this for every scene (scenes.c).
//
// The loop every demo is built round, then:
//
//     frames++;
//     if (stage_status_due()) {
//         uint32_t fps_x100 = stage_fps_x100(frames);
//         stage_print_status("my own words");
//         frames = 0;
//     }
//
// Each function's detail is in the comment above the function itself, in stage.c.

#ifndef STAGE_H
#define STAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "draw.h"

// The size of the picture in dots, with the screen upright: 320 across and 480 down.
#define STAGE_WIDTH 320
#define STAGE_HEIGHT 480

// A whole picture of 16-bit dots, 307,200 bytes, for the early demos (demo_ball, demo_scroll,
// demo_mixed, demo_tricks): they draw here, in the wire's byte order, and send the part that
// changed. The megademo's scenes don't use it: each keeps its own picture in its room
// (scenes.h). In a build whose demo doesn't use it, the linker leaves it out.
extern const picture_t stage_picture;

// Starts the messages (printf), the onboard LED, the screen and the timer that watches the
// push button, and measures how fast the glass repaints. Call once, first.
void stage_start(void);

// True if half a second has gone by since the last status line was due: time to call
// stage_print_status. It stays true until that is called.
bool stage_status_due(void);

// Returns how many status lines have been printed: demos use it to change what they do every
// so often.
uint32_t stage_lines_printed(void);

// Returns frames a second by the clock on the wall, times a hundred (5790 is 57.90): the
// frames given, over the time since the last status line.
uint32_t stage_fps_x100(uint32_t frames);

// Prints the status line with the demo's own words in the middle, flips the onboard LED, and
// asks the chip again where its painting has got to. Takes several thousandths of a second.
void stage_print_status(const char *what);

#endif
