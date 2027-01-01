// Unit tests for src/stars.c (starfields), run on the PC and on GitHub.

#include <stdbool.h>
#include <string.h>

#include "stars.h"
#include "unity.h"

#define COUNT 200
static star_t stars[COUNT];
static stars_run_t runs[4 * COUNT], spare[4 * COUNT];
static uint16_t rows[481];

void setUp(void) {
    memset(stars, 0, sizeof stars);
    memset(runs, 0, sizeof runs);
}

void tearDown(void) {
}

static void test_the_same_state_gives_the_same_numbers_and_they_vary(void) {
    uint32_t a = 12345, b = 12345;
    uint32_t first = stars_random(&a);
    TEST_ASSERT_EQUAL_UINT32(first, stars_random(&b));
    TEST_ASSERT_EQUAL_UINT32(a, b);
    TEST_ASSERT_TRUE(stars_random(&a) != first);
    // Over a thousand goes, both halves of the range turn up about equally.
    int high = 0;
    for (int i = 0; i < 1000; i++) {
        high += stars_random(&a) >> 31;
    }
    TEST_ASSERT_INT_WITHIN(80, 500, high);
}

static void test_a_3d_field_is_scattered_through_the_whole_box(void) {
    uint32_t state = 7;
    stars_scatter_3d(stars, COUNT, &state);
    int near = 0, left = 0;
    for (int i = 0; i < COUNT; i++) {
        TEST_ASSERT_TRUE(stars[i].x >= -STARS_WIDE && stars[i].x <= STARS_WIDE);
        TEST_ASSERT_TRUE(stars[i].y >= -STARS_HIGH && stars[i].y <= STARS_HIGH);
        TEST_ASSERT_TRUE(stars[i].distance_or_layer > STARS_NEAR && stars[i].distance_or_layer <= STARS_FAR);
        near += stars[i].distance_or_layer < STARS_FAR / 2;
        left += stars[i].x < 0;
    }
    TEST_ASSERT_INT_WITHIN(40, COUNT / 2, near);
    TEST_ASSERT_INT_WITHIN(40, COUNT / 2, left);
}

static void test_a_star_straight_ahead_shows_in_the_middle_and_a_nearer_one_further_out(void) {
    stars_spot_t spot;
    const star_t ahead = {0, 0, 500};
    stars_project_3d(&ahead, 320, 480, &spot);
    TEST_ASSERT_EQUAL_INT(160, spot.x);
    TEST_ASSERT_EQUAL_INT(240, spot.y);
    TEST_ASSERT_EQUAL_UINT8(1, spot.size);

    // 100 to the right and 50 up: at distance 512 that is half as far out on the screen as
    // the focal number says (256 / 512), and at 256 all of it.
    const star_t far = {100, -50, 512}, near = {100, -50, 256};
    stars_project_3d(&far, 320, 480, &spot);
    TEST_ASSERT_EQUAL_INT(160 + 50, spot.x);
    TEST_ASSERT_EQUAL_INT(240 - 25, spot.y);
    stars_project_3d(&near, 320, 480, &spot);
    TEST_ASSERT_EQUAL_INT(160 + 100, spot.x);
    TEST_ASSERT_EQUAL_INT(240 - 50, spot.y);
}

static void test_nearer_stars_are_brighter_and_the_nearest_are_bigger(void) {
    stars_spot_t spot;
    uint8_t last = 0;
    for (int z = STARS_FAR; z > STARS_NEAR; z -= 50) {
        const star_t star = {0, 0, (int16_t)z};
        stars_project_3d(&star, 320, 480, &spot);
        TEST_ASSERT_TRUE(spot.shade >= last);
        TEST_ASSERT_TRUE(spot.shade >= 1 && spot.shade <= STARS_SHADES);
        TEST_ASSERT_EQUAL_UINT8(z < STARS_FAR / 3 ? 2 : 1, spot.size);
        last = spot.shade;
    }
    TEST_ASSERT_EQUAL_UINT8(STARS_SHADES, last);
}

