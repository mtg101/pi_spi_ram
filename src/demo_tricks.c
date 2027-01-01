// demo_tricks.c: the megademo's box of tricks, tried one after another.
//
// Each trick changes the whole screen for a few bytes sent to the chip, or none at all. None
// of them draws anything: one still card is sent once, and after that only small commands.
// A label at the top says which trick is running, four seconds each, round and round:
//
//   A  PLAIN       nothing: the card as it is, to compare the others with
//   B  STROBE      the backlight switched off and on, twice a second (no faster: fast
//                  full-screen flashing is unpleasant, and dangerous for some people)
//   C  DIM         the backlight faded down to dark and back up (screen_dim)
//   D  INVERT      every colour flipped to its opposite, a second at a time (commands 21h, 20h)
//   E  BAND        only a band of rows shown, growing from the middle (30h, 12h; 13h ends it)
//   F  8 COLOUR    the chip's 8-colour mode (39h; 38h ends it)
//   G  RED BLUE    red and blue swapped (one bit of command 36h)
//   H  CURVE       the chip's four built-in brightness curves, a second each (26h)
//   I  SHAKE       the scroll position jumped about, then the two halves swapped (37h)
//   J  READ        dots read back out of the chip's memory (2Eh); the answer is in the
//                  status line, not on the screen
//
// The card: colour bars above, smooth ramps of red, green and blue below. The ramps are
// there because the curve and 8-colour tricks show best on smooth shading. (A grey ramp was
// meant to show too, and never does: pictures_ramps wants 320 rows for its four ramps and is
// given a card of 216 here, so it draws red, green and 56 rows of blue, and the grey falls
// off the bottom. Listed in PLAN.md.)
//
// What each trick really does on this screen is written up in screens.md.
//
// A hardware file. It draws in stage_picture (stage.h), in the wire's byte order.
//
// THE COMMANDS. The chip's commands are sent here as bare numbers, in hex, as the chip's
// datasheet writes them (0x20 here is "20h" there). What each one means:
//
//   0x12   show only a band of rows ("partial mode"): the rows set with 0x30
//   0x13   show the whole picture again ("normal mode"): ends 0x12
//   0x20   colours as sent: ends 0x21
//   0x21   every colour flipped to its opposite ("invert")
//   0x26   which brightness curve ("gamma"): one byte, 1, 2, 4 or 8, for the chip's four
//   0x30   which rows the band is: the first row and the last, two bytes each, high half first
//   0x36   which way round the picture goes, and whether red or blue comes first: one byte,
//          each bit a switch. 0x48 is what screen_start sets for the screen upright.
//   0x38   all the colours again: ends 0x39
//   0x39   eight colours only: just the top bit of each of red, green and blue is shown
//
// Scrolling (0x37) and reading dots back (0x2E) have functions of their own in screen.c.

#include <stdio.h>

#include "pico/stdlib.h"

#include "demos.h"
#include "draw.h"
#include "pictures.h"
#include "ram.h"
#include "screen.h"
#include "stage.h"
#include "text.h"

// In rows: the label strip at the top (48), the card below it (432), and the colour bars
// that are the card's top half (216). The ramps get the rows that are left, 216 more.
#define LABEL_HEIGHT 48
#define CARD_HEIGHT (STAGE_HEIGHT - LABEL_HEIGHT)
#define BARS_HEIGHT (CARD_HEIGHT / 2)

// The dots read back in trick J: a run along one row that starts two dots before the first
// colour bar (white) gives way to the second (yellow), so the answer has a change in it to
// find: all-white would look the same however the bytes were arranged. READ_X is the column
// of the first dot read and READ_Y its row, counted on the whole screen: each bar is 40 dots
// wide, so columns 38 and 39 are white and 40 onwards are yellow.
#define READ_X 38
#define READ_Y 100

// The tricks, by number, in the order they run: A to J in the list at the top of the file.
// TRICKS, the last, is how many there are.
enum { PLAIN, STROBE, DIM, INVERT, BAND, EIGHT, RED_BLUE, CURVE, SHAKE, READ, TRICKS };

