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
    player_make_sound(&player, out, 2 * ROW);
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
    player_make_sound(&player, out, 5 * ROW);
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
    player_make_sound(&player, out, 3 * ROW);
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
    player_make_sound(&player, out, 4 * ROW);
    TEST_ASSERT_EQUAL_INT16(NEAR(50, 5), left_at(0));
    TEST_ASSERT_EQUAL_INT16(SOFT, left_at(ROW));
    TEST_ASSERT_EQUAL_INT16(NEAR(50, 5), left_at(3 * ROW));
    TEST_ASSERT_EQUAL_UINT16(214, player.period[0]);
}

static void test_a_note_before_any_sample_is_named_is_silence(void) {
    cell(0, 0, 0, 0, 428, 0, 0);
    begin();
    player_make_sound(&player, out, ROW);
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
    player_make_sound(&player, out, 3 * TICK + 6 * 220 + 1);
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
    player_make_sound(&player, out, 64 * TICK + 1);
    TEST_ASSERT_EQUAL_INT16(0, left_at(64 * TICK - 1));
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(64 * TICK));   // pattern 1, row 0
    TEST_ASSERT_EQUAL_INT(1, player.position);
    TEST_ASSERT_EQUAL_INT(0, player.rounds);

    // One number of pattern 1 has been played. Pattern 0 comes round 64 ticks after pattern 1
    // began: one number short of 64 ticks from here.
    player_make_sound(&player, out, 65 * TICK);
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
    player_make_sound(&player, whole, 3 * ROW);

    begin();
    int done = 0;
    const int pieces[] = {1, 63, 64, 65, 440, 441, 1000, 7};
    for (int i = 0; done < 3 * ROW; i++) {
        int piece = pieces[i % 8];
        if (piece > 3 * ROW - done) {
            piece = 3 * ROW - done;
        }
        player_make_sound(&player, out + 2 * done, piece);
        done += piece;
    }
    TEST_ASSERT_EQUAL_INT16_ARRAY(whole, out, 2 * 3 * ROW);
}

// Plays on to just inside a tick of a row (both counted from 0, from the start of the tune
// at the starting speed of 6), from wherever the playing has got to.
static int played;
static void play_to(int row, int tick) {
    int target = row * ROW + tick * TICK + 1;
    player_make_sound(&player, out, target - played);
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
    player_make_sound(&player, out, 3 * ROW + 1);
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
    player_make_sound(&player, out, 2 * ROW + 1);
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
    player_make_sound(&player, out, 2 * ROW + 1);
    TEST_ASSERT_EQUAL_INT(1, player.position);
    TEST_ASSERT_EQUAL_INT(0, player.row);
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(2 * ROW));
    TEST_ASSERT_EQUAL_INT(0, player.rounds);

    player_make_sound(&player, out, 2 * ROW);
    TEST_ASSERT_EQUAL_INT(1, player.position);
    TEST_ASSERT_EQUAL_INT(5, player.row);
    TEST_ASSERT_EQUAL_INT(1, player.rounds);
}

static void test_a_jump_past_the_end_of_the_song_goes_to_its_start(void) {
    cell(0, 0, 0, 0, 0, 0xB, 100);
    begin();
    player_make_sound(&player, out, ROW + 1);
    TEST_ASSERT_EQUAL_INT(0, player.position);
    TEST_ASSERT_EQUAL_INT(1, player.rounds);
}

