// pictures.c: whole test pictures, drawn with draw.c. See pictures.h.
//
// Hardware-free: built for the Pico and for the PC, where the picture tests draw each one and
// compare it with the copy kept in tests/expected/ (tests/frames.c).
//
// In every draw_colour(red, green, blue) below, each strength is 0 (none) to 255 (full): so
// (255, 255, 0) is yellow, (0, 0, 64) a dark blue, (255, 220, 0) the balls' warm yellow.

#include "pictures.h"

#include "ram.h"
#include "text.h"

// pictures_colour_bars: draws a test card of eight colour bars.
//
// What it does: draws eight upright bars side by side, like a TV test card: from the left
//   white, yellow, cyan, green, magenta, red, blue, black. In ordinary colours.
// Parameters:
//   picture   the picture to draw into, any size. Must not be NULL (not checked). Each bar is
//             an eighth of its width (rounded down) and its full height, so a width that is a
//             multiple of 8 is covered completely; on any other width a few columns are left
//             as they were.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(pictures_colour_bars)(const picture_t *picture) {
    // Each bar's red, green and blue, 0 or 255: every way of having each one off or on.
    static const uint8_t bars[8][3] = {
        {255, 255, 255}, {255, 255, 0}, {0, 255, 255}, {0, 255, 0},
        {255, 0, 255},   {255, 0, 0},   {0, 0, 255},   {0, 0, 0},
    };
    int across = picture->width, down = picture->height;
    for (int i = 0; i < 8; i++) {
        draw_rect(picture, i * across / 8, 0, across / 8, down, draw_colour(bars[i][0], bars[i][1], bars[i][2]));
    }
}

// pictures_rectangles: draws a test card of rectangles, some hanging off the edges.
//
// What it does: draws a dark blue picture with rectangles on it: a 40-dot square in each
//   corner, four more hanging half off each edge (to show that drawing off the picture is left
//   out cleanly), and a white block with a black one inside it. In ordinary colours.
// Parameters:
//   picture   the picture to draw into. Must not be NULL (not checked). Laid out for 480
//             across and 320 down (the screen on its side). Any size is safe, and is filled
//             all over, but on another size the rectangles placed by fixed numbers (the
//             block, and those half off an edge) are not where the notes beside them say.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(pictures_rectangles)(const picture_t *picture) {
    int across = picture->width, down = picture->height;
    draw_fill(picture, draw_colour(0, 0, 64));
    draw_rect(picture, 0, 0, 40, 40, draw_colour(255, 0, 0));                      // top-left corner
    draw_rect(picture, across - 40, 0, 40, 40, draw_colour(0, 255, 0));            // top-right corner
    draw_rect(picture, 0, down - 40, 40, 40, draw_colour(0, 0, 255));              // bottom-left corner
    draw_rect(picture, across - 40, down - 40, 40, 40, draw_colour(255, 255, 0));  // bottom-right corner
    draw_rect(picture, 200, -20, 80, 40, draw_colour(255, 0, 255));                // half off the top
    draw_rect(picture, 200, down - 20, 80, 40, draw_colour(0, 255, 255));          // half off the bottom
    draw_rect(picture, -20, 140, 40, 40, draw_colour(255, 128, 0));                // half off the left
    draw_rect(picture, across - 20, 140, 40, 40, draw_colour(128, 0, 255));        // half off the right
    draw_rect(picture, 160, 100, 160, 120, draw_colour(255, 255, 255));            // a white block
    draw_rect(picture, 180, 120, 120, 80, draw_colour(0, 0, 0));                   // a black one inside it
}

// pictures_ramps: draws a test card of four smooth ramps of colour.
//
// What it does: draws four ramps, each going from black at the left edge to full strength at
//   the right, to show how many steps 16-bit colour really has: red in rows 0 to 79, green in
//   rows 80 to 159, blue in rows 160 to 239 and grey in rows 240 to 319. In ordinary colours.
// Parameters:
//   picture   the picture to draw into. Must not be NULL (not checked). 320 rows tall for all
//             four ramps. Rows from 320 down are left as they were; a shorter picture loses
//             the lower ramps (one 216 rows tall gets red, green and most of the blue, and no
//             grey). Any width from 2 dots: the ramp is stretched to fit. A width of 1 is not
//             allowed (it would divide by zero, and is not checked). A width of 0 or less
//             draws nothing.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(pictures_ramps)(const picture_t *picture) {
    int across = picture->width;
    // One column at a time: its strength is 0 at the left-hand column and 255 at the
    // right-hand one, in even steps between.
    for (int x = 0; x < across; x++) {
        uint8_t level = (uint8_t)(x * 255 / (across - 1));
        draw_rect(picture, x, 0, 1, 80, draw_colour(level, 0, 0));
        draw_rect(picture, x, 80, 1, 80, draw_colour(0, level, 0));
        draw_rect(picture, x, 160, 1, 80, draw_colour(0, 0, level));
        draw_rect(picture, x, 240, 1, 80, draw_colour(level, level, level));
    }
}

