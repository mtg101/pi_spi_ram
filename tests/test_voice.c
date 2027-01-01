// Unit tests for src/voice.c (one sample played at one pitch), run on the PC and on GitHub.

#include <string.h>

#include "unity.h"
#include "voice.h"

// A rate at which a note of period 5 moves through its sample exactly one byte for each
// number sent out: 5 x 709,379 is the Amiga's clock, 3,546,895. It makes the sums easy to
// check by eye. (No real tune uses a period that small.)
#define EASY_PERIOD 5
#define EASY_RATE 709379

static const int8_t sound[8] = {10, 20, 30, 40, -50, -60, 70, 80};
static mod_sample_t once;      // plays through and stops
static mod_sample_t looped;    // loops over bytes 2 to 5: 30, 40, -50, -60
static voice_t voice;
static int32_t out[32];

void setUp(void) {
    memset(&once, 0, sizeof once);
    once.sound = sound;
    once.length = 8;
    once.volume = 64;
    looped = once;
    looped.loop_start = 2;
    looped.loop_length = 4;
    memset(&voice, 0, sizeof voice);
    memset(out, 0, sizeof out);
}

void tearDown(void) {
}

static void test_step_is_the_amiga_clock_over_period_over_rate(void) {
    TEST_ASSERT_EQUAL_UINT32(VOICE_ONE, voice_step(EASY_PERIOD, EASY_RATE));
    // The C in the middle (428) at 22,050 a second: 3,546,895 / 428 / 22,050 = 0.3758 of a
    // byte, which is 24,630 65,536ths.
    TEST_ASSERT_EQUAL_UINT32(24630, voice_step(428, 22050));
    // An octave up is half the period and twice the step.
    TEST_ASSERT_EQUAL_UINT32(49261, voice_step(214, 22050));
    TEST_ASSERT_EQUAL_UINT32(0, voice_step(0, 22050));
    TEST_ASSERT_EQUAL_UINT32(0, voice_step(428, 0));
}

static void test_plays_each_byte_times_the_volume_then_stops(void) {
    voice_start(&voice, &once);
    voice_pitch(&voice, EASY_PERIOD, EASY_RATE);
    voice_mix(&voice, out, 12);
    for (int i = 0; i < 8; i++) {
        TEST_ASSERT_EQUAL_INT32(sound[i] * 64, out[i]);
    }
    for (int i = 8; i < 12; i++) {
        TEST_ASSERT_EQUAL_INT32(0, out[i]);   // played out: the rest is left alone
    }
    TEST_ASSERT_NULL(voice.sample);
    voice_mix(&voice, out, 12);               // and a silent voice adds nothing
    TEST_ASSERT_EQUAL_INT32(sound[0] * 64, out[0]);
}

static void test_adds_to_what_is_there_at_its_own_volume(void) {
    out[0] = 1000;
    out[1] = -1000;
    voice_start(&voice, &once);
    voice.volume = 32;
    voice_pitch(&voice, EASY_PERIOD, EASY_RATE);
    voice_mix(&voice, out, 2);
    TEST_ASSERT_EQUAL_INT32(1000 + 10 * 32, out[0]);
    TEST_ASSERT_EQUAL_INT32(-1000 + 20 * 32, out[1]);
}

static void test_a_lower_note_holds_each_byte_longer_and_a_higher_one_skips(void) {
    // An octave down: twice the period, so every byte comes out twice.
    voice_start(&voice, &once);
    voice_pitch(&voice, 2 * EASY_PERIOD, EASY_RATE);
    voice_mix(&voice, out, 6);
    const int32_t low[6] = {640, 640, 1280, 1280, 1920, 1920};
    TEST_ASSERT_EQUAL_INT32_ARRAY(low, out, 6);

    // Far higher: a fifth of the period, so five bytes a step. Bytes 0 and 5, then the end.
    memset(out, 0, sizeof out);
    voice_start(&voice, &once);
    voice_pitch(&voice, EASY_PERIOD / 5, EASY_RATE);
    voice_mix(&voice, out, 4);
    const int32_t high[4] = {10 * 64, -60 * 64, 0, 0};
    TEST_ASSERT_EQUAL_INT32_ARRAY(high, out, 4);
}

static void test_a_loop_plays_the_whole_sound_once_then_goes_round_its_loop(void) {
    voice_start(&voice, &looped);
    voice_pitch(&voice, EASY_PERIOD, EASY_RATE);
    voice_mix(&voice, out, 18);
    const int8_t heard[18] = {10, 20, 30, 40, -50, -60, 70, 80,   // all of it, the Amiga's way
                              30, 40, -50, -60, 30, 40, -50, -60, 30, 40};
    for (int i = 0; i < 18; i++) {
        TEST_ASSERT_EQUAL_INT32(heard[i] * 64, out[i]);
    }
    TEST_ASSERT_NOT_NULL(voice.sample);
}

static void test_playing_in_pieces_gives_the_same_as_playing_in_one_go(void) {
    int32_t whole[30] = {0};
    voice_start(&voice, &looped);
    voice_pitch(&voice, 428, 22050);
    voice_mix(&voice, whole, 30);

    voice_start(&voice, &looped);
    voice_mix(&voice, out, 7);
    voice_mix(&voice, out + 7, 1);
    voice_mix(&voice, out + 8, 22);
    TEST_ASSERT_EQUAL_INT32_ARRAY(whole, out, 30);
}

static void test_a_tiny_loop_at_a_very_high_pitch_stays_inside_the_sound(void) {
    // Each step is many times round the loop: the place must still land inside it.
    looped.loop_length = 2;   // bytes 2 and 3
    voice_start(&voice, &looped);
    voice_pitch(&voice, 1, 1000);   // 3,546 bytes a step
    voice_mix(&voice, out, 32);
    for (int i = 1; i < 32; i++) {
        TEST_ASSERT_TRUE(out[i] == 30 * 64 || out[i] == 40 * 64);
    }
}

static void test_starting_nothing_is_silence_and_starting_again_goes_back_to_the_top(void) {
    voice_start(&voice, &once);
    voice_pitch(&voice, EASY_PERIOD, EASY_RATE);
    voice_mix(&voice, out, 3);
    voice_start(&voice, &once);          // the same note struck again
    voice_mix(&voice, out + 3, 1);
    TEST_ASSERT_EQUAL_INT32(10 * 64, out[3]);

    mod_sample_t empty;
    memset(&empty, 0, sizeof empty);
    voice_start(&voice, &empty);
    voice_mix(&voice, out + 4, 4);
    voice_start(&voice, NULL);
    voice_mix(&voice, out + 4, 4);
    TEST_ASSERT_EQUAL_INT32(0, out[4]);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_step_is_the_amiga_clock_over_period_over_rate);
    RUN_TEST(test_plays_each_byte_times_the_volume_then_stops);
    RUN_TEST(test_adds_to_what_is_there_at_its_own_volume);
    RUN_TEST(test_a_lower_note_holds_each_byte_longer_and_a_higher_one_skips);
    RUN_TEST(test_a_loop_plays_the_whole_sound_once_then_goes_round_its_loop);
    RUN_TEST(test_playing_in_pieces_gives_the_same_as_playing_in_one_go);
    RUN_TEST(test_a_tiny_loop_at_a_very_high_pitch_stays_inside_the_sound);
    RUN_TEST(test_starting_nothing_is_silence_and_starting_again_goes_back_to_the_top);
    return UNITY_END();
}
