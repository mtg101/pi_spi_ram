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
#define GLASS_LINES SCREEN_LONG_SIDE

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

// The picture's size in dots: how many across a row, and how many rows. It depends on which
// way up the screen was started (screen_start): 320 and 480 upright, 480 and 320 on its side.
static int picture_width = SCREEN_LONG_SIDE;
static int picture_height = SCREEN_SHORT_SIDE;

// The chip's "which way round" setting, as screen_start chose it.
static uint8_t direction;

// One row of the screen, as dots and as bytes ready to send (two bytes for each dot): where
// screen_fill and screen_send get a row ready.
static uint16_t row_dots[SCREEN_LONG_SIDE];
static uint8_t row_bytes[SCREEN_LONG_SIDE * 2];

// send_command: sends one command byte and its data, with CS already low.
//
// What it does: puts the DC wire low and sends the command byte, then puts DC high and sends
//   count bytes of data. (DC low tells the chip the byte is a command; DC high, data.)
// Parameters:
//   command   the chip's command: one of the CMD_ numbers above. Any byte is sent as it is
//             (not checked).
//   data      the bytes the command needs, or dots: count of them, only read. May be NULL if
//             count is 0.
//   count     how many bytes of data: 0 or more. With 0, only the command byte is sent.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: CS must already be low.
// Leaves: CS low (the caller raises it when it has finished) and DC high, so dots can follow
//   straight away.
static void __not_in_flash_func(send_command)(uint8_t command, const uint8_t *data, size_t count) {
    gpio_put(PIN_DC, 0);
    spi_write_blocking(spi0, &command, 1);
    gpio_put(PIN_DC, 1);
    if (count > 0) {
        spi_write_blocking(spi0, data, count);
    }
}

// send_whole_command: sends a whole command by itself.
//
// What it does: puts CS low, sends the command byte and its data (send_command), and puts CS
//   high again. For commands with no dots after them.
// Parameters:
//   command   the chip's command: one of the CMD_ numbers above. Any byte is sent as it is
//             (not checked).
//   data      the bytes the command needs: count of them, only read. May be NULL if count
//             is 0.
//   count     how many bytes of data: 0 or more. With 0, only the command byte is sent.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: CS high and DC high.
static void __not_in_flash_func(send_whole_command)(uint8_t command, const uint8_t *data, size_t count) {
    gpio_put(PIN_CS, 0);
    send_command(command, data, count);
    gpio_put(PIN_CS, 1);
}

// put_16: writes a number as the two bytes the chip wants for it.
//
// What it does: puts the high half of the number in bytes[0] and the low half in bytes[1].
// Parameters:
//   bytes    where to write: room for 2 bytes. Only written. Not NULL (not checked).
//   number   the number: 0 to 65,535. Of any other number only the lowest 16 bits are written.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static void __not_in_flash_func(put_16)(uint8_t *bytes, int number) {
    bytes[0] = (uint8_t)(number >> 8);
    bytes[1] = (uint8_t)(number & 0xFF);
}

// set_rectangle: tells the chip which rectangle of its memory comes next.
//
// What it does: sends "set the columns" with first_x and last_x, then "set the rows" with
//   first_y and last_y: 10 bytes on the wire. Sends no dots and changes nothing on the glass.
//   Both ends are counted, so for one dot the first and last are the same.
// Parameters:
//   first_x, first_y   the rectangle's first column and first row: 0 to 319 and 0 to 479
//                      (upright). Not checked: the numbers are sent as they are.
//   last_x, last_y     its last column and last row: the same ranges, and each no less than
//                      its first. Not checked.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: CS must already be low.
// Leaves: CS low and DC high. The chip keeps these columns and rows until it is told others.
static void __not_in_flash_func(set_rectangle)(int first_x, int first_y, int last_x, int last_y) {
    uint8_t columns[4] = {0}, rows[4] = {0};
    put_16(columns, first_x);
    put_16(columns + 2, last_x);
    put_16(rows, first_y);
    put_16(rows + 2, last_y);
    send_command(CMD_SET_COLUMNS, columns, sizeof columns);
    send_command(CMD_SET_ROWS, rows, sizeof rows);
}

