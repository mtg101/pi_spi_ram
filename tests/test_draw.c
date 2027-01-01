// Unit tests for src/draw.c, run on the PC (and on GitHub), not on the Pico.

#include <limits.h>
#include <string.h>

#include "draw.h"
#include "pictures.h"
#include "text.h"
#include "unity.h"

// A small picture, 8 across and 6 down, with a guard row above and below it.
// If drawing ever strays outside the picture, a guard changes and the test fails.
#define WIDTH 8
#define HEIGHT 6
#define GUARD 0xDEAD
#define BLANK 0x0000

static uint16_t memory[WIDTH * (HEIGHT + 2)];
static picture_t picture;

void setUp(void) {
    for (int i = 0; i < WIDTH * (HEIGHT + 2); i++) {
        memory[i] = GUARD;
    }
    picture.dots = memory + WIDTH;
    picture.width = WIDTH;
    picture.height = HEIGHT;
    for (int i = 0; i < WIDTH * HEIGHT; i++) {
        picture.dots[i] = BLANK;
    }
}

void tearDown(void) {
    for (int i = 0; i < WIDTH; i++) {
        TEST_ASSERT_EQUAL_HEX16_MESSAGE(GUARD, memory[i], "drew above the picture");
        TEST_ASSERT_EQUAL_HEX16_MESSAGE(GUARD, memory[WIDTH * (HEIGHT + 1) + i], "drew below the picture");
    }
}

static uint16_t dot(int x, int y) {
    return picture.dots[y * WIDTH + x];
}

static int count(uint16_t colour) {
    int n = 0;
    for (int i = 0; i < WIDTH * HEIGHT; i++) {
        if (picture.dots[i] == colour) n++;
    }
    return n;
}

static void test_colour_packs_red_green_blue(void) {
    TEST_ASSERT_EQUAL_HEX16(0x0000, draw_colour(0, 0, 0));
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, draw_colour(255, 255, 255));
    TEST_ASSERT_EQUAL_HEX16(0xF800, draw_colour(255, 0, 0));  // red: the top 5 bits
    TEST_ASSERT_EQUAL_HEX16(0x07E0, draw_colour(0, 255, 0));  // green: the middle 6
    TEST_ASSERT_EQUAL_HEX16(0x001F, draw_colour(0, 0, 255));  // blue: the bottom 5
}

static void test_colour_drops_the_lowest_bits(void) {
    TEST_ASSERT_EQUAL_HEX16(0x0000, draw_colour(7, 3, 7));    // too dim to show
    TEST_ASSERT_EQUAL_HEX16(0x0821, draw_colour(8, 4, 8));    // the dimmest that does
}

static void test_fill_colours_every_dot(void) {
    draw_fill(&picture, 0x1234);
    TEST_ASSERT_EQUAL_INT(WIDTH * HEIGHT, count(0x1234));
}

static void test_rect_fills_only_its_own_dots(void) {
    draw_rect(&picture, 2, 1, 3, 2, 0xAAAA);
    TEST_ASSERT_EQUAL_INT(3 * 2, count(0xAAAA));
    TEST_ASSERT_EQUAL_HEX16(0xAAAA, dot(2, 1));  // top-left corner
    TEST_ASSERT_EQUAL_HEX16(0xAAAA, dot(4, 2));  // bottom-right corner
    TEST_ASSERT_EQUAL_HEX16(BLANK, dot(1, 1));   // just left of it
    TEST_ASSERT_EQUAL_HEX16(BLANK, dot(5, 2));   // just right of it
    TEST_ASSERT_EQUAL_HEX16(BLANK, dot(2, 0));   // just above it
    TEST_ASSERT_EQUAL_HEX16(BLANK, dot(2, 3));   // just below it
}

static void test_rect_hanging_off_each_edge_is_cut_to_fit(void) {
    draw_rect(&picture, -2, -2, 4, 4, 0x1111);                // off the top-left: 2 x 2 left
    TEST_ASSERT_EQUAL_INT(2 * 2, count(0x1111));
    draw_rect(&picture, WIDTH - 1, HEIGHT - 1, 5, 5, 0x2222);  // off the bottom-right: 1 dot left
    TEST_ASSERT_EQUAL_INT(1, count(0x2222));
    TEST_ASSERT_EQUAL_HEX16(0x2222, dot(WIDTH - 1, HEIGHT - 1));
}

