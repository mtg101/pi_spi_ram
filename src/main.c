// pi_spi_ram: the first picture.
//
// Fills the big screen with red, then green, then blue, a second each, over and over,
// each round at a different clock speed, to find out how fast this screen will go.
// Every half second it also prints a counted line and switches the onboard LED over.

#include <stdio.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/clocks.h"

#include "draw.h"
#include "screen.h"

// The speeds to try for the screen's clock, slowest first: each gets one round of red, green
// and blue (three seconds), then the next, round and round. They are the four fastest the Pico
// can make (its 150 MHz clock divided by 8, 6, 4 and 2).
#define SPEED_COUNT 4
static const uint32_t speeds_hz[SPEED_COUNT] = {18750000, 25000000, 37500000, 75000000};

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

    uint32_t screen_hz = screen_start(speeds_hz[0]);

    // The three colours, and their names for the printed line.
    const uint16_t colours[3] = {draw_colour(255, 0, 0), draw_colour(0, 255, 0), draw_colour(0, 0, 255)};
    const char *const names[3] = {"red", "green", "blue"};

    uint32_t count = 0;
    bool led_on = false;
    uint32_t fill_us = 0;
    absolute_time_t next = get_absolute_time();

    while (true) {
        // A new colour every second line (once a second), timed with the Pico's own clock.
        unsigned which = (count / 2) % 3;
        if (count % 2 == 0) {
            if (which == 0) {
                // A new round of colours: move on to the next speed.
                screen_hz = screen_set_speed(speeds_hz[(count / 6) % SPEED_COUNT]);
            }
            uint32_t before = time_us_32();
            screen_fill(colours[which]);
            fill_us = time_us_32() - before;
        }

        led_on = !led_on;
        if (led_ok) {
            cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led_on);
        }

        // "red 0xF800" is the drawing code (draw.c) working out a colour on the Pico itself:
        // the same code the PC tests check. The board test looks for it.
        printf("pi_spi_ram hello %lu: system clock %lu Hz, LED %s, red 0x%04X, screen %s filled in %lu us at %lu Hz\n",
               (unsigned long)count,
               (unsigned long)clock_get_hz(clk_sys),
               led_ok ? (led_on ? "on" : "off") : "not available",
               (unsigned)draw_colour(255, 0, 0),
               names[which],
               (unsigned long)fill_us,
               (unsigned long)screen_hz);
        count++;

        // Wait for the next half second on the clock, so the fill's time doesn't slow the count.
        next = delayed_by_ms(next, 500);
        sleep_until(next);
    }
}
