// Unit tests for src/mod.c (reading a MOD tune), run on the PC and on GitHub.
//
// The tests make their own tiny MOD in memory, byte by byte, so they need no tune file.

#include <string.h>

#include "mod.h"
#include "unity.h"

// The tiny MOD: two patterns, and two samples (8 bytes and 6 bytes of sound).
#define PATTERNS_AT 1084
#define PATTERN_BYTES 1024
#define SOUNDS_AT (PATTERNS_AT + 2 * PATTERN_BYTES)
#define TUNE_BYTES (SOUNDS_AT + 8 + 6)

static uint8_t tune[TUNE_BYTES];
static mod_t mod;

// Writes one sample's heading: its name, length, tuning, volume and loop. The lengths are
// in words (pairs of bytes), as the file has them.
static void heading(int number, const char *name, int words, int tuning, int volume, int loop_start, int loop_words) {
    uint8_t *at = tune + 20 + (number - 1) * 30;
    memcpy(at, name, strlen(name));
    at[22] = (uint8_t)(words >> 8);
    at[23] = (uint8_t)words;
    at[24] = (uint8_t)tuning;
    at[25] = (uint8_t)volume;
    at[26] = (uint8_t)(loop_start >> 8);
    at[27] = (uint8_t)loop_start;
    at[28] = (uint8_t)(loop_words >> 8);
    at[29] = (uint8_t)loop_words;
}

void setUp(void) {
    memset(tune, 0, sizeof tune);
    memcpy(tune, "tiny tune", 9);
    heading(1, "first", 4, 0, 64, 1, 2);    // 8 bytes, looping over bytes 2 to 5
    heading(2, "second", 3, 15, 40, 0, 1);  // 6 bytes, tuning -1, no loop
    tune[950] = 3;                          // the song plays 3 positions...
    tune[952] = 0;
    tune[953] = 1;
    tune[954] = 0;                          // ...patterns 0, 1, 0
    memcpy(tune + 1080, "M.K.", 4);
    for (int i = 0; i < 8; i++) {
        tune[SOUNDS_AT + i] = (uint8_t)(10 + i);
    }
    for (int i = 0; i < 6; i++) {
        tune[SOUNDS_AT + 8 + i] = (uint8_t)(0xF0 + i);
    }
}

void tearDown(void) {
}

static void test_opens_a_tune_and_reads_its_name_length_and_patterns(void) {
    TEST_ASSERT_TRUE(mod_open(&mod, tune, sizeof tune));
    TEST_ASSERT_EQUAL_STRING("tiny tune", mod.name);
    TEST_ASSERT_EQUAL_INT(3, mod.positions);
    TEST_ASSERT_EQUAL_INT(2, mod.patterns);
    TEST_ASSERT_EQUAL_UINT8(1, mod.order[1]);
}

static void test_a_full_length_name_is_ended_and_odd_letters_become_spaces(void) {
    memcpy(tune, "ABCDEFGHIJKLMNOPQRST", 20);
    tune[3] = 0x07;
    TEST_ASSERT_TRUE(mod_open(&mod, tune, sizeof tune));
    TEST_ASSERT_EQUAL_STRING("ABC EFGHIJKLMNOPQRST", mod.name);
}

static void test_refuses_what_is_not_a_four_channel_mod(void) {
    TEST_ASSERT_FALSE(mod_open(&mod, tune, 1083));   // too short to hold even the headings
    TEST_ASSERT_FALSE(mod_open(&mod, NULL, sizeof tune));
    memcpy(tune + 1080, "8CHN", 4);                  // an 8-channel MOD: not read here
    TEST_ASSERT_FALSE(mod_open(&mod, tune, sizeof tune));
    memcpy(tune + 1080, "M.K.", 4);
    tune[950] = 0;                                   // a song of no positions
    TEST_ASSERT_FALSE(mod_open(&mod, tune, sizeof tune));
    tune[950] = 129;                                 // or of more than the order holds
    TEST_ASSERT_FALSE(mod_open(&mod, tune, sizeof tune));
}

static void test_counts_patterns_from_the_whole_order_not_just_the_part_played(void) {
    tune[952 + 100] = 1;   // beyond the song's 3 positions, but the file still holds it
    tune[953] = 0;
    TEST_ASSERT_TRUE(mod_open(&mod, tune, sizeof tune));
    TEST_ASSERT_EQUAL_INT(2, mod.patterns);
}

static void test_refuses_a_file_whose_patterns_are_cut_short(void) {
    TEST_ASSERT_FALSE(mod_open(&mod, tune, SOUNDS_AT - 1));
}

static void test_reads_samples_lengths_loops_volume_and_tuning(void) {
    TEST_ASSERT_TRUE(mod_open(&mod, tune, sizeof tune));

    const mod_sample_t *first = &mod.samples[0];
    TEST_ASSERT_EQUAL_STRING("first", first->name);
    TEST_ASSERT_EQUAL_UINT32(8, first->length);
    TEST_ASSERT_EQUAL_UINT32(2, first->loop_start);
    TEST_ASSERT_EQUAL_UINT32(4, first->loop_length);
    TEST_ASSERT_EQUAL_UINT8(64, first->volume);
    TEST_ASSERT_EQUAL_INT8(0, first->tuning);
    TEST_ASSERT_EQUAL_INT8(10, first->sound[0]);
    TEST_ASSERT_EQUAL_INT8(17, first->sound[7]);

    // The second sample's sound starts where the first one's ends. Its bytes are above
    // 127, so they read as negative numbers: the cone pulled in.
    const mod_sample_t *second = &mod.samples[1];
    TEST_ASSERT_EQUAL_UINT32(6, second->length);
    TEST_ASSERT_EQUAL_UINT32(0, second->loop_length);   // a loop of one word means none
    TEST_ASSERT_EQUAL_UINT8(40, second->volume);
    TEST_ASSERT_EQUAL_INT8(-1, second->tuning);
    TEST_ASSERT_EQUAL_INT8(-16, second->sound[0]);
    TEST_ASSERT_EQUAL_INT8(-11, second->sound[5]);

    TEST_ASSERT_EQUAL_UINT32(0, mod.samples[2].length);  // an empty slot
}