static void test_effect_3_glides_to_a_note_without_striking_it_and_stops_there(void) {
    cell(0, 0, 0, 1, 428, 0, 0);
    cell(0, 1, 0, 0, 404, 0x3, 10);   // glide up to 404 by 10 a tick
    cell(0, 2, 0, 0, 0, 0x3, 0);      // 300: carry on, at the same speed
    cell(0, 3, 0, 0, 453, 0x3, 100);  // and back down past 428 to 453
    begin();
    played = 0;
    play_to(0, 5);
    uint64_t place = player.voices[0].place;
    play_to(1, 0);
    TEST_ASSERT_EQUAL_UINT16(428, player.period[0]);        // not yet: glides move on the other ticks
    TEST_ASSERT_TRUE(player.voices[0].place != 0 || place != 0);   // and the sample was not started again
    play_to(1, 2);
    TEST_ASSERT_EQUAL_UINT16(408, player.period[0]);
    TEST_ASSERT_EQUAL_UINT32(voice_step(408, RATE), player.voices[0].step);
    play_to(1, 5);
    TEST_ASSERT_EQUAL_UINT16(404, player.period[0]);        // arrived, and no further
    play_to(2, 5);
    TEST_ASSERT_EQUAL_UINT16(404, player.period[0]);
    play_to(3, 1);
    TEST_ASSERT_EQUAL_UINT16(453, player.period[0]);        // one big step, stopped at the note
}

static void test_a_glide_with_nothing_playing_strikes_the_note_as_usual(void) {
    cell(0, 0, 0, 1, 428, 0x3, 10);
    begin();
    player_make_sound(&player, out, 1);
    TEST_ASSERT_EQUAL_UINT16(428, player.period[0]);
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(0));
}

static void test_effect_4_wobbles_the_pitch_either_side_of_the_note(void) {
    cell(0, 0, 0, 1, 428, 0x4, 0x84);   // 8 fast, 4 deep: once round the wave in 8 ticks
    cell(0, 1, 0, 0, 0, 0x4, 0x00);     // 400: carry on as before
    cell(0, 2, 0, 0, 0, 0, 0);
    begin();
    played = 0;
    // The wave's heights at places 0, 8, 16, 24, 32 are 0, 180, 255, 180, 0, then the same
    // below; times the depth, 4, over 128.
    const int swings[10] = {0, 5, 7, 5, 0, -5, -7, -5, 0, 5};
    play_to(0, 0);
    TEST_ASSERT_EQUAL_UINT32(voice_step(428, RATE), player.voices[0].step);
    for (int tick = 1; tick < 6; tick++) {
        play_to(0, tick);
        TEST_ASSERT_EQUAL_UINT32(voice_step((uint16_t)(428 + swings[tick - 1]), RATE), player.voices[0].step);
    }
    play_to(1, 0);
    TEST_ASSERT_EQUAL_UINT32(voice_step(428, RATE), player.voices[0].step);
    for (int tick = 1; tick < 6; tick++) {
        play_to(1, tick);
        TEST_ASSERT_EQUAL_UINT32(voice_step((uint16_t)(428 + swings[tick + 4]), RATE), player.voices[0].step);
    }
    play_to(2, 3);
    TEST_ASSERT_EQUAL_UINT16(428, player.period[0]);   // the channel's own note never moved
    TEST_ASSERT_EQUAL_UINT32(voice_step(428, RATE), player.voices[0].step);
}

static void test_effect_a_slides_the_volume_up_by_x_or_down_by_y_and_stops_at_the_ends(void) {
    cell(0, 0, 0, 1, 428, 0xC, 30);
    cell(0, 1, 0, 0, 0, 0xA, 0x03);   // down 3 a tick, five ticks
    cell(0, 2, 0, 0, 0, 0xA, 0x40);   // up 4 a tick
    cell(0, 3, 0, 0, 0, 0xA, 0xF0);   // up 15 a tick: stops at 64
    cell(0, 4, 0, 0, 0, 0xA, 0x0F);   // down 15 a tick: stops at 0
    begin();
    played = 0;
    play_to(1, 0);
    TEST_ASSERT_EQUAL_UINT8(30, player.volume[0]);
    play_to(1, 5);
    TEST_ASSERT_EQUAL_UINT8(15, player.volume[0]);
    TEST_ASSERT_EQUAL_UINT8(15, player.voices[0].volume);   // and the voice plays at it
    play_to(2, 5);
    TEST_ASSERT_EQUAL_UINT8(35, player.volume[0]);
    play_to(3, 5);
    TEST_ASSERT_EQUAL_UINT8(64, player.volume[0]);
    play_to(4, 5);
    TEST_ASSERT_EQUAL_UINT8(0, player.volume[0]);
}

