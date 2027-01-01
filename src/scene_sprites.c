// scene_sprites.c: animated sprites moving over a still picture, as a megademo scene
// (scenes.h, sprites.h, packed.h).
//
// Ten or twelve small animated pictures fly about over one of the packed still pictures. The
// scene is told what to show by its setup (a cue from the tune: cues.h): which background,
// which sprite sheet, which path, how many. A poke from the tune changes the path.
//
// No picture of the whole screen is kept in the screen's own 16-bit form: there isn't the
// RAM for that beside the background. The room holds the background at one byte a dot, the
// sprite sheet, both tables of colours, and one row of real colours. Each frame:
//
//   1. every sprite moves along its path, and every fourth frame steps on a frame of its
//      animation;
//   2. for each sprite, the rectangle that holds where it was and where it is now is noted
//      (or, when it has jumped to a place clear of its old one, two rectangles: the old
//      place and the new. A poke that changes the path does that, and so does the snake
//      when a sprite goes off the right edge and round to the left);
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

// The most sprites at once, and the biggest sheet the room has space for, in bytes (one a
// dot): 16 frames of 32 x 32.
#define MAX_SPRITES 16
#define SHEET_BYTES (16 * 32 * 32)

// How many frames of the scene each frame of a sprite's animation is shown for.
#define FRAMES_PER_PICTURE 4

// How many setups there are.
#define SETUPS 3

// The setups, one to a line: setups[n] is setup n. Cue 09 is setup 0, cue 0A is setup 1, cue
// 0B is setup 2 (cues.c). The four numbers of a line, in order:
//
//   [0]  which packed picture is behind: its place in packed_pictures, from 0
//   [1]  which sprite sheet: its place in packed_sprites, from 0 (0 the gems, 1 the orbs)
//   [2]  which path the sprites start on: SPRITES_LEADER, SPRITES_RING or SPRITES_SNAKE
//   [3]  how many sprites: 1 to MAX_SPRITES (more is cut down to MAX_SPRITES)
static uint8_t SCENE_DATA(sprites, setups)[SETUPS][4] = {
    {3, 0, SPRITES_LEADER, 12},     // the city in the rain, gems following a leader
    {2, 1, SPRITES_RING, 12},       // the sunset, orbs in a ring
    {1, 0, SPRITES_SNAKE, 10},      // the hexagons, gems in a snake
};

// Which path the sprites are on (one of sprites.h's SPRITES_ names), how many sprites there
// are (0 to MAX_SPRITES), and how many frames the scene has played: the "moment" the paths
// and the animation are worked out from.
static int SCENE_DATA(sprites, path) = SPRITES_LEADER;
static int SCENE_DATA(sprites, sprite_count) = 0;
static uint32_t SCENE_DATA(sprites, frame_count) = 0;

// The room:
//   background           the picture behind, one byte a dot: a number 0 to 255, a row at a
//                        time from the top
//   background_colours   its table: the colour of each number, in the wire's byte order
//   sheet_numbers        the sprite sheet, one byte a dot (0 is see-through)
//   sheet_colours        its table, in the wire's byte order
//   sheet                those two with the sheet's sizes, as sprites_draw_row wants them
//   at_x, at_y           for each sprite, the column and row of its top left corner
//   anim_frame           for each sprite, which frame of the sheet it is showing
//   parts                this frame's rectangles to send: at most two for each sprite
//   row_dots             one row of real colours on its way to the screen
static uint8_t SCENE_ROOM(sprites, background)[STAGE_WIDTH * STAGE_HEIGHT];
static uint16_t SCENE_ROOM(sprites, background_colours)[256];
static uint8_t SCENE_ROOM(sprites, sheet_numbers)[SHEET_BYTES];
static uint16_t SCENE_ROOM(sprites, sheet_colours)[256];
static sprites_sheet_t SCENE_ROOM(sprites, sheet);
static int16_t SCENE_ROOM(sprites, at_x)[MAX_SPRITES];
static int16_t SCENE_ROOM(sprites, at_y)[MAX_SPRITES];
static uint8_t SCENE_ROOM(sprites, anim_frame)[MAX_SPRITES];
static rect_t SCENE_ROOM(sprites, parts)[2 * MAX_SPRITES];
static uint16_t SCENE_ROOM(sprites, row_dots)[STAGE_WIDTH];

