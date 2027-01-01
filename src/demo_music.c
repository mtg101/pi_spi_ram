// demo_music.c: the tracker player on the Pico, with no sound yet: how much work is it?
//
// Each tune in the program is played once through, as fast as the Pico can go, into a small
// buffer that is thrown away (there is no sound board yet). The sound is made in pieces of
// 441 numbers for each side: one fiftieth of a second at 22,050 numbers a second. Each piece
// is timed. If a piece takes 1,000 millionths of a second to make and lasts 20,000, the
// player needs a twentieth of one of the Pico's two cores.
//
// The status line also gives a fingerprint of all the sound made (tunes.h). The PC's player
// prints the same fingerprint (tests/mod_play.c): if they match, the Pico makes exactly the
// sound that was listened to and approved on the PC.
//
// A measuring tool, not a show: the screen just holds one colour.

#include <stdio.h>

#include "pico/stdlib.h"

#include "demos.h"
#include "draw.h"
#include "mod.h"
#include "player.h"
#include "ram.h"
#include "screen.h"
#include "stage.h"
#include "tunes.h"

#define RATE 22050          // how many numbers of sound a second, for each side
#define PIECE 441           // how many pairs of numbers (left and right) are made at a time
#define MOST_SECONDS 300    // a tune that never says it has ended is stopped after this much of it
#define PIECE_US 20000      // how long one piece lasts when it is played, in millionths of a second

// The tune being played, as mod_open opened it, and the player playing it.
static mod_t mod;
static player_t player;

// Where each piece of sound is made: PIECE pairs of numbers, left then right. Nothing
// listens to it: it is only fingerprinted, then written over by the next piece.
static int16_t piece_sound[2 * PIECE];

// demo_music: the demo that measures how much work the tracker player is.
//
// What it does: plays every tune in the program in turn, as fast as the Pico can go and with
//   no sound, and after each one prints on the status line how long the playing took, how much
//   of a core that is, and the fingerprint of the sound made. After the last tune it starts
//   again with the first. A tune that mod_open can't open is named on the status line and
//   passed over after a second. The screen is filled with dark green and left alone.
// Parameters: none.
// Returns: nothing (void). It never returns: it goes round the tunes for ever.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: the screen must already be started (stage_start does that, before any demo
//   runs).
void __not_in_flash_func(demo_music)(void) {
    screen_fill(draw_colour(0, 40, 0));

    for (int tune_index = 0;; tune_index = (tune_index + 1) % tunes_count) {
        char what[240];
        if (!mod_open(&mod, tunes[tune_index].bytes, tunes[tune_index].size)) {
            snprintf(what, sizeof what, "music %s: not a MOD the player can read", tunes[tune_index].name);
            stage_print_status(what);
            sleep_ms(1000);
            continue;
        }
        player_start(&player, &mod, RATE);

        // Play until the tune has gone once round (player.rounds), or for MOST_SECONDS of
        // it (RATE / PIECE is 50 pieces to a second), timing every piece on the Pico's
        // clock, which counts millionths of a second.
        uint32_t pieces = 0, longest_us = 0, sum = TUNES_SUM_START;
        uint64_t all_us = 0;
        while (player.rounds == 0 && pieces < (uint32_t)(RATE / PIECE) * MOST_SECONDS) {
            uint32_t start_us = time_us_32();
            player_make_sound(&player, piece_sound, PIECE);
            uint32_t took_us = time_us_32() - start_us;
            all_us += took_us;
            if (took_us > longest_us) {
                longest_us = took_us;
            }
            sum = tunes_sum(sum, piece_sound, 2 * PIECE);
            pieces++;
        }

        // The usual (average) time to make a piece, and how much tune was made, in tenths
        // of a second. A piece that took usual_us to make and lasts PIECE_US to play needs
        // usual_us / PIECE_US of a core: printed as a percentage with two decimal places,
        // the whole part (x 100) and the two places (x 10,000, keeping the last two digits)
        // worked out separately because there are no fractions here.
        uint32_t usual_us = (uint32_t)(all_us / pieces);
        uint32_t tenths = pieces * PIECE * 10 / RATE;
        snprintf(what, sizeof what,
                 "music %s: %lu.%lu seconds of tune made in %lu ms, a 20 ms piece took %lu us (longest %lu us), %lu.%02lu%% of a core (most %lu.%02lu%%), sum %08lX",
                 tunes[tune_index].name, (unsigned long)(tenths / 10), (unsigned long)(tenths % 10),
                 (unsigned long)(all_us / 1000), (unsigned long)usual_us, (unsigned long)longest_us,
                 (unsigned long)(usual_us * 100 / PIECE_US), (unsigned long)(usual_us * 10000 / PIECE_US % 100),
                 (unsigned long)(longest_us * 100 / PIECE_US), (unsigned long)(longest_us * 10000 / PIECE_US % 100),
                 (unsigned long)sum);
        stage_print_status(what);
        sleep_ms(500);
    }
}
