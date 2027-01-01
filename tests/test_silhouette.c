// Unit tests for src/silhouette.c (a two-colour film packed as changes only), run on the PC
// and on GitHub. The film itself is made by tools/make_silhouette.py when the tests are built.

#include <string.h>

#include "bits.h"
#include "silhouette.h"
#include "unity.h"

static uint8_t memory[BITS_BYTES(SILHOUETTE_WIDTH, SILHOUETTE_HEIGHT)];
static uint8_t first_frame[sizeof memory];
static const bits_t picture = {memory, SILHOUETTE_WIDTH, SILHOUETTE_HEIGHT};

void setUp(void) {
    memset(memory, 0, sizeof memory);
}

void tearDown(void) {
}

static void test_a_run_unpacks_into_its_four_parts(void) {
    // x 300, y 479, 17 dots, ink.
    silhouette_run_t run = silhouette_unpack_run(300u | (479u << 9) | (17u << 18) | (1u << 27));
    TEST_ASSERT_EQUAL_INT(300, run.x);
    TEST_ASSERT_EQUAL_INT(479, run.y);
    TEST_ASSERT_EQUAL_INT(17, run.count);
    TEST_ASSERT_TRUE(run.ink);
    // A whole row of paper: 320 dots from column 0.
    run = silhouette_unpack_run(320u << 18);
    TEST_ASSERT_EQUAL_INT(0, run.x);
    TEST_ASSERT_EQUAL_INT(0, run.y);
    TEST_ASSERT_EQUAL_INT(320, run.count);
    TEST_ASSERT_FALSE(run.ink);
}

static void test_after_the_last_step_comes_step_one(void) {
    TEST_ASSERT_EQUAL_INT(2, silhouette_next(1));
    TEST_ASSERT_EQUAL_INT(SILHOUETTE_FRAMES, silhouette_next(SILHOUETTE_FRAMES - 1));
    TEST_ASSERT_EQUAL_INT(1, silhouette_next(SILHOUETTE_FRAMES));
}

static void test_every_run_of_the_film_is_on_the_screen_and_in_order(void) {
    for (int step = 0; step <= SILHOUETTE_FRAMES; step++) {
        TEST_ASSERT_TRUE(silhouette_starts[step] <= silhouette_starts[step + 1]);
        int last_y = -1, last_end = 0;
        for (uint32_t i = silhouette_starts[step]; i < silhouette_starts[step + 1]; i++) {
            silhouette_run_t run = silhouette_unpack_run(silhouette_runs[i]);
            TEST_ASSERT_TRUE(run.count >= 1);
            TEST_ASSERT_TRUE(run.x + run.count <= SILHOUETTE_WIDTH);
            TEST_ASSERT_TRUE(run.y < SILHOUETTE_HEIGHT);
            // Top row first; along a row, left to right with no overlap.
            TEST_ASSERT_TRUE(run.y > last_y || (run.y == last_y && run.x >= last_end));
            last_y = run.y;
            last_end = run.x + run.count;
        }
    }
}

static void test_the_first_step_draws_something(void) {
    silhouette_apply_step(&picture, 0);
    int ink = 0;
    for (size_t i = 0; i < sizeof memory; i++) {
        ink += memory[i] != 0;
    }
    TEST_ASSERT_TRUE(ink > 1000);
}

static void test_playing_every_step_comes_back_to_the_first_frame(void) {
    silhouette_apply_step(&picture, 0);
    memcpy(first_frame, memory, sizeof memory);
    int step = 1;
    for (int played = 0; played < SILHOUETTE_FRAMES; played++) {
        silhouette_apply_step(&picture, step);
        if (played == SILHOUETTE_FRAMES / 2) {
            // Half-way round it is a different picture.
            TEST_ASSERT_TRUE(memcmp(first_frame, memory, sizeof memory) != 0);
        }
        step = silhouette_next(step);
    }
    TEST_ASSERT_EQUAL_INT(1, step);
    TEST_ASSERT_EQUAL_MEMORY(first_frame, memory, sizeof memory);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_a_run_unpacks_into_its_four_parts);
    RUN_TEST(test_after_the_last_step_comes_step_one);
    RUN_TEST(test_every_run_of_the_film_is_on_the_screen_and_in_order);
    RUN_TEST(test_the_first_step_draws_something);
    RUN_TEST(test_playing_every_step_comes_back_to_the_first_frame);
    return UNITY_END();
}
