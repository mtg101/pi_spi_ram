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
// ROWS AND LINES. A "row" is a row of the picture. A "line" is a line of the glass as the
// chip repaints it, along its long side. Started upright, as this project does, they are the
// same thing: row n is line n.

#ifndef SCREEN_H
#define SCREEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "draw.h"

// The glass's long side and short side, in dots. (Used upright, as this project does, the
// picture is SCREEN_HEIGHT across and SCREEN_WIDTH down: screen_start says more.)
#define SCREEN_WIDTH 480
#define SCREEN_HEIGHT 320

// The chip repaints the glass a line at a time along its long side: lines 0 to 479 are the
// picture, then four more (480 to 483) are a short rest before it starts again at the top.
// Measured 31 Dec 2026.
#define SCREEN_LINES_PER_REPAINT 484
#define SCREEN_LAST_LINE (SCREEN_LINES_PER_REPAINT - 1)

// --- Starting ---

// Sets up the pins and SPI, restarts the screen's chip and switches the picture on, with the
// backlight lit. speed_hz is the clock speed asked for; the answer is the speed the Pico
// really uses (the nearest it can make that isn't faster).
//
// upright false: the picture is 480 across and 320 down (the screen on its side).
// upright true: 320 across and 480 down. Then the rows of the picture are the very lines the
// chip paints the glass by, in the same order, which is what sending in step with it needs.
uint32_t screen_start(uint32_t speed_hz, bool upright);

// Changes the clock speed. The answer is the speed the Pico really uses. The Pico makes its
// SPI clock by dividing its own 150 MHz clock by an even number, so the only speeds on offer
// near the top are 75, 37.5, 25 and 18.75 MHz. (Nothing calls this now: it was for finding
// the fastest speed the screen would take.)
uint32_t screen_set_speed(uint32_t speed_hz);

// --- The backlight ---

// Switches the backlight, the lamp behind the glass, on or off. Dark, the chip and the
// picture carry on just the same; there is only nothing to see them by. Measured 1 Jan 2027:
// the screen's LED pin takes 2.4 thousandths of an amp, which a Pico pin can give, so the pin
// drives it directly.
//
// The push button switches the light too, from a timer (stage.c), so it can change at any
// moment whatever the demo is doing.
void screen_light(bool lit);

// True if the backlight was last switched on (by screen_light). It knows nothing of
// screen_dim: dimmed right down, it still says what screen_light last set.
bool screen_light_is_on(void);

// Dims the backlight: 0 is dark, 255 full. The Pico pulses the light too fast to see, so
// nothing goes down the wire to the screen. screen_light puts it back to plain on or off.
void screen_dim(uint8_t level);

// --- Sending dots ---

// Fills the whole screen with one colour (an ordinary colour, as draw_colour makes).
void screen_fill(uint16_t colour);

// Sends a whole picture of ordinary colours (it must be the screen's size, the way up it was
// started). The bytes of every dot are changed over on the way, which takes 10 thousandths
// of a second more than screen_send_wire_picture. (Nothing calls this now.)
void screen_send(const picture_t *picture);

// Sends a whole picture that is already in the wire's byte order (drawn only with
// draw_wire_colour colours): it goes out exactly as it sits in RAM.
void screen_send_wire_picture(const picture_t *picture);

// Sends one rectangle of a picture to the same place on the screen. The picture must be as
// wide as the screen, with its top left dot the screen's top left dot, and in the wire's
// byte order. The rectangle must be inside it (draw_rect_inside makes sure); one with no
// size sends nothing.
//
// When to send, to avoid a tear: a rectangle less than half the screen wide goes down the
// screen faster than the painting does, so send it once the painting has passed its bottom.
// A wider one goes slower than the painting: send it just after the painting passes its top.
void screen_send_part(const picture_t *picture, rect_t part);

// Sending a rectangle a piece at a time, for a scene that doesn't keep its picture as 16-bit
// dots but makes each row as it goes:
//
//   screen_part_begin   says which rectangle. It must be on the screen and not empty (not
//                       checked). No dots are sent yet.
//   screen_part_dots    hands over some of its dots, in the wire's byte order: left to
//                       right, top row first. Call as often as needed, usually once a row,
//                       until across x down dots have gone.
//   screen_part_end     says it's finished.
//
// Between begin and end the chip is listening for dots and nothing else: call no other
// screen function there.
void screen_part_begin(rect_t part);
void screen_part_dots(const uint16_t *dots, int count);
void screen_part_end(void);

// Sends a run of dots along one row, starting at (x, y): the quickest way to change a few
// dots. count is at least 1 and the run must stay on the row (not checked). The dots are in
// the wire's byte order. Every run costs 11 bytes on top of its dots (saying where it goes).
void screen_send_run(int x, int y, int count, const uint16_t *dots);

