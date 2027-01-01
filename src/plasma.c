// plasma.c: plasma. See plasma.h, which says how the effect works; the comments here say how
// to call each function and walk through the sums.

#include "plasma.h"

#include "draw.h"
#include "ram.h"
#include "sine.h"

// wave_byte: a wave's height at an angle, as one byte.
//
// What it does: the height is the sine, times swing, over 32,767: from -swing to swing. It is
//   kept as 8 bits, so a height below zero goes round to the top of the range (-1 becomes
//   255), which is just what the sum in plasma_row wants.
// Parameters:
//   angle   where along the wave, 65,536 to a whole turn (sine.h). Any number: only its low
//           16 bits are used, so an angle that has grown past 65,536 has simply gone round.
//   swing   how far the wave goes either side of 0: 0 to 127 (not checked)
// Returns: the height as a byte, 0 to 255: 0 to swing for a height of 0 or more, and 256 less
//   the drop for a height below zero.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static uint8_t __not_in_flash_func(wave_byte)(uint32_t angle, int swing) {
    return (uint8_t)(sine_at((uint16_t)angle) * swing / 32767);
}

// plasma_make_waves: works out every wave for one frame.
//
// What it does: fills all five lists of plasma (plasma.h says what each list is). The same
//   frame_count always gives the same waves.
// Parameters:
//   plasma        the lists to fill (written; not NULL: not checked); everything in it is
//                 overwritten
//   frame_count   the moment, as a count of frames. Any number: add 1 each frame and the
//                 plasma drifts.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(plasma_make_waves)(plasma_t *plasma, uint32_t frame_count) {
    // Each wave has its own length (the number its place is multiplied by: bigger is shorter),
    // its own speed and direction (what frame_count is multiplied by), and its own swing.
    //
    // How to read the numbers: an angle of 65,536 is one whole turn (sine.h). So a wave whose
    // place is multiplied by n is 65,536 / n dots long, and one whose frame_count is
    // multiplied by n goes through one whole wave every 65,536 / n frames. Where the frames
    // are added the wave drifts towards the low numbers (left, or up); where they are taken
    // away it drifts the other way.
    //
    //   wave      place x     long        frames x    one wave every    swing either way
    //   across    330         199 dots    + 400       164 frames        56
    //   down      260         252 rows    - 300       218 frames        56
    //   sway      300         218 rows    + 700       94 frames         16 dots (PLASMA_SWAY)
    //   rising    210         312 steps   + 520       126 frames        48
    //   falling   390         168 steps   - 250       262 frames        48
    //
    // None of the numbers divides neatly into another, so the whole pattern only repeats after
    // 32,768 frames: about nine and a half minutes at 58 frames a second.
    //
    // The four swings add up to 208 either way, far more than one byte's 256 values can
    // hold: the sum is meant to go round, and that is where the rings and bands come from.
    for (int i = 0; i < PLASMA_WIDTH + 2 * PLASMA_SWAY; i++) {
        plasma->column_heights[i] = wave_byte((uint32_t)i * 330u + frame_count * 400u, 56);
    }
    for (int i = 0; i < PLASMA_HEIGHT; i++) {
        plasma->row_heights[i] = wave_byte((uint32_t)i * 260u - frame_count * 300u, 56);
        // The sway is not added to anything, so it is kept as a real number with a sign:
        // how many dots to slide this row's "across" wave, -16 to 16.
        plasma->row_sway[i] = (int8_t)(sine_at((uint16_t)((uint32_t)i * 300u + frame_count * 700u)) * PLASMA_SWAY / 32767);
    }
    for (int i = 0; i < PLASMA_WIDTH + PLASMA_HEIGHT; i++) {
        plasma->rising_heights[i] = wave_byte((uint32_t)i * 210u + frame_count * 520u, 48);
        plasma->falling_heights[i] = wave_byte((uint32_t)i * 390u - frame_count * 250u, 48);
    }
}

