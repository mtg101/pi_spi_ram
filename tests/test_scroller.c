// Unit tests for src/scroller.c (letters riding a wave), src/sine.c and text_letter_column, run on
// the PC and on GitHub.

#include <stdbool.h>
#include <string.h>

#include "scroller.h"
#include "sine.h"
#include "text.h"
#include "unity.h"

void setUp(void) {
}

void tearDown(void) {
}

static void test_the_sine_is_right_at_the_quarters_and_between(void) {
    TEST_ASSERT_EQUAL_INT(0, sine_at(0));
    TEST_ASSERT_EQUAL_INT(32767, sine_at(16384));      // a quarter turn: the top
    TEST_ASSERT_EQUAL_INT(0, sine_at(32768));
    TEST_ASSERT_EQUAL_INT(-32767, sine_at(49152));     // three quarters: the bottom
    TEST_ASSERT_INT_WITHIN(3, 16384, sine_at(5461));   // a twelfth of a turn: a half
    TEST_ASSERT_INT_WITHIN(3, 23170, sine_at(8192));   // an eighth: 0.7071
    TEST_ASSERT_INT_WITHIN(3, -23170, sine_at(40960));
}

static void test_the_sine_never_jumps_between_one_angle_and_the_next(void) {
    for (unsigned angle = 0; angle < 65536; angle++) {
        int step = sine_at((uint16_t)(angle + 1)) - sine_at((uint16_t)angle);
        TEST_ASSERT_TRUE(step >= -4 && step <= 4);
    }
}

static void test_a_letters_column_is_its_dots_from_the_top_down(void) {
    // The letter I: a bar across the top and the bottom, and a stem down the middle.
    TEST_ASSERT_EQUAL_HEX8(0x41, text_letter_column('I', 1));      // top and bottom dots only
    TEST_ASSERT_EQUAL_HEX8(0x7F, text_letter_column('I', 2));      // all seven
    TEST_ASSERT_EQUAL_HEX8(0x00, text_letter_column('I', 0));
    // L: the left column is full, the rest only the bottom dot.
    TEST_ASSERT_EQUAL_HEX8(0x7F, text_letter_column('L', 0));
    TEST_ASSERT_EQUAL_HEX8(0x40, text_letter_column('L', 4));
}

static void test_small_letters_are_capitals_and_gaps_and_unknown_letters_are_empty(void) {
    TEST_ASSERT_EQUAL_HEX8(text_letter_column('L', 0), text_letter_column('l', 0));
    TEST_ASSERT_EQUAL_HEX8(0, text_letter_column('L', 5));     // the gap before the next letter
    TEST_ASSERT_EQUAL_HEX8(0, text_letter_column('L', -1));
    TEST_ASSERT_EQUAL_HEX8(0, text_letter_column(' ', 2));
    TEST_ASSERT_EQUAL_HEX8(0, text_letter_column('#', 2));
}

static void test_the_message_is_laid_out_a_column_at_a_time_and_goes_round(void) {
    uint64_t masks[14];
    scroller_make_masks("IL", 0, 1, masks, 14);
    const uint64_t wanted[14] = {0x00, 0x41, 0x7F, 0x41, 0x00, 0x00,    // I and its gap
                                 0x7F, 0x40, 0x40, 0x40, 0x40, 0x00,    // L and its gap
                                 0x00, 0x41};                           // and round to the I again
    TEST_ASSERT_EQUAL_MEMORY(wanted, masks, 14 * sizeof(uint64_t));
    TEST_ASSERT_EQUAL_INT(12, scroller_message_width("IL", 1));
    TEST_ASSERT_EQUAL_INT(7, scroller_letter_height(1));
}

static void test_scrolling_starts_the_message_further_along(void) {
    uint64_t from_start[20], later[8];
    scroller_make_masks("IL", 0, 1, from_start, 20);
    scroller_make_masks("IL", 7, 1, later, 8);
    TEST_ASSERT_EQUAL_MEMORY(from_start + 7, later, 8 * sizeof(uint64_t));
    // A scroll of many times round is the same as the remainder.
    scroller_make_masks("IL", 7 + 12 * 1000, 1, later, 8);
    TEST_ASSERT_EQUAL_MEMORY(from_start + 7, later, 8 * sizeof(uint64_t));
}