// pictures_which_way: draws a test card that shows which way up and round the picture is.
//
// What it does: draws, on black, a white line round the very edge, a red square in the
//   top-left corner, a big yellow letter F (which looks wrong if it is mirrored or turned),
//   and two patches of the finest detail there is, one-dot stripes and a one-dot chessboard,
//   which are the hardest thing to send cleanly down a fast wire. In ordinary colours.
// Parameters:
//   picture   the picture to draw into. Must not be NULL (not checked). Laid out for 480
//             across and 320 down (the screen on its side). Any size is safe and is filled
//             all over, but on a narrower one the patches of fine detail (columns 340 to 439)
//             are partly or wholly off the edge.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(pictures_which_way)(const picture_t *picture) {
    int across = picture->width, down = picture->height;
    uint16_t white = draw_colour(255, 255, 255);
    uint16_t yellow = draw_colour(255, 255, 0);

    draw_fill(picture, draw_colour(0, 0, 0));

    // A white line, one dot thick, round the very edge: all four sides should show.
    draw_rect(picture, 0, 0, across, 1, white);
    draw_rect(picture, 0, down - 1, across, 1, white);
    draw_rect(picture, 0, 0, 1, down, white);
    draw_rect(picture, across - 1, 0, 1, down, white);

    // A red square just inside the top-left corner.
    draw_rect(picture, 10, 10, 40, 40, draw_colour(255, 0, 0));

    // A big letter F: an upright, a long bar at the top and a shorter one half way down.
    draw_rect(picture, 140, 60, 40, 200, yellow);
    draw_rect(picture, 140, 60, 140, 40, yellow);
    draw_rect(picture, 140, 140, 100, 40, yellow);

    // The finest detail: upright stripes one dot wide, then a chessboard of single dots.
    for (int x = 0; x < 100; x += 2) {
        draw_rect(picture, 340 + x, 60, 1, 90, white);
    }
    // The chessboard: every other dot, starting one dot along on every other row (y % 2 is 0
    // on even rows and 1 on odd ones).
    for (int y = 0; y < 90; y++) {
        for (int x = y % 2; x < 100; x += 2) {
            draw_rect(picture, 340 + x, 170 + y, 1, 1, white);
        }
    }
}

// pictures_backdrop: draws one rectangle of the backdrop.
//
// What it does: fills the rectangle with what the backdrop has there: a blue that deepens down
//   the picture, with a pale line one row thick on every fortieth row (rows 0, 40, 80 and so
//   on). Only the rectangle is drawn, not the whole picture.
// Parameters:
//   picture   the picture to draw into. Must not be NULL (not checked). At least 2 rows tall:
//             the sum divides by its height less one, so a height of exactly 1 divides by
//             zero (not checked). A height of 0 or less draws nothing. Any width.
//   rect      the part to fill with what the backdrop has there. Any part of it off the
//             picture is left out; one with no size draws nothing.
//   wire      true: colours go in with their bytes changed over, ready to send
//             (draw_wire_colour). false: ordinary colours.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Why: each dot's colour depends only on which row it is in and how tall the picture is, so
//   the ground behind a moving thing can be mended without keeping a second copy of the
//   picture: call this again for the rectangle the thing covered.
void __not_in_flash_func(pictures_backdrop)(const picture_t *picture, rect_t rect, bool wire) {
    rect = draw_rect_inside(picture, rect);
    for (int y = rect.y; y < rect.y + rect.down; y++) {
        int depth = y * 255 / (picture->height - 1);      // 0 at the top row, 255 at the bottom
        // Every fortieth row is the pale line; the rest get a little red and more blue the
        // further down they are.
        uint16_t colour = (y % 40 == 0) ? draw_colour(120, 140, 200)
                                        : draw_colour((uint8_t)(depth / 4), 0, (uint8_t)(48 + depth / 2));
        draw_rect(picture, rect.x, y, rect.across, 1, wire ? draw_wire_colour(colour) : colour);
    }
}

// pictures_balls: draws the backdrop with three balls on it, for the picture tests.
//
// What it does: draws the whole backdrop (pictures_backdrop) with three yellow balls on it, 20
//   dots in radius, as the bouncing-ball demo draws them. In ordinary colours.
// Parameters:
//   picture   the picture to draw into. Must not be NULL (not checked). Laid out for 320
//             across and 480 down (the screen upright): the balls' centres are at (80, 100),
//             (200, 300) and 5 dots in from the right edge on row 400, so the third hangs off
//             the right edge. At least 2 rows tall: a height of exactly 1 divides by zero in
//             pictures_backdrop (not checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(pictures_balls)(const picture_t *picture) {
    rect_t all = {0, 0, picture->width, picture->height};
    pictures_backdrop(picture, all, false);
    draw_disc(picture, 80, 100, 20, draw_colour(255, 220, 0));
    draw_disc(picture, 200, 300, 20, draw_colour(255, 220, 0));
    draw_disc(picture, picture->width - 5, 400, 20, draw_colour(255, 220, 0));    // hanging off the right edge
}