// begin_rectangle_dots: tells the chip that dots for a rectangle come next.
//
// What it does: says which rectangle (set_rectangle), then sends "write dots". Sends no dots
//   itself: the caller sends them, two bytes each, left to right, top row first, then raises
//   CS.
// Parameters:
//   first_x, first_y   the rectangle's first column and first row: 0 to 319 and 0 to 479
//                      (upright). Not checked: the numbers are sent as they are.
//   last_x, last_y     its last column and last row, both counted: the same ranges, and each
//                      no less than its first. Not checked.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: CS must already be low.
// Leaves: CS low and DC high, and the chip listening for dots.
static void __not_in_flash_func(begin_rectangle_dots)(int first_x, int first_y, int last_x, int last_y) {
    set_rectangle(first_x, first_y, last_x, last_y);
    send_command(CMD_WRITE_DOTS, NULL, 0);
}

// begin_whole_screen_dots: tells the chip that dots for the whole screen come next.
//
// What it does: the same as begin_rectangle_dots, for every column and every row of the
//   picture, the way up the screen was started. Sends no dots itself.
// Parameters: none.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: CS must already be low.
// Leaves: CS low and DC high, and the chip listening for dots.
static void __not_in_flash_func(begin_whole_screen_dots)(void) {
    begin_rectangle_dots(0, 0, picture_width - 1, picture_height - 1);
}

// screen_start: starts the screen.
//
// What it does: sets up the pins and the Pico's SPI unit, restarts the screen's chip (by its
//   RESET wire, then by command), sets 16 bits for every dot and which way up the picture
//   is, and switches the picture on, with the backlight lit. The waits the chip needs come to
//   about half a second (490 thousandths).
// Parameters:
//   speed_hz   the clock speed asked for, in ticks a second: 75,000,000 is the most. What a
//              faster or a very slow one does is not checked.
//   upright    false: the picture is 480 across and 320 down (the screen on its side).
//              true: 320 across and 480 down. Then the rows of the picture are the very
//              lines the chip paints the glass by, in the same order, which is what sending
//              in step with it needs.
// Returns: the speed the Pico really uses, in ticks a second: the nearest it can make that
//   isn't faster.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: call it once, before anything else here.
// Leaves: the backlight lit, CS high, and the picture's size and direction remembered for the
//   other functions here. The chip's memory is not filled in: nothing is sent to it.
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
    picture_width = upright ? SCREEN_SHORT_SIDE : SCREEN_LONG_SIDE;
    picture_height = upright ? SCREEN_LONG_SIDE : SCREEN_SHORT_SIDE;
    send_whole_command(CMD_DIRECTION, &direction, 1);

    send_whole_command(CMD_PICTURE_ON, NULL, 0);
    sleep_ms(20);
    return real_hz;
}

// screen_light: switches the backlight on or off.
//
// What it does: sets the pin that drives the backlight, the lamp behind the glass. Dark, the
//   chip and the picture carry on just the same; there is only nothing to see them by. Also
//   undoes screen_dim: the pin goes back to plain on or off.
// Parameters:
//   lit   true: the backlight on. false: off.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Measured: 1 Jan 2027: the screen's LED pin takes 2.4 thousandths of an amp, which a Pico pin
//   can give, so the pin drives it directly.
// Note: the push button calls this too, from a timer (stage.c), so the light can change at any
//   moment whatever the demo is doing.
void __not_in_flash_func(screen_light)(bool lit) {
    gpio_put(PIN_LIGHT, lit);
    gpio_set_function(PIN_LIGHT, GPIO_FUNC_SIO);   // back in plain on-or-off hands, after any dimming
}

// screen_dim: dims the backlight.
//
// What it does: hands the backlight's pin to the Pico's timer hardware, which pulses the
//   light too fast to see, on for part of each thousandth of a second. Nothing goes down the
//   wire to the screen.
// Parameters:
//   level   how bright: 0 is dark, 255 is full, and every value between is allowed
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: the pin pulsing until screen_light puts it back to plain on or off.
//   screen_light_is_on knows nothing of this: it still says what screen_light last set.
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

// screen_send_command: sends the chip any command at all.
//
// What it does: puts CS low, sends the command byte and count bytes of data, and puts CS high
//   again. For trying things out (demo_tricks.c): the commands in everyday use have functions
//   of their own.
// Parameters:
//   command   the command's number, from the chip's datasheet. Any byte is sent as it is: what
//             the chip does with one is not checked.
//   data      the bytes the command needs: count of them, only read. May be NULL if count
//             is 0.
//   count     how many bytes of data: 0 or more. With 0, only the command byte is sent.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
void __not_in_flash_func(screen_send_command)(uint8_t command, const uint8_t *data, size_t count) {
    send_whole_command(command, data, count);
}