static void test_effects_5_and_6_carry_on_a_glide_or_vibrato_while_sliding_the_volume(void) {
    cell(0, 0, 0, 1, 428, 0, 0);
    cell(0, 1, 0, 0, 404, 0x3, 2);
    cell(0, 2, 0, 0, 0, 0x5, 0x02);   // the glide goes on; volume down 2 a tick
    cell(0, 3, 1, 1, 428, 0x4, 0x84);
    cell(0, 4, 1, 0, 0, 0x6, 0x01);   // the vibrato goes on; volume down 1 a tick
    begin();
    played = 0;
    play_to(2, 5);
    TEST_ASSERT_EQUAL_UINT16(408, player.period[0]);   // ten steps of 2
    TEST_ASSERT_EQUAL_UINT8(54, player.volume[0]);
    play_to(4, 1);
    // The sixth step of the wobble: five on row 3, and this one.
    TEST_ASSERT_EQUAL_UINT32(voice_step(428 - 5, RATE), player.voices[1].step);
    TEST_ASSERT_EQUAL_UINT8(63, player.volume[1]);
}

static void test_effect_7_wobbles_the_volume_and_the_next_row_is_back_to_the_channels_own(void) {
    cell(0, 0, 0, 1, 428, 0xC, 32);
    cell(0, 1, 0, 0, 0, 0x7, 0x88);   // 8 fast, 8 deep: heights 0, 180, 255... x 8 / 64
    cell(0, 2, 0, 0, 0, 0, 0);
    begin();
    played = 0;
    const int heard[5] = {32, 32 + 22, 32 + 31, 32 + 22, 32};
    for (int tick = 1; tick < 6; tick++) {
        play_to(1, tick);
        TEST_ASSERT_EQUAL_UINT8(heard[tick - 1], player.voices[0].volume);
    }
    TEST_ASSERT_EQUAL_UINT8(32, player.volume[0]);
    play_to(2, 0);
    TEST_ASSERT_EQUAL_UINT8(32, player.voices[0].volume);
}

static void test_effect_9_strikes_the_note_part_way_into_the_sample(void) {
    // Needs a longer sample than the tune has: point sample 1 at 600 bytes of our own.
    static int8_t sound[600];
    for (int i = 0; i < 600; i++) {
        sound[i] = (int8_t)(i < 256 ? 10 : i < 512 ? 20 : 30);
    }
    cell(0, 0, 0, 1, 428, 0x9, 1);    // from byte 256
    cell(0, 1, 0, 1, 428, 0x9, 0);    // 900: the same offset again
    cell(0, 2, 0, 1, 428, 0x9, 2);    // from byte 512
    cell(0, 3, 0, 1, 428, 0x9, 3);    // from byte 768: past the end, so silence
    begin();
    mod.samples[0].sound = sound;
    mod.samples[0].length = 600;
    mod.samples[0].loop_length = 0;
    player_make_sound(&player, out, 3 * ROW + 1);
    TEST_ASSERT_EQUAL_INT16(NEAR(20, 64), left_at(0));
    TEST_ASSERT_EQUAL_INT16(NEAR(20, 64), left_at(ROW));
    TEST_ASSERT_EQUAL_INT16(NEAR(30, 64), left_at(2 * ROW));
    TEST_ASSERT_EQUAL_INT16(0, left_at(3 * ROW));
}

static void test_effect_9_on_a_sample_with_no_sound_is_silence_and_safe(void) {
    // Sample 3 has no heading, so no sound: striking it leaves the voice with no sample, and
    // effect 9 must not go looking for that sample's length. (It once did: 1 Jan 2027.)
    cell(0, 0, 0, 3, 428, 0x9, 1);
    begin();
    player_make_sound(&player, out, ROW);
    TEST_ASSERT_NULL(player.voices[0].sample);
    TEST_ASSERT_EQUAL_INT16(0, left_at(0));
    TEST_ASSERT_EQUAL_INT16(0, left_at(ROW - 1));
}

