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

#define TUNE "cue_test"
#define RATE 22050
#define PIECE 441           // the sound is made in pieces this long: a fiftieth of a second

static mod_t mod;
static player_t player;
static int16_t piece[2 * PIECE];

void __not_in_flash_func(demo_cues)(void) {
    const tune_t *tune = NULL;
    for (int i = 0; i < tunes_count; i++) {
        if (strcmp(tunes[i].name, TUNE) == 0) {
            tune = &tunes[i];
        }
    }
    if (tune == NULL || !mod_open(&mod, tune->bytes, tune->size)) {
        for (;;) {
            printf("cues: the tune %s is missing from the program, or isn't a MOD\n", TUNE);
            sleep_ms(1000);
        }
    }
    player_start(&player, &mod, RATE);

    uint64_t began_us = time_us_64();
    for (;;) {
        // Bring the player up to the clock: how many numbers should have been heard by now?
        uint32_t due = (uint32_t)((time_us_64() - began_us) * RATE / 1000000);
        while ((int32_t)(due - player.made) > 0) {
            player_make_sound(&player, piece, PIECE);
        }

        // Act on every mark reached.
        player_mark_t mark;
        while (player_take_mark(&player, &mark)) {
            // The moment the mark belongs to. (The player may have run up to a fiftieth of a
            // second ahead of the clock, so a mark can be a little early: shown as 0 late.)
            uint64_t belongs_us = began_us + (uint64_t)mark.when * 1000000 / RATE;
            uint64_t now_us = time_us_64();
            uint32_t late_us = now_us > belongs_us ? (uint32_t)(now_us - belongs_us) : 0;
            const cue_t *cue = cues_find(mark.value);
            if (cues_is_poke(mark.value)) {
                scenes_poke(cues_poke_number(mark.value));
                printf("cues: mark %02X, position %d row %d: poke %u, acted on %lu us late\n", mark.value,
                       player.position, player.row, cues_poke_number(mark.value), (unsigned long)late_us);
            } else if (cue != NULL) {
                scenes_cut(cue->scene, cue->setup);
                printf("cues: mark %02X, position %d row %d: cut to scene %u with setup %u, acted on %lu us late\n",
                       mark.value, player.position, player.row, cue->scene, cue->setup, (unsigned long)late_us);
            } else {
                printf("cues: mark %02X, position %d row %d: no such cue in the table\n", mark.value,
                       player.position, player.row);
            }
        }

        scenes_frame();
    }
}
