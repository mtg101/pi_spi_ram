// Unit tests for src/sprites.c (sprites and their paths), run on the PC and on GitHub.

#include <stdbool.h>
#include <string.h>

#include "packed.h"
#include "sprites.h"
#include "unity.h"

// A sheet of two frames, each 2 x 2. Frame 0 is numbers 1 2 / 0 3; frame 1 is 4 0 / 5 6.
static const uint8_t numbers[8] = {
    1, 2, 4, 0,
    0, 3, 5, 6,
};
static uint16_t colours[256];
static const sprites_sheet_t sheet = {numbers, colours, 2, 2};

// A row of 6 dots, all 9999 to begin with, with a guard either side.
static uint16_t memory[8];
static uint16_t *const dots = memory + 1;

void setUp(void) {
    for (int i = 0; i < 256; i++) {
        colours[i] = (uint16_t)(100 + i);
    }
    for (int i = 0; i < 8; i++) {
        memory[i] = 9999;
    }
}

void tearDown(void) {
}

static void test_a_sprite_row_goes_over_the_dots_where_it_crosses_them(void) {
    // The sprite at (12, 5); the dots are row 5, columns 10 to 15.
    sprites_row(&sheet, 0, 12, 5, 5, 10, 6, dots);
    const uint16_t wanted[8] = {9999, 9999, 9999, 101, 102, 9999, 9999, 9999};
    TEST_ASSERT_EQUAL_UINT16_ARRAY(wanted, memory, 8);
}

static void test_number_0_is_see_through(void) {
    // The sprite's second row is 0 3: the 0 leaves what was there.
    sprites_row(&sheet, 0, 12, 5, 6, 10, 6, dots);
    const uint16_t wanted[8] = {9999, 9999, 9999, 9999, 103, 9999, 9999, 9999};
    TEST_ASSERT_EQUAL_UINT16_ARRAY(wanted, memory, 8);
}

static void test_each_frame_has_its_own_dots(void) {
    sprites_row(&sheet, 1, 10, 0, 1, 10, 6, dots);
    const uint16_t wanted[8] = {9999, 105, 106, 9999, 9999, 9999, 9999, 9999};
    TEST_ASSERT_EQUAL_UINT16_ARRAY(wanted, memory, 8);
}

static void test_a_sprite_hanging_off_either_end_of_the_dots_is_cut_there(void) {
    sprites_row(&sheet, 0, 9, 0, 0, 10, 6, dots);       // half off the left: only its 2 shows
    sprites_row(&sheet, 0, 15, 0, 0, 10, 6, dots);      // half off the right: only its 1 shows
    const uint16_t wanted[8] = {9999, 102, 9999, 9999, 9999, 9999, 101, 9999};
    TEST_ASSERT_EQUAL_UINT16_ARRAY(wanted, memory, 8);
}

static void test_a_sprite_that_misses_the_row_or_a_frame_that_isnt_there_changes_nothing(void) {
    sprites_row(&sheet, 0, 12, 5, 4, 10, 6, dots);      // the row above the sprite
    sprites_row(&sheet, 0, 12, 5, 7, 10, 6, dots);      // the row below it
    sprites_row(&sheet, 0, 30, 5, 5, 10, 6, dots);      // far off to the right
    sprites_row(&sheet, 0, -30, 5, 5, 10, 6, dots);     // far off to the left
    sprites_row(&sheet, 2, 12, 5, 5, 10, 6, dots);      // no such frame
    sprites_row(&sheet, -1, 12, 5, 5, 10, 6, dots);
    for (int i = 0; i < 8; i++) {
        TEST_ASSERT_EQUAL_UINT16(9999, memory[i]);
    }
}

static void test_the_sine_is_right_at_the_quarters_and_between(void) {
    TEST_ASSERT_EQUAL_INT(0, sprites_sine(0));
    TEST_ASSERT_EQUAL_INT(32767, sprites_sine(16384));      // a quarter turn: the top
    TEST_ASSERT_EQUAL_INT(0, sprites_sine(32768));
    TEST_ASSERT_EQUAL_INT(-32767, sprites_sine(49152));     // three quarters: the bottom
    TEST_ASSERT_INT_WITHIN(3, 16384, sprites_sine(5461));   // a twelfth of a turn: a half
    TEST_ASSERT_INT_WITHIN(3, 23170, sprites_sine(8192));   // an eighth: 0.7071
    TEST_ASSERT_INT_WITHIN(3, -23170, sprites_sine(40960));
}

static void test_the_sine_never_jumps_between_one_angle_and_the_next(void) {
    for (unsigned angle = 0; angle < 65536; angle++) {
        int step = sprites_sine((uint16_t)(angle + 1)) - sprites_sine((uint16_t)angle);
        TEST_ASSERT_TRUE(step >= -4 && step <= 4);
    }
}

