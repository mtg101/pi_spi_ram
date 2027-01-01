// Unit tests for src/packed.c (unpacking the still pictures), run on the PC and on GitHub.

#include <string.h>

#include "packed.h"
#include "unity.h"

// Room to unpack into, with a guard byte either side to catch writing outside it.
#define GUARD 0xA5
static uint8_t memory[1024 + 2];
static uint8_t *const out = memory + 1;

// A whole picture's worth, for the real pictures.
static uint8_t whole[320 * 480];

void setUp(void) {
    memset(memory, GUARD, sizeof memory);
}

void tearDown(void) {
}

static void test_new_bytes_alone_come_out_as_they_went_in(void) {
    // One piece: 5 new bytes, and no copy because the packed bytes end there.
    const uint8_t packed[] = {0x50, 'h', 'e', 'l', 'l', 'o'};
    TEST_ASSERT_EQUAL_size_t(5, packed_unpack(packed, sizeof packed, out, 1024));
    TEST_ASSERT_EQUAL_MEMORY("hello", out, 5);
}

static void test_a_copy_repeats_what_came_before(void) {
    // "abcd", then copy 4 from 4 back, then the last piece: "!".
    const uint8_t packed[] = {0x40, 'a', 'b', 'c', 'd', 4, 0, 0x10, '!'};
    TEST_ASSERT_EQUAL_size_t(9, packed_unpack(packed, sizeof packed, out, 1024));
    TEST_ASSERT_EQUAL_MEMORY("abcdabcd!", out, 9);
}

static void test_a_copy_may_run_into_its_own_bytes(void) {
    // "x", then copy 10 from 1 back: eleven of the same letter. Then "ab", copy 6 from 2 back.
    const uint8_t packed[] = {0x16, 'x', 1, 0, 0x22, 'a', 'b', 2, 0, 0x00};
    TEST_ASSERT_EQUAL_size_t(19, packed_unpack(packed, sizeof packed, out, 1024));
    TEST_ASSERT_EQUAL_MEMORY("xxxxxxxxxxxabababab", out, 19);
}

static void test_long_lengths_carry_on_into_more_bytes(void) {
    // 20 new bytes (15, and 5 more), then a copy of 4 + 15 + 255 + 26 = 300 from 1 back.
    uint8_t packed[64] = {0xFF, 5};
    for (int i = 0; i < 20; i++) {
        packed[2 + i] = (uint8_t)('A' + i);
    }
    const uint8_t rest[] = {1, 0, 255, 26, 0x00};
    memcpy(packed + 22, rest, sizeof rest);
    TEST_ASSERT_EQUAL_size_t(320, packed_unpack(packed, 22 + sizeof rest, out, 1024));
    TEST_ASSERT_EQUAL_MEMORY("ABCDEFGHIJKLMNOPQRST", out, 20);
    for (int i = 20; i < 320; i++) {
        TEST_ASSERT_EQUAL_UINT8('T', out[i]);
    }
}

static void test_it_never_writes_outside_the_room(void) {
    // Unpacks to 11 bytes: fine with room for 11, refused with room for 10 or for 1.
    const uint8_t packed[] = {0x16, 'x', 1, 0, 0x00};
    TEST_ASSERT_EQUAL_size_t(11, packed_unpack(packed, sizeof packed, out, 11));
    TEST_ASSERT_EQUAL_UINT8(GUARD, out[11]);
    setUp();
    TEST_ASSERT_EQUAL_size_t(0, packed_unpack(packed, sizeof packed, out, 10));
    TEST_ASSERT_EQUAL_UINT8(GUARD, out[10]);
    setUp();
    TEST_ASSERT_EQUAL_size_t(0, packed_unpack(packed, sizeof packed, out, 0));
    TEST_ASSERT_EQUAL_UINT8(GUARD, out[0]);
    TEST_ASSERT_EQUAL_UINT8(GUARD, memory[0]);
}