static void test_rect_wholly_outside_draws_nothing(void) {
    draw_rect(&picture, WIDTH, 0, 3, 3, 0x3333);    // off to the right
    draw_rect(&picture, 0, HEIGHT, 3, 3, 0x3333);      // off the bottom
    draw_rect(&picture, -5, 0, 5, 3, 0x3333);        // off to the left
    draw_rect(&picture, 0, -5, 3, 5, 0x3333);        // off the top
    TEST_ASSERT_EQUAL_INT(0, count(0x3333));
}

static void test_rect_with_no_size_or_a_negative_size_draws_nothing(void) {
    draw_rect(&picture, 2, 2, 0, 3, 0x4444);
    draw_rect(&picture, 2, 2, 3, 0, 0x4444);
    draw_rect(&picture, 2, 2, -3, 3, 0x4444);
    draw_rect(&picture, 2, 2, 3, -3, 0x4444);
    TEST_ASSERT_EQUAL_INT(0, count(0x4444));
}

static void test_rect_with_enormous_numbers_is_safe(void) {
    draw_rect(&picture, 3, 3, 2147483647, 2147483647, 0x5555);  // the biggest int there is
    TEST_ASSERT_EQUAL_INT((WIDTH - 3) * (HEIGHT - 3), count(0x5555));
    draw_rect(&picture, -2147483647, -2147483647, 2147483647, 2147483647, 0x6666);
    TEST_ASSERT_EQUAL_INT(0, count(0x6666));
}

static void test_bytes_puts_the_high_half_of_each_dot_first(void) {
    const uint16_t dots[3] = {0xF800, 0x1234, 0x00FF};
    uint8_t bytes[8];
    const uint8_t expected[8] = {0xF8, 0x00, 0x12, 0x34, 0x00, 0xFF, 0xAA, 0xAA};
    memset(bytes, 0xAA, sizeof bytes);      // the last two are guards: they must be left alone
    draw_dots_to_bytes(dots, 3, bytes);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, bytes, 8);
}

static void test_bytes_with_no_dots_writes_nothing(void) {
    const uint16_t dots[1] = {0xFFFF};
    uint8_t bytes[2] = {0xAA, 0xAA};
    const uint8_t expected[2] = {0xAA, 0xAA};
    draw_dots_to_bytes(dots, 0, bytes);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, bytes, 2);
}

static void test_wire_colour_changes_the_two_bytes_over(void) {
    TEST_ASSERT_EQUAL_HEX16(0x00F8, draw_wire_colour(0xF800));
    TEST_ASSERT_EQUAL_HEX16(0x3412, draw_wire_colour(0x1234));
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, draw_wire_colour(0xFFFF));
    TEST_ASSERT_EQUAL_HEX16(0x1234, draw_wire_colour(draw_wire_colour(0x1234)));    // twice is back where it began
}

static void test_wire_colour_dots_are_already_the_bytes_draw_bytes_would_make(void) {
    const uint16_t plain[2] = {0xF800, 0x1234};
    const uint16_t ready[2] = {draw_wire_colour(0xF800), draw_wire_colour(0x1234)};
    uint8_t bytes[4];
    draw_dots_to_bytes(plain, 2, bytes);
    TEST_ASSERT_EQUAL_MEMORY(bytes, ready, 4);      // true on a low-byte-first computer: the PC and the Pico both are
}