// screen_read_dots: reads dots back out of the chip's own memory.
//
// What it does: tells the chip where to read from, the same way as saying where to write
//   (columns from x, rows from y), then asks for dots (screen_ask) and reads count bytes
//   into answer, going along the row from column x. answer[0] is a spare byte, then come two
//   bytes for each dot, just as they were sent. So one dot is 3 bytes. Takes a little over
//   five thousandths of a second (the chip's quiet time, which it waits out itself).
// Parameters:
//   x, y     where the first dot is: column x of row y, 0 to 319 and 0 to 479 (upright).
//            Not checked.
//   answer   where the bytes go: room for count bytes. Only written. Not NULL (not checked).
//   count    how many BYTES to read, not dots: 1 and two for each dot wanted. What the chip
//            sends past the end of the row is not checked.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
// Leaves: the chip's columns and rows set from (x, y) to the picture's last dot: call
//   screen_rows_begin again before the next screen_send_row.
void __not_in_flash_func(screen_read_dots)(int x, int y, uint8_t *answer, size_t count) {
    // Say where to read from, the same way as saying where to write: columns from x, rows
    // from y. Then "read dots", and the chip clocks them out.
    gpio_put(PIN_CS, 0);
    set_rectangle(x, y, picture_width - 1, picture_height - 1);
    gpio_put(PIN_CS, 1);
    screen_ask(CMD_READ_DOTS, answer, count);
    sleep_us(QUIET_US);
}

// screen_undo_tricks: undoes every trick a scene might have left on in the chip.
//
// What it does: sends the commands that end scrolling, a strip held still, inverted colours,
//   a band, eight colours, red and blue swapped and another brightness curve, so the chip
//   shows its memory as a plain picture again. About 20 bytes sent. The picture itself and
//   the backlight are left alone. The scene loader calls it at every cut.
// Parameters: none.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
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

// screen_light_is_on: says whether the backlight was last switched on.
//
// What it does: reads back what the backlight's pin was last set to by screen_light (or by
//   screen_start, which lights it). It knows nothing of screen_dim: dimmed right down, it
//   still says what was last set.
// Parameters: none.
// Returns: true if the backlight was last switched on, false if off.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
bool __not_in_flash_func(screen_light_is_on)(void) {
    return gpio_get_out_level(PIN_LIGHT);
}

// screen_set_speed: changes the clock speed.
//
// What it does: sets the speed of the SPI clock for everything sent from now on, and
//   remembers it as the speed to go back to after a read.
// Parameters:
//   speed_hz   the speed asked for, in ticks a second: 75,000,000 is the most. What a faster
//              or a very slow one does is not checked.
// Returns: the speed the Pico really uses, in ticks a second.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Why: the Pico makes its SPI clock by dividing its own 150 MHz clock by an even number, so
//   the only speeds on offer near the top are 75, 37.5, 25 and 18.75 MHz.
// Note: nothing calls this now. It was for finding the fastest speed the screen would take.
uint32_t __not_in_flash_func(screen_set_speed)(uint32_t speed_hz) {
    send_speed_hz = speed_hz;
    return spi_set_baudrate(spi0, speed_hz);
}

// screen_ask: asks the screen a question and reads the bytes of its answer.
//
// What it does: puts CS low, sends one command byte, then clocks count bytes into answer
//   from the SDO wire, and puts CS high. Done at a slow clock (the chip answers far more
//   slowly than it listens), then the clock goes back to the speed it had.
// Parameters:
//   command   the question: a command the chip answers, such as the CMD_ASK_ numbers above.
//             Any byte is sent as it is (not checked).
//   answer    where the bytes go: room for count bytes. Only written. Not NULL (not checked).
//   count     how many bytes to read. How long the chip's answer really is depends on the
//             question (not checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
// Note: after one of its longer answers the chip mis-hears whatever comes next for a while
//   (QUIET_US, above). This function does not wait that out: its caller must.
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