static void test_a_bigger_size_makes_every_dot_that_many_across_and_down(void) {
    uint64_t masks[12];
    scroller_make_masks("I", 0, 2, masks, 12);
    // Column 1 of the I (top and bottom dots) is now columns 2 and 3, each dot two tall:
    // bits 0 and 1, and bits 12 and 13.
    TEST_ASSERT_TRUE(masks[1] == 0x0000);
    TEST_ASSERT_TRUE(masks[2] == 0x3003);
    TEST_ASSERT_TRUE(masks[3] == 0x3003);
    TEST_ASSERT_TRUE(masks[4] == 0x3FFF);
    TEST_ASSERT_TRUE(masks[5] == 0x3FFF);
    TEST_ASSERT_EQUAL_INT(14, scroller_letter_height(2));
    TEST_ASSERT_EQUAL_INT(12, scroller_message_width("I", 2));
    // The biggest size still fits in 64 bits: the bottom dot's block ends at bit 62.
    scroller_make_masks("L", 0, SCROLLER_MOST_SIZE, masks, 1);
    TEST_ASSERT_TRUE(masks[0] == 0x7FFFFFFFFFFFFFFFull);
    TEST_ASSERT_EQUAL_INT(63, scroller_letter_height(SCROLLER_MOST_SIZE));
    TEST_ASSERT_EQUAL_INT(63, scroller_letter_height(1000));     // sizes past the biggest are the biggest
}

static void test_an_empty_message_is_all_gaps(void) {
    uint64_t masks[4] = {1, 2, 3, 4};
    scroller_make_masks("", 5, 3, masks, 4);
    const uint64_t wanted[4] = {0, 0, 0, 0};
    TEST_ASSERT_EQUAL_MEMORY(wanted, masks, 4 * sizeof(uint64_t));
    TEST_ASSERT_EQUAL_INT(0, scroller_message_width("", 3));
}

static void test_with_no_wave_every_column_rests_at_the_same_height(void) {
    int16_t tops[5];
    scroller_wave_tops(100, 0, 12345, 300, tops, 5);
    const int16_t flat[5] = {100, 100, 100, 100, 100};
    TEST_ASSERT_EQUAL_INT16_ARRAY(flat, tops, 5);
    // And with a wave that doesn't change along the line, they all move together.
    scroller_wave_tops(100, 30, 16384, 0, tops, 5);
    const int16_t up[5] = {130, 130, 130, 130, 130};
    TEST_ASSERT_EQUAL_INT16_ARRAY(up, tops, 5);
}

static void test_the_wave_goes_its_amplitude_either_way_and_comes_round(void) {
    // along 16384: a quarter turn a column, so the wave is 4 columns long.
    int16_t tops[9];
    scroller_wave_tops(200, 40, 0, 16384, tops, 9);
    const int16_t wanted[9] = {200, 240, 200, 160, 200, 240, 200, 160, 200};
    TEST_ASSERT_EQUAL_INT16_ARRAY(wanted, tops, 9);
    // Turning the wave a quarter moves it one column along.
    scroller_wave_tops(200, 40, 16384, 16384, tops, 8);
    TEST_ASSERT_EQUAL_INT16_ARRAY(wanted + 1, tops, 8);
}

static void test_following_the_leader_every_column_of_a_letter_sits_at_one_height(void) {
    // Size 2: a letter and its gap are 12 columns. Scrolled 5, so column 0 is 5 columns into
    // the first letter, and new letters begin at columns 7 and 19.
    int16_t tops[24];
    scroller_wave_tops_by_letter("ABCD", 5, 2, 100, 40, 0, 700, tops, 24);
    for (int x = 1; x < 24; x++) {
        if (x == 7 || x == 19) {
            TEST_ASSERT_TRUE(tops[x] != tops[x - 1]);
        } else {
            TEST_ASSERT_EQUAL_INT16(tops[x - 1], tops[x]);
        }
    }
}