// pictures_scroll_card: draws a test card for scrolling.
//
// What it does: draws the whole backdrop (pictures_backdrop), two slanting stripes 8 dots wide
//   from corner to corner, a yellow ball near the top and a red square near the bottom, so top
//   and bottom can be told apart when it wraps round.
// Parameters:
//   picture   the picture to draw into. Must not be NULL (not checked). Any size from 2 rows
//             tall; it is drawn to fit. A height of exactly 1 divides by zero (not checked).
//             (Used at 320 by 480, and at 320 by 432 under demo_scroll's label.) The ball's
//             centre is on row 50 and the square starts 74 rows above the bottom, both
//             half-way across.
//   wire      true: colours go in with their bytes changed over, ready to send. false:
//             ordinary colours.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Why: a break in a slanting stripe shows up at once if the picture is ever shown in two
//   halves that don't line up.
void __not_in_flash_func(pictures_scroll_card)(const picture_t *picture, bool wire) {
    int across = picture->width, down = picture->height;
    uint16_t white = draw_colour(255, 255, 255);
    uint16_t orange = draw_colour(255, 128, 0);
    uint16_t yellow = draw_colour(255, 220, 0);
    uint16_t red = draw_colour(255, 0, 0);
    if (wire) {
        white = draw_wire_colour(white);
        orange = draw_wire_colour(orange);
        yellow = draw_wire_colour(yellow);
        red = draw_wire_colour(red);
    }
    rect_t all = {0, 0, across, down};
    pictures_backdrop(picture, all, wire);

    // Two stripes 8 dots wide, one from the top-left corner to the bottom-right, the other
    // from the top-right to the bottom-left, drawn a row at a time.
    for (int y = 0; y < down; y++) {
        // How far along the white stripe is on this row: 0 on the top row, and on the bottom
        // row as far right as an 8-dot stripe can go. The orange one is its mirror picture.
        int x = y * (across - 8) / (down - 1);
        draw_rect(picture, x, y, 8, 1, white);
        draw_rect(picture, across - 8 - x, y, 8, 1, orange);
    }
    draw_disc(picture, across / 2, 50, 24, yellow);
    draw_rect(picture, across / 2 - 24, down - 74, 48, 48, red);
}

// pictures_letters: draws a test card of every letter shape.
//
// What it does: draws every letter shape there is (text.c) in white on black at size 4, in
//   three lines, then a yellow and a green line at size 2 and a white one at size 1. In
//   ordinary colours.
// Parameters:
//   picture   the picture to draw into. Must not be NULL (not checked). Laid out for 480
//             across and 320 down (the screen on its side): the longest line ends near column
//             425 and the lowest is on rows 270 to 276. Any size is safe and is filled all
//             over, but on a narrower one the ends of the lines are cut off (text_draw does
//             not wrap).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(pictures_letters)(const picture_t *picture) {
    uint16_t white = draw_colour(255, 255, 255);
    draw_fill(picture, draw_colour(0, 0, 0));
    text_draw(picture, 20, 20, "ABCDEFGHIJKLM", 4, white);
    text_draw(picture, 20, 70, "NOPQRSTUVWXYZ", 4, white);
    text_draw(picture, 20, 120, "0123456789 .:", 4, white);
    text_draw(picture, 20, 190, "small letters come out as capitals", 2, draw_colour(255, 220, 0));
    text_draw(picture, 20, 230, "58.02 FRAMES A SECOND: NO TEARING", 2, draw_colour(0, 255, 0));
    text_draw(picture, 20, 270, "SIZE 1: THE QUICK BROWN FOX JUMPS OVER THE LAZY DOG 0123456789", 1, white);
}