// screen_send: sends a whole picture of ordinary colours.
//
// What it does: changes every dot of the chip's memory to the picture's. The picture holds
//   each dot as one 16-bit number, as draw_colour makes; the wire wants two bytes, high half
//   first. So each row is turned into bytes just before it is sent.
// Parameters:
//   picture   the picture to send: the screen's size, the way up it was started (its own
//             width and height are not looked at: not checked). Only read. Not NULL (not
//             checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
// Measured: changing the bytes over takes 10 thousandths of a second more than
//   screen_send_wire_picture.
// Note: nothing calls this now.
void __not_in_flash_func(screen_send)(const picture_t *picture) {
    // The picture in RAM holds each dot as one 16-bit number; the wire wants two bytes, high
    // half first. So each row is turned into bytes just before it is sent.
    gpio_put(PIN_CS, 0);
    begin_whole_screen_dots();
    for (int y = 0; y < picture_height; y++) {
        draw_dots_to_bytes(picture->dots + y * picture_width, picture_width, row_bytes);
        spi_write_blocking(spi0, row_bytes, (size_t)picture_width * 2);
    }
    gpio_put(PIN_CS, 1);
}

// screen_send_wire_picture: sends a whole picture that is already in the wire's byte order.
//
// What it does: changes every dot of the chip's memory to the picture's. The picture goes
//   out exactly as it sits in RAM, in one piece, with no work per dot.
// Parameters:
//   picture   the picture to send, drawn only with draw_wire_colour colours: the screen's
//             size, the way up it was started (its own width and height are not looked at:
//             not checked). Only read. Not NULL (not checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
void __not_in_flash_func(screen_send_wire_picture)(const picture_t *picture) {
    gpio_put(PIN_CS, 0);
    begin_whole_screen_dots();
    spi_write_blocking(spi0, (const uint8_t *)picture->dots, (size_t)picture_width * (size_t)picture_height * 2);
    gpio_put(PIN_CS, 1);
}

// screen_send_part: sends one rectangle of a picture to the same place on the screen.
//
// What it does: changes the dots of that rectangle in the chip's memory to the picture's. A
//   rectangle as wide as the picture goes as one piece; a narrower one goes a row at a time.
// Parameters:
//   picture   the picture in RAM: as wide as the screen, its top left dot the screen's top
//             left dot, and in the wire's byte order. Only read. Not NULL (not checked).
//   part      the rectangle to send. One with no size (width or height of 0 or less) sends
//             nothing. It must be inside the picture: not checked here (draw_rect_inside
//             makes sure).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
// Note: when to send, to avoid a tear. A rectangle less than half the screen wide goes down
//   the screen faster than the painting does, so send it once the painting has passed its
//   bottom. A wider one goes slower than the painting: send it just after the painting
//   passes its top.
void __not_in_flash_func(screen_send_part)(const picture_t *picture, rect_t part) {
    if (part.width <= 0 || part.height <= 0) {
        return;
    }
    int last_x = part.x + part.width - 1, last_y = part.y + part.height - 1;
    gpio_put(PIN_CS, 0);
    begin_rectangle_dots(part.x, part.y, last_x, last_y);
    if (part.width == picture->width) {
        // Full width: the rows sit one after another in RAM, so they go as one piece.
        spi_write_blocking(spi0, (const uint8_t *)(picture->dots + part.y * picture->width),
                           (size_t)part.width * (size_t)part.height * 2);
    } else {
        for (int y = part.y; y <= last_y; y++) {
            spi_write_blocking(spi0, (const uint8_t *)(picture->dots + y * picture->width + part.x), (size_t)part.width * 2);
        }
    }
    gpio_put(PIN_CS, 1);
}

// screen_part_begin: the first of three, for sending a rectangle a piece at a time.
//
// What it does: tells the chip which rectangle the dots sent next are for. No dots are sent
//   yet: screen_part_dots hands them over as its rows are made, and screen_part_end finishes.
// Parameters:
//   part   the rectangle: it must be on the screen and not empty (not checked)
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: CS low until screen_part_end. From here until then the chip is listening for dots
//   and nothing else: call no other screen function but screen_part_dots in between.
void __not_in_flash_func(screen_part_begin)(rect_t part) {
    // CS goes low here and stays low until screen_part_end: the dots come in between.
    gpio_put(PIN_CS, 0);
    begin_rectangle_dots(part.x, part.y, part.x + part.width - 1, part.y + part.height - 1);
}

