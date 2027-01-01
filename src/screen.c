// screen.c: the big screen (480 x 320, an ST7796S chip), over SPI.
//
// How talking to the screen works:
//
//  - CS low says "I'm talking to you"; it goes back high when we've finished.
//  - Each bit goes out on the data wire (SDI), and the clock wire (SCK) ticks once per bit.
//  - The DC wire says what a byte is: low for a command ("here comes a picture"),
//    high for data (the numbers that go with a command, or the picture's colours).
//
// To draw, we send three commands: which columns (2Ah), which rows (2Bh), then "picture data
// follows" (2Ch) and two bytes of colour for every dot in that rectangle.

#include "screen.h"

#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/spi.h"

#include "draw.h"
#include "ram.h"

// The Pico's pins, by GP number (wiring.md). GP18 and GP19 are two of the pins the Pico's
// first SPI unit ("spi0") can use for its clock and its data out.
#define PIN_SDO 4       // the data, screen to Pico (only used when reading)
#define PIN_DC 16       // command or data
#define PIN_CS 17       // "I'm talking to you"
#define PIN_SCK 18      // the clock
#define PIN_SDI 19      // the data, Pico to screen
#define PIN_RESET 20    // restarts the screen's chip
#define PIN_LIGHT 21    // the backlight: high is lit

// The screen chip's commands we use (from the ST7796S datasheet).
#define CMD_RESET 0x01          // start again from power-on settings
#define CMD_WAKE 0x11           // leave sleep
#define CMD_PICTURE_ON 0x29     // show the picture
#define CMD_COLUMNS 0x2A        // which columns the next picture data fills
#define CMD_ROWS 0x2B           // which rows
#define CMD_PICTURE_DATA 0x2C   // picture data follows
#define CMD_DIRECTION 0x36      // which way round the picture goes, and the colour order
#define CMD_COLOUR_DEPTH 0x3A   // how many bits per dot

// The clock speed for reading. The datasheet promises answers at up to 6.7 MHz; this asks for
// 4 MHz and gets 3.9 (150 MHz divided by 38).
#define READ_SPEED_HZ (4 * 1000 * 1000)

// After one of the longer answers (the chip's name, the line being painted) the chip mis-hears
// whatever is said to it next for a while: found by experiment, 31 Dec 2026. A question asked
// too soon gets the answer 0, and a picture sent too soon put the chip to sleep.
//
// Measured 1 Jan 2027 (demo_quiet.c, 100 tries at each wait): the edge is sharp and it moves.
// Two thousandths of a second always failed. Two and a half, the wait used until then, passed
// every time once the chip had been running a while, and failed every time in the first
// seconds of one start. That start was one where the glass repainted slowly (56.3 a second,
// not the usual 57.9): the chip's own clock seems to run slower on some starts, and everything
// it times stretches with it. So the wait is now five thousandths, twice the edge, in millionths.
#define QUIET_US 5000

// The clock speed in use for sending, so it can be put back after a read.
static uint32_t send_speed_hz;

// The picture's size, which depends on which way up the screen was started.
static int across = SCREEN_WIDTH;
static int down = SCREEN_HEIGHT;

// One row of the screen as bytes, ready to send: two bytes for each dot.
// The chip's "which way round" setting, as screen_start chose it.
static uint8_t direction;

static uint16_t row_dots[SCREEN_WIDTH];
static uint8_t row_bytes[SCREEN_WIDTH * 2];

// Sends one command byte, then the data bytes that go with it (if any).
// CS is left low: the caller raises it when the whole message is done.
static void __not_in_flash_func(send_command)(uint8_t command, const uint8_t *data, size_t count) {
    gpio_put(PIN_DC, 0);
    spi_write_blocking(spi0, &command, 1);
    gpio_put(PIN_DC, 1);
    if (count > 0) {
        spi_write_blocking(spi0, data, count);
    }
}