static void test_disc_fills_its_middle_and_edges_but_not_its_corners(void) {
    static uint16_t small[21 * 21];
    const picture_t square = {small, 21, 21};
    memset(small, 0, sizeof small);
    draw_disc(&square, 10, 10, 10, 0xFFFF);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, small[10 * 21 + 10]);    // the centre
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, small[10 * 21 + 0]);     // far left of the middle row
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, small[10 * 21 + 20]);    // far right
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, small[0 * 21 + 10]);     // top of the middle column
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, small[20 * 21 + 10]);    // bottom
    TEST_ASSERT_EQUAL_HEX16(0x0000, small[0]);               // the four corners stay empty
    TEST_ASSERT_EQUAL_HEX16(0x0000, small[20]);
    TEST_ASSERT_EQUAL_HEX16(0x0000, small[20 * 21]);
    TEST_ASSERT_EQUAL_HEX16(0x0000, small[20 * 21 + 20]);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, small[3 * 21 + 3]);      // 7 across and 7 up from the centre: inside (49 + 49 < 100)
    TEST_ASSERT_EQUAL_HEX16(0x0000, small[2 * 21 + 2]);      // 8 and 8: outside (64 + 64 > 100)
}

static void test_disc_is_the_same_left_to_right_and_top_to_bottom(void) {
    static uint16_t small[31 * 31];
    const picture_t square = {small, 31, 31};
    memset(small, 0, sizeof small);
    draw_disc(&square, 15, 15, 13, 0x1234);
    for (int y = 0; y < 31; y++) {
        for (int x = 0; x < 31; x++) {
            TEST_ASSERT_EQUAL_HEX16(small[y * 31 + x], small[y * 31 + (30 - x)]);
            TEST_ASSERT_EQUAL_HEX16(small[y * 31 + x], small[(30 - y) * 31 + x]);
        }
    }
}

static void test_disc_off_the_edge_or_with_a_silly_size_is_safe(void) {
    static uint16_t guarded[3 * 8 * 8];     // a picture of 8 by 8, with a guard of the same size each side
    const picture_t middle = {guarded + 64, 8, 8};
    memset(guarded, 0x55, sizeof guarded);
    draw_disc(&middle, 0, 0, 5, 0xFFFF);
    draw_disc(&middle, 7, 7, 30, 0xFFFF);
    draw_disc(&middle, -100, 4, 20, 0xFFFF);
    draw_disc(&middle, 4, 4, -3, 0x0000);
    draw_disc(&middle, 4, 4, 2000000000, 0x0000);
    for (int i = 0; i < 64; i++) {
        TEST_ASSERT_EQUAL_HEX16(0x5555, guarded[i]);
        TEST_ASSERT_EQUAL_HEX16(0xFFFF, guarded[64 + i]);    // the huge disc covered all of it
        TEST_ASSERT_EQUAL_HEX16(0x5555, guarded[128 + i]);
    }
}

static void test_around_holds_both_rectangles(void) {
    const rect_t first = {10, 20, 30, 40};      // reaches to 40 across, 60 down
    const rect_t second = {35, 5, 20, 10};      // reaches to 55 across, 15 down
    rect_t around = draw_rect_around(first, second);
    TEST_ASSERT_EQUAL_INT(10, around.x);
    TEST_ASSERT_EQUAL_INT(5, around.y);
    TEST_ASSERT_EQUAL_INT(45, around.width);
    TEST_ASSERT_EQUAL_INT(55, around.height);
}

static void test_around_ignores_a_rectangle_with_no_size(void) {
    const rect_t real = {10, 20, 30, 40};
    const rect_t nothing = {500, 500, 0, 0};
    rect_t around = draw_rect_around(real, nothing);
    TEST_ASSERT_EQUAL_MEMORY(&real, &around, sizeof real);
    around = draw_rect_around(nothing, real);
    TEST_ASSERT_EQUAL_MEMORY(&real, &around, sizeof real);
}

static void test_inside_cuts_a_rectangle_to_the_picture(void) {
    static uint16_t small[10 * 10];
    const picture_t square = {small, 10, 10};
    const rect_t hanging = {-5, 7, 8, 8};
    rect_t inside = draw_rect_inside(&square, hanging);
    TEST_ASSERT_EQUAL_INT(0, inside.x);
    TEST_ASSERT_EQUAL_INT(7, inside.y);
    TEST_ASSERT_EQUAL_INT(3, inside.width);
    TEST_ASSERT_EQUAL_INT(3, inside.height);
    const rect_t outside = {20, 20, 5, 5};
    inside = draw_rect_inside(&square, outside);
    TEST_ASSERT_EQUAL_INT(0, inside.width);
    TEST_ASSERT_EQUAL_INT(0, inside.height);
}

