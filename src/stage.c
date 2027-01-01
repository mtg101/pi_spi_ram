// stage.c: what every demo shares: starting everything up, and the status line. See stage.h.
//
// A hardware file: it uses the Pico's pins, timers and wireless chip, so it is built only
// for the Pico.

#include "stage.h"

#include <stdio.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/clocks.h"

#include "button.h"
#include "ram.h"
#include "screen.h"

// How fast the screen's clock ticks: 75 MHz, the fastest the Pico can make (its 150 MHz clock
// divided by two). Measured 31 Dec 2026: this screen shows pictures cleanly at that.
#define SCREEN_SPEED_HZ (75 * 1000 * 1000)

// The push button that turns the screen's light off and on: between this pin (GP15) and
// ground. The pin is pulled gently up to 3.3V inside the Pico, so it reads high until the
// button joins it to ground: held down is low. BUTTON_LOOK_MS is how often the button is
// looked at, in thousandths of a second.
#define PIN_BUTTON 15
#define BUTTON_LOOK_MS 10

// The memory behind stage_picture: one 16-bit colour for every dot of the screen, 307,200
// bytes. Then the picture itself (stage.h), which says where those dots are and their size.
static uint16_t picture_dots[STAGE_WIDTH * STAGE_HEIGHT];
const picture_t stage_picture = {picture_dots, STAGE_WIDTH, STAGE_HEIGHT};

// The onboard LED: whether it can be used at all (true if the wireless chip it hangs off
// started), and what it was last set to (true is lit).
static bool led_ok;
static bool led_on;

// The screen's clock speed the Pico really uses, in ticks a second: what screen_start returned.
static uint32_t screen_hz;

// How many status lines have been printed since the start.
static uint32_t lines_printed;

// When the last status line was printed (at first, when stage_start ran), in millionths of a
// second since the Pico started: stage_fps_x100 counts frames over the time since then.
static uint64_t last_status_us;

// The moment the next status line is due, as the SDK keeps a moment.
static absolute_time_t next_status_due;

// What is known about the push button (button.h). It starts as all zeros, which means "up".
// Only look_at_button touches it.
static button_t light_button;

// The SDK's own notes for the timer that looks at the button. They must last as long as the
// timer runs, which is for ever, so they are kept here and not inside a function.
static repeating_timer_t button_timer;

// look_at_button: looks at the push button once, and flips the screen's light on a press.
//
// What it does: reads the button's pin, and if the button has just been pressed, switches
//   the screen's light to the other of on and off. Nothing of ours calls it: the Pico's timer
//   does, every 10 thousandths of a second, whatever the demo is doing. The timer interrupts
//   the demo for a few millionths of a second. The demo is not told of a press: it carries on
//   drawing and sending in the dark.
// Parameters:
//   timer   the SDK's notes for the timer that called. Not used, so anything may be given.
// Returns: true, always, which tells the SDK to keep the timer going (false would stop it).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: what is known about the button (light_button) brought up to date.
static bool __not_in_flash_func(look_at_button)(repeating_timer_t *timer) {
    (void)timer;    // says "not used on purpose", so the compiler doesn't warn
    // gpio_get reads the pin: 1 for high, 0 for low. The pin is low while the button is held,
    // so "!" turns the reading into "is it down right now?". button_pressed is not a plain
    // question: it keeps count in light_button of how many looks running the button has
    // looked changed, so it must be called exactly once for each look. It gives true once
    // for each press, at the look where the press is believed.
    if (button_pressed(&light_button, !gpio_get(PIN_BUTTON))) {
        screen_light(!screen_light_is_on());
    }
    return true;   // keep the timer going
}

// stage_start: starts everything a demo needs.
//
// What it does: starts the messages (printf, over USB and the debug probe), the onboard LED,
//   the screen (upright, at full speed, backlight lit) and the timer that watches the push
//   button. It also measures how fast the glass repaints. It takes most of a second (the
//   screen's chip is given half a second to wake, and measuring the repaint takes a third).
// Parameters: none.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: nothing. Call it once, first, before anything else of ours.
// Leaves: the first status line due half a second later, and the button's timer running
//   for ever.
void __not_in_flash_func(stage_start)(void) {
    stdio_init_all();

    // The Pico 2 W's onboard LED is on the wireless chip, not on a normal GPIO pin,
    // so the wireless chip has to be started before the LED can be used.
    led_ok = (cyw43_arch_init() == 0);

    // The screen: true is "upright", 320 across and 480 down. Then the length of a repaint.
    screen_hz = screen_start(SCREEN_SPEED_HZ, true);
    screen_measure_repaint();

    // The button's pin: an input, pulled gently up to 3.3V by a resistor inside the Pico so
    // that it reads high when the button is not joining it to ground. Then the timer: from
    // now on the SDK calls look_at_button every BUTTON_LOOK_MS thousandths of a second. (NULL:
    // nothing extra to hand to it. button_timer: where the SDK keeps its notes.)
    gpio_init(PIN_BUTTON);
    gpio_set_dir(PIN_BUTTON, GPIO_IN);
    gpio_pull_up(PIN_BUTTON);
    add_repeating_timer_ms(BUTTON_LOOK_MS, look_at_button, NULL, &button_timer);

    last_status_us = time_us_64();
    next_status_due = delayed_by_ms(get_absolute_time(), 500);
}

