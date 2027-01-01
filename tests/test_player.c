// Unit tests for src/player.c (stepping down a tune's rows in time), run on the PC and on
// GitHub. They make their own tiny MOD in memory.

#include <string.h>

#include "player.h"
#include "unity.h"

// The tiny MOD: two patterns and two samples. Each sample is 4 bytes, all the same value,
// and loops for ever, so a channel playing one gives a steady number that is easy to check.
// A channel plays three quarters on its own side and one quarter on the far side, and the
// player doubles everything to fill 16 bits: so byte x volume x 3/2 on its own side (NEAR)
// and byte x volume x 1/2 on the other (FAR).
#define PATTERNS_AT 1084
#define PATTERN_BYTES 1024
#define SOUNDS_AT (PATTERNS_AT + 2 * PATTERN_BYTES)
#define TUNE_BYTES (SOUNDS_AT + 4 + 4)

#define RATE 22050
#define TICK 441             // numbers in a tick at tempo 125: 22,050 x 5 / 250
#define ROW (6 * TICK)       // and in a row at speed 6

#define NEAR(byte, volume) ((byte) * (volume) * 3 / 2)
#define FAR(byte, volume) ((byte) * (volume) / 2)
#define LOUD NEAR(100, 64)   // sample 1 (bytes of 100) at its own volume, 64, on its own side
#define SOFT NEAR(50, 32)    // sample 2 (bytes of 50) at its own volume, 32, on its own side
#define LOUD_FAR FAR(100, 64)
#define SOFT_FAR FAR(50, 32)

static uint8_t tune[TUNE_BYTES];
static mod_t mod;
static player_t player;
static int16_t out[2 * 70 * ROW];   // room for a whole 64-row pattern and a bit

static void heading(int number, int volume) {
    uint8_t *at = tune + 20 + (number - 1) * 30;
    at[23] = 2;        // 2 words: 4 bytes long
    at[25] = (uint8_t)volume;
    at[27] = 0;        // loop from the start...
    at[29] = 2;        // ...for 2 words: all of it
}

// Writes one cell of the tune.
static void cell(int pattern, int row, int channel, int sample, int period, int effect, int value) {
    uint8_t *at = tune + PATTERNS_AT + pattern * PATTERN_BYTES + (row * 4 + channel) * 4;
    at[0] = (uint8_t)((sample & 0xF0) | (period >> 8));
    at[1] = (uint8_t)period;
    at[2] = (uint8_t)(((sample & 0x0F) << 4) | effect);
    at[3] = (uint8_t)value;
}

// Opens the tune as it now stands and gets ready to play it.
static void begin(void) {
    TEST_ASSERT_TRUE(mod_open(&mod, tune, sizeof tune));
    player_start(&player, &mod, RATE);
}

static int16_t left_at(int number) {
    return out[2 * number];
}

static int16_t right_at(int number) {
    return out[2 * number + 1];
}

void setUp(void) {
    memset(tune, 0, sizeof tune);
    heading(1, 64);
    heading(2, 32);
    tune[950] = 2;   // the song: pattern 0, then pattern 1
    tune[952] = 0;
    tune[953] = 1;
    memcpy(tune + 1080, "M.K.", 4);
    memset(tune + SOUNDS_AT, 100, 4);
    memset(tune + SOUNDS_AT + 4, 50, 4);
    memset(out, 0, sizeof out);
}

void tearDown(void) {
}

static void test_a_note_starts_on_its_row_and_a_row_is_six_ticks_of_441_numbers(void) {
    cell(0, 1, 0, 1, 428, 0, 0);
    begin();
    player_mix(&player, out, 2 * ROW);
    TEST_ASSERT_EQUAL_INT16(0, left_at(0));
    TEST_ASSERT_EQUAL_INT16(0, left_at(ROW - 1));   // row 0 is silent to its last number
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(ROW));    // row 1 starts exactly here
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(2 * ROW - 1));
    TEST_ASSERT_EQUAL_INT(1, player.row);
}