// screen_part_dots: the second of three: hands over the next dots of the rectangle.
//
// What it does: sends count dots, which fill the rectangle left to right, top row first,
//   carrying on from where the last call stopped. Call as often as needed (usually once a
//   row) until as many dots as the rectangle holds have gone.
// Parameters:
//   dots    the dots to send, count of them, in the wire's byte order. Only read.
//   count   how many dots: 0 or more (not checked). What the chip does with more than the
//           rectangle holds is not checked.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: screen_part_begin, and no other screen function since.
void __not_in_flash_func(screen_part_dots)(const uint16_t *dots, int count) {
    spi_write_blocking(spi0, (const uint8_t *)dots, (size_t)count * 2);
}

// screen_part_end: the third of three: says the rectangle is finished.
//
// What it does: puts CS high, so the chip stops listening for dots.
// Parameters: none.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: screen_part_begin, and the rectangle's dots handed over.
void __not_in_flash_func(screen_part_end)(void) {
    gpio_put(PIN_CS, 1);
}

// screen_send_run: sends a few dots along one row.
//
// What it does: changes count dots of the chip's memory, starting at column x of row y. The
//   quickest way to change a few dots: 11 bytes on the wire saying where, then the dots.
// Parameters:
//   x       the first column: 0 to 319 (upright). Not checked.
//   y       the row: 0 to 479 (upright). Not checked.
//   count   how many dots: 1 or more, and the run must not go past the end of the row
//           (not checked)
//   dots    the dots to send, count of them, in the wire's byte order. Only read.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
void __not_in_flash_func(screen_send_run)(int x, int y, int count, const uint16_t *dots) {
    // A rectangle one row deep: columns x to the run's last, rows y to y. Then the dots.
    gpio_put(PIN_CS, 0);
    set_rectangle(x, y, x + count - 1, y);
    send_command(CMD_WRITE_DOTS, (const uint8_t *)dots, (size_t)count * 2);
    gpio_put(PIN_CS, 1);
}

// screen_rows_begin: tells the chip that the rows sent next are full width.
//
// What it does: sets the chip's columns to the whole width of the picture. Sends no dots.
//   The chip remembers the columns, so screen_send_row then sets just the rows, which saves
//   five bytes a row.
// Parameters: none.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
// Leaves: the chip's columns set, but only until something else says which columns it
//   wants: any other function here that sends or reads dots. After one of those, call this
//   again before the next screen_send_row.
void __not_in_flash_func(screen_rows_begin)(void) {
    // Only the columns are set: the chip remembers them, and screen_send_row then sets just the
    // rows, which saves five bytes a row.
    uint8_t columns[4] = {0};
    put_16(columns + 2, picture_width - 1);
    send_whole_command(CMD_SET_COLUMNS, columns, sizeof columns);
}

// screen_send_row: sends one whole row of the picture.
//
// What it does: changes row y of the chip's memory to the dots given. Rows can go in any
//   order (for interlacing: every other row). The row's number costs 6 bytes on the wire on
//   top of its dots.
// Parameters:
//   y      the row: 0 to 479 (upright). Not checked.
//   dots   one full row of dots (320 of them, upright) in the wire's byte order. Only read.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: screen_rows_begin, with no other function here that sends or reads dots
//   since.
void __not_in_flash_func(screen_send_row)(int y, const uint16_t *dots) {
    // Rows y to y, with the columns as screen_rows_begin left them. Then the row's dots.
    uint8_t rows[4] = {0};
    put_16(rows, y);
    put_16(rows + 2, y);
    gpio_put(PIN_CS, 0);
    send_command(CMD_SET_ROWS, rows, sizeof rows);
    send_command(CMD_WRITE_DOTS, (const uint8_t *)dots, (size_t)picture_width * 2);
    gpio_put(PIN_CS, 1);
}

// screen_scroll_area: says which part of the glass the chip's own scrolling moves.
//
// What it does: sends the chip three numbers: lines held still at the top, lines that
//   scroll (the rest of the glass's 480), and lines held still at the bottom. The chip's own
//   scrolling moves the picture along the glass without any dots being sent, by starting to
//   show its memory from a different line. ("Lines" are the glass's: upright, scrolling is
//   up and down.)
// Parameters:
//   still_at_top      how many lines at the top of the glass are held still: 0 or more
//   still_at_bottom   how many lines at the bottom are held still: 0 or more. 0 and 0 is the
//                     whole screen scrolling. The two together must be no more than 480
//                     (not checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
// Leaves: the chip set that way until this is called again (screen_undo_tricks calls it with
//   0 and 0).
void __not_in_flash_func(screen_scroll_area)(int still_at_top, int still_at_bottom) {
    // Three numbers, two bytes each: lines held still at the top, lines that scroll, lines
    // held still at the bottom. They must add up to the glass's 480.
    uint8_t numbers[6] = {0};
    put_16(numbers, still_at_top);
    put_16(numbers + 2, GLASS_LINES - still_at_top - still_at_bottom);
    put_16(numbers + 4, still_at_bottom);
    send_whole_command(CMD_SCROLL_AREA, numbers, sizeof numbers);
}

