// Unit tests for src/tunes.c (a fingerprint for a stretch of sound), run on the PC and on GitHub.

#include "tunes.h"
#include "unity.h"

void setUp(void) {
}

void tearDown(void) {
}

static void test_no_sound_leaves_the_sum_as_it_started(void) {
    TEST_ASSERT_EQUAL_HEX32(TUNES_SUM_START, tunes_sum(TUNES_SUM_START, NULL, 0));
}

static void test_the_sum_is_fnv_1a_over_low_byte_then_high_byte(void) {
    // The published FNV-1a sums of the letters "a" and "foobar", with the letters packed two
    // to a number, the first of each pair in the low byte.
    const int16_t foobar[3] = {'f' | ('o' << 8), 'o' | ('b' << 8), 'a' | ('r' << 8)};
    TEST_ASSERT_EQUAL_HEX32(0xBF9CF968u, tunes_sum(TUNES_SUM_START, foobar, 3));
}

static void test_a_sum_made_in_pieces_is_the_same_as_in_one_go(void) {
    const int16_t sound[6] = {100, -200, 32767, -32768, 0, 7};
    uint32_t whole = tunes_sum(TUNES_SUM_START, sound, 6);
    uint32_t pieces = tunes_sum(tunes_sum(TUNES_SUM_START, sound, 2), sound + 2, 4);
    TEST_ASSERT_EQUAL_HEX32(whole, pieces);
}

static void test_the_smallest_change_gives_another_sum(void) {
    int16_t sound[4] = {1000, 2000, 3000, 4000};
    uint32_t before = tunes_sum(TUNES_SUM_START, sound, 4);
    sound[2]++;
    TEST_ASSERT_TRUE(before != tunes_sum(TUNES_SUM_START, sound, 4));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_no_sound_leaves_the_sum_as_it_started);
    RUN_TEST(test_the_sum_is_fnv_1a_over_low_byte_then_high_byte);
    RUN_TEST(test_a_sum_made_in_pieces_is_the_same_as_in_one_go);
    RUN_TEST(test_the_smallest_change_gives_another_sum);
    return UNITY_END();
}