static void test_following_the_leader_a_letter_sits_where_the_wave_is_at_its_middle(void) {
    // The same wave asked for a column at a time: a letter's top is that wave's height at
    // the letter's middle column (6 columns on from where it begins, at size 2).
    int16_t letters[40], wave[40];
    scroller_wave_tops_by_letter("ABCDEF", 5, 2, 100, 40, 1234, 700, letters, 40);
    scroller_wave_tops(100, 40, 1234, 700, wave, 40);
    TEST_ASSERT_EQUAL_INT16(wave[7 + 6], letters[7]);
    TEST_ASSERT_EQUAL_INT16(wave[19 + 6], letters[19]);
    TEST_ASSERT_EQUAL_INT16(wave[1], letters[0]);       // the first letter began at column -5
}

static void test_following_the_leader_each_letter_takes_the_path_of_the_one_in_front(void) {
    // The track stands still (the turn never changes). Note the height of whichever letter
    // begins at column 50 at some moment; one letter's width of scrolling later, the next
    // letter is there, at the very same height.
    int16_t before[60], after[60];
    for (uint32_t scroll = 2; scroll < 200; scroll += 12) {
        scroller_wave_tops_by_letter("FOLLOW THE LEADER", scroll, 2, 100, 40, 0, 700, before, 60);
        scroller_wave_tops_by_letter("FOLLOW THE LEADER", scroll + 12, 2, 100, 40, 0, 700, after, 60);
        TEST_ASSERT_EQUAL_INT16_ARRAY(before, after, 60);
    }
    // And part of the way there, it is somewhere else: the letters do move along the track.
    scroller_wave_tops_by_letter("FOLLOW THE LEADER", 2, 2, 100, 40, 0, 700, before, 60);
    scroller_wave_tops_by_letter("FOLLOW THE LEADER", 8, 2, 100, 40, 0, 700, after, 60);
    TEST_ASSERT_TRUE(memcmp(before, after, sizeof before) != 0);
}

static void test_a_row_takes_ink_only_where_a_columns_slice_covers_it_and_has_a_dot(void) {
    // Four columns, letters 3 dots tall. Column 0: all ink, top at row 10. Column 1: only its
    // middle dot, top at 10. Column 2: all ink, but its top is at row 12. Column 3: no ink.
    const uint64_t masks[4] = {0x7, 0x2, 0x7, 0x0};
    const int16_t tops[4] = {10, 10, 12, 10};
    const uint16_t inks[3] = {111, 222, 333};
    uint16_t memory[6];
    for (int y = 9; y <= 15; y++) {
        for (int i = 0; i < 6; i++) {
            memory[i] = 9;
        }
        scroller_draw_row(masks, tops, 3, inks, y, 4, memory + 1);
        TEST_ASSERT_EQUAL_UINT16(9, memory[0]);     // nothing outside the dots it was given
        TEST_ASSERT_EQUAL_UINT16(9, memory[5]);
        uint16_t wanted[4] = {9, 9, 9, 9};
        if (y >= 10 && y <= 12) {
            wanted[0] = inks[y - 10];
        }
        if (y == 11) {
            wanted[1] = 222;
        }
        if (y >= 12 && y <= 14) {
            wanted[2] = inks[y - 12];
        }
        TEST_ASSERT_EQUAL_UINT16_ARRAY(wanted, memory + 1, 4);
    }
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_the_sine_is_right_at_the_quarters_and_between);
    RUN_TEST(test_the_sine_never_jumps_between_one_angle_and_the_next);
    RUN_TEST(test_a_letters_column_is_its_dots_from_the_top_down);
    RUN_TEST(test_small_letters_are_capitals_and_gaps_and_unknown_letters_are_empty);
    RUN_TEST(test_the_message_is_laid_out_a_column_at_a_time_and_goes_round);
    RUN_TEST(test_scrolling_starts_the_message_further_along);
    RUN_TEST(test_a_bigger_size_makes_every_dot_that_many_across_and_down);
    RUN_TEST(test_an_empty_message_is_all_gaps);
    RUN_TEST(test_with_no_wave_every_column_rests_at_the_same_height);
    RUN_TEST(test_the_wave_goes_its_amplitude_either_way_and_comes_round);
    RUN_TEST(test_following_the_leader_every_column_of_a_letter_sits_at_one_height);
    RUN_TEST(test_following_the_leader_a_letter_sits_where_the_wave_is_at_its_middle);
    RUN_TEST(test_following_the_leader_each_letter_takes_the_path_of_the_one_in_front);
    RUN_TEST(test_a_row_takes_ink_only_where_a_columns_slice_covers_it_and_has_a_dot);
    return UNITY_END();
}