// plasma_row: makes a run of dots along one row of the plasma.
//
// What it does: works out each dot's number (the four waves' heights added) and looks it up
//   in a table of colours.
// Parameters:
//   plasma    this frame's waves, as plasma_make_waves left them (read only; not NULL: not
//             checked)
//   x, y      where the run starts: column x of row y. x is 0 to PLASMA_WIDTH - 1 (319) and
//             y is 0 to PLASMA_HEIGHT - 1 (479).
//   count     how many dots: 0 or more, and x + count no more than PLASMA_WIDTH
//   colours   a table of 256 colours (plasma_make_colours), read only; they go out as they
//             are, so give them in the wire's byte order if the dots are to be sent. Not NULL
//             (not checked).
//   dots      where the colours go (written; not NULL: not checked): room for count dots
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Note: nothing is made, and dots is left alone, if the row or any of the columns is outside
//   the biggest plasma (PLASMA_WIDTH by PLASMA_HEIGHT) or count is below 0.
void __not_in_flash_func(plasma_row)(const plasma_t *plasma, int x, int y, int count, const uint16_t *colours,
                                     uint16_t *dots) {
    if (y < 0 || y >= PLASMA_HEIGHT || x < 0 || count < 0 || x + count > PLASMA_WIDTH) {
        return;
    }
    // Where this row starts in each list. Along the row every list is read one step at a time:
    // going one dot right adds 1 to x, to x + y and to x - y alike.
    //
    //   across    column x is entry PLASMA_SWAY + x, slid left or right by this row's sway
    //   rising    entry x + y
    //   falling   entry x - y, with 479 added to keep it from going below zero
    //   down      one height for the whole row
    const uint8_t *column_wave = plasma->column_heights + PLASMA_SWAY + plasma->row_sway[y] + x;
    const uint8_t *rising_wave = plasma->rising_heights + x + y;
    const uint8_t *falling_wave = plasma->falling_heights + x + (PLASMA_HEIGHT - 1 - y);
    uint8_t row_wave = plasma->row_heights[y];
    for (int i = 0; i < count; i++) {
        // The dot's number: the four heights added, keeping only the low 8 bits (the cast).
        // Each byte stands for a height that may be below zero (250 is -6). Keeping the low 8
        // bits of a sum is taking the remainder after dividing by 256, and that comes out the
        // same whether the heights were added as bytes or as real numbers with signs: so
        // nothing is lost by never keeping the signs.
        dots[i] = colours[(uint8_t)(column_wave[i] + rising_wave[i] + falling_wave[i] + row_wave)];
    }
}

// plasma_at: the number of one dot of the plasma. For the tests.
//
// What it does: the same sum as plasma_row does, for one dot: the four waves' heights added,
//   keeping the low 8 bits.
// Parameters:
//   plasma   this frame's waves, as plasma_make_waves left them (read only; not NULL: not
//            checked)
//   x        the dot's column: 0 to PLASMA_WIDTH - 1 (319)
//   y        the dot's row: 0 to PLASMA_HEIGHT - 1 (479)
// Returns: the dot's number, 0 to 255. 0 for a dot outside the biggest plasma.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
uint8_t __not_in_flash_func(plasma_at)(const plasma_t *plasma, int x, int y) {
    if (y < 0 || y >= PLASMA_HEIGHT || x < 0 || x >= PLASMA_WIDTH) {
        return 0;
    }
    return (uint8_t)(plasma->column_heights[PLASMA_SWAY + plasma->row_sway[y] + x] + plasma->rising_heights[x + y] +
                     plasma->falling_heights[x + (PLASMA_HEIGHT - 1 - y)] + plasma->row_heights[y]);
}

// colour_level: how much of one of red, green or blue a colour of the table has.
//
// What it does: the amount is a wave round the table: a sine that swings between low and
//   high as the colour's number goes up.
// Parameters:
//   colour_number   which colour of the table: 0 to 255 (not checked)
//   turns           how many whole waves fit round the table. A whole number, so that colour
//                   255 joins on to colour 0.
//   start           where the wave begins, in 256ths of a turn (64 is a quarter turn on)
//   low, high       the answer swings between these two; each 0 to 255 (not checked)
// Returns: the amount, from low to high.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static uint8_t __not_in_flash_func(colour_level)(int colour_number, int turns, int start, int low, int high) {
    // The table is 256 colours round and a turn is 65,536 of angle: 256 of angle a colour.
    int height = sine_at((uint16_t)((colour_number * turns + start) * 256));
    // The sine is -32,767 to 32,767. Adding 32,767 makes it 0 to 65,534, and dividing by
    // 65,534 makes that "none of the way to all of the way" from low to high.
    return (uint8_t)(low + (high - low) * (height + 32767) / 65534);
}

