// scroller.c: a line of big letters riding a wave. See scroller.h, which says how the effect
// works; the comments here say how to call each function and walk through the sums.

#include "scroller.h"

#include "ram.h"
#include "sine.h"

// allowed_size: turns any size into one that can be used.
//
// What it does: keeps a size within 1 to SCROLLER_MOST_SIZE (9).
// Parameters:
//   size   how many dots each dot of a letter becomes, each way. Any number: below 1 comes
//          back as 1, above SCROLLER_MOST_SIZE as SCROLLER_MOST_SIZE.
// Returns: the size, 1 to SCROLLER_MOST_SIZE.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static int __not_in_flash_func(allowed_size)(int size) {
    if (size < 1) {
        return 1;
    }
    return size > SCROLLER_MOST_SIZE ? SCROLLER_MOST_SIZE : size;
}

// scroller_letter_height: how many dots tall the letters are at a size.
//
// What it does: a letter is 7 dots tall (text.h), so the answer is 7 x size.
// Parameters:
//   size   as for scroller_make_masks: 1 to SCROLLER_MOST_SIZE (anything else is taken as
//          the nearest of those)
// Returns: the height in dots, 7 to 63.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
int __not_in_flash_func(scroller_letter_height)(int size) {
    return TEXT_HEIGHT * allowed_size(size);
}

// scroller_message_width: how many columns of dots the whole message is.
//
// What it does: counts the message's letters and allows 6 x size columns for each (5 columns
//   of letter and 1 of gap, text.h). That is how far the message goes before it comes round
//   again.
// Parameters:
//   message   the text, ending in a zero byte as C strings do (read only; not NULL: not
//             checked). Every character counts as a letter, spaces too.
//   size      as for scroller_make_masks: 1 to SCROLLER_MOST_SIZE (anything else is taken as
//             the nearest of those)
// Returns: the width in columns of dots. 0 for an empty message.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
int __not_in_flash_func(scroller_message_width)(const char *message, int size) {
    int letters = 0;
    while (message[letters] != '\0') {
        letters++;
    }
    return letters * TEXT_STEP * allowed_size(size);
}

// scroller_make_masks: fills in the mask of every column of the screen.
//
// What it does: works out, for each column, which dots of the message are in it. A mask is 64
//   bits, one for each dot down the column's slice of the message: bit n set means the dot n
//   down from the top of the letters is ink. Only the lowest 7 x size bits are ever set. An
//   empty message gives masks of all zeros.
// Parameters:
//   message   the text (capitals, digits, a full stop and a colon have shapes: text.h). Read
//             only; not NULL (not checked).
//   scroll    how many columns the message has moved to the left: screen column x shows
//             column scroll + x of the message. Any number: the message goes round for ever,
//             after its last letter comes its first.
//   size      how many dots each dot of a letter becomes, each way: 1 to SCROLLER_MOST_SIZE
//             (anything else is taken as the nearest of those)
//   masks     where the masks go (written; not NULL: not checked): room for count of them,
//             masks[x] for screen column x
//   count     how many columns of the screen to fill. 0 or less fills none.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(scroller_make_masks)(const char *message, uint32_t scroll, int size, uint64_t *masks,
                                              int count) {
    size = allowed_size(size);
    int message_width = scroller_message_width(message, size);
    if (message_width == 0) {
        for (int x = 0; x < count; x++) {
            masks[x] = 0;
        }
        return;
    }
    int step = TEXT_STEP * size;                    // columns from one letter to the next
    // "size ones in a row", for one dot of a letter made size dots tall. 1 shifted left by
    // size is a 1 with size zeros after it; taking 1 away turns that into size ones. At size 3:
    // binary 1000 less 1 is 111.
    uint64_t block = (1ull << size) - 1;
    // Which column of the message screen column x shows: the remainder brings scroll round
    // into the message's width.
    int message_column = (int)(scroll % (uint32_t)message_width);
    int done_letter = -1, done_column = -1;         // the slice worked out last, to use again
    uint64_t mask = 0;
    for (int x = 0; x < count; x++) {
        // Which letter of the message, and which of that letter's 6 columns at size 1 (the
        // sixth is the gap, always empty). size screen columns in a row share one of those.
        int letter = message_column / step, column = (message_column % step) / size;
        if (letter != done_letter || column != done_column) {
            // A new slice of a letter: stretch its 7 dots to 7 x size. The slice comes as 7
            // bits, the top dot the lowest bit. For each that is ink, a block of size ones
            // goes into the mask, size places further up for each dot down the letter.
            uint8_t letter_dots = text_letter_column(message[letter], column);
            mask = 0;
            for (int row = 0; row < TEXT_HEIGHT; row++) {
                if (letter_dots & (1u << row)) {
                    mask |= block << (row * size);
                }
            }
            done_letter = letter;
            done_column = column;
        }
        masks[x] = mask;
        if (++message_column == message_width) {
            message_column = 0;
        }
    }
}