static void test_channels_1_and_4_are_mostly_left_and_2_and_3_mostly_right(void) {
    cell(0, 0, 0, 1, 428, 0, 0);     // channel 1 (left), loud
    cell(0, 1, 1, 2, 428, 0, 0);     // channel 2 (right), soft
    cell(0, 2, 2, 1, 428, 0xC, 0);   // channel 3 (right), loud, but silent...
    cell(0, 3, 2, 0, 0, 0xC, 64);    // ...until here
    cell(0, 4, 3, 2, 428, 0, 0);     // channel 4 (left), soft
    begin();
    player_mix(&player, out, 5 * ROW);
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(0));
    TEST_ASSERT_EQUAL_INT16(LOUD_FAR, right_at(0));   // a quarter of it reaches the far side
    TEST_ASSERT_EQUAL_INT16(LOUD + SOFT_FAR, left_at(ROW));
    TEST_ASSERT_EQUAL_INT16(SOFT + LOUD_FAR, right_at(ROW));
    TEST_ASSERT_EQUAL_INT16(SOFT + LOUD_FAR, right_at(2 * ROW));
    TEST_ASSERT_EQUAL_INT16(SOFT + LOUD + LOUD_FAR, right_at(3 * ROW));
    TEST_ASSERT_EQUAL_INT16(LOUD + SOFT_FAR + LOUD_FAR, left_at(4 * ROW - 1));
    TEST_ASSERT_EQUAL_INT16(LOUD + SOFT + SOFT_FAR + LOUD_FAR, left_at(4 * ROW));
    TEST_ASSERT_EQUAL_INT16(SOFT + LOUD + LOUD_FAR + SOFT_FAR, right_at(4 * ROW));
}

static void test_effect_c_sets_the_volume_and_stops_at_64(void) {
    cell(0, 0, 0, 1, 428, 0xC, 16);
    cell(0, 1, 0, 0, 0, 0xC, 0);
    cell(0, 2, 0, 0, 0, 0xC, 200);
    begin();
    player_mix(&player, out, 3 * ROW);
    TEST_ASSERT_EQUAL_INT16(NEAR(100, 16), left_at(0));
    TEST_ASSERT_EQUAL_INT16(0, left_at(ROW));
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(2 * ROW));
}

static void test_a_sample_number_alone_brings_back_its_volume_and_a_note_alone_keeps_the_sample(void) {
    cell(0, 0, 0, 2, 428, 0xC, 5);
    cell(0, 1, 0, 2, 0, 0, 0);     // the sample named again, no note: its own volume again
    cell(0, 2, 0, 0, 0, 0xC, 5);
    cell(0, 3, 0, 0, 214, 0, 0);   // a note with no sample named: the same sample, volume kept
    begin();
    player_mix(&player, out, 4 * ROW);
    TEST_ASSERT_EQUAL_INT16(NEAR(50, 5), left_at(0));
    TEST_ASSERT_EQUAL_INT16(SOFT, left_at(ROW));
    TEST_ASSERT_EQUAL_INT16(NEAR(50, 5), left_at(3 * ROW));
    TEST_ASSERT_EQUAL_UINT16(214, player.period[0]);
}

static void test_a_note_before_any_sample_is_named_is_silence(void) {
    cell(0, 0, 0, 0, 428, 0, 0);
    begin();
    player_mix(&player, out, ROW);
    TEST_ASSERT_EQUAL_INT16(0, left_at(0));
    TEST_ASSERT_EQUAL_INT16(0, left_at(ROW - 1));
}

static void test_effect_f_sets_the_speed_below_32_and_the_tempo_from_32_up(void) {
    cell(0, 0, 0, 0, 0, 0xF, 3);     // 3 ticks a row, from this row on
    cell(0, 1, 0, 1, 428, 0xF, 250); // tempo 250: ticks half as long (220 numbers)
    cell(0, 2, 0, 0, 0, 0xC, 0);
    cell(0, 2, 1, 0, 0, 0xF, 0);     // F00: left alone
    cell(0, 3, 0, 0, 0, 0xC, 64);
    begin();
    player_mix(&player, out, 3 * TICK + 6 * 220 + 1);
    TEST_ASSERT_EQUAL_INT16(0, left_at(3 * TICK - 1));
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(3 * TICK));               // row 1, after 3 long ticks
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(3 * TICK + 3 * 220 - 1));
    TEST_ASSERT_EQUAL_INT16(0, left_at(3 * TICK + 3 * 220));        // row 2, after 3 short ones
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(3 * TICK + 6 * 220));     // row 3
    TEST_ASSERT_EQUAL_INT(3, player.speed);
    TEST_ASSERT_EQUAL_INT(250, player.tempo);
}