// screen_scroll_to: scrolls the picture, by the chip's own scrolling.
//
// What it does: tells the chip which line of its memory to show at the top of the scrolling
//   part (screen_scroll_area). What goes off the top comes round at the bottom. The chip
//   takes up the new position when the painting next starts at the top, so it is never seen
//   half done.
// Parameters:
//   line   the line of the chip's memory to show at the top of the scrolling part. It must
//          be one of that part's own lines (not checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
// Leaves: the picture scrolled until this is called again.
void __not_in_flash_func(screen_scroll_to)(int line) {
    uint8_t number[2] = {0};
    put_16(number, line);
    send_whole_command(CMD_SCROLL_TO, number, sizeof number);
}

// ask_16_bits: asks the chip a question whose answer is a 16-bit number.
//
// What it does: asks (screen_ask), reads three bytes and makes the number from them. An
//   answer longer than one byte arrives one clock tick late (the chip sends one empty tick
//   first). So the three bytes are 24 bits: 1 empty, the 16 wanted, 7 more to throw away.
//   Joined up and shifted right by 7, what is left is the number. Then the chip is left in
//   peace for QUIET_US, so this takes five thousandths of a second.
// Parameters:
//   command   the question: one of the CMD_ASK_ numbers. Any byte is sent as it is (not
//             checked).
//   when_us   if not NULL, it is set to the moment the answer arrived, in millionths of a
//             second on the Pico's clock. NULL is allowed: then nothing is written.
// Returns: the number the chip answered, 0 to 65,535.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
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

// screen_ask_name: reads the chip's name from the chip itself.
//
// What it does: asks "which chip are you?" and makes the name from the answer. This one
//   answers with a whole empty byte first, then the name in two bytes, again a tick late
//   (see ask_16_bits). Then the chip is left in peace for QUIET_US, so this takes five
//   thousandths of a second.
// Parameters: none.
// Returns: the chip's name as a number: 0x7796 for an ST7796.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
// Note: nothing calls this now.
uint16_t __not_in_flash_func(screen_ask_name)(void) {
    // This one answers with a whole empty byte first, then the name in two bytes, again a
    // tick late (see ask_16_bits).
    uint8_t answer[4];
    screen_ask(CMD_ASK_NAME, answer, sizeof answer);
    sleep_us(QUIET_US);
    uint32_t bits = ((uint32_t)answer[1] << 16) | ((uint32_t)answer[2] << 8) | answer[3];
    return (uint16_t)(bits >> 7);
}

// screen_ask_line: asks the chip which line of the glass it is painting right now.
//
// What it does: asks the question and waits out the chip's quiet time (ask_16_bits). This
//   takes five thousandths of a second, so scenes don't call it: they use the functions
//   under "Keeping time with the glass" below.
// Parameters:
//   when_us   if not NULL, it is set to the moment of the answer on the Pico's clock
//             (millionths of a second since it started): the answer is only useful together
//             with when it was true. NULL is allowed: then nothing is written.
// Returns: the line being painted: 0 to 479 are the lines of the picture, 480 to 483 the
//   short rest before it starts again.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
uint16_t __not_in_flash_func(screen_ask_line)(uint64_t *when_us) {
    return ask_16_bits(CMD_ASK_LINE, when_us);
}

