// screen.c: the big screen (480 x 320, an ST7796S chip), over SPI.
//
// How talking to the screen works:
//
//  - CS low says "I'm talking to you"; it goes back high when we've finished.
//  - Each bit goes out on the data wire (SDI), and the clock wire (SCK) ticks once per bit.
//  - The DC wire says what a byte is: low, the byte is a command (an order to the chip, one
//    byte long); high, it is data (the numbers a command needs, or dots' colours).
//
// The chip has a memory of its own that holds the whole picture, and repaints the glass from
// it about 58 times a second. Nothing here draws on the glass: everything changes the chip's
// memory, and the glass follows at the next repaint.
//
// To change some dots, three commands are sent: "set the columns" (2Ah in the chip's
// datasheet, which writes hex that way: 0x2A) with the first and last column, "set the rows"
// (2Bh) with the first and last row, then "write dots" (2Ch) followed by two bytes of colour
// for every dot of that rectangle, left to right, top row first. Those three are in
// begin_rectangle_dots, and every function that sends dots starts with them.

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
#define CMD_INVERT_OFF 0x20     // colours as sent, not turned inside out
#define CMD_CURVE 0x26          // which brightness curve ("gamma")
#define CMD_SET_COLUMNS 0x2A    // the first and last column the dots sent next will fill
#define CMD_SET_ROWS 0x2B       // the first and last row
#define CMD_WRITE_DOTS 0x2C     // the bytes after this are dots, filling that rectangle
#define CMD_READ_DOTS 0x2E      // the chip sends dots back out of its memory
#define CMD_WHOLE_PICTURE 0x13  // show the whole picture, not just a band of it
#define CMD_SCROLL_AREA 0x33    // which lines scroll and which are held still
#define CMD_DIRECTION 0x36      // which way round the picture goes, and the colour order
#define CMD_SCROLL_TO 0x37      // which line of memory shows at the top of the scrolling part
#define CMD_ALL_COLOURS 0x38    // all the colours, not just eight
#define CMD_COLOUR_DEPTH 0x3A   // how many bits per dot
#define CMD_ASK_LINE 0x45       // a question: which line of the glass is being painted?
#define CMD_ASK_NAME 0xD3       // a question: which chip are you?

// The glass is painted in 480 lines, along its long side.
#define GLASS_LINES SCREEN_WIDTH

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

// The chip's "which way round" setting, as screen_start chose it.
static uint8_t direction;

// One row of the screen, as dots and as bytes ready to send (two bytes for each dot): where
// screen_fill and screen_send get a row ready.
static uint16_t row_dots[SCREEN_WIDTH];
static uint8_t row_bytes[SCREEN_WIDTH * 2];

// Sends one command byte, then the data bytes that go with it (if any). CS must already be
// low, and is left low: the caller raises it when it has finished. DC is left high, so dots
// can follow straight away.
static void __not_in_flash_func(send_command)(uint8_t command, const uint8_t *data, size_t count) {
    gpio_put(PIN_DC, 0);
    spi_write_blocking(spi0, &command, 1);
    gpio_put(PIN_DC, 1);
    if (count > 0) {
        spi_write_blocking(spi0, data, count);
    }
}

// A whole command by itself: CS low, the command and its data, CS high. For commands with
// no dots after them.
static void __not_in_flash_func(send_whole_command)(uint8_t command, const uint8_t *data, size_t count) {
    gpio_put(PIN_CS, 0);
    send_command(command, data, count);
    gpio_put(PIN_CS, 1);
}

// Writes a number as the two bytes the chip wants for it: the high half first.
static void __not_in_flash_func(put_16)(uint8_t *bytes, int number) {
    bytes[0] = (uint8_t)(number >> 8);
    bytes[1] = (uint8_t)(number & 0xFF);
}

// Tells the chip which rectangle of its memory comes next: the first and last column, the
// first and last row. Sends no dots and changes nothing on the glass. CS must already be low.
static void __not_in_flash_func(set_rectangle)(int first_x, int first_y, int last_x, int last_y) {
    uint8_t columns[4] = {0}, rows[4] = {0};
    put_16(columns, first_x);
    put_16(columns + 2, last_x);
    put_16(rows, first_y);
    put_16(rows + 2, last_y);
    send_command(CMD_SET_COLUMNS, columns, sizeof columns);
    send_command(CMD_SET_ROWS, rows, sizeof rows);
}