static void test_nonsense_is_refused(void) {
    // A copy from before the start of what has been unpacked.
    const uint8_t too_far_back[] = {0x10, 'x', 2, 0, 0x00};
    TEST_ASSERT_EQUAL_size_t(0, packed_unpack(too_far_back, sizeof too_far_back, out, 1024));
    // A copy from no distance at all.
    const uint8_t no_distance[] = {0x10, 'x', 0, 0, 0x00};
    TEST_ASSERT_EQUAL_size_t(0, packed_unpack(no_distance, sizeof no_distance, out, 1024));
    // It says 5 new bytes follow, and only 2 do.
    const uint8_t cut_short[] = {0x50, 'h', 'e'};
    TEST_ASSERT_EQUAL_size_t(0, packed_unpack(cut_short, sizeof cut_short, out, 1024));
    // It ends half way through saying how far back.
    const uint8_t half_a_distance[] = {0x10, 'x', 1};
    TEST_ASSERT_EQUAL_size_t(0, packed_unpack(half_a_distance, sizeof half_a_distance, out, 1024));
    // It ends in the middle of a long length.
    const uint8_t half_a_length[] = {0xF0, 255};
    TEST_ASSERT_EQUAL_size_t(0, packed_unpack(half_a_length, sizeof half_a_length, out, 1024));
    // Nothing at all unpacks to nothing.
    TEST_ASSERT_EQUAL_size_t(0, packed_unpack(too_far_back, 0, out, 1024));
    TEST_ASSERT_EQUAL_UINT8(GUARD, memory[0]);
}

static void test_a_row_of_numbers_becomes_their_colours(void) {
    uint16_t colours[256];
    for (int i = 0; i < 256; i++) {
        colours[i] = (uint16_t)(i * 257);
    }
    const uint8_t numbers[5] = {0, 1, 255, 7, 1};
    uint16_t dots[6] = {0, 0, 0, 0, 0, 0x1234};
    packed_colour_row(numbers, colours, 5, dots);
    const uint16_t wanted[6] = {0, 257, 65535, 1799, 257, 0x1234};
    TEST_ASSERT_EQUAL_UINT16_ARRAY(wanted, dots, 6);
}

static void test_a_row_laid_over_leaves_the_dots_where_the_number_is_the_key(void) {
    uint16_t colours[256];
    for (int i = 0; i < 256; i++) {
        colours[i] = (uint16_t)(1000 + i);
    }
    const uint8_t numbers[5] = {7, 3, 7, 0, 9};
    uint16_t dots[6] = {1, 2, 3, 4, 5, 6};
    packed_colour_row_over(numbers, colours, 7, 5, dots);
    const uint16_t wanted[6] = {1, 1003, 3, 1000, 1009, 6};
    TEST_ASSERT_EQUAL_UINT16_ARRAY(wanted, dots, 6);
}

static void test_every_picture_in_the_build_unpacks_to_a_whole_screen(void) {
    TEST_ASSERT_TRUE(packed_pictures_count >= 1);
    for (int i = 0; i < packed_pictures_count; i++) {
        const packed_t *picture = &packed_pictures[i];
        TEST_ASSERT_EQUAL_INT_MESSAGE(320, picture->width, picture->name);
        TEST_ASSERT_EQUAL_INT_MESSAGE(480, picture->height, picture->name);
        TEST_ASSERT_TRUE_MESSAGE(picture->packed_size < sizeof whole, picture->name);
        TEST_ASSERT_EQUAL_size_t_MESSAGE(sizeof whole,
                                         packed_unpack(picture->packed, picture->packed_size, whole, sizeof whole),
                                         picture->name);
        // One byte too little room and it is refused.
        TEST_ASSERT_EQUAL_size_t_MESSAGE(0,
                                         packed_unpack(picture->packed, picture->packed_size, whole, sizeof whole - 1),
                                         picture->name);
    }
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_new_bytes_alone_come_out_as_they_went_in);
    RUN_TEST(test_a_copy_repeats_what_came_before);
    RUN_TEST(test_a_copy_may_run_into_its_own_bytes);
    RUN_TEST(test_long_lengths_carry_on_into_more_bytes);
    RUN_TEST(test_it_never_writes_outside_the_room);
    RUN_TEST(test_nonsense_is_refused);
    RUN_TEST(test_a_row_of_numbers_becomes_their_colours);
    RUN_TEST(test_a_row_laid_over_leaves_the_dots_where_the_number_is_the_key);
    RUN_TEST(test_every_picture_in_the_build_unpacks_to_a_whole_screen);
    return UNITY_END();
}