// scroller_wave_tops: fills in the top of every column, each column on its own.
//
// What it does: works out the row where each column's slice of the message starts: rest_row,
//   moved up or down by a sine wave. Each column is worked out on its own, so the letters
//   bend with the wave.
// Parameters:
//   rest_row           the row the tops would all be at with no wave
//   swing              how many rows the wave goes either way of rest_row; 0 for a flat line
//   angle_now          the wave's angle at column 0, 65,536 to a whole turn (sine.h). Any
//                      number. Add to it every frame and the wave travels; leave it alone and
//                      the wave stands still on the screen like a track.
//   angle_per_column   how much the angle grows from one column to the next. Any number. The
//                      wave is 65,536 / angle_per_column columns long: 300 gives about 218.
//   tops               where the tops go (written; not NULL: not checked): room for count of
//                      them, tops[x] for screen column x
//   count              how many columns of the screen to fill. 0 or less fills none.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Note: a top can be off the screen (below 0, say): scroller_draw_row copes. Each top is kept
//   as 16 bits, so rest_row and swing together must stay within -32,768 to 32,767 (not
//   checked).
void __not_in_flash_func(scroller_wave_tops)(int rest_row, int swing, uint16_t angle_now, uint16_t angle_per_column,
                                             int16_t *tops, int count) {
    for (int x = 0; x < count; x++) {
        // The sine is -32,767 to 32,767: times swing, over 32,767, it is -swing to swing.
        // The angle is cut to 16 bits, which is the same as going round past a whole turn.
        tops[x] = (int16_t)(rest_row + swing * sine_at((uint16_t)(angle_now + (uint32_t)x * angle_per_column)) / 32767);
    }
}

// scroller_wave_tops_by_letter: fills in the tops so that each letter rides the wave whole.
//
// What it does: every column of a letter gets the same top: the wave's height at the middle
//   of that letter, wherever on the screen the letter is just now. So each letter keeps its
//   shape and rides the wave as one piece. With angle_now left alone the wave stands still on
//   the screen like a track, and each letter goes over exactly the humps and dips the letter
//   in front went over. An empty message gives the same tops as scroller_wave_tops.
// Parameters:
//   message, scroll, size   must be those given to scroller_make_masks for this frame
//                           (message is needed only for its length)
//   rest_row, swing, angle_now, angle_per_column, tops, count   as for scroller_wave_tops
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(scroller_wave_tops_by_letter)(const char *message, uint32_t scroll, int size, int rest_row,
                                                       int swing, uint16_t angle_now, uint16_t angle_per_column,
                                                       int16_t *tops, int count) {
    size = allowed_size(size);
    int message_width = scroller_message_width(message, size);
    int step = TEXT_STEP * size;                    // columns from one letter to the next
    if (message_width == 0) {
        scroller_wave_tops(rest_row, swing, angle_now, angle_per_column, tops, count);
        return;
    }
    // How far into its letter screen column 0 is. So that letter began this many columns off
    // the left edge of the screen.
    int into = (int)(scroll % (uint32_t)message_width) % step;
    int top = 0;
    for (int x = 0; x < count; x++, into++) {
        if (into == step) {
            into = 0;
        }
        if (x == 0 || into == 0) {
            // A new letter: where on the screen its middle is, and the wave's height there.
            // (The middle can be off the left edge: the angle simply goes round.)
            int middle = x - into + step / 2;
            top = rest_row + swing * sine_at((uint16_t)(angle_now + (uint32_t)middle * angle_per_column)) / 32767;
        }
        tops[x] = (int16_t)top;
    }
}

// scroller_draw_row: lays the message over one row of the screen.
//
// What it does: where a column's slice covers the row and that dot of it is ink, the dot
//   takes a colour; every other dot is left as it was.
// Parameters:
//   masks           each column's mask, from scroller_make_masks (read only)
//   tops            each column's top, from scroller_wave_tops or
//                   scroller_wave_tops_by_letter (read only). A top may be off the screen.
//   letter_height   how many dots tall the letters are (scroller_letter_height): 1 to 64. 0
//                   draws nothing. Below 0 or over 64 is not checked.
//   inks            one colour for each dot of that height (read only; room for
//                   letter_height colours): a dot of ink that is n dots down from the top of
//                   its letter takes inks[n]. They go in as they are, so give them in the
//                   wire's byte order if the row is to be sent.
//   y               which row of the screen this is. Any number: a row the message doesn't
//                   cross is left as it was.
//   count           how many dots: masks, tops and dots must all hold this many. 0 or less
//                   draws nothing.
//   dots            the row's dots, already made (the background), starting at column 0
//                   (read and written)
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: none of the four pointers may be NULL (not checked).
void __not_in_flash_func(scroller_draw_row)(const uint64_t *masks, const int16_t *tops, int letter_height,
                                            const uint16_t *inks, int y, int count, uint16_t *dots) {
    for (int x = 0; x < count; x++) {
        // How far down this column's slice the row is. Above the slice that is below zero,
        // which as a number without a sign is huge: so one test covers "above" and "below".
        unsigned dots_down = (unsigned)(y - tops[x]);
        // Shifting the mask right by that many places brings this dot's bit to the bottom,
        // where "& 1" reads it: 1 for ink.
        if (dots_down < (unsigned)letter_height && ((masks[x] >> dots_down) & 1u)) {
            dots[x] = inks[dots_down];
        }
    }
}