static void test_the_leader_and_the_ring_keep_every_sprite_wholly_on_the_stage(void) {
    for (int path = SPRITES_LEADER; path <= SPRITES_RING; path++) {
        for (uint32_t time = 0; time < 3000; time++) {
            for (int index = 0; index < 12; index++) {
                int x, y;
                sprites_place(path, index, 12, time, 320, 480, 32, &x, &y);
                TEST_ASSERT_TRUE(x >= 0 && x <= 320 - 32);
                TEST_ASSERT_TRUE(y >= 0 && y <= 480 - 32);
            }
        }
    }
}

static void test_the_snake_walks_off_one_edge_and_on_at_the_other_and_stays_between_top_and_bottom(void) {
    bool off_left = false, off_right = false;
    for (uint32_t time = 0; time < 3000; time++) {
        for (int index = 0; index < 10; index++) {
            int x, y;
            sprites_place(SPRITES_SNAKE, index, 10, time, 320, 480, 32, &x, &y);
            TEST_ASSERT_TRUE(x >= -32 && x < 320);
            TEST_ASSERT_TRUE(y >= 0 && y <= 480 - 32);
            off_left |= x < 0;
            off_right |= x > 320 - 32;
        }
    }
    TEST_ASSERT_TRUE(off_left);
    TEST_ASSERT_TRUE(off_right);
}

static void test_each_follower_is_where_the_leader_was_a_few_frames_ago(void) {
    for (uint32_t time = 100; time < 400; time += 37) {
        for (int index = 1; index < 12; index++) {
            int x, y, leader_x, leader_y;
            sprites_place(SPRITES_LEADER, index, 12, time, 320, 480, 32, &x, &y);
            sprites_place(SPRITES_LEADER, 0, 12, time - (uint32_t)index * SPRITES_LEADER_GAP, 320, 480, 32,
                          &leader_x, &leader_y);
            TEST_ASSERT_EQUAL_INT(leader_x, x);
            TEST_ASSERT_EQUAL_INT(leader_y, y);
        }
    }
}

static void test_no_sprite_moves_more_than_a_few_dots_in_a_frame(void) {
    // A slow sprite means a small rectangle to send. (The snake's step from one edge to the
    // other is left out: that is a jump on purpose.)
    for (int path = 0; path < SPRITES_PATHS; path++) {
        for (uint32_t time = 0; time < 2000; time++) {
            int x0, y0, x1, y1;
            sprites_place(path, 3, 12, time, 320, 480, 32, &x0, &y0);
            sprites_place(path, 3, 12, time + 1, 320, 480, 32, &x1, &y1);
            if (path == SPRITES_SNAKE && x1 < x0) {
                continue;
            }
            TEST_ASSERT_INT_WITHIN(8, x0, x1);
            TEST_ASSERT_INT_WITHIN(8, y0, y1);
        }
    }
}

static void test_every_sheet_in_the_build_unpacks_to_whole_square_frames(void) {
    static uint8_t room[16 * 32 * 32];      // as much as the scene's room has for a sheet
    TEST_ASSERT_TRUE(packed_sprites_count >= 1);
    for (int i = 0; i < packed_sprites_count; i++) {
        const packed_t *packed = &packed_sprites[i];
        size_t size = (size_t)packed->width * (size_t)packed->height;
        TEST_ASSERT_TRUE_MESSAGE(packed->height > 0 && packed->width % packed->height == 0, packed->name);
        TEST_ASSERT_TRUE_MESSAGE(size <= sizeof room, packed->name);
        TEST_ASSERT_EQUAL_size_t_MESSAGE(size, packed_unpack(packed->packed, packed->packed_size, room, sizeof room),
                                         packed->name);
    }
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_a_sprite_row_goes_over_the_dots_where_it_crosses_them);
    RUN_TEST(test_number_0_is_see_through);
    RUN_TEST(test_each_frame_has_its_own_dots);
    RUN_TEST(test_a_sprite_hanging_off_either_end_of_the_dots_is_cut_there);
    RUN_TEST(test_a_sprite_that_misses_the_row_or_a_frame_that_isnt_there_changes_nothing);
    RUN_TEST(test_the_sine_is_right_at_the_quarters_and_between);
    RUN_TEST(test_the_sine_never_jumps_between_one_angle_and_the_next);
    RUN_TEST(test_the_leader_and_the_ring_keep_every_sprite_wholly_on_the_stage);
    RUN_TEST(test_the_snake_walks_off_one_edge_and_on_at_the_other_and_stays_between_top_and_bottom);
    RUN_TEST(test_each_follower_is_where_the_leader_was_a_few_frames_ago);
    RUN_TEST(test_no_sprite_moves_more_than_a_few_dots_in_a_frame);
    RUN_TEST(test_every_sheet_in_the_build_unpacks_to_whole_square_frames);
    return UNITY_END();
}