// plasma_make_colours: fills a table of 256 colours that goes smoothly all the way round.
//
// What it does: makes each colour from three waves round the table, one each for red, green
//   and blue, so that colour 255 is next door to colour 0.
// Parameters:
//   scheme    which colours: 0 the rainbow; 1 neon (pinks, purples and cyans); 2 fire (black
//             through red to yellow, and back). Any other number gives the rainbow.
//   wire      true: the colours' bytes are changed over, ready to send (draw_wire_colour),
//             which is what a scene wants. false: ordinary colours, as the PC's picture
//             tests want.
//   colours   the table to fill (written; not NULL: not checked): room for 256 colours
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(plasma_make_colours)(int scheme, bool wire, uint16_t *colours) {
    // Red, green and blue are each a wave round the table (colour_level). The schemes differ
    // only in how many waves each makes, where each begins and how far each swings.
    for (int i = 0; i < 256; i++) {
        uint8_t red, green, blue;
        if (scheme == 1) {          // neon: always some blue, red and green taking turns
            red = colour_level(i, 1, 0, 20, 255);
            green = colour_level(i, 2, 64, 0, 200);
            blue = colour_level(i, 1, 96, 120, 255);
        } else if (scheme == 2) {   // fire: red leads, green follows, blue barely shows
            // Green is scaled by red, and blue by green: so there is never green without
            // red (which makes yellow, not green), nor blue without both.
            red = colour_level(i, 1, 192, 0, 255);
            green = colour_level(i, 1, 176, 0, 230);
            green = (uint8_t)(green * red / 255);
            blue = (uint8_t)(colour_level(i, 1, 192, 0, 60) * green / 255);
        } else {                    // the rainbow: the three a third of a turn apart
            // 85 and 171 are one third and two thirds of 256.
            red = colour_level(i, 1, 0, 0, 255);
            green = colour_level(i, 1, 85, 0, 255);
            blue = colour_level(i, 1, 171, 0, 255);
        }
        uint16_t colour = draw_colour(red, green, blue);
        colours[i] = wire ? draw_wire_colour(colour) : colour;
    }
}

// plasma_half_width: how far a circle reaches to each side of its middle on one row.
//
// What it does: for a plasma seen through a round window. Works out, by Pythagoras and a
//   whole-number square root, how many whole dots of the row are inside the circle on each
//   side of its middle column. So the row's part of the circle is 2 x the answer + 1 dots
//   wide, counting the middle column.
// Parameters:
//   radius             the circle's radius in dots: 0 to 46,340. Below 0 gives -1. Over
//                      46,340 its square no longer fits in 32 bits: not checked.
//   rows_from_middle   how many rows above (below zero) or below the circle's middle the row
//                      is; which of the two makes no difference
// Returns: the reach in dots, 0 to radius; or -1 when the row misses the circle altogether (or
//   radius is below 0).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
int __not_in_flash_func(plasma_half_width)(int radius, int rows_from_middle) {
    if (rows_from_middle < 0) {
        rows_from_middle = -rows_from_middle;
    }
    if (radius < 0 || rows_from_middle > radius) {
        return -1;
    }
    // Pythagoras: half-width squared + rows squared = radius squared. So the half-width is
    // the square root of what is left when the rows squared are taken from the radius squared.
    //
    // A whole-number square root, found by halving: the answer is the biggest whole number
    // whose square is no more than that. It is somewhere from low to high. Try the number in
    // the middle: if its square fits, the answer is that or more; if not, it is less. Each try
    // halves what is left, so a radius of 92 takes at most 7 tries, and no fractions.
    int half_squared = radius * radius - rows_from_middle * rows_from_middle;
    int low = 0, high = radius;
    while (low < high) {
        int middle = (low + high + 1) / 2;
        if (middle * middle <= half_squared) {
            low = middle;
        } else {
            high = middle - 1;
        }
    }
    return low;
}