// Each trick's two names, in the same order as the numbers above.
static const struct {
    const char *name;    // for the status line
    const char *label;   // for the screen
} tricks[TRICKS] = {
    {"A_plain", "A: PLAIN"},   {"B_strobe", "B: STROBE"},     {"C_dim", "C: DIM"},     {"D_invert", "D: INVERT"},
    {"E_band", "E: BAND"},     {"F_8_colour", "F: 8 COLOUR"}, {"G_red_blue", "G: RED BLUE"},
    {"H_curve", "H: CURVE"},   {"I_shake", "I: SHAKE"},       {"J_read", "J: READ"},
};

// How long each trick runs: 8 status lines, which is 4 seconds. The same time again in
// thousandths of a second, for the tricks that change as their four seconds go by.
#define LINES_EACH 8
#define TRICK_MS 4000

// send_command_and_byte: sends the chip a command that has one byte of data after it.
//
// What it does: sends the command byte, then the one data byte (screen_send_command).
// Parameters:
//   command     the command's number (the list is at the top of the file). Any byte is sent
//               as it is: what the chip does with one is not checked.
//   data_byte   the one byte the command needs. Which values mean something depends on the
//               command (not checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static void __not_in_flash_func(send_command_and_byte)(uint8_t command, uint8_t data_byte) {
    screen_send_command(command, &data_byte, 1);
}

// show_label: shows words in the label strip at the top of the screen.
//
// What it does: draws the label strip (the top LABEL_HEIGHT rows) in the Pico's picture, black
//   with white letters, and sends it to the screen. Waits for the painting to reach line 4
//   first (just past the strip's top: the strip is full width, so it goes down the screen
//   slower than the painting), so it can take up to one repaint.
// Parameters:
//   label   the words to show, in capitals, at size 4: text ending in a zero byte, only
//           read. At most 13 letters fit across the screen, and more are cut off at the
//           edge. NULL shows an empty black strip.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static void __not_in_flash_func(show_label)(const char *label) {
    const rect_t strip = {0, 0, STAGE_WIDTH, LABEL_HEIGHT};
    draw_rect(&stage_picture, 0, 0, STAGE_WIDTH, LABEL_HEIGHT, draw_wire_colour(draw_colour(0, 0, 0)));
    text_draw(&stage_picture, 10, 10, label, 4, draw_wire_colour(draw_colour(255, 255, 255)));
    screen_wait_for_line(4);
    screen_send_part(&stage_picture, strip);
}

// undo_trick: puts back whatever a trick changed.
//
// What it does: sends the command that ends the trick (or switches the backlight back), so
//   the next trick starts from the plain card.
// Parameters:
//   trick     which trick has just finished: one of the numbers PLAIN to READ. Those that
//             change nothing lasting (PLAIN, READ) need nothing undone. Any other number
//             does nothing.
//   was_lit   whether the backlight was on when that trick began (true: on). The two
//             backlight tricks put it back to that, so a light the button had switched off
//             stays off.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static void __not_in_flash_func(undo_trick)(int trick, bool was_lit) {
    switch (trick) {
    case STROBE:
    case DIM:
        screen_light(was_lit);      // plain on or off again; this also ends any dimming
        break;
    case INVERT:
        screen_send_command(0x20, NULL, 0);   // "invert off": colours as they were sent
        break;
    case BAND:
        screen_send_command(0x13, NULL, 0);   // "normal mode": the whole picture again
        break;
    case EIGHT:
        screen_send_command(0x38, NULL, 0);   // "idle mode off": all the colours again
        break;
    case RED_BLUE:
        // 0x36 sets which way round the picture goes and the colour order. 0x48 is the
        // setting screen_start gave it.
        send_command_and_byte(0x36, 0x48);
        break;
    case CURVE:
        // 0x26 picks a brightness curve: 1 is the curve the chip starts with.
        send_command_and_byte(0x26, 0x01);
        break;
    case SHAKE:
        screen_scroll_to(LABEL_HEIGHT);   // not scrolled at all: the card's top line at the top
        break;
    default:
        break;
    }
}

