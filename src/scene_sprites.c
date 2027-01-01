// scene_sprites.c: animated sprites moving over a still picture, as a megademo scene
// (scenes.h, sprites.h, packed.h).
//
// A dozen small animated pictures fly about over one of the packed still pictures. The scene
// is told what to show by its setup (a cue from the tune: cues.h): which background, which
// sprite sheet, which path, how many. A poke from the tune changes the path.
//
// No picture of the whole screen is kept in the screen's own 16-bit form: there isn't the
// RAM for that beside the background. The room holds the background at one byte a dot, the
// sprite sheet, both tables of colours, and one row of real colours. Each frame:
//
//   1. every sprite moves along its path and steps on a frame of its animation;
//   2. for each sprite, the rectangle that holds where it was and where it is now is noted;
//   3. the rectangles are put in order down the screen, and each is sent just after the
//      glass's painting has gone past it, so none is ever seen half changed;
//   4. a rectangle is made a row at a time: the background's dots through its table, then
//      whatever part of any sprite crosses that row laid over them.
//
// So a frame costs a few thousand dots, not a whole screen, and runs at one frame for every
// repaint of the glass.

#include <stdbool.h>
#include <stdio.h>

#include "pico/stdlib.h"

#include "draw.h"
#include "packed.h"
#include "scenes.h"
#include "screen.h"
#include "sprites.h"
#include "stage.h"

// The most sprites at once, and the biggest sheet the room has space for (16 frames of 32 x 32).
#define MOST 16
#define SHEET_BYTES (16 * 32 * 32)

// How many frames of the scene each frame of a sprite's animation is shown for.
#define HOLD 4

// The setups: which packed picture is behind, which sprite sheet, which path, how many sprites.
// Cue 09 is setup 0, cue 0A is setup 1, cue 0B is setup 2 (cues.c).
#define SETUPS 3
static uint8_t SCENE_DATA(sprites, setups)[SETUPS][4] = {
    {3, 0, SPRITES_LEADER, 12},     // the city in the rain, gems following a leader
    {2, 1, SPRITES_RING, 12},       // the sunset, orbs in a ring
    {1, 0, SPRITES_SNAKE, 10},      // the hexagons, gems in a snake
};

// Which path the sprites are on, how many there are, and the count of frames.
static int SCENE_DATA(sprites, path) = SPRITES_LEADER;
static int SCENE_DATA(sprites, count) = 0;
static uint32_t SCENE_DATA(sprites, time) = 0;

// The room: the background and the sheet at one byte a dot, their colours in the wire's byte
// order, where each sprite is and which frame it shows, the rectangles to send, and one row.
static uint8_t SCENE_ROOM(sprites, ground)[STAGE_ACROSS * STAGE_DOWN];
static uint16_t SCENE_ROOM(sprites, ground_colours)[256];
static uint8_t SCENE_ROOM(sprites, sheet_numbers)[SHEET_BYTES];
static uint16_t SCENE_ROOM(sprites, sheet_colours)[256];
static sprites_sheet_t SCENE_ROOM(sprites, sheet);
static int16_t SCENE_ROOM(sprites, at_x)[MOST];
static int16_t SCENE_ROOM(sprites, at_y)[MOST];
static uint8_t SCENE_ROOM(sprites, showing)[MOST];
static rect_t SCENE_ROOM(sprites, parts)[2 * MOST];
static uint16_t SCENE_ROOM(sprites, row)[STAGE_ACROSS];

// Makes one rectangle of the screen, a row at a time, and sends it. Returns its bytes.
static uint32_t SCENE_CODE(sprites, send)(rect_t part) {
    screen_part_begin(part);
    for (int y = part.y; y < part.y + part.down; y++) {
        packed_row(ground + y * STAGE_ACROSS + part.x, ground_colours, part.across, row);
        for (int i = 0; i < count; i++) {
            sprites_row(&sheet, showing[i], at_x[i], at_y[i], y, part.x, part.across, row);
        }
        screen_part_dots(row, part.across);
    }
    screen_part_end();
    return (uint32_t)part.across * (uint32_t)part.down * 2;
}

// Puts every sprite where it belongs at this moment, showing the right frame.
static void SCENE_CODE(sprites, place_all)(void) {
    for (int i = 0; i < count; i++) {
        int x, y;
        sprites_place(path, i, count, time, STAGE_ACROSS, STAGE_DOWN, sheet.size, &x, &y);
        at_x[i] = (int16_t)x;
        at_y[i] = (int16_t)y;
        showing[i] = (uint8_t)((time / HOLD + (uint32_t)i) % (uint32_t)sheet.frames);
    }
}