static void test_a_star_off_the_screen_has_no_spot(void) {
    stars_spot_t spot;
    const star_t wide = {600, 0, 100}, high = {0, -900, 100}, behind = {0, 0, 0};
    stars_project_3d(&wide, 320, 480, &spot);
    TEST_ASSERT_EQUAL_UINT8(0, spot.size);
    stars_project_3d(&high, 320, 480, &spot);
    TEST_ASSERT_EQUAL_UINT8(0, spot.size);
    stars_project_3d(&behind, 320, 480, &spot);
    TEST_ASSERT_EQUAL_UINT8(0, spot.size);
    // A big star is off as soon as any of it would hang over the edge.
    const star_t edge = {159 * 100 / 256 + 1, 0, 100};
    stars_project_3d(&edge, 320, 480, &spot);
    TEST_ASSERT_TRUE(spot.size == 0 || spot.x + spot.size <= 320);
}

static void test_flying_brings_stars_nearer_and_starts_the_lost_ones_again_far_away(void) {
    uint32_t state = 99;
    stars[0] = (star_t){10, 10, 500};       // comes 8 nearer
    stars[1] = (star_t){10, 10, 30};        // passes the nearest allowed: starts again
    stars[2] = (star_t){600, 0, 400};       // slides off the right edge: starts again
    stars_move_3d(stars, 3, 8, 320, 480, &state);
    TEST_ASSERT_EQUAL_INT16(492, stars[0].distance_or_layer);
    TEST_ASSERT_EQUAL_INT16(10, stars[0].x);
    TEST_ASSERT_EQUAL_INT16(STARS_FAR, stars[1].distance_or_layer);
    TEST_ASSERT_EQUAL_INT16(STARS_FAR, stars[2].distance_or_layer);
    TEST_ASSERT_TRUE(stars[2].x >= -STARS_WIDE && stars[2].x <= STARS_WIDE);
}

static void test_a_field_flown_for_a_long_time_keeps_every_star_on_the_screen(void) {
    uint32_t state = 2027;
    stars_scatter_3d(stars, COUNT, &state);
    for (int frame = 0; frame < 2000; frame++) {
        stars_move_3d(stars, COUNT, 8, 320, 480, &state);
        if (frame % 100 != 99) {
            continue;
        }
        for (int i = 0; i < COUNT; i++) {
            stars_spot_t spot;
            stars_project_3d(&stars[i], 320, 480, &spot);
            TEST_ASSERT_TRUE(spot.size >= 1);
            TEST_ASSERT_TRUE(spot.x >= 0 && spot.x + spot.size <= 320);
            TEST_ASSERT_TRUE(spot.y >= 0 && spot.y + spot.size <= 480);
        }
    }
}

static void test_a_2d_field_has_three_layers_and_the_near_ones_are_big_and_bright(void) {
    uint32_t state = 5;
    stars_scatter_2d(stars, COUNT, 320, 480, &state);
    int layers[4] = {0, 0, 0, 0};
    for (int i = 0; i < COUNT; i++) {
        TEST_ASSERT_TRUE(stars[i].distance_or_layer >= 1 && stars[i].distance_or_layer <= 3);
        layers[stars[i].distance_or_layer]++;
        stars_spot_t spot;
        stars_project_2d(&stars[i], &spot);
        TEST_ASSERT_EQUAL_UINT8(stars[i].distance_or_layer == 3 ? 2 : 1, spot.size);
        TEST_ASSERT_TRUE(spot.x >= 0 && spot.x + spot.size <= 320);
        TEST_ASSERT_TRUE(spot.y >= 0 && spot.y + spot.size <= 480);
    }
    TEST_ASSERT_INT_WITHIN(1, COUNT / 3, layers[1]);
    TEST_ASSERT_INT_WITHIN(1, COUNT / 3, layers[3]);
    const star_t far = {0, 0, 1}, middle = {0, 0, 2}, near = {0, 0, 3};
    stars_spot_t a, b, c;
    stars_project_2d(&far, &a);
    stars_project_2d(&middle, &b);
    stars_project_2d(&near, &c);
    TEST_ASSERT_TRUE(a.shade < b.shade && b.shade < c.shade);
}

