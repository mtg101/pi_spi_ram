// Unit tests for src/plasma.c (plasma), run on the PC and on GitHub.

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "plasma.h"
#include "unity.h"

static plasma_t plasma, other;
static uint16_t colours[256];

void setUp(void) {
    memset(&plasma, 0, sizeof plasma);
    memset(&other, 0, sizeof other);
    for (int i = 0; i < 256; i++) {
        colours[i] = (uint16_t)(5000 + i);
    }
}

void tearDown(void) {
}

// How far apart two numbers are on a ring of 256 (255 and 0 are 1 apart).
static int apart(uint8_t a, uint8_t b) {
    int d = abs((int)a - (int)b);
    return d > 128 ? 256 - d : d;
}

static void test_the_same_moment_gives_the_same_waves_and_another_moment_others(void) {
    plasma_make_waves(&plasma, 77);
    plasma_make_waves(&other, 77);
    TEST_ASSERT_EQUAL_MEMORY(&plasma, &other, sizeof plasma);
    plasma_make_waves(&other, 78);
    TEST_ASSERT_TRUE(memcmp(&plasma, &other, sizeof plasma) != 0);
}

static void test_a_row_is_each_dots_number_looked_up_in_the_colours(void) {
    plasma_make_waves(&plasma, 123);
    uint16_t dots[40];
    for (int y = 0; y < PLASMA_HEIGHT; y += 37) {
        plasma_row(&plasma, 100, y, 40, colours, dots);
        for (int i = 0; i < 40; i++) {
            TEST_ASSERT_EQUAL_UINT16(5000 + plasma_at(&plasma, 100 + i, y), dots[i]);
        }
    }
}

static void test_a_row_asked_for_in_two_pieces_is_the_same_as_in_one(void) {
    plasma_make_waves(&plasma, 9);
    uint16_t whole[PLASMA_WIDTH], pieces[PLASMA_WIDTH];
    plasma_row(&plasma, 0, 200, PLASMA_WIDTH, colours, whole);
    plasma_row(&plasma, 0, 200, 111, colours, pieces);
    plasma_row(&plasma, 111, 200, PLASMA_WIDTH - 111, colours, pieces + 111);
    TEST_ASSERT_EQUAL_UINT16_ARRAY(whole, pieces, PLASMA_WIDTH);
}

static void test_nothing_is_made_outside_the_plasma(void) {
    plasma_make_waves(&plasma, 5);
    uint16_t dots[4] = {1, 2, 3, 4};
    const uint16_t untouched[4] = {1, 2, 3, 4};
    plasma_row(&plasma, 0, -1, 4, colours, dots);
    plasma_row(&plasma, 0, PLASMA_HEIGHT, 4, colours, dots);
    plasma_row(&plasma, -1, 10, 4, colours, dots);
    plasma_row(&plasma, PLASMA_WIDTH - 3, 10, 4, colours, dots);
    TEST_ASSERT_EQUAL_UINT16_ARRAY(untouched, dots, 4);
    // The very last dots of the last row are inside.
    plasma_row(&plasma, PLASMA_WIDTH - 4, PLASMA_HEIGHT - 1, 4, colours, dots);
    TEST_ASSERT_EQUAL_UINT16(5000 + plasma_at(&plasma, PLASMA_WIDTH - 1, PLASMA_HEIGHT - 1), dots[3]);
    TEST_ASSERT_EQUAL_UINT8(0, plasma_at(&plasma, PLASMA_WIDTH, 0));
    TEST_ASSERT_EQUAL_UINT8(0, plasma_at(&plasma, 0, -1));
}

static void test_the_plasma_is_smooth_along_a_row_and_from_one_frame_to_the_next(void) {
    // No dot's number is far from its neighbour's, or from its own a frame later: colours
    // flow, they never jump. (Numbers go round: 255 is next to 0.)
    for (uint32_t time = 0; time < 600; time += 97) {
        plasma_make_waves(&plasma, time);
        plasma_make_waves(&other, time + 1);
        for (int y = 0; y < PLASMA_HEIGHT; y += 13) {
            for (int x = 0; x + 1 < PLASMA_WIDTH; x += 3) {
                TEST_ASSERT_TRUE(apart(plasma_at(&plasma, x, y), plasma_at(&plasma, x + 1, y)) <= 8);
                TEST_ASSERT_TRUE(apart(plasma_at(&plasma, x, y), plasma_at(&other, x, y)) <= 20);
            }
        }
    }
}