// screen_fill: fills the whole screen with one colour.
//
// What it does: changes every dot of the chip's memory to the colour. Every row is the
//   same, so one row is made ready and sent once for each row.
// Parameters:
//   colour   an ordinary colour, as draw_colour makes (not in the wire's byte order). Every
//            value is a colour.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
void __not_in_flash_func(screen_fill)(uint16_t colour) {
    // Every row is the same, so one row is made ready and sent once for each row.
    for (int x = 0; x < picture_width; x++) {
        row_dots[x] = colour;
    }
    draw_dots_to_bytes(row_dots, picture_width, row_bytes);

    gpio_put(PIN_CS, 0);
    begin_whole_screen_dots();
    for (int y = 0; y < picture_height; y++) {
        spi_write_blocking(spi0, row_bytes, (size_t)picture_width * 2);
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

// screen_resync: asks the chip where the painting is, to correct the Pico's count.
//
// What it does: asks which line is being painted (screen_ask_line) and works back from the
//   answer to a moment when the painting was at line 0. The Pico's clock and the chip's
//   drift apart slowly, so this is done a couple of times a second. It takes five
//   thousandths of a second.
// Parameters: none.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: not between screen_part_begin and screen_part_end.
// Leaves: the moment the painting was at line 0 (top_us), which the waiting functions work
//   from.
// Note: stage_print_status calls it, so demos and scenes never need to.
void __not_in_flash_func(screen_resync)(void) {
    uint64_t now;
    uint32_t line = screen_ask_line(&now);
    top_us = now - (line * repaint_ns / LINES_PER_REPAINT) / 1000;
}

// screen_measure_repaint: measures how long one repaint of the glass takes.
//
// What it does: first roughly, from two asks a few thousandths of a second apart, counting
//   the lines painted in between. Then finely, from two "top" moments a third of a second
//   apart: the rough figure says how many repaints went by, and dividing the time by that
//   gives a much finer one. If the first two asks give the same line (no sensible answer: the
//   wire is out?), the rough step keeps the usual figure.
//   It takes about a third of a second.
// Parameters: none.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: screen_start. Call it once; stage_start does.
// Leaves: the length of a repaint (repaint_ns) and a moment the painting was at line 0
//   (top_us), which the functions below work from.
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

// bring_top_up_to_date: moves the remembered "top" moment forward to the latest one.
//
// What it does: moves top_us, "a moment the painting was at line 0", forward by whole
//   repaints to the latest such moment that isn't in the future.
// Parameters: none.
// Returns: the time now, in millionths of a second on the Pico's clock.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: top_us moved forward.
static uint64_t __not_in_flash_func(bring_top_up_to_date)(void) {
    uint64_t now = time_us_64();
    if (now > top_us + repaint_ns / 1000) {
        uint64_t steps = (now - top_us) * 1000 / repaint_ns;
        top_us += steps * repaint_ns / 1000;
    }
    return now;
}

// screen_when_last_at_line: says when the painting was last at a line.
//
// What it does: works it out from the length of a repaint and the last moment the painting
//   was at the top: nothing is asked of the chip. For a scene that times its own sending
//   (scene_stars.c).
// Parameters:
//   line   the line of the glass: 0 to 483. Any other is not checked.
// Returns: the last moment the painting was at that line, in millionths of a second on the
//   Pico's clock.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
uint64_t __not_in_flash_func(screen_when_last_at_line)(int line) {
    uint64_t now = bring_top_up_to_date();
    uint64_t repaint_us = repaint_ns / 1000;
    uint64_t at_us = top_us + (uint64_t)line * repaint_ns / LINES_PER_REPAINT / 1000;
    return at_us > now ? at_us - repaint_us : at_us;
}

// screen_ns_per_line: says how long the painting takes to move down one line.
//
// What it does: divides the length of a repaint, as measured at the start, by its 484 lines.
// Parameters: none.
// Returns: the time for one line, in thousand-millionths of a second (about 35,800).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
uint32_t __not_in_flash_func(screen_ns_per_line)(void) {
    return (uint32_t)(repaint_ns / LINES_PER_REPAINT);
}

// screen_repaints_x100: says how many times a second the glass is repainted.
//
// What it does: works it out from the length of a repaint as measured (screen_measure_repaint;
//   the usual figure until then).
// Parameters: none.
// Returns: repaints a second, times a hundred (5774 is 57.74).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
uint32_t __not_in_flash_func(screen_repaints_x100)(void) {
    return (uint32_t)(100000000000ull / repaint_ns);
}

// screen_wait_for_line: waits until the painting reaches a line of the glass.
//
// What it does: works out when the painting will be at the line and does nothing else until
//   then. If the painting is there or only just past (up to 20 lines), returns at once; but
//   never twice in the same repaint for nearly the same line, so calling it once for each
//   frame gives one frame for each repaint.
// Parameters:
//   line   the line of the glass: 0 to 483. Any other is not checked.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Leaves: the moment waited for (last_wait_us), which the next call uses to keep to one wait
//   a repaint.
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
