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
#include "hardware/spi.h"

#include "draw.h"
#include "ram.h"

// The Pico's pins, by GP number (wiring.md). GP18 and GP19 are two of the pins the Pico's
// first SPI unit ("spi0") can use for its clock and its data out.
#define PIN_DC 16       // command or data
#define PIN_CS 17       // "I'm talking to you"
#define PIN_SCK 18      // the clock
#define PIN_SDI 19      // the data, Pico to screen
#define PIN_RESET 20    // restarts the screen's chip

// The screen chip's commands we use (from the ST7796S datasheet).
#define CMD_RESET 0x01          // start again from power-on settings
#define CMD_WAKE 0x11           // leave sleep
#define CMD_PICTURE_ON 0x29     // show the picture
#define CMD_COLUMNS 0x2A        // which columns the next picture data fills
#define CMD_ROWS 0x2B           // which rows
#define CMD_PICTURE_DATA 0x2C   // picture data follows
#define CMD_DIRECTION 0x36      // which way round the picture goes, and the colour order
#define CMD_COLOUR_DEPTH 0x3A   // how many bits per dot

// One row of the screen as bytes, ready to send: two bytes for each dot.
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

uint32_t __not_in_flash_func(screen_start)(uint32_t speed_hz) {
    // The three wires we work by hand: all outputs, CS resting high (not talking).
    gpio_init(PIN_CS);
    gpio_put(PIN_CS, 1);
    gpio_set_dir(PIN_CS, GPIO_OUT);
    gpio_init(PIN_DC);
    gpio_put(PIN_DC, 1);
    gpio_set_dir(PIN_DC, GPIO_OUT);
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

    // 28h: the picture lies on its side (480 across, 320 down), and the chip's colour order
    // is set to suit this glass. If red and blue come out swapped, this is the number to change.
    const uint8_t direction = 0x28;
    message(CMD_DIRECTION, &direction, 1);

    message(CMD_PICTURE_ON, NULL, 0);
    sleep_ms(20);
    return real_hz;
}

uint32_t __not_in_flash_func(screen_set_speed)(uint32_t speed_hz) {
    return spi_set_baudrate(spi0, speed_hz);
}

// Says "the picture data that follows fills the whole screen": columns 0 to 479, rows 0 to 319.
// Each number is sent as two bytes, high byte first. CS must already be low.
static void __not_in_flash_func(whole_screen)(void) {
    const uint8_t columns[4] = {0, 0, (SCREEN_WIDTH - 1) >> 8, (SCREEN_WIDTH - 1) & 0xFF};
    const uint8_t rows[4] = {0, 0, (SCREEN_HEIGHT - 1) >> 8, (SCREEN_HEIGHT - 1) & 0xFF};
    send_command(CMD_COLUMNS, columns, sizeof columns);
    send_command(CMD_ROWS, rows, sizeof rows);
    send_command(CMD_PICTURE_DATA, NULL, 0);
}

void __not_in_flash_func(screen_send)(const picture_t *picture) {
    // The picture in RAM holds each dot as one 16-bit number; the wire wants two bytes, high
    // half first. So each row is turned into bytes just before it is sent.
    gpio_put(PIN_CS, 0);
    whole_screen();
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
        draw_bytes(picture->dots + y * SCREEN_WIDTH, SCREEN_WIDTH, row_bytes);
        spi_write_blocking(spi0, row_bytes, sizeof row_bytes);
    }
    gpio_put(PIN_CS, 1);
}

void __not_in_flash_func(screen_fill)(uint16_t colour) {

    // Every row is the same, so one row is made ready and sent 320 times.
    for (int x = 0; x < SCREEN_WIDTH; x++) {
        row_dots[x] = colour;
    }
    draw_bytes(row_dots, SCREEN_WIDTH, row_bytes);

    gpio_put(PIN_CS, 0);
    whole_screen();
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
        spi_write_blocking(spi0, row_bytes, sizeof row_bytes);
    }
    gpio_put(PIN_CS, 1);
}