// A whole short message: CS low, the command and its data, CS high.
static void __not_in_flash_func(message)(uint8_t command, const uint8_t *data, size_t count) {
    gpio_put(PIN_CS, 0);
    send_command(command, data, count);
    gpio_put(PIN_CS, 1);
}

uint32_t __not_in_flash_func(screen_start)(uint32_t speed_hz, bool upright) {
    // The three wires we work by hand: all outputs, CS resting high (not talking).
    gpio_init(PIN_CS);
    gpio_put(PIN_CS, 1);
    gpio_set_dir(PIN_CS, GPIO_OUT);
    gpio_init(PIN_DC);
    gpio_put(PIN_DC, 1);
    gpio_set_dir(PIN_DC, GPIO_OUT);
    // The backlight, lit from the start. (Until this line runs the pin is not driven at all,
    // so the screen is dark for the first moment after power-on or a flash.)
    gpio_init(PIN_LIGHT);
    gpio_put(PIN_LIGHT, 1);
    gpio_set_dir(PIN_LIGHT, GPIO_OUT);
    gpio_init(PIN_RESET);
    gpio_put(PIN_RESET, 1);
    gpio_set_dir(PIN_RESET, GPIO_OUT);

    // The clock and data wires are handed to the Pico's SPI unit, which shifts the bits
    // out by itself, 8 at a time, highest bit first.
    uint32_t real_hz = spi_init(spi0, speed_hz);

    // "Mode 3": the clock wire rests high between bytes, and the screen reads the data wire
    // each time the clock goes up. The screen reads on the same edge as in the usual setting
    // (mode 0, clock resting low), but in mode 0 the Pico's SPI unit pauses for one and a half
    // ticks after every byte; in mode 3 it sends them back to back.
    spi_set_format(spi0, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);
    gpio_set_function(PIN_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_SDI, GPIO_FUNC_SPI);
    send_speed_hz = speed_hz;

    // The wire the screen answers on. The screen lets go of it when it isn't answering, so a
    // gentle pull towards zero (a resistor inside the Pico) stops it drifting about.
    gpio_set_function(PIN_SDO, GPIO_FUNC_SPI);
    gpio_pull_down(PIN_SDO);

    // Restart the chip with its RESET wire (low, then high), then by command as well.
    // The waits are the datasheet's: the chip needs time to wake.
    gpio_put(PIN_RESET, 0);
    sleep_ms(20);
    gpio_put(PIN_RESET, 1);
    sleep_ms(150);
    message(CMD_RESET, NULL, 0);
    sleep_ms(150);
    message(CMD_WAKE, NULL, 0);
    sleep_ms(150);

    // 55h: 16 bits for every dot.
    const uint8_t depth = 0x55;
    message(CMD_COLOUR_DEPTH, &depth, 1);

    // 28h: the picture lies on its side (480 across, 320 down). 48h: upright (320 across, 480
    // down). Both also set the chip's colour order to suit this glass: if red and blue come
    // out swapped, these are the numbers to change.
    direction = upright ? 0x48 : 0x28;
    across = upright ? SCREEN_HEIGHT : SCREEN_WIDTH;
    down = upright ? SCREEN_WIDTH : SCREEN_HEIGHT;
    message(CMD_DIRECTION, &direction, 1);

    message(CMD_PICTURE_ON, NULL, 0);
    sleep_ms(20);
    return real_hz;
}

void __not_in_flash_func(screen_light)(bool lit) {
    gpio_put(PIN_LIGHT, lit);
    gpio_set_function(PIN_LIGHT, GPIO_FUNC_SIO);   // back in plain on-or-off hands, after any dimming
}

