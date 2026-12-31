// pi_spi_ram: the base speed.
//
// Draws the whole picture afresh, with a block that has moved along a little, sends all of it
// to the screen, and does that again and again as fast as it can, counting: the "frames a
// second" to beat. Measured 31 Dec 2026: 21.8 (and 23.1 when only sending, with no drawing).
//
// Every half second it prints a counted line and switches the onboard LED over.

#include <stdio.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/clocks.h"

#include "draw.h"
#include "pictures.h"
#include "screen.h"

// How fast the screen's clock ticks: 75 MHz, the fastest the Pico can make (its 150 MHz clock
// divided by two). Measured 31 Dec 2026: this screen shows plain colours cleanly at that.
#define SCREEN_SPEED_HZ (75 * 1000 * 1000)

// The picture: one 16-bit colour for every dot of the screen, 307,200 bytes, well over half
// of all the Pico's RAM.
static uint16_t picture_dots[SCREEN_WIDTH * SCREEN_HEIGHT];
static const picture_t picture = {picture_dots, SCREEN_WIDTH, SCREEN_HEIGHT};

// Where the code lives:
//
// Our own code runs from RAM, not from the flash chip. Every function of ours is wrapped in
// __not_in_flash_func(...), which tells the build to keep it in RAM (the Pico copies it there
// from flash at power-on, before main starts).
//
// The Pico SDK's code and the wireless chip's driver stay in flash: the wireless chip's
// firmware alone is about 223 KiB, which would not fit in RAM beside the picture.
int __not_in_flash_func(main)(void) {
    stdio_init_all();

    // The Pico 2 W's onboard LED is on the wireless chip, not on a normal GPIO pin,
    // so the wireless chip has to be started before the LED can be used.
    bool led_ok = (cyw43_arch_init() == 0);

    uint32_t screen_hz = screen_start(SCREEN_SPEED_HZ);

    uint32_t count = 0;
    bool led_on = false;

    // Added up since the last printed line: how many pictures, and the time spent drawing
    // and sending them (the Pico's clock counts millionths of a second).
    uint32_t frames = 0, draw_us = 0, send_us = 0;
    uint32_t block_x = 0;
    absolute_time_t next = delayed_by_ms(get_absolute_time(), 500);

    while (true) {
        uint32_t start = time_us_32();
        pictures_rectangles(&picture);
        draw_rect(&picture, (int)block_x, 60, 30, 30, draw_colour(255, 255, 255));
        block_x = (block_x + 4) % SCREEN_WIDTH;
        uint32_t drawn = time_us_32();
        screen_send(&picture);
        draw_us += drawn - start;
        send_us += time_us_32() - drawn;
        frames++;

        if (absolute_time_diff_us(get_absolute_time(), next) > 0) {
            continue;       // not time for a line yet: straight on to the next picture
        }
        next = delayed_by_ms(next, 500);

        led_on = !led_on;
        if (led_ok) {
            cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led_on);
        }

        // The frames a second is worked out from the time spent drawing and sending only, so
        // the time this line takes to print doesn't count against it. Times a hundred, to
        // print two decimal places without needing fractions.
        uint32_t each_us = (draw_us + send_us) / frames;
        uint32_t fps_x100 = (uint32_t)(100000000ull / each_us);

        // "red 0xF800" is the drawing code (draw.c) working out a colour on the Pico itself:
        // the same code the PC tests check. The board test looks for it.
        printf("pi_spi_ram hello %lu: system clock %lu Hz, LED %s, red 0x%04X, screen draw_and_send: %lu pictures, each drawn in %lu us, sent in %lu us, fps %lu.%02lu at %lu Hz\n",
               (unsigned long)count,
               (unsigned long)clock_get_hz(clk_sys),
               led_ok ? (led_on ? "on" : "off") : "not available",
               (unsigned)draw_colour(255, 0, 0),
               (unsigned long)frames,
               (unsigned long)(draw_us / frames),
               (unsigned long)(send_us / frames),
               (unsigned long)(fps_x100 / 100), (unsigned long)(fps_x100 % 100),
               (unsigned long)screen_hz);
        count++;
        frames = 0;
        draw_us = 0;
        send_us = 0;
    }
}