static void test_text_draws_the_letter_i_dot_for_dot(void) {
    static uint16_t small[7 * 9];
    const picture_t patch = {small, 7, 9};
    static const char *const expected[9] = {
        ".......",
        "..###..",
        "...#...",
        "...#...",
        "...#...",
        "...#...",
        "...#...",
        "..###..",
        ".......",
    };
    memset(small, 0, sizeof small);
    text_draw(&patch, 1, 1, "I", 1, 0xFFFF);
    for (int y = 0; y < 9; y++) {
        for (int x = 0; x < 7; x++) {
            TEST_ASSERT_EQUAL_HEX16(expected[y][x] == '#' ? 0xFFFF : 0x0000, small[y * 7 + x]);
        }
    }
}

static void test_text_at_size_two_doubles_every_dot_and_small_letters_are_capitals(void) {
    static uint16_t once[12 * 7];
    static uint16_t twice[24 * 14];
    const picture_t size_one = {once, 12, 7};
    const picture_t size_two = {twice, 24, 14};
    memset(once, 0, sizeof once);
    memset(twice, 0, sizeof twice);
    text_draw(&size_one, 0, 0, "R2", 1, 0x1234);
    text_draw(&size_two, 0, 0, "r2", 2, 0x1234);
    for (int y = 0; y < 14; y++) {
        for (int x = 0; x < 24; x++) {
            TEST_ASSERT_EQUAL_HEX16(once[(y / 2) * 12 + x / 2], twice[y * 24 + x]);
        }
    }
    TEST_ASSERT_EQUAL_HEX16(0x1234, once[0]);       // R has its top-left dot
    TEST_ASSERT_EQUAL_HEX16(0x0000, once[5]);       // the gap between letters
}

static void test_text_leaves_a_gap_for_a_shape_it_has_not_got_and_is_safe_off_the_edge(void) {
    static uint16_t guarded[3 * 20 * 8];
    const picture_t middle = {guarded + 160, 20, 8};
    memset(guarded, 0x55, sizeof guarded);
    text_draw(&middle, 0, 0, "?", 1, 0xFFFF);                   // no such shape: nothing drawn
    text_draw(&middle, 0, 0, " ", 1, 0xFFFF);
    text_draw(&middle, 0, 0, NULL, 1, 0xFFFF);
    text_draw(&middle, 0, 0, "A", 0, 0xFFFF);                   // silly sizes: nothing drawn
    text_draw(&middle, 0, 0, "A", 1000000, 0xFFFF);
    for (int i = 0; i < 3 * 160; i++) {
        TEST_ASSERT_EQUAL_HEX16(0x5555, guarded[i]);
    }
    text_draw(&middle, -30, -20, "WWWWWWWWWWWW", 8, 0xFFFF);    // far bigger than the picture
    for (int i = 0; i < 160; i++) {
        TEST_ASSERT_EQUAL_HEX16(0x5555, guarded[i]);
        TEST_ASSERT_EQUAL_HEX16(0x5555, guarded[320 + i]);
    }
}

// The test pictures are checked whole by the picture tests; these check a few telling dots.
#define BIG_WIDTH 480
#define BIG_HEIGHT 320
static uint16_t big_dots[BIG_WIDTH * BIG_HEIGHT];
static const picture_t big = {big_dots, BIG_WIDTH, BIG_HEIGHT};

static uint16_t big_dot(int x, int y) {
    return big_dots[y * BIG_WIDTH + x];
}

static void test_colour_bars_start_white_and_end_black(void) {
    memset(big_dots, 0x55, sizeof big_dots);
    pictures_colour_bars(&big);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, big_dot(0, 0));
    TEST_ASSERT_EQUAL_HEX16(0xF800, big_dot(5 * 60 + 30, 160));     // the sixth bar is red
    TEST_ASSERT_EQUAL_HEX16(0x0000, big_dot(479, 319));
}

