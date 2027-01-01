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

#define RATE 22050
#define PIECE 441
#define MOST_SECONDS 300
#define PIECE_US 20000      // how long one piece lasts when it is played

static mod_t mod;
static player_t player;
static int16_t piece[2 * PIECE];

void __not_in_flash_func(demo_music)(void) {
    screen_fill(draw_colour(0, 40, 0));

    for (int which = 0;; which = (which + 1) % tunes_count) {
        char what[240];
        if (!mod_open(&mod, tunes[which].bytes, tunes[which].size)) {
            snprintf(what, sizeof what, "music %s: not a MOD the player can read", tunes[which].name);
            stage_print_status(what);
            sleep_ms(1000);
            continue;
        }
        player_start(&player, &mod, RATE);

        uint32_t pieces = 0, longest_us = 0, sum = TUNES_SUM_START;
        uint64_t all_us = 0;
        while (player.rounds == 0 && pieces < (uint32_t)(RATE / PIECE) * MOST_SECONDS) {
            uint32_t start = time_us_32();
            player_make_sound(&player, piece, PIECE);
            uint32_t took = time_us_32() - start;
            all_us += took;
            if (took > longest_us) {
                longest_us = took;
            }
            sum = tunes_sum(sum, piece, 2 * PIECE);
            pieces++;
        }

        uint32_t usual_us = (uint32_t)(all_us / pieces);
        uint32_t tenths = pieces * PIECE * 10 / RATE;
        snprintf(what, sizeof what,
                 "music %s: %lu.%lu seconds of tune made in %lu ms, a 20 ms piece took %lu us (longest %lu us), %lu.%02lu%% of a core (most %lu.%02lu%%), sum %08lX",
                 tunes[which].name, (unsigned long)(tenths / 10), (unsigned long)(tenths % 10),
                 (unsigned long)(all_us / 1000), (unsigned long)usual_us, (unsigned long)longest_us,
                 (unsigned long)(usual_us * 100 / PIECE_US), (unsigned long)(usual_us * 10000 / PIECE_US % 100),
                 (unsigned long)(longest_us * 100 / PIECE_US), (unsigned long)(longest_us * 10000 / PIECE_US % 100),
                 (unsigned long)sum);
        stage_print_status(what);
        sleep_ms(500);
    }
}
