// demo_quiet.c: how long must the chip be left alone after it has answered a question?
//
// After one of its longer answers the chip mis-hears whatever is said next for a while
// (screen.c, QUIET_US). This measures how long "a while" is. Each try: ask the chip its name
// (a long answer), wait a chosen time, ask again, and see whether the second answer is right.
// A hundred tries at each wait, from half a thousandth of a second to six, and the status
// line says how many second answers were wrong at each.
//
// A measuring tool, not a show: the screen just holds one colour.

#include <stdio.h>

#include "pico/stdlib.h"

#include "demos.h"
#include "draw.h"
#include "ram.h"
#include "screen.h"
#include "stage.h"

#define WAITS 12    // how many different waits are tried: 0.5, 1, 1.5... 6 thousandths of a second
#define TRIES 100   // how many tries at each wait

// name_now: asks the chip its name, and does not wait afterwards.
//
// What it does: sends the chip's "which chip are you?" command and reads its answer. The name
//   comes in four answer bytes: one spare byte, then the name's 16 bits one clock tick late.
//   So the last three bytes are joined up and shifted right by 7, which drops the 7 bits
//   after the name (screen.c, ask_16_bits, explains the same sum).
// Parameters: none.
// Returns: the name: 0x7796 when the chip heard the question properly, something else (0,
//   usually) when it did not.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Note: unlike screen_ask_name, it does not leave the chip in peace afterwards: the caller
//   chooses the wait, which is the whole point of this demo.
static uint16_t __not_in_flash_func(name_now)(void) {
    uint8_t answer[4];
    screen_ask(0xD3, answer, sizeof answer);   // 0xD3: the chip's "which chip are you?" command
    uint32_t bits = ((uint32_t)answer[1] << 16) | ((uint32_t)answer[2] << 8) | answer[3];
    return (uint16_t)(bits >> 7);
}

// demo_quiet: the demo that measures how long the chip must be left alone after an answer.
//
// What it does: over and over, tries each of the 12 waits a hundred times and prints on the
//   status line how many second answers were wrong at each wait, shortest wait first. The
//   screen is filled with dark blue and left alone.
// Parameters: none.
// Returns: nothing (void). It never returns: it goes round for ever.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: the screen must already be started (stage_start does that, before any demo
//   runs).
// Note: one round takes about 14 seconds (a sum, not a measurement: 1,200 tries of about 11
//   thousandths of a second each).
void __not_in_flash_func(demo_quiet)(void) {
    screen_fill(draw_colour(0, 0, 72));
    sleep_ms(20);
    uint32_t rounds_done = 0;

    while (true) {
        // How many wrong second answers at each wait: wrong_answers[0] for the shortest.
        uint32_t wrong_answers[WAITS];
        for (int wait_index = 0; wait_index < WAITS; wait_index++) {
            // The waits go up in steps of 500 millionths of a second: 500, 1,000... 6,000.
            uint32_t wait_us = 500 * (uint32_t)(wait_index + 1);
            wrong_answers[wait_index] = 0;
            for (int attempt = 0; attempt < TRIES; attempt++) {
                name_now();                     // the long answer that upsets the chip
                busy_wait_us(wait_us);
                if (name_now() != 0x7796) {     // asked after the wait: heard properly?
                    wrong_answers[wait_index]++;
                }
                sleep_ms(8);                    // plenty of quiet before the next try
            }
        }
        rounds_done++;
        // The status line is built up a bit at a time: text_length is how much of what[]
        // is written so far, so each count is added where the last one ended.
        char what[200];
        int text_length = snprintf(what, sizeof what, "quiet test round %lu, wrong answers in %d at each wait (0.5 ms steps from 0.5):",
                                   (unsigned long)rounds_done, TRIES);
        for (int wait_index = 0; wait_index < WAITS; wait_index++) {
            text_length += snprintf(what + text_length, sizeof what - (size_t)text_length, " %lu",
                                    (unsigned long)wrong_answers[wait_index]);
        }
        stage_print_status(what);
    }
}