void __not_in_flash_func(screen_dim)(uint8_t level) {
    // "PWM", pulse width modulation: the Pico's timer hardware switches the pin on and off a
    // thousand times a second by itself, on for level/255 of each thousandth. Far too fast to
    // see as flicker: the eye sees the average, a dimmer light.
    //
    // The timer counts 0 to 999 and starts again; the pin is high while the count is below
    // the level set. Counting at 1 MHz (the Pico's 150 MHz clock divided by 150) makes each
    // round a thousandth of a second.
    unsigned slice = pwm_gpio_to_slice_num(PIN_LIGHT);
    pwm_set_clkdiv(slice, 150.0f);
    pwm_set_wrap(slice, 999);
    pwm_set_gpio_level(PIN_LIGHT, (uint16_t)(level * 1000u / 255u));
    pwm_set_enabled(slice, true);
    gpio_set_function(PIN_LIGHT, GPIO_FUNC_PWM);
}

void __not_in_flash_func(screen_command)(uint8_t command, const uint8_t *data, size_t count) {
    message(command, data, count);
}

void __not_in_flash_func(screen_read_dots)(int x, int y, uint8_t *answer, size_t count) {
    // Say where to read from, the same way as saying where to write: columns from x, rows
    // from y. Then 2Eh, "read memory", and the chip clocks the dots out.
    const uint8_t columns[4] = {(uint8_t)(x >> 8), (uint8_t)(x & 0xFF), (uint8_t)((across - 1) >> 8), (uint8_t)((across - 1) & 0xFF)};
    const uint8_t rows[4] = {(uint8_t)(y >> 8), (uint8_t)(y & 0xFF), (uint8_t)((down - 1) >> 8), (uint8_t)((down - 1) & 0xFF)};
    gpio_put(PIN_CS, 0);
    send_command(CMD_COLUMNS, columns, sizeof columns);
    send_command(CMD_ROWS, rows, sizeof rows);
    gpio_put(PIN_CS, 1);
    screen_read(0x2E, answer, count);
    sleep_us(QUIET_US);
}

void __not_in_flash_func(screen_ordinary)(void) {
    const uint8_t curve = 0x01;
    screen_scroll_area(0, 0);               // nothing held still,
    screen_scroll_to(0);                    // nothing scrolled
    message(0x20, NULL, 0);                 // colours not inverted
    message(0x13, NULL, 0);                 // the whole picture shown, not a band of it
    message(0x38, NULL, 0);                 // all the colours, not just eight
    message(CMD_DIRECTION, &direction, 1);  // the right way round, red and blue not swapped
    message(0x26, &curve, 1);               // the brightness curve the chip starts with
}

bool __not_in_flash_func(screen_lit)(void) {
    return gpio_get_out_level(PIN_LIGHT);
}

uint32_t __not_in_flash_func(screen_set_speed)(uint32_t speed_hz) {
    send_speed_hz = speed_hz;
    return spi_set_baudrate(spi0, speed_hz);
}

void __not_in_flash_func(screen_read)(uint8_t command, uint8_t *answer, size_t count) {
    spi_set_baudrate(spi0, READ_SPEED_HZ);
    gpio_put(PIN_CS, 0);
    gpio_put(PIN_DC, 0);
    spi_write_blocking(spi0, &command, 1);
    gpio_put(PIN_DC, 1);
    // To read, the Pico keeps the clock ticking (sending zeros, which the screen ignores)
    // and notes what the screen puts on the SDO wire at each tick.
    spi_read_blocking(spi0, 0x00, answer, count);
    gpio_put(PIN_CS, 1);
    spi_set_baudrate(spi0, send_speed_hz);
}

// Says "the picture data that follows fills the whole screen": every column and every row.
// Each number is sent as two bytes, high byte first. CS must already be low.
static void __not_in_flash_func(whole_screen)(void) {
    const uint8_t columns[4] = {0, 0, (uint8_t)((across - 1) >> 8), (uint8_t)((across - 1) & 0xFF)};
    const uint8_t rows[4] = {0, 0, (uint8_t)((down - 1) >> 8), (uint8_t)((down - 1) & 0xFF)};
    send_command(CMD_COLUMNS, columns, sizeof columns);
    send_command(CMD_ROWS, rows, sizeof rows);
    send_command(CMD_PICTURE_DATA, NULL, 0);
}

