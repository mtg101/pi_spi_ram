// scene_logos.c: still pictures unpacked from flash, as a megademo scene (scenes.h, packed.h).
//
// Shows each packed picture in the build for a couple of seconds: four logos of made-up
// companies, from a flat two-colour one to a busy city in the rain (pictures/). It is here to
// measure the packing: how long each picture takes to unpack, and to send.
//
// The scene's room holds the picture at one byte a dot (153,600 bytes), its table of 256
// colours, and one row of real colours on its way to the screen. To change picture:
//
//   1. unpack the new one from flash into the room, over the old one (the screen still shows
//      the old picture: it has its own memory);
//   2. wait for the glass's painting to reach the top;
//   3. send all 480 rows, each turned into real colours through the table as it goes.
//
// A whole picture takes about two repaints of the glass to send, so the painting, which
// started just ahead of the sending, comes round again and overtakes it near the bottom: for
// one repaint the last few rows still show the old picture.
//
// Every change prints a line of its own with the times.
//
// Started with a setup (a cue from the tune: cues.h), it shows that picture and stays on it;
// a poke from the tune changes to the picture of the poke's number. Started with none, it
// shows them all in turn, two seconds each.

#include <stdbool.h>
#include <stdio.h>

#include "pico/stdlib.h"

#include "draw.h"
#include "packed.h"
#include "scenes.h"
#include "screen.h"
#include "stage.h"

// How long each picture stays up, in millionths of a second.
#define SHOW_US 2000000

// Which picture is showing, when it went up, and whether they are being shown in turn.
static int SCENE_DATA(logos, picture_number) = 0;
static bool SCENE_DATA(logos, in_turn) = true;
static uint32_t SCENE_DATA(logos, shown_at_us) = 0;

// The picture, one byte a dot; its colours, in the wire's byte order; and one row to send.
static uint8_t SCENE_ROOM(logos, background)[STAGE_ACROSS * STAGE_DOWN];
static uint16_t SCENE_ROOM(logos, colours)[256];
static uint16_t SCENE_ROOM(logos, row)[STAGE_ACROSS];

// Unpacks picture number "which" and sends it to the screen.
static void SCENE_CODE(logos, unpack_and_send)(int which) {
    const packed_t *picture = &packed_pictures[which];

    uint32_t start = time_us_32();
    size_t unpacked_bytes = packed_unpack(picture->packed, picture->packed_size, background, sizeof background);
    uint32_t unpack_us = time_us_32() - start;
    if (unpacked_bytes != sizeof background) {
        // Not a whole screen's worth (the PC tests check every picture, so this can't happen).
        printf("logos: picture %s unpacked to %u bytes, not a screen's %u: not shown\n", picture->name, (unsigned)unpacked_bytes,
               (unsigned)sizeof background);
        return;
    }
    for (int i = 0; i < 256; i++) {
        colours[i] = draw_wire_colour(picture->colours[i]);
    }

    screen_wait_for_line(0);
    start = time_us_32();
    const rect_t all = {0, 0, STAGE_ACROSS, STAGE_DOWN};
    screen_part_begin(all);
    for (int y = 0; y < STAGE_DOWN; y++) {
        packed_colour_row(background + y * STAGE_ACROSS, colours, STAGE_ACROSS, row);
        screen_part_dots(row, STAGE_ACROSS);
    }
    screen_part_end();
    uint32_t send_us = time_us_32() - start;

    printf("logos: picture %s: %u bytes in flash unpacked to %u in %lu us, sent in %lu us\n", picture->name,
           (unsigned)picture->packed_size, (unsigned)unpacked_bytes, (unsigned long)unpack_us, (unsigned long)send_us);
    shown_at_us = time_us_32();
}

void SCENE_CODE(logos, scene_logos_start)(void) {
    int setup = scenes_setup_given();
    if (setup >= 0) {
        in_turn = false;
        picture_number = setup % packed_pictures_count;
    }
    unpack_and_send(picture_number);
}

// A poke from the tune: change to that picture.
void SCENE_CODE(logos, scene_logos_poke)(uint8_t value) {
    picture_number = value % packed_pictures_count;
    unpack_and_send(picture_number);
}

void SCENE_CODE(logos, scene_logos_frame)(void) {
    // Nothing moves: one "frame" for each repaint of the glass, until it is time to change.
    screen_wait_for_line(0);
    if (in_turn && time_us_32() - shown_at_us >= SHOW_US) {
        picture_number = (picture_number + 1) % packed_pictures_count;
        unpack_and_send(picture_number);
    }
}
