// demo_cues.c: the tune in charge. The scenes change when marks in the tune say so (cues.h).
//
// The tracker player plays the test tune (tunes/cue_test.mod, a click track with marks in
// it). There is no sound board yet, so the sound is made and thrown away, but it is made in
// time: every pass round the loop, the player is brought up to the clock, so it is always at
// the row it would be at if it could be heard. Each mark it reaches is collected and acted on:
//
//   a cue    cut to the scene on that line of the table, with that line's setup;
//   a poke   hand the number to the scene that is playing.
//
// Then the scene makes one frame. Every mark prints a line of its own saying how late it was
// acted on: the time between the moment it belongs to in the tune and the moment it was dealt
// with. That lateness is mostly one frame of the scene (a mark can't be seen while a frame is
// being made and sent), and after a cut, the length of the cut.
//
// A hardware file. A word used below: a "number" of sound is one value of the sound wave
// (what most books call a sample). The sound is stereo, so the numbers come in pairs, one
// for the left and one for the right, and every count of numbers here (the rate, how many
// are due, how many the player has made, when a mark belongs) counts PAIRS: 22,050 of them
// is one second, whichever side is meant.

#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"

#include "cues.h"
#include "demos.h"
#include "mod.h"
#include "player.h"
#include "ram.h"
#include "scenes.h"
#include "tunes.h"

// Which tune to play: its file's name in tunes/, without the ".mod".
#define TUNE_NAME "cue_test"

// How many numbers of sound there are in a second, for each side: so, pairs a second.
#define SOUND_RATE 22050

// The sound is made in pieces this long, in pairs: a fiftieth of a second.
#define PIECE_PAIRS 441

// The tune, opened: where its parts are in the file's bytes, which stay in flash (mod.h).
static mod_t opened_tune;

// The player: everything about where the tune has got to (player.h). player.numbers_made is how many
// pairs of numbers it has made since the tune began.
static player_t player;

// Where the player writes each piece of sound: PIECE_PAIRS pairs, left then right, so twice
// that many numbers. Nothing reads it: with no sound board yet, it is overwritten every time.
static int16_t sound_piece[2 * PIECE_PAIRS];

// demo_cues: the megademo, with the tune in charge.
//
// What it does: plays the tune silently, in time with the clock, and does what its marks say
//   (cuts to scenes, pokes them), making one frame of the playing scene each time round. Each
//   mark prints a line of its own; the scenes' status lines are printed by scenes_frame. If
//   the tune is not in the program, or is not a MOD file, it prints a message saying so once
//   a second, for ever.
// Parameters: none.
// Returns: nothing (void), and it never returns: it loops for ever.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: stage_start.
void __not_in_flash_func(demo_cues)(void) {
    // Find the tune by name in the table of tunes built into the program (tunes.h).
    // (strcmp gives 0 when two pieces of text are the same.)
    const tune_t *tune = NULL;
    for (int i = 0; i < tunes_count; i++) {
        if (strcmp(tunes[i].name, TUNE_NAME) == 0) {
            tune = &tunes[i];
        }
    }
    if (tune == NULL || !mod_open(&opened_tune, tune->bytes, tune->size)) {
        for (;;) {
            printf("cues: the tune %s is missing from the program, or isn't a MOD\n", TUNE_NAME);
            sleep_ms(1000);
        }
    }
    player_start(&player, &opened_tune, SOUND_RATE);

    // The moment the tune began, in millionths of a second on the Pico's clock.
    uint64_t began_us = time_us_64();
    for (;;) {
        // Bring the player up to the clock: how many numbers should have been heard by now?
        // (Millionths of a second since the start, times pairs a second, divided by a million.)
        //
        // Both counts are 32-bit and wrap round to 0 after about 54 hours. "due > made" would
        // then be wrong for a moment: just after due wraps it is a small number and made is
        // still a huge one. So the two are taken apart first, which wraps the same way and
        // gives the true gap, and the gap is read as a signed number: above nought means the
        // player is behind the clock, nought or below means it has caught up or is ahead.
        uint32_t due = (uint32_t)((time_us_64() - began_us) * SOUND_RATE / 1000000);
        while ((int32_t)(due - player.numbers_made) > 0) {
            player_make_sound(&player, sound_piece, PIECE_PAIRS);
        }

        // Act on every mark reached.
        player_mark_t mark;
        while (player_take_mark(&player, &mark)) {
            // The moment the mark belongs to: mark.when is counted in pairs since the tune
            // began, so divided by the rate it is seconds. (The player may have run up to a
            // fiftieth of a second ahead of the clock, so a mark can be a little early:
            // shown as 0 late.)
            uint64_t belongs_us = began_us + (uint64_t)mark.when * 1000000 / SOUND_RATE;
            uint64_t now_us = time_us_64();
            uint32_t late_us = now_us > belongs_us ? (uint32_t)(now_us - belongs_us) : 0;
            // The table's line for this mark, or NULL if it is a poke or past the table's end.
            const cue_t *cue = cues_cue_of_mark(mark.mark_value);
            // In each line printed below, "position" and "row" are player.position and
            // player.row: where the player is NOW, not where the mark was. The mark does not
            // carry its own row, and the player was brought right up to the clock (above)
            // before the marks were collected, so it may have gone on past the mark. After a
            // long cut it has a lot to catch up, and the row printed can be well after the
            // mark's own. (Listed in PLAN.md.)
            if (cues_is_poke(mark.mark_value)) {
                scenes_poke(cues_poke_number(mark.mark_value));
                printf("cues: mark %02X, position %d row %d: poke %u, acted on %lu us late\n", mark.mark_value,
                       player.position, player.row, cues_poke_number(mark.mark_value), (unsigned long)late_us);
            } else if (cue != NULL) {
                scenes_cut(cue->scene, cue->setup);
                printf("cues: mark %02X, position %d row %d: cut to scene %u with setup %u, acted on %lu us late\n",
                       mark.mark_value, player.position, player.row, cue->scene, cue->setup, (unsigned long)late_us);
            } else {
                printf("cues: mark %02X, position %d row %d: no such cue in the table\n", mark.mark_value,
                       player.position, player.row);
            }
        }

        scenes_frame();
    }
}
