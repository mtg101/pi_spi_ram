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
// The card: colour bars above, smooth ramps of grey, red, green and blue below. The ramps
// are there because the curve and 8-colour tricks show best on smooth shading.
//
// What each trick really does on this screen is written up in screens.md.

#include <stdio.h>

#include "pico/stdlib.h"

#include "demos.h"
#include "draw.h"
#include "pictures.h"
#include "ram.h"
#include "screen.h"
#include "stage.h"
#include "text.h"

// The label strip at the top, and the card below it.
#define LABEL_DOWN 48
#define CARD_DOWN (STAGE_DOWN - LABEL_DOWN)
#define BARS_DOWN (CARD_DOWN / 2)

// The dots read back in trick J: a run along one row that starts two dots before the first
// colour bar (white) gives way to the second (yellow), so the answer has a change in it to
// find: all-white would look the same however the bytes were arranged.
#define READ_X 38
#define READ_Y 100

enum { PLAIN, STROBE, DIM, INVERT, BAND, EIGHT, RED_BLUE, CURVE, SHAKE, READ, TRICKS };

static const struct {
    const char *name;    // for the status line
    const char *label;   // for the screen
} tricks[TRICKS] = {
    {"A_plain", "A: PLAIN"},   {"B_strobe", "B: STROBE"},     {"C_dim", "C: DIM"},     {"D_invert", "D: INVERT"},
    {"E_band", "E: BAND"},     {"F_8_colour", "F: 8 COLOUR"}, {"G_red_blue", "G: RED BLUE"},
    {"H_curve", "H: CURVE"},   {"I_shake", "I: SHAKE"},       {"J_read", "J: READ"},
};

// How long each trick runs: 8 status lines, which is 4 seconds.
#define LINES_EACH 8
#define TRICK_MS 4000

// Sends a command that has one data byte.
static void __not_in_flash_func(command_1)(uint8_t command, uint8_t data) {
    screen_send_command(command, &data, 1);
}

// Draws the label strip in the Pico's picture and sends it.
static void __not_in_flash_func(show_label)(const char *label) {
    const rect_t strip = {0, 0, STAGE_ACROSS, LABEL_DOWN};
    draw_rect(&stage_picture, 0, 0, STAGE_ACROSS, LABEL_DOWN, draw_wire_colour(draw_colour(0, 0, 0)));
    text_draw(&stage_picture, 10, 10, label, 4, draw_wire_colour(draw_colour(255, 255, 255)));
    screen_wait_for_line(4);
    screen_send_part(&stage_picture, strip);
}

// Puts back whatever a trick changed, so the next one starts from the plain card.
static void __not_in_flash_func(undo)(int trick, bool was_lit) {
    switch (trick) {
    case STROBE:
    case DIM:
        screen_light(was_lit);
        break;
    case INVERT:
        screen_send_command(0x20, NULL, 0);
        break;
    case BAND:
        screen_send_command(0x13, NULL, 0);   // "normal mode": the whole picture again
        break;
    case EIGHT:
        screen_send_command(0x38, NULL, 0);
        break;
    case RED_BLUE:
        command_1(0x36, 0x48);           // the setting screen_start gave it
        break;
    case CURVE:
        command_1(0x26, 0x01);           // the curve the chip starts with
        break;
    case SHAKE:
        screen_scroll_to(LABEL_DOWN);
        break;
    default:
        break;
    }
}