// stage_status_due: says whether it is time to print a status line.
//
// What it does: compares the clock with the moment the next status line is due. A demo asks
//   each time round its loop.
// Parameters: none.
// Returns: true if half a second has gone by since the last status line was due (or since
//   stage_start, for the first). It stays true until stage_print_status is called.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
bool __not_in_flash_func(stage_status_due)(void) {
    // absolute_time_diff_us gives how long from the first moment to the second, in millionths
    // of a second: nought or less means the due moment is now or already past.
    return absolute_time_diff_us(get_absolute_time(), next_status_due) <= 0;
}

// stage_lines_printed: says how many status lines have been printed.
//
// What it does: gives the count kept by stage_print_status. Two lines are printed a second,
//   so it is also a slow clock: demos use it to change what they do every so often.
// Parameters: none.
// Returns: how many status lines have been printed since the start: 0 or more.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
uint32_t __not_in_flash_func(stage_lines_printed)(void) {
    return lines_printed;
}

// stage_fps_x100: works out frames a second by the clock on the wall.
//
// What it does: divides the frames by the time since the last stage_print_status (or since
//   stage_start). So the caller counts its frames, calls this just before
//   stage_print_status, and starts counting again from 0 after it.
// Parameters:
//   frames   how many frames the caller has made since the last stage_print_status (or
//            since stage_start): 0 or more
// Returns: frames a second, times a hundred (5790 is 57.90). 0 if no time at all has passed
//   since the last stage_print_status (less than a millionth of a second), since the sum
//   divides by that time.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
uint32_t __not_in_flash_func(stage_fps_x100)(uint32_t frames) {
    uint64_t since_status_us = time_us_64() - last_status_us;
    if (since_status_us == 0) {
        return 0;
    }
    // Frames a second is frames divided by seconds. The time is in millionths of a second,
    // so multiply by a million; and by a hundred more for the "times a hundred".
    return (uint32_t)(frames * 100000000ull / since_status_us);
}

// stage_print_status: prints the status line.
//
// What it does: prints one long line of text saying how things are going, which the board
//   test reads. It also flips the onboard LED (so the LED blinks once a second while all is
//   well) and asks the chip again where its painting has got to (screen_resync: the Pico's
//   clock and the chip's drift apart). Takes several thousandths of a second, so a scene
//   with no time to spare loses a frame here.
// Parameters:
//   what   the demo's own words for the middle of the line, with no line end: text ending
//          in a zero byte, only read. They go after "screen " and before ", at ... Hz". Not
//          NULL (not checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: stage_start.
// Leaves: the next status line due half a second after this one was due, the count of lines
//   printed one higher, and the time that stage_fps_x100 measures over started again.
void __not_in_flash_func(stage_print_status)(const char *what) {
    // Half a second after the last one was DUE, not after now: so the lines keep to a steady
    // beat even when one is printed a little late.
    next_status_due = delayed_by_ms(next_status_due, 500);

    led_on = !led_on;
    if (led_ok) {
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led_on);
    }

    // "red 0xF800" is the drawing code (draw.c) working out a colour on the Pico itself:
    // the same code the PC tests check. The board test looks for it.
    uint32_t repaints_x100 = screen_repaints_x100();
    printf("pi_spi_ram hello %lu: system clock %lu Hz, LED %s, red 0x%04X, screen %s, at %lu Hz, glass repaints %lu.%02lu a second, light %s\n",
           (unsigned long)lines_printed,
           (unsigned long)clock_get_hz(clk_sys),
           led_ok ? (led_on ? "on" : "off") : "not available",
           (unsigned)draw_colour(255, 0, 0),
           what,
           (unsigned long)screen_hz,
           (unsigned long)(repaints_x100 / 100), (unsigned long)(repaints_x100 % 100),
           screen_light_is_on() ? "on" : "off");
    lines_printed++;

    // Printing took a while, and the Pico's clock and the chip's drift apart slowly, so ask
    // again where the painting is.
    screen_resync();
    last_status_us = time_us_64();
}