void SCENE_CODE(sprites, scene_sprites_start)(void) {
    int setup = scenes_setup();
    const uint8_t *chosen = setups[setup >= 0 ? setup % SETUPS : 0];
    const packed_t *picture = &packed_pictures[chosen[0] % packed_count];
    const packed_t *sprite = &packed_sprites[chosen[1] % packed_sprites_count];
    path = chosen[2];
    count = chosen[3] > MOST ? MOST : chosen[3];

    // The background and the sheet, out of flash into the room.
    size_t got = packed_unpack(picture->packed, picture->packed_size, ground, sizeof ground);
    size_t sheet_size = (size_t)sprite->width * (size_t)sprite->height;
    size_t got_sheet = sheet_size <= sizeof sheet_numbers
                           ? packed_unpack(sprite->packed, sprite->packed_size, sheet_numbers, sizeof sheet_numbers)
                           : 0;
    if (got != sizeof ground || got_sheet != sheet_size || sprite->height == 0) {
        // The PC tests check every picture and sheet, so this can't happen.
        printf("sprites: picture %s or sheet %s did not unpack: nothing shown\n", picture->name, sprite->name);
        count = 0;
    }
    for (int i = 0; i < 256; i++) {
        ground_colours[i] = draw_wire_colour(picture->colours[i]);
        sheet_colours[i] = draw_wire_colour(sprite->colours[i]);
    }
    sheet.numbers = sheet_numbers;
    sheet.colours = sheet_colours;
    sheet.size = sprite->height;
    sheet.frames = sprite->height > 0 ? sprite->width / sprite->height : 1;

    // The first picture: the whole screen, sprites and all.
    place_all();
    const rect_t all = {0, 0, STAGE_ACROSS, STAGE_DOWN};
    send(all);
}

// A poke from the tune: the sprites take path number "value" (and round again after the last).
// They jump to their places on it at the next frame.
void SCENE_CODE(sprites, scene_sprites_poke)(uint8_t value) {
    path = value % SPRITES_PATHS;
}

void SCENE_CODE(sprites, scene_sprites_frame)(void) {
    const picture_t whole = {NULL, STAGE_ACROSS, STAGE_DOWN};   // only its size is used
    // 1 and 2: move everything, noting where each sprite was and is.
    rect_t was[MOST] = {{0, 0, 0, 0}};
    for (int i = 0; i < count; i++) {
        was[i] = (rect_t){at_x[i], at_y[i], sheet.size, sheet.size};
    }
    time++;
    place_all();
    int n = 0;
    for (int i = 0; i < count; i++) {
        rect_t now = {at_x[i], at_y[i], sheet.size, sheet.size};
        bool apart = now.x >= was[i].x + sheet.size || was[i].x >= now.x + sheet.size ||
                     now.y >= was[i].y + sheet.size || was[i].y >= now.y + sheet.size;
        // Usually one rectangle holds both places. After a jump, two small ones are less to send.
        const rect_t both[2] = {apart ? was[i] : draw_around(was[i], now), now};
        for (int k = 0; k < (apart ? 2 : 1); k++) {
            rect_t part = draw_inside(&whole, both[k]);
            if (part.across > 0 && part.down > 0) {
                parts[n++] = part;
            }
        }
    }
    if (n == 0) {
        screen_wait_for_line(0);    // nothing on the screen moved: keep to one frame a repaint
        return;
    }

    // 3: in order of their bottom edges, top of the screen first (few of them, so the simple
    // way: each is slid back past any that end lower).
    for (int i = 1; i < n; i++) {
        rect_t part = parts[i];
        int k = i;
        while (k > 0 && parts[k - 1].y + parts[k - 1].down > part.y + part.down) {
            parts[k] = parts[k - 1];
            k--;
        }
        parts[k] = part;
    }

    // 4: wait for the painting to pass the first, then send each once the painting has passed it.
    int first_bottom = parts[0].y + parts[0].down;
    screen_wait_for_line(first_bottom + 2 > 483 ? 483 : first_bottom + 2);
    uint64_t start_us = time_us_64();
    uint32_t line_ns = screen_line_ns();
    uint32_t bytes = 0;
    for (int i = 0; i < n; i++) {
        uint64_t clear_us = start_us + (uint64_t)(parts[i].y + parts[i].down - first_bottom) * line_ns / 1000;
        while (time_us_64() < clear_us) {
        }
        bytes += send(parts[i]);
    }
    scenes_sent((uint32_t)n, bytes, (uint32_t)(time_us_64() - start_us));
}