// send_part: makes one rectangle of the screen and sends it.
//
// What it does: makes the rectangle a row at a time and sends it: the background's dots
//   through its table of colours, with every sprite that crosses them laid over, as the
//   sprites stand now (at_x, at_y, anim_frame). A later sprite covers an earlier one. It does
//   not wait for the painting: the caller chooses the moment.
// Parameters:
//   part   the rectangle, in dots (a rect_t, draw.h: x and y its top left corner, across and
//          down its size). It must be wholly on the screen (320 across, 480 down) and not
//          empty (not checked).
// Returns: how many bytes of dots it sent: two for each dot, so part.width x part.height x 2.
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: the room must be set up (scene_sprites_start) and the sprites placed
//   (place_all). Not between screen_part_begin and screen_part_end (it uses them itself).
// Leaves: row_dots holding the last row sent.
static uint32_t SCENE_CODE(sprites, send_part)(rect_t part) {
    screen_part_begin(part);
    for (int y = part.y; y < part.y + part.height; y++) {
        // This row of the rectangle: the background's numbers through its table of colours,
        // then each sprite in turn laid over (a later sprite covers an earlier one).
        packed_colour_row(background + y * STAGE_WIDTH + part.x, background_colours, part.width, row_dots);
        for (int i = 0; i < sprite_count; i++) {
            sprites_draw_row(&sheet, anim_frame[i], at_x[i], at_y[i], y, part.x, part.width, row_dots);
        }
        screen_part_dots(row_dots, part.width);
    }
    screen_part_end();
    return (uint32_t)part.width * (uint32_t)part.height * 2;
}

// place_all: works out where every sprite is at this moment.
//
// What it does: puts every sprite where its path (path) has it at this moment (frame_count),
//   showing the right frame of its animation. Nothing is drawn or sent.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: sheet must be set up, with at least one frame, and sprite_count set
//   (scene_sprites_start does both).
// Leaves: at_x, at_y and anim_frame filled in for sprites 0 to sprite_count - 1.
static void SCENE_CODE(sprites, place_all)(void) {
    for (int i = 0; i < sprite_count; i++) {
        int x, y;
        sprites_path_position(path, i, sprite_count, frame_count, STAGE_WIDTH, STAGE_HEIGHT, sheet.size, &x, &y);
        at_x[i] = (int16_t)x;
        at_y[i] = (int16_t)y;
        // The animation steps on one frame of the sheet every FRAMES_PER_PICTURE frames of the
        // scene, and goes round. Adding the sprite's own number puts each sprite one frame of
        // the animation ahead of the one before, so they don't all move as one.
        anim_frame[i] = (uint8_t)((frame_count / FRAMES_PER_PICTURE + (uint32_t)i) % (uint32_t)sheet.frames);
    }
}

// scene_sprites_start: the scene's start: unpacks what its setup names and sends the screen.
//
// What it does: asks which setup the scene was started with (scenes_setup_given), unpacks
//   that setup's background and sprite sheet from flash into the room, puts the sprites at
//   their first places, and sends the whole screen. What each setup means (a line of the
//   setups table above: which background, sheet, path and how many sprites):
//     0                 twelve gems following a leader over the city in the rain
//     1                 twelve orbs in a ring over the sunset
//     2                 ten gems in a snake over the hexagons
//     3 or more         goes round (3 is 0 again: the remainder after dividing by 3)
//     -1 (none given)   taken as setup 0
//   If the picture or the sheet does not unpack (the PC tests check them all, so this can't
//   happen) it prints that, and sends the screen with no sprites, from whatever the
//   background's memory then holds.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), once,
//   just after copying this scene into RAM.
// Leaves: the whole room set up for the frames: the background and the sheet with their
//   colours, path, sprite_count, and every sprite's place.
void SCENE_CODE(sprites, scene_sprites_start)(void) {
    int setup = scenes_setup_given();
    // chosen is the setup's line of the table: four numbers (the table's comment says which).
    const uint8_t *chosen = setups[setup >= 0 ? setup % SETUPS : 0];
    const packed_t *picture = &packed_pictures[chosen[0] % packed_pictures_count];  // [0] the picture
    const packed_t *sprite = &packed_sprites[chosen[1] % packed_sprites_count];     // [1] the sheet
    path = chosen[2];                                                               // [2] the path
    sprite_count = chosen[3] > MAX_SPRITES ? MAX_SPRITES : chosen[3];               // [3] how many

    // The background and the sheet, out of flash into the room.
    size_t got = packed_unpack(picture->packed, picture->packed_size, background, sizeof background);
    size_t sheet_size = (size_t)sprite->width * (size_t)sprite->height;
    size_t got_sheet = sheet_size <= sizeof sheet_numbers
                           ? packed_unpack(sprite->packed, sprite->packed_size, sheet_numbers, sizeof sheet_numbers)
                           : 0;
    // (A sheet narrower than it is tall holds no whole frame: place_all would divide by 0.)
    if (got != sizeof background || got_sheet != sheet_size || sprite->height <= 0 || sprite->width < sprite->height) {
        // The PC tests check every picture and sheet, so this can't happen.
        printf("sprites: picture %s or sheet %s did not unpack: nothing shown\n", picture->name, sprite->name);
        sprite_count = 0;
    }
    for (int i = 0; i < 256; i++) {
        background_colours[i] = draw_wire_colour(picture->colours[i]);
        sheet_colours[i] = draw_wire_colour(sprite->colours[i]);
    }
    // The sheet is one frame tall, and its frames are squares side by side: so its height is
    // a frame's size, and its width divided by its height is how many frames it has.
    sheet.numbers = sheet_numbers;
    sheet.colours = sheet_colours;
    sheet.size = sprite->height;
    sheet.frames = sprite->height > 0 ? sprite->width / sprite->height : 1;

    // The first picture: the whole screen, sprites and all.
    place_all();
    const rect_t all = {0, 0, STAGE_WIDTH, STAGE_HEIGHT};
    send_part(all);
}