static void test_drifting_moves_near_layers_faster_and_comes_round_at_the_edges(void) {
    stars[0] = (star_t){100, 50, 1};
    stars[1] = (star_t){100, 50, 2};
    stars[2] = (star_t){100, 50, 3};
    stars[3] = (star_t){1, 50, 3};          // about to leave the left edge
    stars_move_2d(stars, 4, 1, 320);
    TEST_ASSERT_EQUAL_INT16(99, stars[0].x);
    TEST_ASSERT_EQUAL_INT16(98, stars[1].x);
    TEST_ASSERT_EQUAL_INT16(96, stars[2].x);
    TEST_ASSERT_EQUAL_INT16(319 - 3, stars[3].x);   // 1 - 4, round a track of 319 columns
    // A speed below zero slides them back the other way.
    stars_move_2d(stars, 4, -1, 320);
    TEST_ASSERT_EQUAL_INT16(100, stars[0].x);
    TEST_ASSERT_EQUAL_INT16(100, stars[2].x);
    TEST_ASSERT_EQUAL_INT16(1, stars[3].x);
    TEST_ASSERT_EQUAL_INT16(50, stars[3].y);
}

static void test_a_star_that_moved_is_rubbed_out_where_it_was_and_drawn_where_it_is(void) {
    const stars_spot_t was[1] = {{10, 20, 1, 3}}, now[1] = {{12, 25, 1, 4}};
    int n = stars_list_changes(was, now, 1, 320, 480, runs, spare, rows);
    TEST_ASSERT_EQUAL_INT(2, n);
    TEST_ASSERT_EQUAL_INT16(10, runs[0].x);
    TEST_ASSERT_EQUAL_INT16(20, runs[0].y);
    TEST_ASSERT_EQUAL_UINT8(1, runs[0].count);
    TEST_ASSERT_EQUAL_UINT8(0, runs[0].shade);      // rubbed out
    TEST_ASSERT_EQUAL_INT16(12, runs[1].x);
    TEST_ASSERT_EQUAL_INT16(25, runs[1].y);
    TEST_ASSERT_EQUAL_UINT8(4, runs[1].shade);      // drawn
}

static void test_a_star_that_has_not_moved_sends_nothing(void) {
    const stars_spot_t was[2] = {{10, 20, 1, 3}, {0, 0, 0, 0}}, now[2] = {{10, 20, 1, 3}, {5, 5, 0, 0}};
    TEST_ASSERT_EQUAL_INT(0, stars_list_changes(was, now, 2, 320, 480, runs, spare, rows));
    // But one that only changed brightness is drawn again.
    const stars_spot_t brighter[2] = {{10, 20, 1, 4}, {0, 0, 0, 0}};
    TEST_ASSERT_EQUAL_INT(2, stars_list_changes(was, brighter, 2, 320, 480, runs, spare, rows));
}

static void test_a_star_appearing_is_only_drawn_and_one_vanishing_only_rubbed_out(void) {
    const stars_spot_t was[2] = {{0, 0, 0, 0}, {30, 40, 1, 2}}, now[2] = {{50, 60, 1, 5}, {0, 0, 0, 0}};
    int n = stars_list_changes(was, now, 2, 320, 480, runs, spare, rows);
    TEST_ASSERT_EQUAL_INT(2, n);
    TEST_ASSERT_EQUAL_INT16(40, runs[0].y);
    TEST_ASSERT_EQUAL_UINT8(0, runs[0].shade);
    TEST_ASSERT_EQUAL_INT16(60, runs[1].y);
    TEST_ASSERT_EQUAL_UINT8(5, runs[1].shade);
}

static void test_a_big_star_is_a_run_on_each_of_its_rows_cut_off_at_the_edges(void) {
    // Two dots each way in the bottom right corner: only its top left dot is on the screen.
    const stars_spot_t was[1] = {{0, 0, 0, 0}}, now[1] = {{319, 479, 2, 7}};
    int n = stars_list_changes(was, now, 1, 320, 480, runs, spare, rows);
    TEST_ASSERT_EQUAL_INT(1, n);
    TEST_ASSERT_EQUAL_INT16(319, runs[0].x);
    TEST_ASSERT_EQUAL_UINT8(1, runs[0].count);
    // And wholly on the screen: two runs of two.
    const stars_spot_t whole[1] = {{100, 100, 2, 7}};
    n = stars_list_changes(was, whole, 1, 320, 480, runs, spare, rows);
    TEST_ASSERT_EQUAL_INT(2, n);
    TEST_ASSERT_EQUAL_INT16(100, runs[0].y);
    TEST_ASSERT_EQUAL_INT16(101, runs[1].y);
    TEST_ASSERT_EQUAL_UINT8(2, runs[0].count);
}