static void test_a_vibrato_before_any_note_leaves_the_channel_with_no_pitch(void) {
    // Nothing has been struck, so there is no note to wobble either side of: the voice must
    // stand still (step 0), not take a swing below nought as a very high number.
    cell(0, 0, 0, 0, 0, 0x4, 0x8F);
    begin();
    player_make_sound(&player, out, ROW);
    TEST_ASSERT_EQUAL_UINT32(0, player.voices[0].step);
    TEST_ASSERT_EQUAL_INT16(0, left_at(ROW - 1));
}

static void test_the_fine_e_effects_happen_once_on_the_rows_first_tick(void) {
    cell(0, 0, 0, 1, 428, 0xE, 0x13);   // E13: pitch up 3
    cell(0, 1, 0, 0, 0, 0xE, 0x25);     // E25: pitch down 5
    cell(0, 2, 0, 0, 0, 0xE, 0xB9);     // EB9: volume down 9
    cell(0, 3, 0, 0, 0, 0xE, 0xA2);     // EA2: volume up 2
    begin();
    played = 0;
    play_to(0, 5);
    TEST_ASSERT_EQUAL_UINT16(425, player.period[0]);
    play_to(1, 5);
    TEST_ASSERT_EQUAL_UINT16(430, player.period[0]);
    play_to(2, 5);
    TEST_ASSERT_EQUAL_UINT8(55, player.volume[0]);
    play_to(3, 5);
    TEST_ASSERT_EQUAL_UINT8(57, player.volume[0]);
}

static void test_ec_cuts_a_note_ed_strikes_it_late_and_e9_strikes_it_again(void) {
    cell(0, 0, 0, 1, 428, 0xE, 0xC2);   // cut on tick 2
    cell(0, 1, 1, 2, 214, 0xE, 0xD3);   // struck on tick 3
    cell(0, 2, 3, 1, 428, 0xE, 0x92);   // struck again every 2 ticks
    begin();
    // Sample 1 made long and without a loop, so that where the voice has got to in it says
    // when it was last struck. (Bytes of 100, as in the tune.)
    static int8_t sound[6000];
    memset(sound, 100, sizeof sound);
    mod.samples[0].sound = sound;
    mod.samples[0].length = sizeof sound;
    mod.samples[0].loop_length = 0;
    player_make_sound(&player, out, 3 * ROW);
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(2 * TICK - 1));
    TEST_ASSERT_EQUAL_INT16(0, left_at(2 * TICK));

    TEST_ASSERT_EQUAL_INT16(0, right_at(ROW + 3 * TICK - 1));
    TEST_ASSERT_EQUAL_INT16(SOFT, right_at(ROW + 3 * TICK));
    TEST_ASSERT_EQUAL_UINT16(214, player.period[1]);

    // Struck again on ticks 2 and 4 of row 2, and played on to the end of tick 5: so the
    // voice is two ticks into its sample.
    uint64_t two_ticks = (uint64_t)voice_step(428, RATE) * (2 * TICK);
    TEST_ASSERT_TRUE(player.voices[3].place == two_ticks);
}

static void test_e6_goes_back_up_the_pattern_the_number_of_times_asked(void) {
    cell(0, 1, 0, 0, 0, 0xE, 0x60);   // the loop starts at row 1
    cell(0, 3, 0, 0, 0, 0xE, 0x62);   // and from row 3 goes back to it twice
    begin();
    const int rows[12] = {0, 1, 2, 3, 1, 2, 3, 1, 2, 3, 4, 5};
    played = 0;
    for (int i = 0; i < 12; i++) {
        play_to(i, 0);
        TEST_ASSERT_EQUAL_INT(rows[i], player.row);
    }
    TEST_ASSERT_EQUAL_INT(0, player.position);
}