// Tells the chip that the bytes sent next are dots for that rectangle. Sends no dots itself:
// the caller sends them, two bytes each, left to right, top row first, then raises CS.
// CS must already be low.
static void __not_in_flash_func(begin_rectangle_dots)(int first_x, int first_y, int last_x, int last_y) {
    set_rectangle(first_x, first_y, last_x, last_y);
    send_command(CMD_WRITE_DOTS, NULL, 0);
}

// The same, for the whole screen: every column and every row.
static void __not_in_flash_func(begin_whole_screen_dots)(void) {
    begin_rectangle_dots(0, 0, across - 1, down - 1);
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
    send_whole_command(CMD_RESET, NULL, 0);
    sleep_ms(150);
    send_whole_command(CMD_WAKE, NULL, 0);
    sleep_ms(150);

    // 55h: 16 bits for every dot.
    const uint8_t depth = 0x55;
    send_whole_command(CMD_COLOUR_DEPTH, &depth, 1);

    // 28h: the picture lies on its side (480 across, 320 down). 48h: upright (320 across, 480
    // down). Both also set the chip's colour order to suit this glass: if red and blue come
    // out swapped, these are the numbers to change.
    direction = upright ? 0x48 : 0x28;
    across = upright ? SCREEN_HEIGHT : SCREEN_WIDTH;
    down = upright ? SCREEN_WIDTH : SCREEN_HEIGHT;
    send_whole_command(CMD_DIRECTION, &direction, 1);

    send_whole_command(CMD_PICTURE_ON, NULL, 0);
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

void __not_in_flash_func(screen_send_command)(uint8_t command, const uint8_t *data, size_t count) {
    send_whole_command(command, data, count);
}

void __not_in_flash_func(screen_read_dots)(int x, int y, uint8_t *answer, size_t count) {
    // Say where to read from, the same way as saying where to write: columns from x, rows
    // from y. Then "read dots", and the chip clocks them out.
    gpio_put(PIN_CS, 0);
    set_rectangle(x, y, across - 1, down - 1);
    gpio_put(PIN_CS, 1);
    screen_ask(CMD_READ_DOTS, answer, count);
    sleep_us(QUIET_US);
}

void __not_in_flash_func(screen_undo_tricks)(void) {
    const uint8_t curve = 0x01;
    screen_scroll_area(0, 0);               // nothing held still,
    screen_scroll_to(0);                    // nothing scrolled
    send_whole_command(CMD_INVERT_OFF, NULL, 0);                 // colours not inverted
    send_whole_command(CMD_WHOLE_PICTURE, NULL, 0);                 // the whole picture shown, not a band of it
    send_whole_command(CMD_ALL_COLOURS, NULL, 0);                 // all the colours, not just eight
    send_whole_command(CMD_DIRECTION, &direction, 1);  // the right way round, red and blue not swapped
    send_whole_command(CMD_CURVE, &curve, 1);               // the brightness curve the chip starts with
}

bool __not_in_flash_func(screen_light_is_on)(void) {
    return gpio_get_out_level(PIN_LIGHT);
}

uint32_t __not_in_flash_func(screen_set_speed)(uint32_t speed_hz) {
    send_speed_hz = speed_hz;
    return spi_set_baudrate(spi0, speed_hz);
}

void __not_in_flash_func(screen_ask)(uint8_t command, uint8_t *answer, size_t count) {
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

void __not_in_flash_func(screen_send)(const picture_t *picture) {
    // The picture in RAM holds each dot as one 16-bit number; the wire wants two bytes, high
    // half first. So each row is turned into bytes just before it is sent.
    gpio_put(PIN_CS, 0);
    begin_whole_screen_dots();
    for (int y = 0; y < down; y++) {
        draw_dots_to_bytes(picture->dots + y * across, across, row_bytes);
        spi_write_blocking(spi0, row_bytes, (size_t)across * 2);
    }
    gpio_put(PIN_CS, 1);
}

void __not_in_flash_func(screen_send_wire_picture)(const picture_t *picture) {
    gpio_put(PIN_CS, 0);
    begin_whole_screen_dots();
    spi_write_blocking(spi0, (const uint8_t *)picture->dots, (size_t)across * (size_t)down * 2);
    gpio_put(PIN_CS, 1);
}

void __not_in_flash_func(screen_send_part)(const picture_t *picture, rect_t part) {
    if (part.across <= 0 || part.down <= 0) {
        return;
    }
    int last_x = part.x + part.across - 1, last_y = part.y + part.down - 1;
    gpio_put(PIN_CS, 0);
    begin_rectangle_dots(part.x, part.y, last_x, last_y);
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
    // CS goes low here and stays low until screen_part_end: the dots come in between.
    gpio_put(PIN_CS, 0);
    begin_rectangle_dots(part.x, part.y, part.x + part.across - 1, part.y + part.down - 1);
}

void __not_in_flash_func(screen_part_dots)(const uint16_t *dots, int count) {
    spi_write_blocking(spi0, (const uint8_t *)dots, (size_t)count * 2);
}

void __not_in_flash_func(screen_part_end)(void) {
    gpio_put(PIN_CS, 1);
}

void __not_in_flash_func(screen_send_run)(int x, int y, int count, const uint16_t *dots) {
    // A rectangle one row deep: columns x to the run's last, rows y to y. Then the dots.
    gpio_put(PIN_CS, 0);
    set_rectangle(x, y, x + count - 1, y);
    send_command(CMD_WRITE_DOTS, (const uint8_t *)dots, (size_t)count * 2);
    gpio_put(PIN_CS, 1);
}

void __not_in_flash_func(screen_rows_begin)(void) {
    // Only the columns are set: the chip remembers them, and screen_send_row then sets just the
    // rows, which saves five bytes a row.
    uint8_t columns[4] = {0};
    put_16(columns + 2, across - 1);
    send_whole_command(CMD_SET_COLUMNS, columns, sizeof columns);
}

void __not_in_flash_func(screen_send_row)(int y, const uint16_t *dots) {
    // Rows y to y, with the columns as screen_rows_begin left them. Then the row's dots.
    uint8_t rows[4] = {0};
    put_16(rows, y);
    put_16(rows + 2, y);
    gpio_put(PIN_CS, 0);
    send_command(CMD_SET_ROWS, rows, sizeof rows);
    send_command(CMD_WRITE_DOTS, (const uint8_t *)dots, (size_t)across * 2);
    gpio_put(PIN_CS, 1);
}

void __not_in_flash_func(screen_scroll_area)(int still_at_top, int still_at_bottom) {
    // Three numbers, two bytes each: lines held still at the top, lines that scroll, lines
    // held still at the bottom. They must add up to the glass's 480.
    uint8_t numbers[6] = {0};
    put_16(numbers, still_at_top);
    put_16(numbers + 2, GLASS_LINES - still_at_top - still_at_bottom);
    put_16(numbers + 4, still_at_bottom);
    send_whole_command(CMD_SCROLL_AREA, numbers, sizeof numbers);
}

void __not_in_flash_func(screen_scroll_to)(int line) {
    uint8_t number[2] = {0};
    put_16(number, line);
    send_whole_command(CMD_SCROLL_TO, number, sizeof number);
}

// Asks the chip a question whose answer is a 16-bit number, and returns the number. An
// answer longer than one byte arrives one clock tick late (the chip sends one empty tick
// first). So three bytes are read, 24 bits: 1 empty, the 16 wanted, 7 more to throw away.
// Joined up and shifted right by 7, what is left is the number.
//
// when_us, if given, is set to the moment the answer arrived. Then the chip is left in peace
// for QUIET_US, so this takes five thousandths of a second.
static uint16_t __not_in_flash_func(ask_16_bits)(uint8_t command, uint64_t *when_us) {
    uint8_t answer[3];
    screen_ask(command, answer, sizeof answer);
    if (when_us != NULL) {
        *when_us = time_us_64();
    }
    sleep_us(QUIET_US);
    uint32_t bits = ((uint32_t)answer[0] << 16) | ((uint32_t)answer[1] << 8) | answer[2];
    return (uint16_t)(bits >> 7);
}

uint16_t __not_in_flash_func(screen_ask_name)(void) {
    // This one answers with a whole empty byte first, then the name in two bytes, again a
    // tick late (see ask_16_bits).
    uint8_t answer[4];
    screen_ask(CMD_ASK_NAME, answer, sizeof answer);
    sleep_us(QUIET_US);
    uint32_t bits = ((uint32_t)answer[1] << 16) | ((uint32_t)answer[2] << 8) | answer[3];
    return (uint16_t)(bits >> 7);
}

uint16_t __not_in_flash_func(screen_ask_line)(uint64_t *when_us) {
    return ask_16_bits(CMD_ASK_LINE, when_us);
}

void __not_in_flash_func(screen_fill)(uint16_t colour) {
    // Every row is the same, so one row is made ready and sent once for each row.
    for (int x = 0; x < across; x++) {
        row_dots[x] = colour;
    }
    draw_dots_to_bytes(row_dots, across, row_bytes);

    gpio_put(PIN_CS, 0);
    begin_whole_screen_dots();
    for (int y = 0; y < down; y++) {
        spi_write_blocking(spi0, row_bytes, (size_t)across * 2);
    }
    gpio_put(PIN_CS, 1);
}

// --- Keeping time with the glass (screen.h says what for) ---

#define LINES_PER_REPAINT SCREEN_LINES_PER_REPAINT   // 480 lines of picture and 4 of rest (screen.h)

// One whole repaint, in thousand-millionths of a second, and a moment when the painting was at
// line 0, in millionths of a second on the Pico's clock. The first is the usual figure until
// screen_measure_repaint has measured it.
static uint64_t repaint_ns = 17320000;
static uint64_t top_us;

// The moment the last screen_wait_for_line waited for.
static uint64_t last_wait_us;

void __not_in_flash_func(screen_resync)(void) {
    uint64_t now;
    uint32_t line = screen_ask_line(&now);
    top_us = now - (line * repaint_ns / LINES_PER_REPAINT) / 1000;
}

void __not_in_flash_func(screen_measure_repaint)(void) {
    // First roughly, from two asks a few thousandths of a second apart: less than one repaint,
    // so the lines in between can simply be counted.
    uint64_t first_us, second_us;
    uint32_t first = screen_ask_line(&first_us);
    sleep_us(3500);
    uint32_t second = screen_ask_line(&second_us);
    uint32_t lines = (second + LINES_PER_REPAINT - first) % LINES_PER_REPAINT;
    if (lines != 0) {       // 0 would mean no sensible answer (the wire is out?): keep the usual figure
        repaint_ns = (second_us - first_us) * 1000 * LINES_PER_REPAINT / lines;
    }

    // Then finely, from two "top" moments a third of a second apart: the rough figure says how
    // many repaints went by in between, and dividing the time by that gives a much finer one.
    screen_resync();
    uint64_t early_top = top_us;
    sleep_ms(300);
    screen_resync();
    uint64_t gap_ns = (top_us - early_top) * 1000;
    uint64_t repaints = (gap_ns + repaint_ns / 2) / repaint_ns;
    if (repaints > 0) {
        repaint_ns = gap_ns / repaints;
    }
}

// Moves top_us, "a moment the painting was at line 0", forward by whole repaints to the
// latest such moment that isn't in the future. Returns the time now.
static uint64_t __not_in_flash_func(bring_top_up_to_date)(void) {
    uint64_t now = time_us_64();
    if (now > top_us + repaint_ns / 1000) {
        uint64_t steps = (now - top_us) * 1000 / repaint_ns;
        top_us += steps * repaint_ns / 1000;
    }
    return now;
}

uint64_t __not_in_flash_func(screen_when_last_at_line)(int line) {
    uint64_t now = bring_top_up_to_date();
    uint64_t repaint_us = repaint_ns / 1000;
    uint64_t at_us = top_us + (uint64_t)line * repaint_ns / LINES_PER_REPAINT / 1000;
    return at_us > now ? at_us - repaint_us : at_us;
}

uint32_t __not_in_flash_func(screen_ns_per_line)(void) {
    return (uint32_t)(repaint_ns / LINES_PER_REPAINT);
}

uint32_t __not_in_flash_func(screen_repaints_x100)(void) {
    return (uint32_t)(100000000000ull / repaint_ns);
}

void __not_in_flash_func(screen_wait_for_line)(int line) {
    uint64_t now = bring_top_up_to_date();
    uint64_t repaint_us = repaint_ns / 1000;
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
