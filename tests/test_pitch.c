// Unit tests for src/pitch.c (notes as periods, and fine tuning), run on the PC and on GitHub.

#include "pitch.h"
#include "unity.h"

void setUp(void) {
}

void tearDown(void) {
}

static void test_the_plain_notes_run_from_856_to_113_and_an_octave_halves(void) {
    TEST_ASSERT_EQUAL_UINT16(856, pitch_period_of_note(0, 0));    // C-1
    TEST_ASSERT_EQUAL_UINT16(428, pitch_period_of_note(12, 0));   // C-2
    TEST_ASSERT_EQUAL_UINT16(339, pitch_period_of_note(16, 0));   // E-2
    TEST_ASSERT_EQUAL_UINT16(285, pitch_period_of_note(19, 0));   // G-2
    TEST_ASSERT_EQUAL_UINT16(214, pitch_period_of_note(24, 0));   // C-3
    TEST_ASSERT_EQUAL_UINT16(113, pitch_period_of_note(35, 0));   // B-3
}

static void test_fine_tuning_matches_the_amigas_own_tables_where_checked(void) {
    // Sharper is a smaller period, flatter a bigger one. These are the first entries of the
    // tables ProTracker carried for each tuning.
    TEST_ASSERT_EQUAL_UINT16(850, pitch_period_of_note(0, 1));
    TEST_ASSERT_EQUAL_UINT16(425, pitch_period_of_note(12, 1));
    TEST_ASSERT_EQUAL_UINT16(814, pitch_period_of_note(0, 7));
    TEST_ASSERT_EQUAL_UINT16(862, pitch_period_of_note(0, -1));
    TEST_ASSERT_EQUAL_UINT16(431, pitch_period_of_note(12, -1));
    TEST_ASSERT_EQUAL_UINT16(907, pitch_period_of_note(0, -8));
}

static void test_a_note_or_tuning_out_of_range_is_safe(void) {
    TEST_ASSERT_EQUAL_UINT16(856, pitch_period_of_note(-3, 0));
    TEST_ASSERT_EQUAL_UINT16(113, pitch_period_of_note(99, 0));
    TEST_ASSERT_EQUAL_UINT16(428, pitch_period_of_note(12, 40));
}

static void test_finds_which_note_a_period_is(void) {
    TEST_ASSERT_EQUAL_INT(0, pitch_note_of_period(856, 0));
    TEST_ASSERT_EQUAL_INT(12, pitch_note_of_period(428, 0));
    TEST_ASSERT_EQUAL_INT(35, pitch_note_of_period(113, 0));
    TEST_ASSERT_EQUAL_INT(12, pitch_note_of_period(425, 1));
    TEST_ASSERT_EQUAL_INT(0, pitch_note_of_period(2000, 0));   // lower than any note: the lowest
    TEST_ASSERT_EQUAL_INT(35, pitch_note_of_period(50, 0));    // higher than any: the highest
    TEST_ASSERT_EQUAL_INT(13, pitch_note_of_period(420, 0));   // between two notes: the next one up
}

static void test_tunes_a_cells_period_for_a_sample(void) {
    TEST_ASSERT_EQUAL_UINT16(428, pitch_tuned_period(428, 0));
    TEST_ASSERT_EQUAL_UINT16(425, pitch_tuned_period(428, 1));
    TEST_ASSERT_EQUAL_UINT16(431, pitch_tuned_period(428, -1));
    TEST_ASSERT_EQUAL_UINT16(0, pitch_tuned_period(0, 3));      // no note stays no note
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_the_plain_notes_run_from_856_to_113_and_an_octave_halves);
    RUN_TEST(test_fine_tuning_matches_the_amigas_own_tables_where_checked);
    RUN_TEST(test_a_note_or_tuning_out_of_range_is_safe);
    RUN_TEST(test_finds_which_note_a_period_is);
    RUN_TEST(test_tunes_a_cells_period_for_a_sample);
    return UNITY_END();
}