void __not_in_flash_func(demo_tricks)(void) {
    // The card, drawn in ordinary colours and then changed over to the wire's byte order
    // (the bars and ramps are from the first picture tests, which draw ordinary colours).
    const picture_t bars = {stage_picture.dots + LABEL_DOWN * STAGE_ACROSS, STAGE_ACROSS, BARS_DOWN};
    const picture_t ramps = {bars.dots + BARS_DOWN * STAGE_ACROSS, STAGE_ACROSS, CARD_DOWN - BARS_DOWN};
    pictures_colour_bars(&bars);
    pictures_ramps(&ramps);
    uint16_t sent_dot = stage_picture.dots[READ_Y * STAGE_ACROSS + READ_X];
    uint16_t sent_next = stage_picture.dots[READ_Y * STAGE_ACROSS + READ_X + 2];
    for (int i = LABEL_DOWN * STAGE_ACROSS; i < STAGE_ACROSS * STAGE_DOWN; i++) {
        stage_picture.dots[i] = draw_wire_colour(stage_picture.dots[i]);
    }
    draw_rect(&stage_picture, 0, 0, STAGE_ACROSS, LABEL_DOWN, draw_wire_colour(draw_colour(0, 0, 0)));
    screen_send_wire_picture(&stage_picture);
    screen_scroll_area(LABEL_DOWN, 0);   // for trick I: the label stays put, the card scrolls

    int trick = -1;
    bool was_lit = true;          // the backlight, as the button left it, when the trick began
    uint32_t began_ms = 0;
    uint32_t frames = 0;
    uint32_t seed = 12345;        // for the shake's jumps
    uint8_t read_back[12] = {0};
    char what[200];

    while (true) {
        int now_trick = (int)((stage_lines_printed() / LINES_EACH) % TRICKS);
        if (now_trick != trick) {
            if (trick >= 0) {
                undo(trick, was_lit);
            }
            trick = now_trick;
            was_lit = screen_light_is_on();
            show_label(tricks[trick].label);
            began_ms = to_ms_since_boot(get_absolute_time());

            // The tricks that are one command, sent once.
            if (trick == EIGHT) {
                screen_send_command(0x39, NULL, 0);
            } else if (trick == RED_BLUE) {
                command_1(0x36, 0x40);   // 48h without its "blue first" bit
            } else if (trick == READ) {
                screen_read_dots(READ_X, READ_Y, read_back, sizeof read_back);
            }
        }

        // Once a repaint: the tricks that keep changing.
        screen_wait_for_line(4);
        uint32_t ms = to_ms_since_boot(get_absolute_time()) - began_ms;
        switch (trick) {
        case STROBE:
            // Only if the light was on to begin with: the button's "off" is respected.
            if (was_lit) {
                screen_light((ms / 250) % 2 == 0);
            }
            break;
        case DIM:
            if (was_lit) {
                // Down to dark over two seconds, and back up over the next two.
                uint32_t along = ms % TRICK_MS;
                uint32_t level = along < TRICK_MS / 2 ? 255 - along * 255 / (TRICK_MS / 2) : (along - TRICK_MS / 2) * 255 / (TRICK_MS / 2);
                screen_dim((uint8_t)(level > 255 ? 255 : level));
            }
            break;
        case INVERT:
            screen_send_command((ms / 1000) % 2 == 0 ? 0x21 : 0x20, NULL, 0);
            break;
        case BAND: {
            // A band around the middle of the card, its half-height growing from 8 rows to
            // the whole card over the four seconds. 30h: first row and last row, two bytes each.
            int middle = LABEL_DOWN + CARD_DOWN / 2;
            int half = 8 + (int)(ms % TRICK_MS) * (CARD_DOWN / 2 - 8) / TRICK_MS;
            int first = middle - half, last = middle + half - 1;
            const uint8_t rows[4] = {(uint8_t)(first >> 8), (uint8_t)(first & 0xFF), (uint8_t)(last >> 8), (uint8_t)(last & 0xFF)};
            screen_send_command(0x30, rows, sizeof rows);
            screen_send_command(0x12, NULL, 0);
            break;
        }
        case CURVE:
            command_1(0x26, (uint8_t)(1u << ((ms / 1000) % 4)));   // curves 1, 2, 4 and 8
            break;
        case SHAKE:
            if (ms < TRICK_MS / 2) {
                // A jump of 0 to 15 rows, a new one every repaint.
                seed = seed * 1103515245u + 12345u;
                screen_scroll_to(LABEL_DOWN + (int)((seed >> 16) % 16));
            } else {
                // The card's two halves changing places, twice a second.
                screen_scroll_to((ms / 500) % 2 == 0 ? LABEL_DOWN + CARD_DOWN / 2 : LABEL_DOWN);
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
