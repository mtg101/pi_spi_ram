// Unit tests for src/bits.c (pictures with one bit for every dot), run on the PC and on GitHub.

#include <limits.h>
#include <string.h>

#include "bits.h"
#include "unity.h"

// A small picture, 20 across and 6 down: 3 bytes a row (the last 4 bits of each row unused).
static uint8_t memory[BITS_BYTES(20, 6)];
static const bits_t picture = {memory, 20, 6};

void setUp(void) {
    memset(memory, 0, sizeof memory);
}

void tearDown(void) {
}

// How many dots of the whole picture are ink.
static int ink_dots(void) {
    int count = 0;
    for (int y = 0; y < picture.height; y++) {
        for (int x = 0; x < picture.width; x++) {
            count += bits_is_ink(&picture, x, y) ? 1 : 0;
        }
    }
    return count;
}

static void test_the_size_in_bytes_rounds_each_row_up(void) {
    TEST_ASSERT_EQUAL_INT(18, BITS_BYTES(20, 6));
    TEST_ASSERT_EQUAL_INT(19200, BITS_BYTES(320, 480));     // a whole upright screen
}

static void test_the_highest_bit_is_the_dot_furthest_left(void) {
    bits_rect(&picture, 0, 0, 1, 1, BITS_INK);
    bits_rect(&picture, 9, 2, 1, 1, BITS_INK);
    TEST_ASSERT_EQUAL_HEX8(0x80, memory[0]);
    TEST_ASSERT_EQUAL_HEX8(0x40, memory[2 * 3 + 1]);        // row 2, second byte, second bit
    TEST_ASSERT_TRUE(bits_is_ink(&picture, 9, 2));
    TEST_ASSERT_FALSE(bits_is_ink(&picture, 8, 2));
}

static void test_a_rectangle_inks_exactly_its_own_dots(void) {
    bits_rect(&picture, 3, 1, 10, 4, BITS_INK);
    TEST_ASSERT_EQUAL_INT(40, ink_dots());
    TEST_ASSERT_TRUE(bits_is_ink(&picture, 3, 1));
    TEST_ASSERT_TRUE(bits_is_ink(&picture, 12, 4));
    TEST_ASSERT_FALSE(bits_is_ink(&picture, 2, 1));
    TEST_ASSERT_FALSE(bits_is_ink(&picture, 13, 4));
    TEST_ASSERT_FALSE(bits_is_ink(&picture, 3, 0));
    TEST_ASSERT_FALSE(bits_is_ink(&picture, 3, 5));
}

static void test_paper_rubs_ink_out(void) {
    bits_rect(&picture, 0, 0, 20, 6, BITS_INK);
    bits_rect(&picture, 5, 2, 4, 2, BITS_PAPER);
    TEST_ASSERT_EQUAL_INT(120 - 8, ink_dots());
    TEST_ASSERT_FALSE(bits_is_ink(&picture, 5, 2));
    TEST_ASSERT_TRUE(bits_is_ink(&picture, 9, 2));
}

static void test_flipping_twice_puts_everything_back(void) {
    bits_rect(&picture, 2, 1, 7, 3, BITS_INK);
    uint8_t before[sizeof memory];
    memcpy(before, memory, sizeof memory);
    bits_rect(&picture, 5, 0, 9, 5, BITS_FLIP);
    TEST_ASSERT_FALSE(bits_is_ink(&picture, 5, 1));            // was ink
    TEST_ASSERT_TRUE(bits_is_ink(&picture, 13, 4));            // was paper
    bits_rect(&picture, 5, 0, 9, 5, BITS_FLIP);
    TEST_ASSERT_EQUAL_MEMORY(before, memory, sizeof memory);
}

static void test_a_rectangle_hanging_off_the_picture_is_cut_to_fit(void) {
    bits_rect(&picture, -5, -5, 8, 8, BITS_INK);            // only 3 across and 3 down are on it
    TEST_ASSERT_EQUAL_INT(9, ink_dots());
    bits_rect(&picture, 18, 4, 50, 50, BITS_INK);           // 2 across and 2 down
    TEST_ASSERT_EQUAL_INT(13, ink_dots());
    bits_rect(&picture, 30, 30, 5, 5, BITS_INK);            // wholly off: nothing
    TEST_ASSERT_EQUAL_INT(13, ink_dots());
    // The spare bits at the end of each row were never touched.
    TEST_ASSERT_EQUAL_HEX8(0x00, memory[2] & 0x0F);
    TEST_ASSERT_EQUAL_HEX8(0x00, memory[5 * 3 + 2] & 0x0F);
}

static void test_a_rectangle_too_big_for_an_int_to_add_up_is_still_cut_to_fit(void) {
    // 10 + the biggest int there is doesn't fit in an int: the sum must not go wrong.
    bits_rect(&picture, 10, 3, INT_MAX, INT_MAX, BITS_INK);     // 10 across and 3 down are on it
    TEST_ASSERT_EQUAL_INT(30, ink_dots());
}

static void test_a_dot_off_the_picture_reads_as_paper(void) {
    bits_rect(&picture, 0, 0, 20, 6, BITS_INK);
    TEST_ASSERT_FALSE(bits_is_ink(&picture, -1, 0));
    TEST_ASSERT_FALSE(bits_is_ink(&picture, 20, 0));
    TEST_ASSERT_FALSE(bits_is_ink(&picture, 0, 6));
}

static void test_a_row_turns_into_the_two_colours(void) {
    bits_rect(&picture, 4, 3, 2, 1, BITS_INK);
    uint16_t dots[6] = {0};
    bits_row_to_colours(&picture, 3, 3, 5, 0xAAAA, 0x5555, dots);      // columns 3 to 7
    const uint16_t expected[6] = {0x5555, 0xAAAA, 0xAAAA, 0x5555, 0x5555, 0};
    TEST_ASSERT_EQUAL_HEX16_ARRAY(expected, dots, 6);       // and the sixth was left alone
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_the_size_in_bytes_rounds_each_row_up);
    RUN_TEST(test_the_highest_bit_is_the_dot_furthest_left);
    RUN_TEST(test_a_rectangle_inks_exactly_its_own_dots);
    RUN_TEST(test_paper_rubs_ink_out);
    RUN_TEST(test_flipping_twice_puts_everything_back);
    RUN_TEST(test_a_rectangle_hanging_off_the_picture_is_cut_to_fit);
    RUN_TEST(test_a_rectangle_too_big_for_an_int_to_add_up_is_still_cut_to_fit);
    RUN_TEST(test_a_dot_off_the_picture_reads_as_paper);
    RUN_TEST(test_a_row_turns_into_the_two_colours);
    return UNITY_END();
}
