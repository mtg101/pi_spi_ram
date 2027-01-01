// Unit tests for src/cues.c (what the tune's marks mean), run on the PC and on GitHub.

#include "cues.h"
#include "unity.h"

void setUp(void) {
}

void tearDown(void) {
}

static void test_the_bottom_half_of_the_values_are_cues_and_the_top_half_pokes(void) {
    TEST_ASSERT_FALSE(cues_is_poke(0x00));
    TEST_ASSERT_FALSE(cues_is_poke(0x7F));
    TEST_ASSERT_TRUE(cues_is_poke(0x80));
    TEST_ASSERT_TRUE(cues_is_poke(0xFF));
}

static void test_a_poke_carries_a_number_from_0_to_127(void) {
    TEST_ASSERT_EQUAL_UINT8(0, cues_poke_number(0x80));
    TEST_ASSERT_EQUAL_UINT8(1, cues_poke_number(0x81));
    TEST_ASSERT_EQUAL_UINT8(127, cues_poke_number(0xFF));
}

static void test_a_cue_is_found_by_its_number_in_the_table(void) {
    TEST_ASSERT_EQUAL_PTR(&cues[0], cues_cue_of_mark(0));
    TEST_ASSERT_EQUAL_PTR(&cues[cues_count - 1], cues_cue_of_mark((uint8_t)(cues_count - 1)));
}

static void test_a_poke_or_a_number_past_the_tables_end_finds_no_cue(void) {
    TEST_ASSERT_NULL(cues_cue_of_mark(0x80));
    TEST_ASSERT_NULL(cues_cue_of_mark(0xFF));
    if (cues_count < CUES_MOST) {
        TEST_ASSERT_NULL(cues_cue_of_mark((uint8_t)cues_count));
        TEST_ASSERT_NULL(cues_cue_of_mark(0x7F));
    }
}

static void test_the_table_fits_and_every_line_names_a_real_scene(void) {
    TEST_ASSERT_TRUE(cues_count >= 1);
    TEST_ASSERT_TRUE(cues_count <= CUES_MOST);
    for (int i = 0; i < cues_count; i++) {
        TEST_ASSERT_TRUE_MESSAGE(cues[i].scene < SCENE_COUNT, "a cue names a scene that isn't there");
    }
}

static void test_the_logos_cues_ask_for_pictures_0_to_3(void) {
    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_EQUAL_UINT8(SCENE_LOGOS, cues[5 + i].scene);
        TEST_ASSERT_EQUAL_UINT8(i, cues[5 + i].setup);
    }
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_the_bottom_half_of_the_values_are_cues_and_the_top_half_pokes);
    RUN_TEST(test_a_poke_carries_a_number_from_0_to_127);
    RUN_TEST(test_a_cue_is_found_by_its_number_in_the_table);
    RUN_TEST(test_a_poke_or_a_number_past_the_tables_end_finds_no_cue);
    RUN_TEST(test_the_table_fits_and_every_line_names_a_real_scene);
    RUN_TEST(test_the_logos_cues_ask_for_pictures_0_to_3);
    return UNITY_END();
}