static void test_ramps_go_from_black_to_full_colour(void) {
    memset(big_dots, 0x55, sizeof big_dots);
    pictures_ramps(&big);
    TEST_ASSERT_EQUAL_HEX16(0x0000, big_dot(0, 40));
    TEST_ASSERT_EQUAL_HEX16(0xF800, big_dot(479, 40));
    TEST_ASSERT_EQUAL_HEX16(0x07E0, big_dot(479, 120));
    TEST_ASSERT_EQUAL_HEX16(0x001F, big_dot(479, 200));
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, big_dot(479, 280));
}

static void test_the_cards_are_safe_on_a_picture_one_dot_wide_or_one_row_tall(void) {
    // Their sums divide by the width or height less one: a size of 1 once divided by nought.
    static uint16_t thin_dots[480];
    const picture_t wide = {thin_dots, 480, 1};
    const picture_t tall = {thin_dots, 1, 480};
    const rect_t row = {0, 0, 480, 1};
    pictures_backdrop(&wide, row, false);
    TEST_ASSERT_EQUAL_HEX16(draw_colour(120, 140, 200), thin_dots[0]);      // row 0 is a pale line
    pictures_scroll_card(&wide, false);
    pictures_ramps(&tall);
    TEST_ASSERT_EQUAL_HEX16(0x0000, thin_dots[40]);         // a ramp one dot wide is its black end
}

static void test_a_rectangle_too_big_for_an_int_to_add_up_is_still_trimmed(void) {
    const rect_t huge = {10, 20, INT_MAX, INT_MAX};
    rect_t inside = draw_rect_inside(&big, huge);
    TEST_ASSERT_EQUAL_INT(10, inside.x);
    TEST_ASSERT_EQUAL_INT(20, inside.y);
    TEST_ASSERT_EQUAL_INT(BIG_WIDTH - 10, inside.width);
    TEST_ASSERT_EQUAL_INT(BIG_HEIGHT - 20, inside.height);
}

static void test_backdrop_mends_only_its_rectangle_and_matches_the_whole(void) {
    static uint16_t whole[320 * 480];
    static uint16_t patched[320 * 480];
    const picture_t first = {whole, 320, 480};
    const picture_t second = {patched, 320, 480};
    const rect_t all = {0, 0, 320, 480};
    const rect_t patch = {100, 190, 44, 60};
    pictures_backdrop(&first, all, false);
    memcpy(patched, whole, sizeof whole);
    draw_disc(&second, 120, 220, 20, 0xFFE0);               // something in the way...
    pictures_backdrop(&second, patch, false);               // ...mended
    TEST_ASSERT_EQUAL_MEMORY(whole, patched, sizeof whole);
    TEST_ASSERT_EQUAL_HEX16(draw_colour(120, 140, 200), whole[200 * 320 + 5]);     // a pale line every 40 rows
}

static void test_backdrop_for_the_wire_has_every_dots_bytes_changed_over(void) {
    static uint16_t plain[32 * 48];
    static uint16_t ready[32 * 48];
    const picture_t first = {plain, 32, 48};
    const picture_t second = {ready, 32, 48};
    const rect_t all = {0, 0, 32, 48};
    pictures_backdrop(&first, all, false);
    pictures_backdrop(&second, all, true);
    for (int i = 0; i < 32 * 48; i++) {
        TEST_ASSERT_EQUAL_HEX16(draw_wire_colour(plain[i]), ready[i]);
    }
}

static void test_scroll_card_has_its_stripes_ball_and_square_and_a_wire_twin(void) {
    static uint16_t plain[320 * 480];
    static uint16_t ready[320 * 480];
    const picture_t first = {plain, 320, 480};
    const picture_t second = {ready, 320, 480};
    pictures_scroll_card(&first, false);
    pictures_scroll_card(&second, true);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, plain[0 * 320 + 0]);                           // the white stripe starts top-left...
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, plain[479 * 320 + 319]);                       // ...and ends bottom-right
    TEST_ASSERT_EQUAL_HEX16(draw_colour(255, 128, 0), plain[0 * 320 + 319]);       // the orange one starts top-right
    TEST_ASSERT_EQUAL_HEX16(draw_colour(255, 220, 0), plain[50 * 320 + 160]);      // the ball near the top
    TEST_ASSERT_EQUAL_HEX16(draw_colour(255, 0, 0), plain[430 * 320 + 160]);       // the square near the bottom
    for (int i = 0; i < 320 * 480; i += 97) {
        TEST_ASSERT_EQUAL_HEX16(draw_wire_colour(plain[i]), ready[i]);
    }
}