// demo_tricks: the demo of the chip's tricks, tried one after another.
//
// What it does: sends one still card, then plays ten tricks on it turn about, four seconds
//   each, for ever (the list is at the top of the file). Twice a second it prints a status
//   line naming the trick and the frames made; during trick J the line gives the two colours
//   that were sent and the 12 bytes read back.
// Parameters: none.
// Returns: nothing (void), and it never returns: it loops for ever.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: stage_start.
// Leaves: the chip's scroll area set (the top 48 lines held still).
void __not_in_flash_func(demo_tricks)(void) {
    // The card, drawn in ordinary colours and then changed over to the wire's byte order
    // (the bars and ramps are from the first picture tests, which draw ordinary colours).
    // The bars are a picture in their own right, 216 rows starting below the label; the
    // ramps are another, the 216 rows below the bars. pictures_ramps wants 320 rows for its
    // four ramps, so only red, green and part of the blue are drawn: the grey never shows
    // (listed in PLAN.md).
    const picture_t bars = {stage_picture.dots + LABEL_HEIGHT * STAGE_WIDTH, STAGE_WIDTH, BARS_HEIGHT};
    const picture_t ramps = {bars.dots + BARS_HEIGHT * STAGE_WIDTH, STAGE_WIDTH, CARD_HEIGHT - BARS_HEIGHT};
    pictures_colour_bars(&bars);
    pictures_ramps(&ramps);
    // For trick J's status line: the colours drawn at the first dot that will be read back
    // (white) and two dots further along (yellow), noted now while they are ordinary colours.
    uint16_t sent_dot = stage_picture.dots[READ_Y * STAGE_WIDTH + READ_X];
    uint16_t sent_next = stage_picture.dots[READ_Y * STAGE_WIDTH + READ_X + 2];
    // Every dot below the label strip is changed over to the wire's byte order.
    for (int i = LABEL_HEIGHT * STAGE_WIDTH; i < STAGE_WIDTH * STAGE_HEIGHT; i++) {
        stage_picture.dots[i] = draw_wire_colour(stage_picture.dots[i]);
    }
    draw_rect(&stage_picture, 0, 0, STAGE_WIDTH, LABEL_HEIGHT, draw_wire_colour(draw_colour(0, 0, 0)));
    screen_send_wire_picture(&stage_picture);
    screen_scroll_area(LABEL_HEIGHT, 0);   // for trick I: the label stays put, the card scrolls

    int trick = -1;               // the trick that is running; -1 before the first
    bool was_lit = true;          // the backlight, as the button left it, when the trick began
    uint32_t began_ms = 0;        // when the trick began: thousandths of a second since the start
    uint32_t frames = 0;          // frames made since the last status line
    uint32_t seed = 12345;        // for the shake's jumps
    uint8_t read_back[12] = {0};  // trick J's answer: a spare byte, five dots of two bytes, 1 over
    char what[200];               // the demo's words for the status line

    while (true) {
        // Which trick it is time for: the count of status lines printed is the clock. It
        // goes up by one every LINES_EACH lines, and "% TRICKS" brings it round to 0 again.
        int now_trick = (int)((stage_lines_printed() / LINES_EACH) % TRICKS);
        if (now_trick != trick) {
            if (trick >= 0) {
                undo_trick(trick, was_lit);
            }
            trick = now_trick;
            was_lit = screen_light_is_on();
            show_label(tricks[trick].label);
            began_ms = to_ms_since_boot(get_absolute_time());

            // The tricks that are one command, sent once.
            if (trick == EIGHT) {
                screen_send_command(0x39, NULL, 0);   // "idle mode on": eight colours only
            } else if (trick == RED_BLUE) {
                // 0x36 again, with 0x40: the usual 0x48 without its "blue first" bit (0x08), so
                // the chip takes the red and blue of every dot the other way round.
                send_command_and_byte(0x36, 0x40);
            } else if (trick == READ) {
                screen_read_dots(READ_X, READ_Y, read_back, sizeof read_back);
            }
        }

        // Once a repaint: the tricks that keep changing.
        // ms is how long this trick has been running, in thousandths of a second.
        screen_wait_for_line(4);
        uint32_t ms = to_ms_since_boot(get_absolute_time()) - began_ms;
        switch (trick) {
        case STROBE:
            // Only if the light was on to begin with: the button's "off" is respected.
            // ms / 250 counts quarter seconds; on for the even ones, off for the odd: two
            // flashes a second.
            if (was_lit) {
                screen_light((ms / 250) % 2 == 0);
            }
            break;
        case DIM:
            if (was_lit) {
                // Down to dark over two seconds, and back up over the next two. along is how
                // far through the four seconds, in thousandths; level is the brightness, 255
                // (full) at the start, 0 (dark) half-way, and back to 255 at the end.
                uint32_t along = ms % TRICK_MS;
                uint32_t level = along < TRICK_MS / 2 ? 255 - along * 255 / (TRICK_MS / 2) : (along - TRICK_MS / 2) * 255 / (TRICK_MS / 2);
                screen_dim((uint8_t)(level > 255 ? 255 : level));
            }
            break;
        case INVERT:
            // 0x21 is "invert on", 0x20 "invert off": on for the even seconds, off for the odd.
            // (Sent again every repaint, though it only changes once a second.)
            screen_send_command((ms / 1000) % 2 == 0 ? 0x21 : 0x20, NULL, 0);
            break;
        case BAND: {
            // A band around the middle of the card, its half-height growing from 8 rows to
            // the whole card over the four seconds. 30h: first row and last row, two bytes each.
            int middle = LABEL_HEIGHT + CARD_HEIGHT / 2;
            int half = 8 + (int)(ms % TRICK_MS) * (CARD_HEIGHT / 2 - 8) / TRICK_MS;
            int first = middle - half, last = middle + half - 1;
            // Each row number goes as two bytes, its high half first: ">> 8" is the top 8 bits
            // of the number, "& 0xFF" the bottom 8.
            const uint8_t rows[4] = {(uint8_t)(first >> 8), (uint8_t)(first & 0xFF), (uint8_t)(last >> 8), (uint8_t)(last & 0xFF)};
            screen_send_command(0x30, rows, sizeof rows);   // "the band is these rows"
            screen_send_command(0x12, NULL, 0);             // "show only the band"
            break;
        }
        case CURVE:
            // 0x26 picks a brightness curve. The chip numbers its four 1, 2, 4 and 8: one bit
            // each. "1u << n" is a 1 moved n places left, so seconds 0 to 3 give 1, 2, 4, 8.
            send_command_and_byte(0x26, (uint8_t)(1u << ((ms / 1000) % 4)));
            break;
        case SHAKE:
            if (ms < TRICK_MS / 2) {
                // A jump of 0 to 15 rows, a new one every repaint. The sum on seed is a
                // well-known recipe for numbers that look random: multiply by a big odd number
                // and add another, letting the answer overflow. Its low bits are the least
                // random, so the jump is taken from bit 16 upward (">> 16").
                seed = seed * 1103515245u + 12345u;
                screen_scroll_to(LABEL_HEIGHT + (int)((seed >> 16) % 16));
            } else {
                // The card's two halves changing places, twice a second.
                screen_scroll_to((ms / 500) % 2 == 0 ? LABEL_HEIGHT + CARD_HEIGHT / 2 : LABEL_HEIGHT);
            }
            break;
        default:
            break;
        }
        frames++;

        if (!stage_status_due()) {
            continue;
        }
        if (trick == READ) {
            // The bytes read back are added to the line one at a time as two hex digits.
            // used is how much of what[] is filled so far; it stops 4 short of the end, so
            // there is always room for one more byte's three letters and the closing zero.
            int used = snprintf(what, sizeof what, "tricks %s: sent %04X %04X from (%d,%d), read back", tricks[trick].name,
                                (unsigned)sent_dot, (unsigned)sent_next, READ_X, READ_Y);
            for (size_t i = 0; i < sizeof read_back && used < (int)sizeof what - 4; i++) {
                used += snprintf(what + used, sizeof what - (size_t)used, " %02X", read_back[i]);
            }
        } else {
            snprintf(what, sizeof what, "tricks %s: %lu frames", tricks[trick].name, (unsigned long)frames);
        }
        stage_print_status(what);
        frames = 0;
    }
}
