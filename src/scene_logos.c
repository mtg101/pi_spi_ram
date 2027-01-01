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

// Which picture is showing (its place in packed_pictures, from 0); whether they are being
// shown in turn (true) or the scene stays on one (false); and when the picture showing went
// up, in millionths of a second on the Pico's clock.
static int SCENE_DATA(logos, picture_number) = 0;
static bool SCENE_DATA(logos, in_turn) = true;
static uint32_t SCENE_DATA(logos, shown_at_us) = 0;

// The room. The picture, one byte a dot: each is a number, 0 to 255, a row at a time from
// the top. Its table of 256 colours, in the wire's byte order: colours[n] is the colour of
// number n. And one row of real colours, made from those two, on its way to the screen.
static uint8_t SCENE_ROOM(logos, background)[STAGE_WIDTH * STAGE_HEIGHT];
static uint16_t SCENE_ROOM(logos, colours)[256];
static uint16_t SCENE_ROOM(logos, row_dots)[STAGE_WIDTH];

// unpack_and_send: changes the picture on the screen.
//
// What it does: unpacks one picture from flash into the room, over the old one, waits for
//   the glass's painting to reach the top, and sends all 480 rows to the screen, each turned
//   into real colours through the picture's table as it goes. Prints a line with how long the
//   unpacking and the sending took. If the picture doesn't unpack to exactly a screen's worth
//   it prints that, and sends nothing; the room then no longer holds the old picture, though
//   the screen still shows it.
// Parameters:
//   which_picture   its place in packed_pictures: 0 to packed_pictures_count - 1. Not
//                   checked: any other number reads outside packed_pictures.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: not between screen_part_begin and screen_part_end (it uses them itself).
// Leaves: background and colours holding the new picture, and shown_at_us holding the moment
//   it finished, in millionths of a second on the Pico's clock. If the picture did not
//   unpack: only background is changed.
// Note: the sending takes about two repaints of the glass. It starts as the painting reaches
//   the top, and the painting is the quicker, so for the first repaint the glass still shows
//   the old picture everywhere. By the time the painting comes down again the top rows are
//   new, but it overtakes the sending near the bottom: the last rows show the old picture for
//   one more repaint.
static void SCENE_CODE(logos, unpack_and_send)(int which_picture) {
    const packed_t *picture = &packed_pictures[which_picture];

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
    const rect_t all = {0, 0, STAGE_WIDTH, STAGE_HEIGHT};
    screen_part_begin(all);
    for (int y = 0; y < STAGE_HEIGHT; y++) {
        // Row y's numbers, looked up in the table, become a row of colours ready to send.
        packed_colour_row(background + y * STAGE_WIDTH, colours, STAGE_WIDTH, row_dots);
        screen_part_dots(row_dots, STAGE_WIDTH);
    }
    screen_part_end();
    uint32_t send_us = time_us_32() - start;

    printf("logos: picture %s: %u bytes in flash unpacked to %u in %lu us, sent in %lu us\n", picture->name,
           (unsigned)picture->packed_size, (unsigned)unpacked_bytes, (unsigned long)unpack_us, (unsigned long)send_us);
    shown_at_us = time_us_32();
}

// scene_logos_start: the scene's start: shows the first picture.
//
// What it does: asks which setup the scene was started with (scenes_setup_given), and unpacks
//   and sends the picture it chooses. What each setup means:
//     -1 (none given)   start at picture 0 and show them all in turn, two seconds each
//     0 or more         which picture, by its place in packed_pictures: show it and stay on
//                       it. A setup past the last picture goes round to the first again (the
//                       remainder after dividing by packed_pictures_count).
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), once,
//   just after copying this scene into RAM.
// Leaves: picture_number and in_turn set, and whatever unpack_and_send leaves.
void SCENE_CODE(logos, scene_logos_start)(void) {
    int setup = scenes_setup_given();
    if (setup >= 0) {
        in_turn = false;
        picture_number = setup % packed_pictures_count;
    }
    unpack_and_send(picture_number);
}

// scene_logos_poke: a poke from the tune changes the picture.
//
// What it does: unpacks and sends the picture the poke names, here and now, not at the next
//   frame: that takes a few repaints. A scene showing the pictures in turn carries on in turn
//   from this one.
// Parameters:
//   poke_number   the poke's number, which the loader hands on from the tune: 0 to 127. To this
//                 scene: which picture, by its place in packed_pictures (0 the first). One past
//                 the last picture goes round to the first again (the remainder after dividing by
//                 packed_pictures_count). Any value a uint8_t can hold is taken the same way.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), between
//   frames, while this scene plays.
// Leaves: picture_number changed, and whatever unpack_and_send leaves.
void SCENE_CODE(logos, scene_logos_poke)(uint8_t poke_number) {
    picture_number = poke_number % packed_pictures_count;
    unpack_and_send(picture_number);
}

// scene_logos_frame: one frame: waits, and changes picture when it is time.
//
// What it does: waits one repaint of the glass and sends nothing, unless the pictures are
//   being shown in turn and this one has had its SHOW_US (two seconds): then it unpacks and
//   sends the next (the first again after the last).
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), over
//   and over, after scene_logos_start.
// Leaves: when it changes picture, picture_number one on, and whatever unpack_and_send leaves.
void SCENE_CODE(logos, scene_logos_frame)(void) {
    // Nothing moves: one "frame" for each repaint of the glass, until it is time to change.
    screen_wait_for_line(0);
    if (in_turn && time_us_32() - shown_at_us >= SHOW_US) {
        picture_number = (picture_number + 1) % packed_pictures_count;
        unpack_and_send(picture_number);
    }
}
