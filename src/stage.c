// stage.c: what every demo shares. See stage.h.

#include "stage.h"

#include <stdio.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/clocks.h"

#include "ram.h"
#include "screen.h"

// How fast the screen's clock ticks: 75 MHz, the fastest the Pico can make (its 150 MHz clock
// divided by two). Measured 31 Dec 2026: this screen shows pictures cleanly at that.
#define SCREEN_SPEED_HZ (75 * 1000 * 1000)

static uint16_t picture_dots[STAGE_ACROSS * STAGE_DOWN];
const picture_t stage_picture = {picture_dots, STAGE_ACROSS, STAGE_DOWN};

static bool led_ok;
static bool led_on;
static uint32_t screen_hz;
static uint32_t count;
static uint64_t window_us;
static absolute_time_t next_line;

void __not_in_flash_func(stage_start)(void) {
    stdio_init_all();

    // The Pico 2 W's onboard LED is on the wireless chip, not on a normal GPIO pin,
    // so the wireless chip has to be started before the LED can be used.
    led_ok = (cyw43_arch_init() == 0);

    screen_hz = screen_start(SCREEN_SPEED_HZ, true);
    screen_find_beat();

    window_us = time_us_64();
    next_line = delayed_by_ms(get_absolute_time(), 500);
}

bool __not_in_flash_func(stage_line_due)(void) {
    return absolute_time_diff_us(get_absolute_time(), next_line) <= 0;
}

uint32_t __not_in_flash_func(stage_count)(void) {
    return count;
}

uint32_t __not_in_flash_func(stage_fps_x100)(uint32_t frames) {
    uint64_t window = time_us_64() - window_us;
    return (uint32_t)(frames * 100000000ull / window);
}

void __not_in_flash_func(stage_line)(const char *what) {
    next_line = delayed_by_ms(next_line, 500);

    led_on = !led_on;
    if (led_ok) {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led_on);
    }

    // "red 0xF800" is the drawing code (draw.c) working out a colour on the Pico itself:
    // the same code the PC tests check. The board test looks for it.
    uint32_t repaints_x100 = screen_repaints_x100();
    printf("pi_spi_ram hello %lu: system clock %lu Hz, LED %s, red 0x%04X, screen %s, at %lu Hz, glass repaints %lu.%02lu a second\n",
           (unsigned long)count,
           (unsigned long)clock_get_hz(clk_sys),
           led_ok ? (led_on ? "on" : "off") : "not available",
           (unsigned)draw_colour(255, 0, 0),
           what,
           (unsigned long)screen_hz,
           (unsigned long)(repaints_x100 / 100), (unsigned long)(repaints_x100 % 100));
    count++;

    // Printing took a while, and the Pico's clock and the chip's drift apart slowly, so ask
    // again where the painting is.
    screen_find_top();
    window_us = time_us_64();
}