static void test_ee_holds_a_row_for_extra_rows_and_its_effects_carry_on(void) {
    cell(0, 0, 0, 1, 428, 0xC, 40);
    cell(0, 1, 0, 0, 0, 0xA, 0x01);   // volume down 1 a tick...
    cell(0, 1, 1, 0, 0, 0xE, 0xE2);   // ...on a row that lasts three rows' time
    cell(0, 2, 0, 0, 0, 0xC, 64);
    begin();
    played = 0;
    play_to(3, 5);                    // the end of the long row: 18 ticks, 17 of them sliding
    TEST_ASSERT_EQUAL_INT(1, player.row);
    TEST_ASSERT_EQUAL_UINT8(40 - 17, player.volume[0]);
    play_to(4, 0);
    TEST_ASSERT_EQUAL_INT(2, player.row);
    TEST_ASSERT_EQUAL_UINT8(64, player.volume[0]);
    play_to(5, 0);                    // and the row after is an ordinary length again
    TEST_ASSERT_EQUAL_INT(3, player.row);
}

static void test_e4_changes_the_shape_of_the_vibratos_wave(void) {
    cell(0, 0, 0, 1, 428, 0xE, 0x42);   // a square wave
    cell(0, 1, 0, 0, 0, 0x4, 0x84);     // 8 fast, 4 deep: flat out one way for 4 ticks, then the other
    cell(0, 2, 0, 0, 0, 0xE, 0x41);     // a ramp
    cell(0, 3, 0, 1, 428, 0x4, 0x84);
    begin();
    played = 0;
    // Square: 255 x 4 / 128 is 7, above for the first half of the wave and below for the second.
    const int square[5] = {7, 7, 7, 7, -7};
    for (int tick = 1; tick < 6; tick++) {
        play_to(1, tick);
        TEST_ASSERT_EQUAL_UINT32(voice_step((uint16_t)(428 + square[tick - 1]), RATE), player.voices[0].step);
    }
    // Ramp: heights 0, 64, 128, 192 climbing, then (the second half) -255 and back toward 0.
    const int ramp[5] = {0, 2, 4, 6, -7};
    for (int tick = 1; tick < 6; tick++) {
        play_to(3, tick);
        TEST_ASSERT_EQUAL_UINT32(voice_step((uint16_t)(428 + ramp[tick - 1]), RATE), player.voices[0].step);
    }
}

static void test_e4_with_4_added_lets_the_wobble_run_on_through_a_new_note(void) {
    cell(0, 0, 0, 1, 428, 0x4, 0x84);
    cell(0, 1, 0, 1, 428, 0x4, 0x00);   // a new note: the wobble starts afresh (swing 0 first)
    cell(0, 2, 0, 0, 0, 0xE, 0x44);
    cell(0, 3, 0, 1, 428, 0x4, 0x00);   // a new note, but now the wobble carries on
    begin();
    played = 0;
    play_to(1, 1);
    TEST_ASSERT_EQUAL_UINT32(voice_step(428, RATE), player.voices[0].step);
    play_to(3, 1);
    // Row 1's note started the wobble afresh and took five steps of 8: so this, the sixth,
    // is at place 40, in the wave's lower half: -180 x 4 / 128. Started afresh it would be 0.
    TEST_ASSERT_EQUAL_UINT32(voice_step(428 - 5, RATE), player.voices[0].step);
}

static void test_e3_makes_a_glide_step_from_note_to_note(void) {
    cell(0, 0, 0, 1, 428, 0xE, 0x31);
    cell(0, 1, 0, 0, 339, 0x3, 10);     // down from C (428) toward E (339), 10 a tick
    cell(0, 2, 0, 0, 0, 0xE, 0x30);
    cell(0, 3, 0, 0, 0, 0x3, 0);
    begin();
    played = 0;
    play_to(1, 1);
    TEST_ASSERT_EQUAL_UINT16(418, player.period[0]);                           // underneath, smooth
    TEST_ASSERT_EQUAL_UINT32(voice_step(404, RATE), player.voices[0].step);    // heard: the next note up, C#
    play_to(1, 3);
    TEST_ASSERT_EQUAL_UINT16(398, player.period[0]);
    TEST_ASSERT_EQUAL_UINT32(voice_step(381, RATE), player.voices[0].step);    // D
    play_to(3, 1);
    TEST_ASSERT_EQUAL_UINT16(368, player.period[0]);                           // E30: heard as it is
    TEST_ASSERT_EQUAL_UINT32(voice_step(368, RATE), player.voices[0].step);
}