void __not_in_flash_func(screen_send)(const picture_t *picture) {
    // The picture in RAM holds each dot as one 16-bit number; the wire wants two bytes, high
    // half first. So each row is turned into bytes just before it is sent.
    gpio_put(PIN_CS, 0);
    whole_screen();
    for (int y = 0; y < down; y++) {
        draw_bytes(picture->dots + y * across, across, row_bytes);
        spi_write_blocking(spi0, row_bytes, (size_t)across * 2);
    }
    gpio_put(PIN_CS, 1);
}

void __not_in_flash_func(screen_send_ready)(const picture_t *picture) {
    gpio_put(PIN_CS, 0);
    whole_screen();
    spi_write_blocking(spi0, (const uint8_t *)picture->dots, (size_t)across * (size_t)down * 2);
    gpio_put(PIN_CS, 1);
}

void __not_in_flash_func(screen_send_part)(const picture_t *picture, rect_t part) {
    if (part.across <= 0 || part.down <= 0) {
        return;
    }
    // Which columns, which rows (first and last of each, two bytes a number, high byte first),
    // then the dots.
    int last_x = part.x + part.across - 1, last_y = part.y + part.down - 1;
    const uint8_t columns[4] = {(uint8_t)(part.x >> 8), (uint8_t)(part.x & 0xFF), (uint8_t)(last_x >> 8), (uint8_t)(last_x & 0xFF)};
    const uint8_t rows[4] = {(uint8_t)(part.y >> 8), (uint8_t)(part.y & 0xFF), (uint8_t)(last_y >> 8), (uint8_t)(last_y & 0xFF)};
    gpio_put(PIN_CS, 0);
    send_command(CMD_COLUMNS, columns, sizeof columns);
    send_command(CMD_ROWS, rows, sizeof rows);
    send_command(CMD_PICTURE_DATA, NULL, 0);
    if (part.across == picture->width) {
        // Full width: the rows sit one after another in RAM, so they go as one piece.
        spi_write_blocking(spi0, (const uint8_t *)(picture->dots + part.y * picture->width),
                           (size_t)part.across * (size_t)part.down * 2);
    } else {
        for (int y = part.y; y <= last_y; y++) {
            spi_write_blocking(spi0, (const uint8_t *)(picture->dots + y * picture->width + part.x), (size_t)part.across * 2);
        }
    }
    gpio_put(PIN_CS, 1);
}

void __not_in_flash_func(screen_part_begin)(rect_t part) {
    int last_x = part.x + part.across - 1, last_y = part.y + part.down - 1;
    const uint8_t columns[4] = {(uint8_t)(part.x >> 8), (uint8_t)(part.x & 0xFF), (uint8_t)(last_x >> 8), (uint8_t)(last_x & 0xFF)};
    const uint8_t rows[4] = {(uint8_t)(part.y >> 8), (uint8_t)(part.y & 0xFF), (uint8_t)(last_y >> 8), (uint8_t)(last_y & 0xFF)};
    gpio_put(PIN_CS, 0);
    send_command(CMD_COLUMNS, columns, sizeof columns);
    send_command(CMD_ROWS, rows, sizeof rows);
    send_command(CMD_PICTURE_DATA, NULL, 0);
}

void __not_in_flash_func(screen_part_dots)(const uint16_t *dots, int count) {
    spi_write_blocking(spi0, (const uint8_t *)dots, (size_t)count * 2);
}

void __not_in_flash_func(screen_part_end)(void) {
    gpio_put(PIN_CS, 1);
}

void __not_in_flash_func(screen_run)(int x, int y, int count, const uint16_t *dots) {
    int last_x = x + count - 1;
    const uint8_t columns[4] = {(uint8_t)(x >> 8), (uint8_t)(x & 0xFF), (uint8_t)(last_x >> 8), (uint8_t)(last_x & 0xFF)};
    const uint8_t rows[4] = {(uint8_t)(y >> 8), (uint8_t)(y & 0xFF), (uint8_t)(y >> 8), (uint8_t)(y & 0xFF)};
    gpio_put(PIN_CS, 0);
    send_command(CMD_COLUMNS, columns, sizeof columns);
    send_command(CMD_ROWS, rows, sizeof rows);
    send_command(CMD_PICTURE_DATA, (const uint8_t *)dots, (size_t)count * 2);
    gpio_put(PIN_CS, 1);
}

