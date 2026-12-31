// pi_spi_ram: real pictures.
//
// Holds a whole picture for the screen in RAM, draws a test picture into it, and sends it to
// the screen at full speed: four pictures, three seconds each, round and round.
// Every half second it also prints a counted line and switches the onboard LED over.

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

// The test pictures (pictures.c): the PC tests draw exactly the same ones.
#define PICTURE_COUNT 4
typedef void (*picture_maker_t)(const picture_t *picture);
static const picture_maker_t makers[PICTURE_COUNT] = {
    pictures_which_way, pictures_colour_bars, pictures_ramps, pictures_rectangles};
static const char *const names[PICTURE_COUNT] = {"which_way", "colour_bars", "ramps", "rectangles"};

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
    uint32_t draw_us = 0, send_us = 0;
    absolute_time_t next = get_absolute_time();

    while (true) {
        // A new picture every sixth line (every three seconds). Drawing it into RAM and
        // sending it to the screen are timed separately, with the Pico's own clock.
        unsigned which = (count / 6) % PICTURE_COUNT;
        if (count % 6 == 0) {
            uint32_t start = time_us_32();
            makers[which](&picture);
            uint32_t drawn = time_us_32();
            screen_send(&picture);
            draw_us = drawn - start;
            send_us = time_us_32() - drawn;
        }

        led_on = !led_on;
        if (led_ok) {
            cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led_on);
        }

        // "red 0xF800" is the drawing code (draw.c) working out a colour on the Pico itself:
        // the same code the PC tests check. The board test looks for it.
        printf("pi_spi_ram hello %lu: system clock %lu Hz, LED %s, red 0x%04X, screen %s drawn in %lu us, sent in %lu us at %lu Hz\n",
               (unsigned long)count,
               (unsigned long)clock_get_hz(clk_sys),
               led_ok ? (led_on ? "on" : "off") : "not available",
               (unsigned)draw_colour(255, 0, 0),
               names[which],
               (unsigned long)draw_us,
               (unsigned long)send_us,
               (unsigned long)screen_hz);
        count++;

        // Wait for the next half second on the clock, so the drawing's time doesn't slow the count.
        next = delayed_by_ms(next, 500);
        sleep_until(next);
    }
}
