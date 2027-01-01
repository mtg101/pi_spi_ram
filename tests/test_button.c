// Unit tests for src/button.c (telling a real press from a bouncing contact), run on the PC
// and on GitHub.

#include "button.h"
#include "unity.h"

static button_t button;

void setUp(void) {
    button = (button_t){false, 0};
}

void tearDown(void) {
}

// Looks at the button the same way several times; says how many presses that gave.
static int looks(bool held_down, int times) {
    int presses = 0;
    for (int i = 0; i < times; i++) {
        presses += button_pressed(&button, held_down) ? 1 : 0;
    }
    return presses;
}

static void test_a_press_counts_once_however_long_it_is_held(void) {
    TEST_ASSERT_EQUAL_INT(0, looks(false, 10));
    TEST_ASSERT_EQUAL_INT(0, looks(true, BUTTON_SURE - 1));   // not believed yet
    TEST_ASSERT_EQUAL_INT(1, looks(true, 1));                 // now it is
    TEST_ASSERT_EQUAL_INT(0, looks(true, 500));               // held: no more presses
    TEST_ASSERT_TRUE(button.held_down);
}

static void test_letting_go_is_not_a_press_and_the_next_press_counts(void) {
    TEST_ASSERT_EQUAL_INT(1, looks(true, 10));
    TEST_ASSERT_EQUAL_INT(0, looks(false, 10));
    TEST_ASSERT_FALSE(button.held_down);
    TEST_ASSERT_EQUAL_INT(1, looks(true, 10));
}

static void test_a_bouncing_contact_is_one_press(void) {
    // Down, with the contact flickering on the way in and on the way out.
    int presses = looks(true, 1) + looks(false, 1) + looks(true, 2) + looks(false, 1) + looks(true, 20);
    presses += looks(false, 1) + looks(true, 1) + looks(false, 2) + looks(true, 1) + looks(false, 20);
    TEST_ASSERT_EQUAL_INT(1, presses);
    TEST_ASSERT_FALSE(button.held_down);
}

static void test_a_blip_too_short_to_be_a_finger_is_ignored(void) {
    TEST_ASSERT_EQUAL_INT(0, looks(true, BUTTON_SURE - 1) + looks(false, 10));
    TEST_ASSERT_FALSE(button.held_down);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_a_press_counts_once_however_long_it_is_held);
    RUN_TEST(test_letting_go_is_not_a_press_and_the_next_press_counts);
    RUN_TEST(test_a_bouncing_contact_is_one_press);
    RUN_TEST(test_a_blip_too_short_to_be_a_finger_is_ignored);
    return UNITY_END();
}