void __not_in_flash_func(screen_all_columns)(void) {
    const uint8_t columns[4] = {0, 0, (uint8_t)((across - 1) >> 8), (uint8_t)((across - 1) & 0xFF)};
    message(CMD_COLUMNS, columns, sizeof columns);
}

void __not_in_flash_func(screen_row)(int y, const uint16_t *dots) {
    const uint8_t rows[4] = {(uint8_t)(y >> 8), (uint8_t)(y & 0xFF), (uint8_t)(y >> 8), (uint8_t)(y & 0xFF)};
    gpio_put(PIN_CS, 0);
    send_command(CMD_ROWS, rows, sizeof rows);
    send_command(CMD_PICTURE_DATA, (const uint8_t *)dots, (size_t)across * 2);
    gpio_put(PIN_CS, 1);
}

void __not_in_flash_func(screen_scroll_area)(int still_at_top, int still_at_bottom) {
    // 33h: three numbers, two bytes each, high byte first: lines held still at the top, lines
    // that scroll, lines held still at the bottom. They must add up to 480.
    int scrolling = SCREEN_WIDTH - still_at_top - still_at_bottom;
    const uint8_t numbers[6] = {(uint8_t)(still_at_top >> 8), (uint8_t)(still_at_top & 0xFF),
                                (uint8_t)(scrolling >> 8), (uint8_t)(scrolling & 0xFF),
                                (uint8_t)(still_at_bottom >> 8), (uint8_t)(still_at_bottom & 0xFF)};
    message(0x33, numbers, sizeof numbers);
}

void __not_in_flash_func(screen_scroll_to)(int line) {
    // 37h: one number, two bytes, high byte first.
    const uint8_t number[2] = {(uint8_t)(line >> 8), (uint8_t)(line & 0xFF)};
    message(0x37, number, sizeof number);
}

// An answer longer than one byte arrives one clock tick late (the chip sends one empty tick
// first), so the three bytes read are joined up and shifted along by one bit, and the top 16
// bits of what's left are the number.
static uint16_t __not_in_flash_func(late_answer)(uint8_t command, uint64_t *when_us) {
    uint8_t answer[3];
    screen_read(command, answer, sizeof answer);
    if (when_us != NULL) {
        *when_us = time_us_64();
    }
    sleep_us(QUIET_US);
    uint32_t bits = ((uint32_t)answer[0] << 16) | ((uint32_t)answer[1] << 8) | answer[2];
    return (uint16_t)(bits >> 7);
}

uint16_t __not_in_flash_func(screen_chip)(void) {
    // D3h answers with an empty byte, then the name in two bytes.
    uint8_t answer[4];
    screen_read(0xD3, answer, sizeof answer);
    sleep_us(QUIET_US);
    uint32_t bits = ((uint32_t)answer[1] << 16) | ((uint32_t)answer[2] << 8) | answer[3];
    return (uint16_t)(bits >> 7);
}

uint16_t __not_in_flash_func(screen_line)(uint64_t *when_us) {
    return late_answer(0x45, when_us);
}

void __not_in_flash_func(screen_fill)(uint16_t colour) {

    // Every row is the same, so one row is made ready and sent 320 times.
    for (int x = 0; x < across; x++) {
        row_dots[x] = colour;
    }
    draw_bytes(row_dots, across, row_bytes);

    gpio_put(PIN_CS, 0);
    whole_screen();
    for (int y = 0; y < down; y++) {
        spi_write_blocking(spi0, row_bytes, (size_t)across * 2);
    }
    gpio_put(PIN_CS, 1);
}

// --- Keeping time with the glass (screen.h says what for) ---

#define LINES_PER_REPAINT 484   // 480 lines of picture and 4 of rest (measured 31 Dec 2026)