static void test_the_song_follows_its_order_and_goes_round_again_at_the_end(void) {
    cell(0, 0, 0, 0, 0, 0xF, 1);     // one tick a row, to get through the patterns quickly
    cell(1, 0, 0, 1, 428, 0, 0);     // pattern 1 starts a note...
    cell(0, 0, 0, 0, 0, 0xF, 1);
    cell(0, 1, 0, 0, 0, 0xC, 0);     // ...which pattern 0, second time round, stops
    begin();
    player_mix(&player, out, 64 * TICK + 1);
    TEST_ASSERT_EQUAL_INT16(0, left_at(64 * TICK - 1));
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(64 * TICK));   // pattern 1, row 0
    TEST_ASSERT_EQUAL_INT(1, player.position);
    TEST_ASSERT_EQUAL_INT(0, player.rounds);

    // One number of pattern 1 has been played. Pattern 0 comes round 64 ticks after pattern 1
    // began: one number short of 64 ticks from here.
    player_mix(&player, out, 65 * TICK);
    TEST_ASSERT_EQUAL_INT(0, player.position);
    TEST_ASSERT_EQUAL_INT(1, player.rounds);
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(64 * TICK - 1));   // still sounding on pattern 0, row 0
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(65 * TICK - 2));
    TEST_ASSERT_EQUAL_INT16(0, left_at(65 * TICK - 1));      // and stopped on row 1
}

static void test_playing_in_odd_pieces_gives_the_same_as_playing_in_one_go(void) {
    static int16_t whole[2 * 3 * ROW];
    cell(0, 0, 0, 1, 428, 0, 0);
    cell(0, 1, 1, 2, 300, 0xF, 4);
    cell(0, 2, 3, 1, 214, 0xC, 20);
    begin();
    player_mix(&player, whole, 3 * ROW);

    begin();
    int done = 0;
    const int pieces[] = {1, 63, 64, 65, 440, 441, 1000, 7};
    for (int i = 0; done < 3 * ROW; i++) {
        int piece = pieces[i % 8];
        if (piece > 3 * ROW - done) {
            piece = 3 * ROW - done;
        }
        player_mix(&player, out + 2 * done, piece);
        done += piece;
    }
    TEST_ASSERT_EQUAL_INT16_ARRAY(whole, out, 2 * 3 * ROW);
}

// Plays on to just inside a tick of a row (both counted from 0, from the start of the tune
// at the starting speed of 6), from wherever the playing has got to.
static int played;
static void play_to(int row, int tick) {
    int target = row * ROW + tick * TICK + 1;
    player_mix(&player, out, target - played);
    played = target;
}

static void test_effect_1_slides_the_pitch_up_and_2_down_on_every_tick_but_the_first(void) {
    cell(0, 0, 0, 1, 428, 0x1, 10);
    cell(0, 1, 0, 0, 0, 0x2, 3);
    begin();
    played = 0;
    play_to(0, 0);
    TEST_ASSERT_EQUAL_UINT16(428, player.period[0]);   // not on the first tick
    play_to(0, 1);
    TEST_ASSERT_EQUAL_UINT16(418, player.period[0]);
    TEST_ASSERT_EQUAL_UINT32(voice_step(418, RATE), player.voices[0].step);
    play_to(0, 5);
    TEST_ASSERT_EQUAL_UINT16(378, player.period[0]);   // five steps of ten
    play_to(1, 5);
    TEST_ASSERT_EQUAL_UINT16(393, player.period[0]);   // and back down five steps of three
    play_to(2, 5);
    TEST_ASSERT_EQUAL_UINT16(393, player.period[0]);   // no effect on row 2: it stays
}

static void test_slides_stop_at_the_highest_and_lowest_notes(void) {
    cell(0, 0, 0, 1, 127, 0x1, 255);
    cell(0, 1, 0, 0, 0, 0x2, 255);
    cell(0, 2, 0, 0, 0, 0x2, 255);
    cell(0, 3, 0, 0, 0, 0x2, 255);
    begin();
    played = 0;
    play_to(0, 5);
    TEST_ASSERT_EQUAL_UINT16(113, player.period[0]);
    play_to(3, 5);
    TEST_ASSERT_EQUAL_UINT16(856, player.period[0]);
}

static void test_effect_0_is_an_arpeggio_three_notes_in_turn(void) {
    cell(0, 0, 0, 1, 428, 0x0, 0x47);   // C, then E (4 semitones up), then G (7 up)
    begin();
    played = 0;
    const uint16_t heard[6] = {428, 339, 285, 428, 339, 285};
    for (int tick = 0; tick < 6; tick++) {
        play_to(0, tick);
        TEST_ASSERT_EQUAL_UINT32(voice_step(heard[tick], RATE), player.voices[0].step);
    }
    // The channel's own note was never changed, and the next row is back on it.
    play_to(1, 2);
    TEST_ASSERT_EQUAL_UINT16(428, player.period[0]);
    TEST_ASSERT_EQUAL_UINT32(voice_step(428, RATE), player.voices[0].step);
}