// Sending whole rows one at a time, in any order (for interlacing: every other row).
//
//   screen_rows_begin   tells the chip that rows sent next are full width. Sends no dots.
//   screen_send_row     sends row y: a full row of dots (320, upright) in the wire's byte
//                       order. The row's number costs 6 bytes on top of its dots.
//
// The chip remembers "full width" only until something else says which columns it wants:
// any other function here that sends or reads dots. After one of those, call
// screen_rows_begin again before the next screen_send_row.
void screen_rows_begin(void);
void screen_send_row(int y, const uint16_t *dots);

// --- The chip's own tricks ---

// The chip's own scrolling. It moves the picture along the glass without any dots being
// sent: the chip simply starts showing its memory from a different line. (Lines of the
// glass: upright, that is up and down.) A new position is taken up when the painting next
// starts at the top, so it is never seen half done.
//
// screen_scroll_area: says which part scrolls. So many lines at the top and at the bottom of
// the glass are held still (0 and 0 for the whole screen); the lines between scroll.
// screen_scroll_to: the line of the chip's memory to show at the top of the scrolling part.
// It must be one of that part's own lines. What goes off the top comes round at the bottom.
void screen_scroll_area(int still_at_top, int still_at_bottom);
void screen_scroll_to(int line);

// Sends the chip any command, with its data bytes (if any). For trying things out
// (demo_tricks.c): the commands in everyday use have functions of their own.
void screen_send_command(uint8_t command, const uint8_t *data, size_t count);

// Undoes every trick a scene might have left on (scrolling, a strip held still, inverted
// colours, a band, eight colours, red and blue swapped, another brightness curve), so the
// chip shows its memory as a plain picture again. The picture itself and the backlight are
// left alone. About 20 bytes sent. The scene loader calls it at every cut.
void screen_undo_tricks(void);

// --- Asking the chip ---

// Asks the screen a question and reads its answer: sends one command byte, then clocks in
// count bytes on the SDO wire. Done at a slow clock (the chip answers far more slowly than
// it listens), then the clock goes back to the speed it had.
//
// After one of its longer answers the chip mis-hears whatever comes next for a while
// (screen.c says more). This function does not wait that out: its caller must leave the chip
// alone for five thousandths of a second. The functions below all do.
void screen_ask(uint8_t command, uint8_t *answer, size_t count);

// The chip's name, read from the chip itself: 0x7796 for an ST7796. (Nothing calls this now.)
uint16_t screen_ask_name(void);

// Reads dots back out of the chip's own memory, starting at (x, y) and going along the row.
// count is in bytes: answer[0] is a spare byte, then come two bytes for each dot, just as
// they were sent. So one dot is 3 bytes. Takes a little over five thousandths of a second.
void screen_read_dots(int x, int y, uint8_t *answer, size_t count);

// Asks the chip which line of the glass it is painting right now: 0 to 479 are the lines of
// the picture, 480 to 483 the short rest before it starts again.
//
// when_us, if given, is set to the moment of the answer on the Pico's clock (millionths of a
// second since it started): the answer is only useful together with when it was true.
//
// This takes five thousandths of a second, because the chip needs quiet after one of its
// longer answers. So scenes don't call it: they use the functions below.
uint16_t screen_ask_line(uint64_t *when_us);

// --- Keeping time with the glass ---
//
// The chip repaints the glass line by line, top to bottom, about 58 times a second. A change
// sent while the painting is passing through it shows half old and half new for one repaint:
// a tear. So changes are sent when the painting is somewhere else, and for that the Pico has
// to know where the painting is at any moment. Asking the chip is slow (screen_ask_line), so
// the Pico asks now and then and keeps count in between on its own clock: it knows how long
// a repaint takes, and a moment when the painting was at the top, and the rest is sums.

// Measures how long one repaint takes. Call once, after screen_start (it takes about a third
// of a second). stage_start does.
void screen_measure_repaint(void);

// Asks the chip where the painting is, to correct the Pico's count (the two clocks drift
// apart slowly). Call a couple of times a second; it takes five thousandths of a second.
// stage_print_status does, so demos and scenes never need to.
void screen_resync(void);

// Repaints a second as measured, times a hundred (5774 is 57.74).
uint32_t screen_repaints_x100(void);

// Waits until the painting reaches the given line (0 to 483), doing nothing else meanwhile.
// If the painting is there or only just past, returns at once; but never twice in the same
// repaint for nearly the same line, so calling it once for each frame gives one frame for
// each repaint.
void screen_wait_for_line(int line);

// The last moment the painting was at this line, in millionths of a second on the Pico's
// clock. For a scene that times its own sending (scene_stars.c).
uint64_t screen_when_last_at_line(int line);

// How long the painting takes to move down one line, in thousand-millionths of a second
// (about 35,800), as measured at the start.
uint32_t screen_ns_per_line(void);

#endif