static void test_the_runs_come_in_order_down_the_screen_with_rubbing_out_first_in_each_row(void) {
    static stars_spot_t was[COUNT], now[COUNT];
    uint32_t state = 31;
    stars_scatter_3d(stars, COUNT, &state);
    for (int i = 0; i < COUNT; i++) {
        stars_project_3d(&stars[i], 320, 480, &was[i]);
    }
    stars_move_3d(stars, COUNT, 16, 320, 480, &state);
    for (int i = 0; i < COUNT; i++) {
        stars_project_3d(&stars[i], 320, 480, &now[i]);
    }
    int n = stars_list_changes(was, now, COUNT, 320, 480, runs, spare, rows);
    TEST_ASSERT_TRUE(n > COUNT / 2 && n <= 4 * COUNT);
    for (int i = 1; i < n; i++) {
        TEST_ASSERT_TRUE(runs[i].y >= runs[i - 1].y);
        if (runs[i].y == runs[i - 1].y) {
            // Once a row has started drawing, it doesn't go back to rubbing out.
            TEST_ASSERT_FALSE(runs[i - 1].shade != 0 && runs[i].shade == 0);
        }
        TEST_ASSERT_TRUE(runs[i].x >= 0 && runs[i].x + runs[i].count <= 320);
        TEST_ASSERT_TRUE(runs[i].y >= 0 && runs[i].y < 480);
    }
}

static void test_the_colours_go_from_black_up_to_white(void) {
    uint16_t plain[STARS_SHADES + 1], wire[STARS_SHADES + 1];
    stars_make_colours(false, plain);
    stars_make_colours(true, wire);
    TEST_ASSERT_EQUAL_HEX16(0x0000, plain[0]);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, plain[STARS_SHADES]);
    for (int shade = 1; shade <= STARS_SHADES; shade++) {
        TEST_ASSERT_TRUE((plain[shade] >> 11) > (plain[shade - 1] >> 11));      // more red each step
        TEST_ASSERT_EQUAL_HEX16((uint16_t)((plain[shade] << 8) | (plain[shade] >> 8)), wire[shade]);
    }
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_the_same_state_gives_the_same_numbers_and_they_vary);
    RUN_TEST(test_a_3d_field_is_scattered_through_the_whole_box);
    RUN_TEST(test_a_star_straight_ahead_shows_in_the_middle_and_a_nearer_one_further_out);
    RUN_TEST(test_nearer_stars_are_brighter_and_the_nearest_are_bigger);
    RUN_TEST(test_a_star_off_the_screen_has_no_spot);
    RUN_TEST(test_flying_brings_stars_nearer_and_starts_the_lost_ones_again_far_away);
    RUN_TEST(test_a_field_flown_for_a_long_time_keeps_every_star_on_the_screen);
    RUN_TEST(test_a_2d_field_has_three_layers_and_the_near_ones_are_big_and_bright);
    RUN_TEST(test_drifting_moves_near_layers_faster_and_comes_round_at_the_edges);
    RUN_TEST(test_a_star_that_moved_is_rubbed_out_where_it_was_and_drawn_where_it_is);
    RUN_TEST(test_a_star_that_has_not_moved_sends_nothing);
    RUN_TEST(test_a_star_appearing_is_only_drawn_and_one_vanishing_only_rubbed_out);
    RUN_TEST(test_a_big_star_is_a_run_on_each_of_its_rows_cut_off_at_the_edges);
    RUN_TEST(test_the_runs_come_in_order_down_the_screen_with_rubbing_out_first_in_each_row);
    RUN_TEST(test_the_colours_go_from_black_up_to_white);
    return UNITY_END();
}
