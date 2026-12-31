// pi_spi_ram: sending in step with the glass, to stop tearing.
//
// The screen's chip repaints the glass line by line, about 59 times a second. If a new picture
// arrives while it is part-way down, that repaint shows the top of one picture and the bottom
// of another: a "tear". The chip will say which line it is painting (screen_line), so the
// sending can be timed to follow just behind the painting.
//
// A white bar slides across a dark screen, two ways, six seconds each, turn about:
//
//   free      each picture is sent the moment the last one is done
//   in_step   each picture is sent just after the painting has passed the top
//
// The screen is used upright here (320 across, 480 down), so the picture's rows are the lines
// the chip paints, in the same order. Every half second the Pico prints a counted line and
// switches the onboard LED over.

#include <stdio.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/clocks.h"

#include "draw.h"
#include "screen.h"

// How fast the screen's clock ticks: 75 MHz, the fastest the Pico can make.
#define SCREEN_SPEED_HZ (75 * 1000 * 1000)

// The picture, upright: 320 across and 480 down, 307,200 bytes.
#define ACROSS SCREEN_HEIGHT
#define DOWN SCREEN_WIDTH
static uint16_t picture_dots[ACROSS * DOWN];
static const picture_t picture = {picture_dots, ACROSS, DOWN};

// The bar: how wide, and how far it moves each picture.
#define BAR_WIDE 24
#define BAR_STEP 4

// The line the painting should have reached when a send starts: just past the top, so the
// painting stays ahead of the sending all the way down.
#define START_LINE 8

// How the chip's painting keeps time, found by asking it (find_the_beat):
static uint64_t frame_ns;       // one whole repaint of the glass, in thousand-millionths of a second
static uint64_t top_us;         // a moment when the painting was at line 0, on the Pico's clock
#define LINES_PER_REPAINT 484   // 480 lines of picture and 4 of rest (measured 31 Dec 2026)

// Asks which line is being painted and works out when the painting was last at the top.
static void __not_in_flash_func(find_the_top)(void) {
    uint64_t now;
    uint32_t line = screen_line(&now);
    top_us = now - (line * frame_ns / LINES_PER_REPAINT) / 1000;
}

// Finds how long one repaint takes. First roughly, from two asks a few thousandths of a second
// apart (less than one repaint, so the lines can simply be counted). Then finely, from two
// "top" moments a third of a second apart: the rough figure says how many repaints went by
// in between, and dividing gives a much finer one.
static void __not_in_flash_func(find_the_beat)(void) {
    uint64_t first_us, second_us;
    uint32_t first = screen_line(&first_us);
    sleep_us(3500);
    uint32_t second = screen_line(&second_us);
    uint32_t lines = (second + LINES_PER_REPAINT - first) % LINES_PER_REPAINT;
    if (lines == 0) {
        lines = 172;    // no sensible answer (the wire is out?): fall back on the usual figure
    }
    frame_ns = (second_us - first_us) * 1000 * LINES_PER_REPAINT / lines;

    find_the_top();
    uint64_t early_top = top_us;
    sleep_ms(300);
    find_the_top();
    uint64_t gap_ns = (top_us - early_top) * 1000;
    uint64_t repaints = (gap_ns + frame_ns / 2) / frame_ns;
    if (repaints > 0) {
        frame_ns = gap_ns / repaints;
    }
}

// Waits for the next moment the painting reaches START_LINE.
static void __not_in_flash_func(wait_for_start)(void) {
    uint64_t start_us = top_us + (START_LINE * frame_ns / LINES_PER_REPAINT) / 1000;
    uint64_t now = time_us_64();
    if (start_us < now) {
        // Step on by whole repaints to the first start that is still to come.
        uint64_t behind_ns = (now - start_us) * 1000;
        uint64_t steps = behind_ns / frame_ns + 1;
        start_us += steps * frame_ns / 1000;
        top_us += steps * frame_ns / 1000;
    }
    busy_wait_until(from_us_since_boot(start_us));
}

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

    uint32_t screen_hz = screen_start(SCREEN_SPEED_HZ, true);

    // The picture is drawn with colours already in the wire's byte order, so it can be sent
    // exactly as it sits in RAM.
    const uint16_t dark = draw_wire_colour(draw_colour(0, 0, 64));
    const uint16_t white = draw_wire_colour(draw_colour(255, 255, 255));
    draw_fill(&picture, dark);
    screen_send_ready(&picture);

    find_the_beat();

    uint32_t count = 0;
    bool led_on = false;
    int bar_x = 0;
    uint32_t frames = 0, send_us = 0;
    uint64_t window_us = time_us_64();
    absolute_time_t next = delayed_by_ms(get_absolute_time(), 500);

    while (true) {
        // Six seconds (twelve lines) of each way.
        bool in_step = ((count / 12) % 2) == 1;

        // Move the bar: rub out the strip it leaves behind, add the strip it moves onto.
        // Only those two thin strips are drawn, to keep the drawing quick: there is less than a
        // thousandth of a second to spare between one in-step send and the next.
        draw_rect(&picture, bar_x, 0, BAR_STEP, DOWN, dark);
        bar_x = (bar_x + BAR_STEP) % ACROSS;
        draw_rect(&picture, (bar_x + BAR_WIDE - BAR_STEP) % ACROSS, 0, BAR_STEP, DOWN, white);

        if (in_step) {
            wait_for_start();
        }
        uint32_t before = time_us_32();
        screen_send_ready(&picture);
        send_us += time_us_32() - before;
        frames++;

        if (absolute_time_diff_us(get_absolute_time(), next) > 0) {
            continue;       // not time for a line yet: straight on to the next picture
        }
        next = delayed_by_ms(next, 500);

        led_on = !led_on;
        if (led_ok) {
            cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led_on);
        }

        // Frames a second by the clock on the wall: pictures sent, over the time since the
        // last line was printed. Times a hundred, to print two decimal places.
        uint64_t window = time_us_64() - window_us;
        uint32_t fps_x100 = (uint32_t)(frames * 100000000ull / window);
        uint32_t repaints_x100 = (uint32_t)(100000000000ull / frame_ns);

        // "red 0xF800" is the drawing code (draw.c) working out a colour on the Pico itself:
        // the same code the PC tests check. The board test looks for it.
        printf("pi_spi_ram hello %lu: system clock %lu Hz, LED %s, red 0x%04X, screen %s: %lu pictures, each sent in %lu us, fps %lu.%02lu at %lu Hz, glass repaints %lu.%02lu a second\n",
               (unsigned long)count,
               (unsigned long)clock_get_hz(clk_sys),
               led_ok ? (led_on ? "on" : "off") : "not available",
               (unsigned)draw_colour(255, 0, 0),
               in_step ? "in_step" : "free",
               (unsigned long)frames,
               (unsigned long)(send_us / frames),
               (unsigned long)(fps_x100 / 100), (unsigned long)(fps_x100 % 100),
               (unsigned long)screen_hz,
               (unsigned long)(repaints_x100 / 100), (unsigned long)(repaints_x100 % 100));
        count++;
        frames = 0;
        send_us = 0;

        // Printing took a while and the Pico's clock and the chip's drift apart slowly, so ask
        // again where the painting is. 
        find_the_top();
        window_us = time_us_64();
    }
}
