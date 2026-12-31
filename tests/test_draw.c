// Unit tests for src/draw.c, run on the PC (and on GitHub), not on the Pico.

#include <string.h>

#include "draw.h"
#include "unity.h"

// A small picture, 8 across and 6 down, with a guard row above and below it.
// If drawing ever strays outside the picture, a guard changes and the test fails.
#define ACROSS 8
#define DOWN 6
#define GUARD 0xDEAD
#define BLANK 0x0000

static uint16_t memory[ACROSS * (DOWN + 2)];
static picture_t picture;

void setUp(void) {
    for (int i = 0; i < ACROSS * (DOWN + 2); i++) {
        memory[i] = GUARD;
    }
    picture.dots = memory + ACROSS;
    picture.width = ACROSS;
    picture.height = DOWN;
    for (int i = 0; i < ACROSS * DOWN; i++) {
        picture.dots[i] = BLANK;
    }
}

void tearDown(void) {
    for (int i = 0; i < ACROSS; i++) {
        TEST_ASSERT_EQUAL_HEX16_MESSAGE(GUARD, memory[i], "drew above the picture");
        TEST_ASSERT_EQUAL_HEX16_MESSAGE(GUARD, memory[ACROSS * (DOWN + 1) + i], "drew below the picture");
    }
}

static uint16_t dot(int x, int y) {
    return picture.dots[y * ACROSS + x];
}

static int count(uint16_t colour) {
    int n = 0;
    for (int i = 0; i < ACROSS * DOWN; i++) {
        if (picture.dots[i] == colour) n++;
    }
    return n;
}

static void test_colour_packs_red_green_blue(void) {
    TEST_ASSERT_EQUAL_HEX16(0x0000, draw_colour(0, 0, 0));
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, draw_colour(255, 255, 255));
    TEST_ASSERT_EQUAL_HEX16(0xF800, draw_colour(255, 0, 0));  // red: the top 5 bits
    TEST_ASSERT_EQUAL_HEX16(0x07E0, draw_colour(0, 255, 0));  // green: the middle 6
    TEST_ASSERT_EQUAL_HEX16(0x001F, draw_colour(0, 0, 255));  // blue: the bottom 5
}

static void test_colour_drops_the_lowest_bits(void) {
    TEST_ASSERT_EQUAL_HEX16(0x0000, draw_colour(7, 3, 7));    // too dim to show
    TEST_ASSERT_EQUAL_HEX16(0x0821, draw_colour(8, 4, 8));    // the dimmest that does
}

static void test_fill_colours_every_dot(void) {
    draw_fill(&picture, 0x1234);
    TEST_ASSERT_EQUAL_INT(ACROSS * DOWN, count(0x1234));
}

static void test_rect_fills_only_its_own_dots(void) {
    draw_rect(&picture, 2, 1, 3, 2, 0xAAAA);
    TEST_ASSERT_EQUAL_INT(3 * 2, count(0xAAAA));
    TEST_ASSERT_EQUAL_HEX16(0xAAAA, dot(2, 1));  // top-left corner
    TEST_ASSERT_EQUAL_HEX16(0xAAAA, dot(4, 2));  // bottom-right corner
    TEST_ASSERT_EQUAL_HEX16(BLANK, dot(1, 1));   // just left of it
    TEST_ASSERT_EQUAL_HEX16(BLANK, dot(5, 2));   // just right of it
    TEST_ASSERT_EQUAL_HEX16(BLANK, dot(2, 0));   // just above it
    TEST_ASSERT_EQUAL_HEX16(BLANK, dot(2, 3));   // just below it
}

static void test_rect_hanging_off_each_edge_is_cut_to_fit(void) {
    draw_rect(&picture, -2, -2, 4, 4, 0x1111);                // off the top-left: 2 x 2 left
    TEST_ASSERT_EQUAL_INT(2 * 2, count(0x1111));
    draw_rect(&picture, ACROSS - 1, DOWN - 1, 5, 5, 0x2222);  // off the bottom-right: 1 dot left
    TEST_ASSERT_EQUAL_INT(1, count(0x2222));
    TEST_ASSERT_EQUAL_HEX16(0x2222, dot(ACROSS - 1, DOWN - 1));
}

static void test_rect_wholly_outside_draws_nothing(void) {
    draw_rect(&picture, ACROSS, 0, 3, 3, 0x3333);    // off to the right
    draw_rect(&picture, 0, DOWN, 3, 3, 0x3333);      // off the bottom
    draw_rect(&picture, -5, 0, 5, 3, 0x3333);        // off to the left
    draw_rect(&picture, 0, -5, 3, 5, 0x3333);        // off the top
    TEST_ASSERT_EQUAL_INT(0, count(0x3333));
}

static void test_rect_with_no_size_or_a_negative_size_draws_nothing(void) {
    draw_rect(&picture, 2, 2, 0, 3, 0x4444);
    draw_rect(&picture, 2, 2, 3, 0, 0x4444);
    draw_rect(&picture, 2, 2, -3, 3, 0x4444);
    draw_rect(&picture, 2, 2, 3, -3, 0x4444);
    TEST_ASSERT_EQUAL_INT(0, count(0x4444));
}

static void test_rect_with_enormous_numbers_is_safe(void) {
    draw_rect(&picture, 3, 3, 2147483647, 2147483647, 0x5555);  // the biggest int there is
    TEST_ASSERT_EQUAL_INT((ACROSS - 3) * (DOWN - 3), count(0x5555));
    draw_rect(&picture, -2147483647, -2147483647, 2147483647, 2147483647, 0x6666);
    TEST_ASSERT_EQUAL_INT(0, count(0x6666));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_colour_packs_red_green_blue);
    RUN_TEST(test_colour_drops_the_lowest_bits);
    RUN_TEST(test_fill_colours_every_dot);
    RUN_TEST(test_rect_fills_only_its_own_dots);
    RUN_TEST(test_rect_hanging_off_each_edge_is_cut_to_fit);
    RUN_TEST(test_rect_wholly_outside_draws_nothing);
    RUN_TEST(test_rect_with_no_size_or_a_negative_size_draws_nothing);
    RUN_TEST(test_rect_with_enormous_numbers_is_safe);
    return UNITY_END();
}