// scene_sprites_poke: a poke from the tune changes the sprites' path.
//
// What it does: notes which path the sprites are to take. Nothing is drawn or sent here: they
//   jump to their places on it at the next frame.
// Parameters:
//   poke_number   the poke's number, which the loader hands on from the tune: 0 to 127. To this
//                 scene: 0 follow the leader, 1 the ring, 2 the snake, and round again after the
//                 last (3 is 0: the remainder after dividing by 3). Any value a uint8_t can hold is
//                 taken the same way.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), between
//   frames, while this scene plays.
// Leaves: path changed.
void SCENE_CODE(sprites, scene_sprites_poke)(uint8_t poke_number) {
    path = poke_number % SPRITES_PATH_COUNT;
}

// scene_sprites_frame: one frame: every sprite moves on.
//
// What it does: moves every sprite on, works out the rectangles that changed, and sends each
//   just after the glass's painting has gone past it (steps 1 to 4 at the top of this file).
//   Takes one repaint of the glass. Counts what it sent for the status line
//   (scenes_count_sent), unless nothing on the screen moved.
// Parameters: none.
// Returns: nothing (void).
// Runs from: the scenes' stretch of RAM, only while this scene plays (SCENE_CODE: scenes.h
//   says how).
// Before calling: only the loader calls this (scenes.c, through its table of scenes), over
//   and over, after scene_sprites_start.
// Leaves: frame_count one more, every sprite's place moved on, and parts holding this
//   frame's rectangles.
void SCENE_CODE(sprites, scene_sprites_frame)(void) {
    const picture_t screen_size = {NULL, STAGE_WIDTH, STAGE_HEIGHT};   // only its size is used
    // 1 and 2: move everything, noting where each sprite was and is.
    rect_t old_places[MAX_SPRITES] = {{0, 0, 0, 0}};
    for (int i = 0; i < sprite_count; i++) {
        old_places[i] = (rect_t){at_x[i], at_y[i], sheet.size, sheet.size};
    }
    frame_count++;
    place_all();
    int part_count = 0;     // how many rectangles are in parts so far
    for (int i = 0; i < sprite_count; i++) {
        rect_t new_place = {at_x[i], at_y[i], sheet.size, sheet.size};
        // apart: the old square and the new don't touch at all (one is wholly to the side of
        // the other, or wholly above or below it). Moving along a path a sprite goes a few
        // dots a frame, so they overlap. They are apart after a poke changed the path, and
        // when a sprite of the snake goes off the right edge and round to the left.
        bool apart = new_place.x >= old_places[i].x + sheet.size ||
                     old_places[i].x >= new_place.x + sheet.size ||
                     new_place.y >= old_places[i].y + sheet.size ||
                     old_places[i].y >= new_place.y + sheet.size;
        // Usually one rectangle holds both places. After a jump, two small ones are less to send.
        const rect_t both[2] = {apart ? old_places[i] : draw_rect_around(old_places[i], new_place), new_place};
        for (int k = 0; k < (apart ? 2 : 1); k++) {
            // Cut off whatever is off the screen (the snake's sprites walk off the edges).
            rect_t part = draw_rect_inside(&screen_size, both[k]);
            if (part.width > 0 && part.height > 0) {
                parts[part_count++] = part;
            }
        }
    }
    if (part_count == 0) {
        screen_wait_for_line(0);    // nothing on the screen moved: keep to one frame a repaint
        return;
    }

    // 3: in order of their bottom edges, top of the screen first (few of them, so the simple
    // way, an "insertion sort": each is slid back past any that end lower).
    for (int i = 1; i < part_count; i++) {
        rect_t part = parts[i];
        int k = i;
        while (k > 0 && parts[k - 1].y + parts[k - 1].height > part.y + part.height) {
            parts[k] = parts[k - 1];
            k--;
        }
        parts[k] = part;
    }

    // 4: wait for the painting to pass the first, then send each once the painting has passed it.
    // first_bottom is the row just below the first rectangle. The wait is for 2 lines past
    // that (or the repaint's very last line, if that would be off the end). From then on the
    // painting's place is worked out from the clock: it takes line_ns (thousand-millionths of
    // a second) a line, so it is 2 lines past a rectangle whose bottom is so many rows
    // further down at clear_us (millionths: hence the 1000).
    int first_bottom = parts[0].y + parts[0].height;
    screen_wait_for_line(first_bottom + 2 > SCREEN_LAST_LINE ? SCREEN_LAST_LINE : first_bottom + 2);
    uint64_t start_us = time_us_64();
    uint32_t line_ns = screen_ns_per_line();
    uint32_t bytes = 0;
    for (int i = 0; i < part_count; i++) {
        uint64_t clear_us = start_us + (uint64_t)(parts[i].y + parts[i].height - first_bottom) * line_ns / 1000;
        while (time_us_64() < clear_us) {
        }
        bytes += send_part(parts[i]);
    }
    scenes_count_sent((uint32_t)part_count, bytes, (uint32_t)(time_us_64() - start_us));
}
