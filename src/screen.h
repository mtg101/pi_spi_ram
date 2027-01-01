// screen.h: the big screen (480 x 320, an ST7796S chip), over SPI.
//
// A hardware file: it drives the Pico's pins, so it is built only for the Pico. It is the
// only file that talks to the screen. The wiring is in wiring.md; how the talking works is
// at the top of screen.c; the whole design is in code.md.
//
// THE IDEA. The screen's chip has a memory of its own that holds the whole picture, and it
// repaints the glass from that memory about 58 times a second. Nothing here draws on the
// glass: every "send" changes some dots of the chip's memory, and the glass shows the change
// at its next repaint. So a picture stays up with nothing being sent, and changing a small
// part costs only that part.
//
// What is in here, in this order:
//
//   starting      screen_start
//   the backlight screen_light, screen_light_is_on, screen_dim
//   sending dots  a whole picture; a rectangle out of a picture; a rectangle a piece at a
//                 time; a run along one row; whole rows in any order
//   the chip's tricks   scrolling, any command at all, undoing them
//   asking the chip     questions and their answers, reading dots back
//   keeping time  knowing which line of the glass is being repainted, and waiting for it
//
// TWO BYTE ORDERS, and the compiler can't tell them apart. A dot is a 16-bit colour, a
// uint16_t. The Pico keeps the low byte of a number first in memory; the wire wants the high
// byte first. So there are two kinds of colour:
//
//   ordinary    as draw_colour makes it. screen_fill and screen_send take these, and change
//               the bytes over as they send.
//   wire order  as draw_wire_colour makes it: the two bytes already changed over, so dots go
//               out exactly as they sit in RAM with no work per dot. Everything else that
//               sends dots takes these: screen_send_wire_picture, screen_send_part,
//               screen_part_dots, screen_send_run, screen_send_row.
//
// Get it wrong and nothing fails: the colours are just wrong (red and blue-green muddled).
//
// WHERE THE DETAIL IS. Below, each function has a line or two saying what it is for. What
// each parameter means, what comes back and what must be true before calling are in the
// comment above the function itself, in screen.c.
//
// ROWS AND LINES. A "row" is a row of the picture. A "line" is a line of the glass as the
// chip repaints it, along its long side. Started upright, as this project does, they are the
// same thing: row n is line n.

#ifndef SCREEN_H
#define SCREEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "draw.h"

// The glass's long side and short side, in dots. Upright, as this project uses it, the
// picture is the short side across (320) and the long side down (480).
#define SCREEN_LONG_SIDE 480
#define SCREEN_SHORT_SIDE 320

// The chip repaints the glass a line at a time along its long side: lines 0 to 479 are the
// picture, then four more (480 to 483) are a short rest before it starts again at the top.
// Measured 31 Dec 2026.
#define SCREEN_LINES_PER_REPAINT 484
#define SCREEN_LAST_LINE (SCREEN_LINES_PER_REPAINT - 1)

// --- Starting ---

// Starts the screen, upright or on its side, at a clock speed; returns the real speed.
uint32_t screen_start(uint32_t speed_hz, bool upright);

// Changes the clock speed; returns the real speed.
uint32_t screen_set_speed(uint32_t speed_hz);

// --- The backlight ---

// Switches the backlight on or off; says which it was last switched to; dims it (0 to 255).
void screen_light(bool lit);
bool screen_light_is_on(void);
void screen_dim(uint8_t level);

// --- Sending dots ---

// Fills the whole screen with one ordinary colour.
void screen_fill(uint16_t colour);

// Sends a whole picture: of ordinary colours (slower), or already in the wire's byte order.
void screen_send(const picture_t *picture);
void screen_send_wire_picture(const picture_t *picture);

// Sends one rectangle out of a picture held in RAM.
void screen_send_part(const picture_t *picture, rect_t part);

// Sends a rectangle a piece at a time, as its rows are made: say which rectangle, hand over
// its dots (as often as needed), say it's finished.
void screen_part_begin(rect_t part);
void screen_part_dots(const uint16_t *dots, int count);
void screen_part_end(void);

// Sends a few dots along one row, starting at (x, y).
void screen_send_run(int x, int y, int count, const uint16_t *dots);

// Sends whole rows in any order: say once that rows follow (this sends no dots), then send
// each row. Saying so is forgotten as soon as any other function here sends or reads dots.
void screen_rows_begin(void);
void screen_send_row(int y, const uint16_t *dots);

// --- The chip's own tricks ---

// The chip's own scrolling, which moves the picture with no dots sent: which lines scroll,
// and which line of memory shows at the top of them.
void screen_scroll_area(int still_at_top, int still_at_bottom);
void screen_scroll_to(int line);

// Sends the chip any command at all, for trying things out.
void screen_send_command(uint8_t command, const uint8_t *data, size_t count);

// Undoes every trick a scene might have left on, so the chip shows a plain picture again.
void screen_undo_tricks(void);

// --- Asking the chip ---

// Asks the chip a question and reads the bytes of its answer. (The caller must then leave
// the chip alone for five thousandths of a second; the three below do that themselves.)
void screen_ask(uint8_t command, uint8_t *answer, size_t count);

// Returns the chip's name: 0x7796 for an ST7796.
uint16_t screen_ask_name(void);

// Reads dots back out of the chip's memory.
void screen_read_dots(int x, int y, uint8_t *answer, size_t count);

// Asks which line of the glass is being painted right now. Slow (five thousandths of a
// second): scenes use the functions below.
uint16_t screen_ask_line(uint64_t *when_us);

// --- Keeping time with the glass ---
//
// The chip repaints the glass line by line, top to bottom, about 58 times a second. A change
// sent while the painting is passing through it shows half old and half new for one repaint:
// a tear. So changes are sent when the painting is somewhere else, and for that the Pico has
// to know where the painting is at any moment. Asking the chip is slow (screen_ask_line), so
// the Pico asks now and then and keeps count in between on its own clock: it knows how long
// a repaint takes, and a moment when the painting was at the top, and the rest is sums.

// Measures how long a repaint takes (once, at the start); asks the chip where the painting
// is, to correct the count (twice a second: stage_print_status does it).
void screen_measure_repaint(void);
void screen_resync(void);

// Returns repaints a second, times a hundred (5774 is 57.74).
uint32_t screen_repaints_x100(void);

// Waits for the painting to reach a line (0 to 483). Once a frame, it keeps a scene to one
// frame for each repaint.
void screen_wait_for_line(int line);

// For a scene that times its own sending: the moment the painting was last at a line (in
// millionths of a second), and how long the painting takes per line (in thousand-millionths).
uint64_t screen_when_last_at_line(int line);
uint32_t screen_ns_per_line(void);

#endif
