// packed.c: unpacks the still pictures. See packed.h.
//
// Hardware-free: built for the Pico and for the PC, where the tests run it (tests/test_packed.c).
//
// The packed bytes are a string of pieces ("LZ4 block format"). One piece, in order:
//
//   1 byte        two lengths, 4 bits each: new bytes in the top 4, copied bytes in the bottom 4
//   0 or more     more of the first length, if its 4 bits were 15 (see read_longer_length)
//   the new bytes, that many: copied straight to the picture
//   2 bytes       how far back in the picture to copy from, low byte first
//   0 or more     more of the second length, if its 4 bits were 15
//
// and then that many bytes, plus 4, are copied from further back in the picture to its end.
// The very last piece stops after its new bytes.

#include "packed.h"

#include <stdbool.h>
#include <string.h>

#include "ram.h"

// read_longer_length: finishes reading a length from the packed bytes.
//
// What it does: a length in the packed bytes starts as 4 bits, so 0 to 15. Fifteen means "and
//   more": add the next byte, and if that byte was 255, the one after it too, and so on.
// Parameters:
//   in       where reading has got to in the packed bytes: the address of the caller's own
//            pointer, which is moved on past any bytes read here. Neither it nor the pointer
//            it holds may be NULL (not checked). The pointer must not be past in_end (not
//            checked).
//   in_end   one past the last packed byte: reading stops before it
//   length   comes in holding the 4 bits already read (0 to 15); leaves holding the whole
//            length. Unless it comes in as 15, nothing is read and it is left as it is. Must
//            not be NULL (not checked).
// Returns: true if the length was read, false if the packed bytes ran out first (length then
//   holds only what had been added so far).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static bool __not_in_flash_func(read_longer_length)(const uint8_t **in, const uint8_t *in_end, size_t *length) {
    if (*length != 15) {
        return true;
    }
    uint8_t more;
    do {
        if (*in == in_end) {
            return false;
        }
        more = *(*in)++;    // the byte "in" points at, and "in" then moves on by one
        *length += more;
    } while (more == 255);
    return true;
}

// packed_unpack: unpacks a picture (or anything else packed the same way).
//
// What it does: reads the packed bytes a piece at a time (the top of the file says what a
//   piece is) and writes what they stand for to out. It never writes outside out's room and
//   never reads outside the packed bytes, whatever the packed bytes say.
// Parameters:
//   packed        the packed bytes: packed_size of them, read only
//   packed_size   how many packed bytes there are. 0 unpacks nothing and returns 0.
//   out           where the unpacked bytes go: for a picture, one byte a dot, row after row.
//                 Written, and read back for the copies.
//   out_size      how many bytes out has room for. If the packed bytes would need more, it
//                 returns 0.
// Returns: how many bytes it wrote to out (up to out_size), or 0 if the packed bytes make no
//   sense, would not fit, or hold nothing. When it returns 0 because they make no sense or
//   would not fit, some of out may already have been written.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
size_t __not_in_flash_func(packed_unpack)(const uint8_t *packed, size_t packed_size, uint8_t *out, size_t out_size) {
    // in: the next packed byte to read. to: where the next unpacked byte goes. Each has an
    // end, one past its last byte, that it must not reach.
    const uint8_t *in = packed, *in_end = packed + packed_size;
    uint8_t *to = out;
    const uint8_t *to_end = out + out_size;

    while (in < in_end) {
        // A piece starts with one byte holding two lengths, 4 bits each.
        uint8_t two_lengths = *in++;

        // The top 4 bits: how many new bytes follow. Copy them straight across. (First make
        // sure that many packed bytes are left to read, and that they fit in what is left of
        // out.)
        size_t count = two_lengths >> 4;
        if (!read_longer_length(&in, in_end, &count) || count > (size_t)(in_end - in) || count > (size_t)(to_end - to)) {
            return 0;
        }
        memcpy(to, in, count);
        in += count;
        to += count;
        if (in == in_end) {
            break;      // the last piece is new bytes only
        }

        // Then two bytes: how far back to copy from (low byte first).
        if (in_end - in < 2) {
            return 0;
        }
        size_t back = (size_t)in[0] | ((size_t)in[1] << 8);
        in += 2;
        if (back == 0 || back > (size_t)(to - out)) {
            return 0;   // from before the start of the picture: nonsense
        }

        // The bottom 4 bits ("& 15" keeps them): how many bytes to copy, less 4 (a copy is
        // never shorter than 4).
        count = two_lengths & 15;
        if (!read_longer_length(&in, in_end, &count)) {
            return 0;
        }
        count += 4;
        if (count > (size_t)(to_end - to)) {
            return 0;
        }
        const uint8_t *from = to - back;
        if (back >= count) {
            memcpy(to, from, count);
            to += count;
        } else {
            // The copy runs into the bytes it is itself writing. That is allowed, and useful:
            // "go back 1 and copy 500" makes 500 of the same byte. It must go a byte at a time.
            while (count-- > 0) {
                *to++ = *from++;
            }
        }
    }
    return (size_t)(to - out);
}

// packed_colour_row: turns a run of dots' numbers into their colours.
//
// What it does: for each dot, looks its number up in the table and writes the colour found
//   there. The colours come out as they are in the table.
// Parameters:
//   numbers   the dots' numbers, one byte each, as packed_unpack wrote them: count of them,
//             read only
//   colours   the picture's table of 256 colours: colours[n] is the colour for number n. Read
//             only. It must hold all 256 (not checked), since a number can be anything from 0
//             to 255.
//   count     how many dots; 0 or less does nothing
//   dots      where the colours go: written only. It needs room for count of them (not
//             checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Note: a picture's own table (packed_t) holds ordinary colours, so a scene that sends the
//   dots first makes a copy of the table in the wire's byte order (draw_wire_colour) and
//   passes that.
void __not_in_flash_func(packed_colour_row)(const uint8_t *numbers, const uint16_t *colours, int count, uint16_t *dots) {
    for (int i = 0; i < count; i++) {
        dots[i] = colours[numbers[i]];
    }
}

// packed_colour_row_over: lays a run of a picture over dots already made.
//
// What it does: like packed_colour_row, but one of the picture's numbers is see-through: a
//   dot with that number is skipped, and every other dot's colour is written over what was
//   there.
// Parameters:
//   numbers       the dots' numbers, one byte each: count of them, read only
//   colours       the picture's table of 256 colours. Read only. It must hold all 256 (not
//                 checked).
//   see_through   the number that means "nothing here", 0 to 255: where a dot has this
//                 number, the dot already in dots is left alone. If no dot has it, every dot
//                 is overwritten.
//   count         how many dots; 0 or less does nothing
//   dots          count dots made earlier (not checked); those under the picture's other
//                 numbers are overwritten with the picture's colours
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Why: so one of the picture's colours becomes a window on to whatever was made underneath (a
//   plasma showing through a logo's background).
void __not_in_flash_func(packed_colour_row_over)(const uint8_t *numbers, const uint16_t *colours, uint8_t see_through, int count,
                                          uint16_t *dots) {
    for (int i = 0; i < count; i++) {
        if (numbers[i] != see_through) {
            dots[i] = colours[numbers[i]];
        }
    }
}