static void test_ground_is_a_chessboard_with_a_pale_band_every_200_rows(void) {
    static uint16_t dots_here[320 * 432];
    const picture_t ring = {dots_here, 320, 432};
    pictures_ground(&ring, 0, 320, 0, 432, false);
    uint16_t dark = draw_colour(0, 0, 72), light = draw_colour(0, 28, 120), pale = draw_colour(120, 140, 200);
    TEST_ASSERT_EQUAL_HEX16(pale, dots_here[0 * 320 + 100]);        // rows 0 to 3 are the pale band
    TEST_ASSERT_EQUAL_HEX16(pale, dots_here[3 * 320 + 319]);
    TEST_ASSERT_EQUAL_HEX16(dark, dots_here[4 * 320 + 0]);          // then the squares: 40 dots each way
    TEST_ASSERT_EQUAL_HEX16(dark, dots_here[39 * 320 + 39]);
    TEST_ASSERT_EQUAL_HEX16(light, dots_here[39 * 320 + 40]);
    TEST_ASSERT_EQUAL_HEX16(light, dots_here[40 * 320 + 39]);
    TEST_ASSERT_EQUAL_HEX16(dark, dots_here[40 * 320 + 40]);
    TEST_ASSERT_EQUAL_HEX16(pale, dots_here[200 * 320 + 5]);        // the next pale band
    TEST_ASSERT_EQUAL_HEX16(pale, dots_here[400 * 320 + 5]);
}

static void test_ground_goes_round_the_ring_and_a_piece_matches_the_whole(void) {
    static uint16_t whole[320 * 432];
    static uint16_t later[320 * 432];
    const picture_t first = {whole, 320, 432};
    const picture_t second = {later, 320, 432};
    // World rows 1000 to 1431, all at once: row 1000 lands on ring row 1000 - 2 * 432 = 136.
    pictures_ground(&first, 0, 320, 1000, 432, false);
    TEST_ASSERT_EQUAL_HEX16(draw_colour(120, 140, 200), whole[136 * 320 + 7]);     // 1000 is a pale row
    TEST_ASSERT_EQUAL_HEX16(draw_colour(120, 140, 200), whole[(1200 % 432) * 320 + 7]);
    // The same world rows arriving two at a time, as scrolling does it, give the same ring.
    memset(later, 0x55, sizeof later);
    for (int row = 1000; row < 1432; row += 2) {
        pictures_ground(&second, 0, 320, row, 2, false);
    }
    TEST_ASSERT_EQUAL_MEMORY(whole, later, sizeof whole);
    // Mending a piece (as after a ball has been over it), across the join in the ring.
    draw_disc(&second, 100, 431, 20, 0xFFE0);
    draw_disc(&second, 100, -1, 20, 0xFFE0);
    pictures_ground(&second, 80, 41, 1000 + (431 - 136) - 20, 41, false);
    TEST_ASSERT_EQUAL_MEMORY(whole, later, sizeof whole);
}

static void test_ground_off_the_sides_or_before_the_start_is_safe(void) {
    static uint16_t guarded[3 * 16 * 8];
    const picture_t middle = {guarded + 128, 16, 8};
    memset(guarded, 0x55, sizeof guarded);
    pictures_ground(&middle, -50, 500, 0, 100, true);       // wider than the ring, many times round it
    pictures_ground(&middle, 5, 5, -3, 10, true);           // before the start of the world: nothing
    for (int i = 0; i < 128; i++) {
        TEST_ASSERT_EQUAL_HEX16(0x5555, guarded[i]);
        TEST_ASSERT_NOT_EQUAL(0x5555, guarded[128 + i]);
        TEST_ASSERT_EQUAL_HEX16(0x5555, guarded[256 + i]);
    }
}