// One whole repaint, in thousand-millionths of a second, and a moment when the painting was at
// line 0, in millionths of a second on the Pico's clock. The first is the usual figure until
// screen_find_beat has measured it.
static uint64_t repaint_ns = 17320000;
static uint64_t top_us;

// The moment the last screen_wait_for_line waited for.
static uint64_t last_wait_us;

void __not_in_flash_func(screen_find_top)(void) {
    uint64_t now;
    uint32_t line = screen_line(&now);
    top_us = now - (line * repaint_ns / LINES_PER_REPAINT) / 1000;
}

void __not_in_flash_func(screen_find_beat)(void) {
    // First roughly, from two asks a few thousandths of a second apart: less than one repaint,
    // so the lines in between can simply be counted.
    uint64_t first_us, second_us;
    uint32_t first = screen_line(&first_us);
    sleep_us(3500);
    uint32_t second = screen_line(&second_us);
    uint32_t lines = (second + LINES_PER_REPAINT - first) % LINES_PER_REPAINT;
    if (lines != 0) {       // 0 would mean no sensible answer (the wire is out?): keep the usual figure
        repaint_ns = (second_us - first_us) * 1000 * LINES_PER_REPAINT / lines;
    }

    // Then finely, from two "top" moments a third of a second apart: the rough figure says how
    // many repaints went by in between, and dividing the time by that gives a much finer one.
    screen_find_top();
    uint64_t early_top = top_us;
    sleep_ms(300);
    screen_find_top();
    uint64_t gap_ns = (top_us - early_top) * 1000;
    uint64_t repaints = (gap_ns + repaint_ns / 2) / repaint_ns;
    if (repaints > 0) {
        repaint_ns = gap_ns / repaints;
    }
}

uint64_t __not_in_flash_func(screen_last_at_line)(int line) {
    // Bring "the last time the painting was at the top" up to date, by whole repaints.
    uint64_t now = time_us_64();
    uint64_t repaint_us = repaint_ns / 1000;
    if (now > top_us + repaint_us) {
        uint64_t steps = (now - top_us) * 1000 / repaint_ns;
        top_us += steps * repaint_ns / 1000;
    }
    uint64_t at_us = top_us + (uint64_t)line * repaint_ns / LINES_PER_REPAINT / 1000;
    return at_us > now ? at_us - repaint_us : at_us;
}

uint32_t __not_in_flash_func(screen_line_ns)(void) {
    return (uint32_t)(repaint_ns / LINES_PER_REPAINT);
}

uint32_t __not_in_flash_func(screen_repaints_x100)(void) {
    return (uint32_t)(100000000000ull / repaint_ns);
}

void __not_in_flash_func(screen_wait_for_line)(int line) {
    // Bring "the last time the painting was at the top" up to date, by whole repaints.
    uint64_t now = time_us_64();
    uint64_t repaint_us = repaint_ns / 1000;
    if (now > top_us + repaint_us) {
        uint64_t steps = (now - top_us) * 1000 / repaint_ns;
        top_us += steps * repaint_ns / 1000;
    }
    // When the painting reaches the line in this repaint. If that was more than a few lines
    // ago (20 lines is about 0.7 thousandths of a second), wait for the next time round.
    uint64_t line_us = repaint_us / LINES_PER_REPAINT;
    uint64_t when_us = top_us + (uint64_t)line * repaint_ns / LINES_PER_REPAINT / 1000;
    if (now > when_us + 20 * line_us) {
        when_us += repaint_us;
    }
    // Never twice in one repaint for nearly the same line: if the last wait ended less than a
    // sixteenth of a repaint (30 lines) before this moment (the line asked for has moved up the
    // screen a little), take the next time round. Two waits in one repaint for lines further
    // apart than that are fine.
    if (when_us < last_wait_us + repaint_us / 16) {
        when_us += repaint_us;
    }
    last_wait_us = when_us;
    busy_wait_until(from_us_since_boot(when_us));
}