static void test_the_plasma_uses_the_whole_round_of_numbers(void) {
    bool seen[256] = {false};
    plasma_make_waves(&plasma, 300);
    for (int y = 0; y < PLASMA_HEIGHT; y++) {
        for (int x = 0; x < PLASMA_WIDTH; x++) {
            seen[plasma_at(&plasma, x, y)] = true;
        }
    }
    for (int i = 0; i < 256; i++) {
        TEST_ASSERT_TRUE(seen[i]);
    }
}

// The red, green and blue of a 16-bit colour, each as a number from 0 to 255.
static void parts(uint16_t colour, int *red, int *green, int *blue) {
    *red = (colour >> 11) * 255 / 31;
    *green = ((colour >> 5) & 63) * 255 / 63;
    *blue = (colour & 31) * 255 / 31;
}

static void test_every_table_of_colours_goes_smoothly_all_the_way_round(void) {
    for (int scheme = 0; scheme < PLASMA_SCHEMES; scheme++) {
        uint16_t table[256];
        plasma_make_colours(scheme, false, table);
        for (int i = 0; i < 256; i++) {
            int r0, g0, b0, r1, g1, b1;
            parts(table[i], &r0, &g0, &b0);
            parts(table[(i + 1) % 256], &r1, &g1, &b1);     // and 255 on to 0
            TEST_ASSERT_INT_WITHIN(20, r0, r1);
            TEST_ASSERT_INT_WITHIN(20, g0, g1);
            TEST_ASSERT_INT_WITHIN(20, b0, b1);
        }
    }
}

static void test_the_wire_colours_are_the_same_with_their_bytes_changed_over(void) {
    uint16_t plain[256], wire[256];
    plasma_make_colours(1, false, plain);
    plasma_make_colours(1, true, wire);
    for (int i = 0; i < 256; i++) {
        TEST_ASSERT_EQUAL_HEX16((uint16_t)((plain[i] << 8) | (plain[i] >> 8)), wire[i]);
    }
}

static void test_a_chord_is_how_far_a_circle_reaches_on_a_row(void) {
    TEST_ASSERT_EQUAL_INT(10, plasma_half_width(10, 0));     // through the middle: the radius
    TEST_ASSERT_EQUAL_INT(0, plasma_half_width(10, 10));     // the very top: one dot
    TEST_ASSERT_EQUAL_INT(0, plasma_half_width(10, -10));
    TEST_ASSERT_EQUAL_INT(8, plasma_half_width(10, 6));      // 6, 8, 10: a right-angled triangle
    TEST_ASSERT_EQUAL_INT(8, plasma_half_width(10, -6));
    TEST_ASSERT_EQUAL_INT(4, plasma_half_width(5, 3));
    TEST_ASSERT_EQUAL_INT(9, plasma_half_width(10, 4));      // the square root of 84, rounded down
    TEST_ASSERT_EQUAL_INT(-1, plasma_half_width(10, 11));    // misses
    TEST_ASSERT_EQUAL_INT(-1, plasma_half_width(-1, 0));
    TEST_ASSERT_EQUAL_INT(0, plasma_half_width(0, 0));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_the_same_moment_gives_the_same_waves_and_another_moment_others);
    RUN_TEST(test_a_row_is_each_dots_number_looked_up_in_the_colours);
    RUN_TEST(test_a_row_asked_for_in_two_pieces_is_the_same_as_in_one);
    RUN_TEST(test_nothing_is_made_outside_the_plasma);
    RUN_TEST(test_the_plasma_is_smooth_along_a_row_and_from_one_frame_to_the_next);
    RUN_TEST(test_the_plasma_uses_the_whole_round_of_numbers);
    RUN_TEST(test_every_table_of_colours_goes_smoothly_all_the_way_round);
    RUN_TEST(test_the_wire_colours_are_the_same_with_their_bytes_changed_over);
    RUN_TEST(test_a_chord_is_how_far_a_circle_reaches_on_a_row);
    return UNITY_END();
}