static void test_e5_retunes_the_channel_for_this_rows_note_and_after(void) {
    cell(0, 0, 0, 1, 428, 0xE, 0x51);   // tuning 1
    cell(0, 1, 0, 0, 428, 0, 0);        // still tuned
    cell(0, 2, 0, 0, 428, 0xE, 0x5F);   // tuning -1
    cell(0, 3, 0, 1, 428, 0, 0);        // the sample named again: back to its own tuning, 0
    begin();
    played = 0;
    const uint16_t heard[4] = {425, 425, 431, 428};
    for (int row = 0; row < 4; row++) {
        play_to(row, 0);
        TEST_ASSERT_EQUAL_UINT16(heard[row], player.period[0]);
    }
}

static void test_e0_switches_a_filter_that_smooths_sudden_changes_and_lets_steady_sound_through(void) {
    cell(0, 0, 0, 0, 0, 0xE, 0x00);     // filter on
    cell(0, 1, 0, 1, 428, 0, 0);        // a note starts: a sudden jump from 0 to LOUD
    cell(0, 3, 1, 0, 0, 0xE, 0x01);     // filter off
    cell(0, 3, 0, 0, 0, 0xC, 0);
    cell(0, 4, 0, 0, 0, 0xC, 64);       // and the same jump again, unfiltered
    begin();
    player_make_sound(&player, out, 5 * ROW);
    TEST_ASSERT_TRUE(player.filter_share > 0 && player.filter_share < 65536);
    TEST_ASSERT_TRUE(left_at(ROW) > 0);                    // the jump is smoothed:
    TEST_ASSERT_TRUE(left_at(ROW) < LOUD / 2);             // well short of the top at first,
    TEST_ASSERT_TRUE(left_at(ROW + 1) > left_at(ROW));     // climbing,
    TEST_ASSERT_INT16_WITHIN(2, LOUD, left_at(2 * ROW));   // and a steady sound comes through whole
    TEST_ASSERT_EQUAL_INT16(0, left_at(4 * ROW - 1));
    TEST_ASSERT_EQUAL_INT16(LOUD, left_at(4 * ROW));       // filter off: the jump is sudden again
}

static void test_effect_8_leaves_a_mark_with_its_value_and_its_moment(void) {
    cell(0, 0, 0, 1, 428, 0x8, 0x05);
    cell(0, 3, 2, 0, 0, 0x8, 0x91);
    begin();
    player_mark_t mark;
    TEST_ASSERT_FALSE(player_take_mark(&player, &mark));     // nothing played yet

    player_make_sound(&player, out, 4 * ROW);
    TEST_ASSERT_TRUE(player_take_mark(&player, &mark));
    TEST_ASSERT_EQUAL_UINT8(0x05, mark.mark_value);
    TEST_ASSERT_EQUAL_UINT32(0, mark.when);
    TEST_ASSERT_TRUE(player_take_mark(&player, &mark));
    TEST_ASSERT_EQUAL_UINT8(0x91, mark.mark_value);
    TEST_ASSERT_EQUAL_UINT32(3 * ROW, mark.when);
    TEST_ASSERT_FALSE(player_take_mark(&player, &mark));     // each is collected once
}

