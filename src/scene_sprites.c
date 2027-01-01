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
//
// Setups (cue 09 is setup 0, and so on): 0, twelve gems following a leader over the city
//   (picture 3, mirage); 1, twelve orbs in a ring over the sunset (2, sundial); 2, ten gems in
//   a snake over the hexagons (1, hexacore). Poke: the path, 0 leader, 1 ring, 2 snake.
// The sums (sprites.h): every path is sines and cosines of the time. A ring is cosine for x
//   and sine for y. Follow-the-leader is one wave for x and a quicker one for y, which draws
//   a looping figure, with each sprite a few frames behind the one in front.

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
#define MAX_SPRITES 16
#define SHEET_BYTES (16 * 32 * 32)

// How many frames of the scene each frame of a sprite's animation is shown for.
#define FRAMES_PER_PICTURE 4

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
static uint32_t SCENE_DATA(sprites, frame_count) = 0;

// The room: the background and the sheet at one byte a dot, their colours in the wire's byte
// order, where each sprite is and which frame it shows, the rectangles to send, and one row.
static uint8_t SCENE_ROOM(sprites, background)[STAGE_ACROSS * STAGE_DOWN];
static uint16_t SCENE_ROOM(sprites, background_colours)[256];
static uint8_t SCENE_ROOM(sprites, sheet_numbers)[SHEET_BYTES];
static uint16_t SCENE_ROOM(sprites, sheet_colours)[256];
static sprites_sheet_t SCENE_ROOM(sprites, sheet);
static int16_t SCENE_ROOM(sprites, at_x)[MAX_SPRITES];
static int16_t SCENE_ROOM(sprites, at_y)[MAX_SPRITES];
static uint8_t SCENE_ROOM(sprites, anim_frame)[MAX_SPRITES];
static rect_t SCENE_ROOM(sprites, parts)[2 * MAX_SPRITES];
static uint16_t SCENE_ROOM(sprites, row)[STAGE_ACROSS];

// Makes one rectangle of the screen, a row at a time, and sends it. Returns its bytes.
static uint32_t SCENE_CODE(sprites, send_part)(rect_t part) {
    screen_part_begin(part);
    for (int y = part.y; y < part.y + part.down; y++) {
        packed_colour_row(background + y * STAGE_ACROSS + part.x, background_colours, part.across, row);
        for (int i = 0; i < count; i++) {
            sprites_draw_row(&sheet, anim_frame[i], at_x[i], at_y[i], y, part.x, part.across, row);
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
        sprites_path_position(path, i, count, frame_count, STAGE_ACROSS, STAGE_DOWN, sheet.size, &x, &y);
        at_x[i] = (int16_t)x;
        at_y[i] = (int16_t)y;
        anim_frame[i] = (uint8_t)((frame_count / FRAMES_PER_PICTURE + (uint32_t)i) % (uint32_t)sheet.frames);
    }
}

void SCENE_CODE(sprites, scene_sprites_start)(void) {
    int setup = scenes_setup_given();
    const uint8_t *chosen = setups[setup >= 0 ? setup % SETUPS : 0];
    const packed_t *picture = &packed_pictures[chosen[0] % packed_pictures_count];
    const packed_t *sprite = &packed_sprites[chosen[1] % packed_sprites_count];
    path = chosen[2];
    count = chosen[3] > MAX_SPRITES ? MAX_SPRITES : chosen[3];

    // The background and the sheet, out of flash into the room.
    size_t got = packed_unpack(picture->packed, picture->packed_size, background, sizeof background);
    size_t sheet_size = (size_t)sprite->width * (size_t)sprite->height;
    size_t got_sheet = sheet_size <= sizeof sheet_numbers
                           ? packed_unpack(sprite->packed, sprite->packed_size, sheet_numbers, sizeof sheet_numbers)
                           : 0;
    if (got != sizeof background || got_sheet != sheet_size || sprite->height == 0) {
        // The PC tests check every picture and sheet, so this can't happen.
        printf("sprites: picture %s or sheet %s did not unpack: nothing shown\n", picture->name, sprite->name);
        count = 0;
    }
    for (int i = 0; i < 256; i++) {
        background_colours[i] = draw_wire_colour(picture->colours[i]);
        sheet_colours[i] = draw_wire_colour(sprite->colours[i]);
    }
    sheet.numbers = sheet_numbers;
    sheet.colours = sheet_colours;
    sheet.size = sprite->height;
    sheet.frames = sprite->height > 0 ? sprite->width / sprite->height : 1;

    // The first picture: the whole screen, sprites and all.
    place_all();
    const rect_t all = {0, 0, STAGE_ACROSS, STAGE_DOWN};
    send_part(all);
}

// A poke from the tune: the sprites take path number "value" (and round again after the last).
// They jump to their places on it at the next frame.
void SCENE_CODE(sprites, scene_sprites_poke)(uint8_t value) {
    path = value % SPRITES_PATH_COUNT;
}

void SCENE_CODE(sprites, scene_sprites_frame)(void) {
    const picture_t screen_size = {NULL, STAGE_ACROSS, STAGE_DOWN};   // only its size is used
    // 1 and 2: move everything, noting where each sprite was and is.
    rect_t was[MAX_SPRITES] = {{0, 0, 0, 0}};
    for (int i = 0; i < count; i++) {
        was[i] = (rect_t){at_x[i], at_y[i], sheet.size, sheet.size};
    }
    frame_count++;
    place_all();
    int n = 0;
    for (int i = 0; i < count; i++) {
        rect_t now = {at_x[i], at_y[i], sheet.size, sheet.size};
        bool apart = now.x >= was[i].x + sheet.size || was[i].x >= now.x + sheet.size ||
                     now.y >= was[i].y + sheet.size || was[i].y >= now.y + sheet.size;
        // Usually one rectangle holds both places. After a jump, two small ones are less to send.
        const rect_t both[2] = {apart ? was[i] : draw_rect_around(was[i], now), now};
        for (int k = 0; k < (apart ? 2 : 1); k++) {
            rect_t part = draw_rect_inside(&screen_size, both[k]);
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
    screen_wait_for_line(first_bottom + 2 > SCREEN_LAST_LINE ? SCREEN_LAST_LINE : first_bottom + 2);
    uint64_t start_us = time_us_64();
    uint32_t line_ns = screen_ns_per_line();
    uint32_t bytes = 0;
    for (int i = 0; i < n; i++) {
        uint64_t clear_us = start_us + (uint64_t)(parts[i].y + parts[i].down - first_bottom) * line_ns / 1000;
        while (time_us_64() < clear_us) {
        }
        bytes += send_part(parts[i]);
    }
    scenes_count_sent((uint32_t)n, bytes, (uint32_t)(time_us_64() - start_us));
}
