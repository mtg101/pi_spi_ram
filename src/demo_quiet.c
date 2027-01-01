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

#define WAITS 12
#define TRIES 100

// The chip's name as its four answer bytes carry it: one spare byte, then the name a bit late.
static uint16_t __not_in_flash_func(name_now)(void) {
    uint8_t answer[4];
    screen_ask(0xD3, answer, sizeof answer);
    uint32_t bits = ((uint32_t)answer[1] << 16) | ((uint32_t)answer[2] << 8) | answer[3];
    return (uint16_t)(bits >> 7);
}

void __not_in_flash_func(demo_quiet)(void) {
    screen_fill(draw_colour(0, 0, 72));
    sleep_ms(20);
    uint32_t round = 0;

    while (true) {
        uint32_t wrong[WAITS];
        for (int i = 0; i < WAITS; i++) {
            uint32_t wait_us = 500 * (uint32_t)(i + 1);
            wrong[i] = 0;
            for (int t = 0; t < TRIES; t++) {
                name_now();                     // the long answer that upsets the chip
                busy_wait_us(wait_us);
                if (name_now() != 0x7796) {     // asked after the wait: heard properly?
                    wrong[i]++;
                }
                sleep_ms(8);                    // plenty of quiet before the next try
            }
        }
        round++;
        char what[200];
        int at = snprintf(what, sizeof what, "quiet test round %lu, wrong answers in %d at each wait (0.5 ms steps from 0.5):",
                          (unsigned long)round, TRIES);
        for (int i = 0; i < WAITS; i++) {
            at += snprintf(what + at, sizeof what - (size_t)at, " %lu", (unsigned long)wrong[i]);
        }
        stage_print_status(what);
    }
}