static void test_a_mark_is_noted_as_soon_as_its_row_begins_and_changes_no_sound(void) {
    cell(0, 0, 0, 1, 428, 0, 0);
    cell(0, 2, 0, 0, 0, 0x8, 0x7F);
    begin();
    player_make_sound(&player, out, 4 * ROW);
    static int16_t plain[2 * 4 * ROW];
    memcpy(plain, out, sizeof plain);

    // The same tune without the mark makes the same numbers.
    cell(0, 2, 0, 0, 0, 0, 0);
    begin();
    player_make_sound(&player, out, 4 * ROW);
    TEST_ASSERT_EQUAL_INT16_ARRAY(plain, out, 2 * 4 * ROW);

    // One number into row 2, and the mark is already there.
    cell(0, 2, 0, 0, 0, 0x8, 0x7F);
    begin();
    player_mark_t mark;
    player_make_sound(&player, out, 2 * ROW);
    TEST_ASSERT_FALSE(player_take_mark(&player, &mark));
    player_make_sound(&player, out, 1);
    TEST_ASSERT_TRUE(player_take_mark(&player, &mark));
    TEST_ASSERT_EQUAL_UINT8(0x7F, mark.mark_value);
    TEST_ASSERT_EQUAL_UINT32(2 * ROW, mark.when);
}

static void test_marks_on_one_row_come_in_channel_order_and_the_oldest_is_lost_when_too_many_wait(void) {
    // Four marks on each of three rows: twelve, with room for eight.
    for (int row = 0; row < 3; row++) {
        for (int channel = 0; channel < 4; channel++) {
            cell(0, row, channel, 0, 0, 0x8, row * 16 + channel);
        }
    }
    begin();
    player_make_sound(&player, out, 3 * ROW);
    player_mark_t mark;
    for (int i = 4; i < 12; i++) {
        TEST_ASSERT_TRUE(player_take_mark(&player, &mark));
        TEST_ASSERT_EQUAL_UINT8((i / 4) * 16 + i % 4, mark.mark_value);
        TEST_ASSERT_EQUAL_UINT32((uint32_t)(i / 4) * ROW, mark.when);
    }
    TEST_ASSERT_FALSE(player_take_mark(&player, &mark));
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
    RUN_TEST(test_effect_3_glides_to_a_note_without_striking_it_and_stops_there);
    RUN_TEST(test_a_glide_with_nothing_playing_strikes_the_note_as_usual);
    RUN_TEST(test_effect_4_wobbles_the_pitch_either_side_of_the_note);
    RUN_TEST(test_effect_a_slides_the_volume_up_by_x_or_down_by_y_and_stops_at_the_ends);
    RUN_TEST(test_effects_5_and_6_carry_on_a_glide_or_vibrato_while_sliding_the_volume);
    RUN_TEST(test_effect_7_wobbles_the_volume_and_the_next_row_is_back_to_the_channels_own);
    RUN_TEST(test_effect_9_strikes_the_note_part_way_into_the_sample);
    RUN_TEST(test_effect_9_on_a_sample_with_no_sound_is_silence_and_safe);
    RUN_TEST(test_a_vibrato_before_any_note_leaves_the_channel_with_no_pitch);
    RUN_TEST(test_the_fine_e_effects_happen_once_on_the_rows_first_tick);
    RUN_TEST(test_ec_cuts_a_note_ed_strikes_it_late_and_e9_strikes_it_again);
    RUN_TEST(test_e6_goes_back_up_the_pattern_the_number_of_times_asked);
    RUN_TEST(test_ee_holds_a_row_for_extra_rows_and_its_effects_carry_on);
    RUN_TEST(test_e4_changes_the_shape_of_the_vibratos_wave);
    RUN_TEST(test_e4_with_4_added_lets_the_wobble_run_on_through_a_new_note);
    RUN_TEST(test_e3_makes_a_glide_step_from_note_to_note);
    RUN_TEST(test_e5_retunes_the_channel_for_this_rows_note_and_after);
    RUN_TEST(test_e0_switches_a_filter_that_smooths_sudden_changes_and_lets_steady_sound_through);
    RUN_TEST(test_effect_8_leaves_a_mark_with_its_value_and_its_moment);
    RUN_TEST(test_a_mark_is_noted_as_soon_as_its_row_begins_and_changes_no_sound);
    RUN_TEST(test_marks_on_one_row_come_in_channel_order_and_the_oldest_is_lost_when_too_many_wait);
    return UNITY_END();
}