static void test_a_tuned_sample_plays_its_notes_and_arpeggios_at_its_own_periods(void) {
    tune[20 + 24] = 1;                  // sample 1: tuning 1, a touch sharp
    cell(0, 0, 0, 1, 428, 0x0, 0x0C);   // C, with the C an octave up on every third tick
    begin();
    played = 0;
    play_to(0, 0);
    TEST_ASSERT_EQUAL_UINT16(425, player.period[0]);
    play_to(0, 2);
    TEST_ASSERT_EQUAL_UINT32(voice_step(212, RATE), player.voices[0].step);   // 214, tuned
}

static void test_effect_d_breaks_to_a_row_of_the_next_position(void) {
    cell(0, 2, 0, 0, 0, 0xD, 0x12);   // D12: row twelve, not row 0x12
    cell(1, 12, 0, 1, 428, 0, 0);
    begin();
    player_mix(&player, out, 3 * ROW + 1);
    TEST_ASSERT_EQUAL_INT(1, player.position);
    TEST_ASSERT_EQUAL_INT(12, player.row);
    TEST_ASSERT_EQUAL_INT16(0, left_at(3 * ROW - 1));
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(3 * ROW));
    TEST_ASSERT_EQUAL_INT(0, player.rounds);
}

static void test_a_break_from_the_last_position_goes_round_to_the_first(void) {
    tune[952] = 1;                    // the song: pattern 1, then pattern 0
    tune[953] = 0;
    cell(1, 0, 0, 0, 0, 0xD, 0x00);
    cell(0, 0, 0, 0, 0, 0xD, 0x99);   // a row that isn't there: row 0
    begin();
    player_mix(&player, out, 2 * ROW + 1);
    TEST_ASSERT_EQUAL_INT(0, player.position);
    TEST_ASSERT_EQUAL_INT(0, player.row);
    TEST_ASSERT_EQUAL_INT(1, player.rounds);
}

static void test_effect_b_jumps_to_a_position_and_a_jump_back_counts_as_a_round(void) {
    cell(0, 1, 0, 0, 0, 0xB, 1);      // from position 0, on to position 1
    cell(1, 0, 0, 1, 428, 0, 0);
    cell(1, 1, 3, 0, 0, 0xB, 1);      // from position 1, back to its own start...
    cell(1, 1, 0, 0, 0, 0xD, 0x05);   // ...at row 5 (a jump and a break on one row)
    begin();
    player_mix(&player, out, 2 * ROW + 1);
    TEST_ASSERT_EQUAL_INT(1, player.position);
    TEST_ASSERT_EQUAL_INT(0, player.row);
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(2 * ROW));
    TEST_ASSERT_EQUAL_INT(0, player.rounds);

    player_mix(&player, out, 2 * ROW);
    TEST_ASSERT_EQUAL_INT(1, player.position);
    TEST_ASSERT_EQUAL_INT(5, player.row);
    TEST_ASSERT_EQUAL_INT(1, player.rounds);
}

static void test_a_jump_past_the_end_of_the_song_goes_to_its_start(void) {
    cell(0, 0, 0, 0, 0, 0xB, 100);
    begin();
    player_mix(&player, out, ROW + 1);
    TEST_ASSERT_EQUAL_INT(0, player.position);
    TEST_ASSERT_EQUAL_INT(1, player.rounds);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_a_note_starts_on_its_row_and_a_row_is_six_ticks_of_441_numbers);
    RUN_TEST(test_channels_1_and_4_are_mostly_left_and_2_and_3_mostly_right);
    RUN_TEST(test_effect_c_sets_the_volume_and_stops_at_64);
    RUN_TEST(test_a_sample_number_alone_brings_back_its_volume_and_a_note_alone_keeps_the_sample);
    RUN_TEST(test_a_note_before_any_sample_is_named_is_silence);
    RUN_TEST(test_effect_f_sets_the_speed_below_32_and_the_tempo_from_32_up);
    RUN_TEST(test_the_song_follows_its_order_and_goes_round_again_at_the_end);
    RUN_TEST(test_playing_in_odd_pieces_gives_the_same_as_playing_in_one_go);
    RUN_TEST(test_effect_1_slides_the_pitch_up_and_2_down_on_every_tick_but_the_first);
    RUN_TEST(test_slides_stop_at_the_highest_and_lowest_notes);
    RUN_TEST(test_effect_0_is_an_arpeggio_three_notes_in_turn);
    RUN_TEST(test_a_tuned_sample_plays_its_notes_and_arpeggios_at_its_own_periods);
    RUN_TEST(test_effect_d_breaks_to_a_row_of_the_next_position);
    RUN_TEST(test_a_break_from_the_last_position_goes_round_to_the_first);
    RUN_TEST(test_effect_b_jumps_to_a_position_and_a_jump_back_counts_as_a_round);
    RUN_TEST(test_a_jump_past_the_end_of_the_song_goes_to_its_start);
    return UNITY_END();
}