// pictures_ground: draws some rows of the endless ground into a picture used as a ring.
//
// What it does: draws the asked-for columns of the asked-for rows of the ground. The ground is
//   a chessboard of two blues, 40 dots to a square, with a pale band 4 rows thick at the start
//   of every 200 rows. It is worked out, not stored: each dot's colour depends only on where
//   it is in the "world", a picture as wide as the screen and as long as you like. Only those
//   rows and columns are drawn: the rest of the picture is left as it was.
// Parameters:
//   ring        the picture to draw into, used as a ring: world row w goes in the picture's
//               row (w mod the picture's height). So as the world scrolls by, each new world
//               row lands on the picture row that the oldest one has just left, which is how
//               the screen's chip scrolls. Must not be NULL (not checked). A picture with a
//               height of 0 or less draws nothing.
//   x           the first column to draw. Below 0, the part off the left edge is left out.
//   across      how many dots to draw along each row. Any part past the right edge is left
//               out; 0 or less draws nothing.
//   first_row   the first world row to draw, 0 or more. Below 0 draws nothing at all.
//   how_many    how many world rows to draw, going down from first_row; 0 or less draws
//               nothing. More than the ring's height goes round it more than once, and the
//               later rows overwrite the earlier. first_row + how_many must fit in an int
//               (not checked).
//   wire        true: colours go in with their bytes changed over, ready to send. false:
//               ordinary colours.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Why: like the backdrop, it can mend the ground behind a moving thing.
void __not_in_flash_func(pictures_ground)(const picture_t *ring, int x, int across, int first_row, int how_many, bool wire) {
    if (first_row < 0 || ring->height <= 0) {
        return;
    }
    if (x < 0) {
        across += x;
        x = 0;
    }
    if (x + across > ring->width) {
        across = ring->width - x;
    }
    uint16_t blues[2] = {draw_colour(0, 0, 72), draw_colour(0, 28, 120)};
    uint16_t pale = draw_colour(120, 140, 200);
    if (wire) {
        blues[0] = draw_wire_colour(blues[0]);
        blues[1] = draw_wire_colour(blues[1]);
        pale = draw_wire_colour(pale);
    }
    // row is a row of the world; y is the ring's row it lands on.
    for (int row = first_row; row < first_row + how_many; row++) {
        int y = row % ring->height;
        if (row % 200 < 4) {    // the first 4 rows of every 200: the pale band
            draw_rect(ring, x, y, across, 1, pale);
            continue;
        }
        // Along the row, one run of dots for each chessboard square it crosses.
        for (int left = x; left < x + across;) {
            int square = left / 40;
            int right = (square + 1) * 40;
            if (right > x + across) {
                right = x + across;
            }
            // Which blue: squares take turns along a row, and rows of squares take turns
            // down the world. Adding the square's number along to its number down and
            // keeping the lowest bit ("& 1": 0 for even, 1 for odd) gives the chessboard.
            draw_rect(ring, left, y, right - left, 1, blues[(square + row / 40) & 1]);
            left = right;
        }
    }
}

// pictures_ground_card: draws the ground with a ball on it, for the picture tests.
//
// What it does: draws the first rows of the ground (world rows 0 to the picture's height less
//   one, with pictures_ground) over the whole picture, then a yellow ball 20 dots in radius a
//   third of the way down the middle. In ordinary colours.
// Parameters:
//   picture   the picture to draw into, any size. Must not be NULL (not checked).
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(pictures_ground_card)(const picture_t *picture) {
    pictures_ground(picture, 0, picture->width, 0, picture->height, false);
    draw_disc(picture, picture->width / 2, picture->height / 3, 20, draw_colour(255, 220, 0));
}

// pictures_mono_card: draws a test card for one-bit pictures.
//
// What it does: draws a card for one-bit pictures (bits.h), in ink and paper: rings 20 dots
//   thick working in from the edge, ink and paper by turns (three of ink), and in the middle a
//   chessboard of 20-dot squares above thin stripes. Every dot of the picture is set, so it
//   needn't be cleared first.
// Parameters:
//   picture   the one-bit picture to draw into. Must not be NULL (not checked). Laid out for
//             320 across and 480 down (the screen upright). The middle part starts 120 dots
//             in from every edge, so a picture 240 dots or less either way has rings only.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(pictures_mono_card)(const bits_t *picture) {
    int width = picture->width, height = picture->height;
    bits_rect(picture, 0, 0, width, height, BITS_PAPER);

    // Rings: each rectangle flips everything inside it, so ink and paper take turns inwards.
    for (int inset = 0; inset < 120 && 2 * inset < width && 2 * inset < height; inset += 20) {
        bits_rect(picture, inset, inset, width - 2 * inset, height - 2 * inset, BITS_FLIP);
    }

    // In the middle: a chessboard of 20-dot squares above, thin stripes below.
    int left = 120, top = 120, across = width - 240, down = height - 240;
    bits_rect(picture, left, top, across, down, BITS_PAPER);
    // Every other square is inked; every other row of squares starts one square along
    // (y / 20 % 2 is 0 for even rows of squares and 1 for odd ones).
    for (int y = 0; y < down / 2; y += 20) {
        for (int x = (y / 20 % 2) * 20; x < across; x += 40) {
            bits_rect(picture, left + x, top + y, 20, 20, BITS_INK);
        }
    }
    // Stripes: 2 rows of ink, then 2 of paper.
    for (int y = down / 2; y < down; y += 4) {
        bits_rect(picture, left, top + y, across, 2, BITS_INK);
    }
}