static void test_which_way_is_different_in_every_corner_and_not_the_same_mirrored(void) {
    memset(big_dots, 0x55, sizeof big_dots);
    pictures_which_way(&big);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, big_dot(0, 0));                 // the line round the edge
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, big_dot(479, 319));
    TEST_ASSERT_EQUAL_HEX16(0xF800, big_dot(20, 20));               // the red square, top-left only
    TEST_ASSERT_EQUAL_HEX16(0x0000, big_dot(479 - 20, 20));
    TEST_ASSERT_EQUAL_HEX16(0x0000, big_dot(20, 319 - 20));
    TEST_ASSERT_EQUAL_HEX16(0xFFE0, big_dot(260, 80));              // the F's top bar reaches here...
    TEST_ASSERT_EQUAL_HEX16(0x0000, big_dot(260, 160));             // ...its middle bar doesn't
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, big_dot(340, 100));             // one-dot stripes: on, off
    TEST_ASSERT_EQUAL_HEX16(0x0000, big_dot(341, 100));
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, big_dot(340, 170));             // the chessboard: each row shifts by one
    TEST_ASSERT_EQUAL_HEX16(0x0000, big_dot(340, 171));
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, big_dot(341, 171));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_colour_packs_red_green_blue);
    RUN_TEST(test_colour_drops_the_lowest_bits);
    RUN_TEST(test_fill_colours_every_dot);
    RUN_TEST(test_rect_fills_only_its_own_dots);
    RUN_TEST(test_rect_hanging_off_each_edge_is_cut_to_fit);
    RUN_TEST(test_rect_wholly_outside_draws_nothing);
    RUN_TEST(test_rect_with_no_size_or_a_negative_size_draws_nothing);
    RUN_TEST(test_rect_with_enormous_numbers_is_safe);
    RUN_TEST(test_bytes_puts_the_high_half_of_each_dot_first);
    RUN_TEST(test_bytes_with_no_dots_writes_nothing);
    RUN_TEST(test_wire_colour_changes_the_two_bytes_over);
    RUN_TEST(test_wire_colour_dots_are_already_the_bytes_draw_bytes_would_make);
    RUN_TEST(test_colour_bars_start_white_and_end_black);
    RUN_TEST(test_ramps_go_from_black_to_full_colour);
    RUN_TEST(test_which_way_is_different_in_every_corner_and_not_the_same_mirrored);
    RUN_TEST(test_disc_fills_its_middle_and_edges_but_not_its_corners);
    RUN_TEST(test_disc_is_the_same_left_to_right_and_top_to_bottom);
    RUN_TEST(test_disc_off_the_edge_or_with_a_silly_size_is_safe);
    RUN_TEST(test_around_holds_both_rectangles);
    RUN_TEST(test_around_ignores_a_rectangle_with_no_size);
    RUN_TEST(test_inside_cuts_a_rectangle_to_the_picture);
    RUN_TEST(test_the_cards_are_safe_on_a_picture_one_dot_wide_or_one_row_tall);
    RUN_TEST(test_a_rectangle_too_big_for_an_int_to_add_up_is_still_trimmed);
    RUN_TEST(test_backdrop_mends_only_its_rectangle_and_matches_the_whole);
    RUN_TEST(test_backdrop_for_the_wire_has_every_dots_bytes_changed_over);
    RUN_TEST(test_scroll_card_has_its_stripes_ball_and_square_and_a_wire_twin);
    RUN_TEST(test_ground_is_a_chessboard_with_a_pale_band_every_200_rows);
    RUN_TEST(test_ground_goes_round_the_ring_and_a_piece_matches_the_whole);
    RUN_TEST(test_ground_off_the_sides_or_before_the_start_is_safe);
    RUN_TEST(test_text_draws_the_letter_i_dot_for_dot);
    RUN_TEST(test_text_at_size_two_doubles_every_dot_and_small_letters_are_capitals);
    RUN_TEST(test_text_leaves_a_gap_for_a_shape_it_has_not_got_and_is_safe_off_the_edge);
    return UNITY_END();
}