static void test_tuning_runs_from_minus_8_to_7_and_volume_stops_at_64(void) {
    heading(1, "first", 4, 7, 200, 0, 1);
    heading(2, "second", 3, 8, 64, 0, 1);
    TEST_ASSERT_TRUE(mod_open(&mod, tune, sizeof tune));
    TEST_ASSERT_EQUAL_INT8(7, mod.samples[0].tuning);
    TEST_ASSERT_EQUAL_UINT8(64, mod.samples[0].volume);
    TEST_ASSERT_EQUAL_INT8(-8, mod.samples[1].tuning);
}

static void test_a_loop_past_the_end_of_the_sound_is_cut_to_fit(void) {
    heading(1, "first", 4, 0, 64, 3, 4);   // from byte 6 for 8 bytes, in a sound of 8
    heading(2, "second", 3, 0, 64, 5, 2);  // starting beyond the end: no loop at all
    TEST_ASSERT_TRUE(mod_open(&mod, tune, sizeof tune));
    TEST_ASSERT_EQUAL_UINT32(6, mod.samples[0].loop_start);
    TEST_ASSERT_EQUAL_UINT32(2, mod.samples[0].loop_length);
    TEST_ASSERT_EQUAL_UINT32(0, mod.samples[1].loop_length);
}

static void test_a_sample_cut_short_by_the_end_of_the_file_is_shortened(void) {
    TEST_ASSERT_TRUE(mod_open(&mod, tune, sizeof tune - 4));
    TEST_ASSERT_EQUAL_UINT32(8, mod.samples[0].length);
    TEST_ASSERT_EQUAL_UINT32(2, mod.samples[1].length);
}

static void test_reads_a_cell_sample_period_effect_and_value(void) {
    // Pattern 1, row 2, channel 3: sample 0x1D (29), period 0x2AB, effect C, value 0x30.
    uint8_t *cell_bytes = tune + PATTERNS_AT + PATTERN_BYTES + (2 * 4 + 3) * 4;
    cell_bytes[0] = 0x12;
    cell_bytes[1] = 0xAB;
    cell_bytes[2] = 0xDC;
    cell_bytes[3] = 0x30;
    TEST_ASSERT_TRUE(mod_open(&mod, tune, sizeof tune));

    mod_cell_t cell = mod_cell_at(&mod, 1, 2, 3);
    TEST_ASSERT_EQUAL_UINT8(29, cell.sample);
    TEST_ASSERT_EQUAL_UINT16(0x2AB, cell.period);
    TEST_ASSERT_EQUAL_UINT8(0xC, cell.effect);
    TEST_ASSERT_EQUAL_UINT8(0x30, cell.effect_value);

    // Its neighbours are untouched, and empty.
    cell = mod_cell_at(&mod, 1, 2, 2);
    TEST_ASSERT_EQUAL_UINT8(0, cell.sample);
    TEST_ASSERT_EQUAL_UINT16(0, cell.period);
    cell = mod_cell_at(&mod, 0, 2, 3);
    TEST_ASSERT_EQUAL_UINT16(0, cell.period);
}

static void test_a_cell_that_is_not_there_comes_back_empty(void) {
    tune[PATTERNS_AT] = 0xFF;   // something in the very first cell, so "empty" isn't luck
    tune[SOUNDS_AT] = 0xFF;     // and in the byte after the last pattern
    TEST_ASSERT_TRUE(mod_open(&mod, tune, sizeof tune));
    const int asked[][3] = {{-1, 0, 0}, {2, 0, 0}, {0, -1, 0}, {0, 64, 0}, {0, 0, -1}, {0, 0, 4}};
    for (size_t i = 0; i < sizeof asked / sizeof asked[0]; i++) {
        mod_cell_t cell = mod_cell_at(&mod, asked[i][0], asked[i][1], asked[i][2]);
        TEST_ASSERT_EQUAL_UINT8(0, cell.sample);
        TEST_ASSERT_EQUAL_UINT16(0, cell.period);
        TEST_ASSERT_EQUAL_UINT8(0, cell.effect);
        TEST_ASSERT_EQUAL_UINT8(0, cell.effect_value);
    }
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_opens_a_tune_and_reads_its_name_length_and_patterns);
    RUN_TEST(test_a_full_length_name_is_ended_and_odd_letters_become_spaces);
    RUN_TEST(test_refuses_what_is_not_a_four_channel_mod);
    RUN_TEST(test_counts_patterns_from_the_whole_order_not_just_the_part_played);
    RUN_TEST(test_refuses_a_file_whose_patterns_are_cut_short);
    RUN_TEST(test_reads_samples_lengths_loops_volume_and_tuning);
    RUN_TEST(test_tuning_runs_from_minus_8_to_7_and_volume_stops_at_64);
    RUN_TEST(test_a_loop_past_the_end_of_the_sound_is_cut_to_fit);
    RUN_TEST(test_a_sample_cut_short_by_the_end_of_the_file_is_shortened);
    RUN_TEST(test_reads_a_cell_sample_period_effect_and_value);
    RUN_TEST(test_a_cell_that_is_not_there_comes_back_empty);
    return UNITY_END();
}
