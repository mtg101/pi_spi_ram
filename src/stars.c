// stars.c: starfields. See stars.h, which says how the two fields work; the comments here say
// how to call each function and walk through the sums.

#include "stars.h"

#include "draw.h"
#include "ram.h"

// stars_random: makes the next number that looks random.
//
// What it does: scrambles the number it is carrying and hands the new one back. The same
//   starting state always gives the same run of numbers.
// Parameters:
//   random_state   the number it carries from one call to the next (read and written; not
//                  NULL: not checked). Set it to anything but 0 before the first call (0
//                  would give 0 for ever); each call changes it.
// Returns: the new number: any 32-bit number but 0 (given a state that was not 0).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
uint32_t __not_in_flash_func(stars_random)(uint32_t *random_state) {
    // "Xorshift": three shifts and exclusive-ors scramble the number thoroughly enough for
    // scattering stars, and it never lands on 0 unless it starts there. The shifts 13, 17 and
    // 5 are the standard ones for 32 bits (George Marsaglia's, 2003): with them the numbers go
    // through every value but 0 before they repeat.
    uint32_t x = *random_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *random_state = x;
    return x;
}

// either_way: makes a random whole number either side of 0.
//
// What it does: takes the next random number and brings it into the range -reach to reach,
//   both ends counted.
// Parameters:
//   random_state   as for stars_random: it is moved on by one number
//   reach          how far either side of 0 the answer can be: 0 to 32,767. Anything else is
//                  not checked, and the answer then means nothing.
// Returns: the number, -reach to reach.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static int16_t __not_in_flash_func(either_way)(uint32_t *random_state, int reach) {
    // The remainder after dividing by 2 x reach + 1 is 0 to 2 x reach: that many different
    // answers. Taking reach away puts 0 in the middle of them.
    return (int16_t)((int)(stars_random(random_state) % (uint32_t)(2 * reach + 1)) - reach);
}

// stars_scatter_3d: scatters the 3D field.
//
// What it does: gives every star a random place in space, at every distance from just beyond
//   STARS_NEAR out to STARS_FAR, so the field is full from the first frame. x is within
//   STARS_WIDE either side of 0 and y within STARS_HIGH.
// Parameters:
//   stars          the stars to set (written; not NULL: not checked). It must hold
//                  star_count stars: all of them are overwritten.
//   star_count     how many stars there are. 0 or less sets none.
//   random_state   as for stars_random: it is moved on by three numbers a star
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(stars_scatter_3d)(star_t *stars, int star_count, uint32_t *random_state) {
    for (int i = 0; i < star_count; i++) {
        stars[i].x = either_way(random_state, STARS_WIDE);
        stars[i].y = either_way(random_state, STARS_HIGH);
        // The remainder is 0 to 999, so z is 25 to 1,024: STARS_NEAR + 1 to STARS_FAR.
        stars[i].distance_or_layer = (int16_t)(STARS_NEAR + 1 + stars_random(random_state) % (STARS_FAR - STARS_NEAR));
    }
}

// stars_project_3d: says where one star of the 3D field shows on the screen.
//
// What it does: works out the star's place on the screen by perspective (dividing by its
//   distance), and from its distance how big and how bright it is: 2 dots each way when it is
//   in the nearest third, brighter the nearer it is. The star itself is not changed.
// Parameters:
//   star     the star: its x, y and z in space (stars.h). Read only; not NULL (not checked).
//            z is meant to be 1 to STARS_FAR. Below 1 the star is "not showing". Above
//            STARS_FAR is not checked: the shade can come out wrong.
//   width    the screen's width in dots. Any number: a star can't show on a screen of 0 or
//            less.
//   height   the screen's height in dots, the same
//   spot     filled in (written; not NULL: not checked): the top left corner of the star's
//            square, its size (1 or 2 dots each way) and its shade (1 to STARS_SHADES). If
//            any of the square would be off the screen, or z is below 1, everything in spot
//            is 0: size 0 means "not showing".
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(stars_project_3d)(const star_t *star, int width, int height, stars_spot_t *spot) {
    spot->size = 0;
    spot->shade = 0;
    spot->x = spot->y = 0;
    if (star->distance_or_layer < 1) {
        return;
    }
    // Near stars are two dots each way: those in the nearest third, z below 1024 / 3 = 341.
    int size = star->distance_or_layer < STARS_FAR / 3 ? 2 : 1;
    // Divide by the distance: all of perspective. The star's x is how far it is from the
    // middle at distance STARS_ZOOM (256). Twice as far away (z = 512) it shows half as far
    // from the middle; half as far away (z = 128), twice as far. y is the same sum with the
    // screen's height: so x = 100, y = -50 at z = 512 shows 50 dots right of the middle and 25
    // above it. The multiplying is done first, so nothing is lost to whole-number division.
    int x = width / 2 + star->x * STARS_ZOOM / star->distance_or_layer;
    int y = height / 2 + star->y * STARS_ZOOM / star->distance_or_layer;
    if (x < 0 || y < 0 || x + size > width || y + size > height) {
        return;
    }
    // The shade: 1 at the far end, one more for every 73 of distance covered (1024 / 14),
    // and held at STARS_SHADES (7) from z = 585 inward. That is full brightness after 43% of
    // the way in, not at the very end: most stars are far off at any moment, and would all be
    // dim otherwise.
    int shade = 1 + (STARS_FAR - star->distance_or_layer) * 2 * STARS_SHADES / STARS_FAR;
    spot->x = (int16_t)x;
    spot->y = (int16_t)y;
    spot->size = (uint8_t)size;
    spot->shade = (uint8_t)(shade > STARS_SHADES ? STARS_SHADES : shade);
}

// stars_move_3d: moves every star of the 3D field one frame nearer.
//
// What it does: takes speed off every star's distance. A star that comes as close as
//   STARS_NEAR, or whose square is no longer wholly on the screen, is made into a new star: a
//   random x and y, at distance STARS_FAR.
// Parameters:
//   stars          the field (read and written; not NULL: not checked). Every star's z
//                  changes (or all three numbers, for a new star).
//   star_count     how many stars there are. 0 or less moves none.
//   speed          how much z shrinks this frame, in the same units as z: 0 or more (the
//                  scene uses 3 to 32). Below 0 is not checked.
//   width, height  the screen's width and height in dots, for telling when a star has left
//   random_state   as for stars_random: moved on by two numbers for each new star
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(stars_move_3d)(star_t *stars, int star_count, int speed, int width, int height,
                                        uint32_t *random_state) {
    for (int i = 0; i < star_count; i++) {
        int z = stars[i].distance_or_layer - speed;
        // The spot is only used to ask "is it still on the screen?": size 0 says no. It
        // starts as 0, so a star that is too close (and is never asked about) counts as gone.
        stars_spot_t spot = {0, 0, 0, 0};
        if (z > STARS_NEAR) {
            stars[i].distance_or_layer = (int16_t)z;
            stars_project_3d(&stars[i], width, height, &spot);
        }
        if (spot.size == 0) {
            // Too close, or off the edge: a new star, far away.
            stars[i].x = either_way(random_state, STARS_WIDE);
            stars[i].y = either_way(random_state, STARS_HIGH);
            stars[i].distance_or_layer = STARS_FAR;
        }
    }
}

// stars_scatter_2d: scatters the 2D field.
//
// What it does: gives every star a random place on the screen and a layer. A near star is two
//   dots each way, so every star is kept a dot clear of the right and bottom edges.
// Parameters:
//   stars          the stars to set (written; not NULL: not checked): all of them are
//                  overwritten. x and y become a place on the screen (x 0 to width - 2, y 0
//                  to height - 2), z the layer: 1, 2, 3, 1, 2, 3 and so on down the list.
//   star_count     how many stars there are. 0 or less sets none.
//   width, height  the screen's width and height in dots: each at least 2. 1 is divided by
//                  zero, and less means nothing: not checked.
//   random_state   as for stars_random: it is moved on by two numbers a star
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(stars_scatter_2d)(star_t *stars, int star_count, int width, int height,
                                           uint32_t *random_state) {
    for (int i = 0; i < star_count; i++) {
        stars[i].distance_or_layer = (int16_t)(1 + i % 3);      // the layers take turns: a third of the stars each
        // A near star is two dots each way: kept a dot clear of the right and bottom edges.
        // So x is 0 to width - 2 and y is 0 to height - 2.
        stars[i].x = (int16_t)(stars_random(random_state) % (uint32_t)(width - 1));
        stars[i].y = (int16_t)(stars_random(random_state) % (uint32_t)(height - 1));
    }
}

// stars_move_2d: slides every star of the 2D field sideways by one frame's worth.
//
// What it does: moves each star along its row, the nearer layers faster. A star that goes off
//   one edge comes back on at the other, on the same row.
// Parameters:
//   stars        the field (read and written; not NULL: not checked). Only each star's x
//                changes. A star's z is its layer: 3 or more moves as layer 3, 2 as layer 2,
//                anything else as layer 1.
//   star_count   how many stars there are. 0 or less moves none.
//   speed        dots a frame that layer 1 (the far one) moves to the LEFT. Layer 2 moves
//                twice that and layer 3 four times. Below zero slides them to the right.
//   width        the screen's width in dots, as given to stars_scatter_2d: at least 2. 1 is
//                divided by zero, and less means nothing: not checked.
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(stars_move_2d)(star_t *stars, int star_count, int speed, int width) {
    int track = width - 1;     // how many columns a star's left edge can be in: 0 to width - 2
    for (int i = 0; i < star_count; i++) {
        int step = speed * (stars[i].distance_or_layer >= 3 ? 4 : stars[i].distance_or_layer == 2 ? 2 : 1);
        // Going round: the remainder after dividing by the track's length. C's % gives an
        // answer below zero for a number below zero, so one track's length is added back.
        int x = (stars[i].x - step) % track;
        stars[i].x = (int16_t)(x < 0 ? x + track : x);
    }
}

// stars_project_2d: says where one star of the 2D field shows, how big and how bright.
//
// What it does: copies the star's place and turns its layer into a size and a shade. Nothing
//   to work out: its x and y are already a place on the screen.
// Parameters:
//   star   the star: x and y its place, z its layer, 1 to 3 (3 or more counts as layer 3,
//          anything under 2 as layer 1). Read only; not NULL (not checked).
//   spot   filled in (written; not NULL: not checked): the same x and y; layer 3 is 2 dots
//          each way and the brightest shade (STARS_SHADES, 7), layer 2 is 1 dot at shade 4,
//          layer 1 is 1 dot at shade 2
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(stars_project_2d)(const star_t *star, stars_spot_t *spot) {
    spot->x = star->x;
    spot->y = star->y;
    spot->size = star->distance_or_layer >= 3 ? 2 : 1;
    spot->shade = star->distance_or_layer >= 3 ? STARS_SHADES : star->distance_or_layer == 2 ? 4 : 2;
}

// add_spot: adds the runs for one spot to the end of a list.
//
// What it does: adds one run for each row of the spot's square that is on the screen, cut
//   off at the screen's left and right edges. A square wholly off the screen adds nothing.
// Parameters:
//   spot           the square (read only; not NULL: not checked); one of size 0 adds nothing
//   shade          what to put in each run's shade: 0 for rubbing out, 1 to STARS_SHADES for
//                  drawing. It is copied as it is (not checked).
//   width, height  the screen's width and height in dots
//   runs           the list being built (written; not NULL: not checked). It must have room
//                  for up to spot->size more runs after run_count (not checked).
//   run_count      how many runs are in the list already: the new ones go in from here
//   runs_per_row   a count for each row of the screen, down of them (written): 1 is added to
//                  the count of the row each new run is on
// Returns: the new length of the list: run_count plus the runs added.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
static int __not_in_flash_func(add_spot)(const stars_spot_t *spot, uint8_t shade, int width, int height,
                                         stars_run_t *runs, int run_count, uint16_t *runs_per_row) {
    // The columns of the square that are on the screen: left is the first, right is one past
    // the last.
    int left = spot->x < 0 ? 0 : spot->x;
    int right = spot->x + spot->size > width ? width : spot->x + spot->size;
    if (right <= left) {
        return run_count;
    }
    for (int y = spot->y; y < spot->y + spot->size; y++) {
        if (y < 0 || y >= height) {
            continue;
        }
        runs[run_count].x = (int16_t)left;
        runs[run_count].y = (int16_t)y;
        runs[run_count].count = (uint8_t)(right - left);
        runs[run_count].shade = shade;
        runs_per_row[y]++;
        run_count++;
    }
    return run_count;
}

// stars_list_changes: lists the runs that turn last frame's stars into this frame's.
//
// What it does: for every star whose place, size or brightness changed: its old square rubbed
//   out and its new one drawn, cut off at the screen's edges. A star that looks the same adds
//   nothing. The runs are then sorted into order down the screen.
// Parameters:
//   old_spots      where each star showed last frame (size 0: it didn't). Read only.
//   new_spots      where each shows now; star number i is the same star in both lists. Read
//                  only.
//   star_count     how many spots are in each list. 0 or less gives an empty list.
//   width, height  the screen's width and height in dots
//   runs          where the finished list goes (written): room for 4 x star_count runs (a
//                  star's square is at most 2 rows, once rubbed out and once drawn)
//   spare          workspace for the sorting, as big as runs. What is left in it means
//                  nothing.
//   runs_per_row   more workspace for the sorting: room for down + 1 numbers (one for each
//                  row, and one more that is cleared but never used). What is left in it
//                  means nothing.
// Returns: how many runs are in the list. They are in order down the screen, and within a row
//   every rubbing-out comes before any drawing, so one star's rubbing out can't leave a hole
//   in another.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: none of the five pointers may be NULL, and the spots' sizes must be 0 to 2,
//   as stars_project_3d and stars_project_2d make them (not checked).
int __not_in_flash_func(stars_list_changes)(const stars_spot_t *old_spots, const stars_spot_t *new_spots,
                                            int star_count, int width, int height, stars_run_t *runs,
                                            stars_run_t *spare, uint16_t *runs_per_row) {
    for (int y = 0; y <= height; y++) {
        runs_per_row[y] = 0;
    }
    // Every rubbing-out first (pass 0), then every drawing (pass 1), into the spare list,
    // counting how many runs land on each row.
    int run_count = 0;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < star_count; i++) {
            bool same = old_spots[i].size == new_spots[i].size && old_spots[i].shade == new_spots[i].shade &&
                        (old_spots[i].size == 0 ||
                         (old_spots[i].x == new_spots[i].x && old_spots[i].y == new_spots[i].y));
            if (same) {
                continue;   // it looks exactly as it did: nothing to send
            }
            if (pass == 0) {
                run_count = add_spot(&old_spots[i], 0, width, height, spare, run_count, runs_per_row);
            } else {
                run_count = add_spot(&new_spots[i], new_spots[i].shade, width, height, spare, run_count,
                                     runs_per_row);
            }
        }
    }
    // Then into order down the screen, with a "counting sort": no run is ever compared with
    // another. The counts say how many runs each row has, so adding them up from the top says
    // where each row's runs must start in the finished list: runs_per_row[y] is changed from
    // "how many on row y" to "where row y's runs start".
    uint16_t start = 0;
    for (int y = 0; y <= height; y++) {
        uint16_t runs_here = runs_per_row[y];
        runs_per_row[y] = start;
        start = (uint16_t)(start + runs_here);
    }
    // Each run is then dropped into its row's next free place, and that place moves on one.
    // Runs of one row keep the order they had, so rubbing-out stays ahead of drawing.
    for (int i = 0; i < run_count; i++) {
        runs[runs_per_row[spare[i].y]++] = spare[i];
    }
    return run_count;
}

// stars_make_colours: fills the table of the stars' colours.
//
// What it does: works out a colour for each shade. colours[0] is black (never used to draw:
//   shade 0 means rub out); colours[1] to colours[STARS_SHADES] go from a dim bluish grey up
//   to plain white.
// Parameters:
//   wire      true: each colour's bytes are changed over, ready to send (draw_wire_colour),
//             which is what a scene wants. false: ordinary colours, for the PC's tests.
//   colours   the table to fill (written; not NULL: not checked): room for STARS_SHADES + 1
//             colours
// Returns: nothing (void).
// Runs from: RAM (__not_in_flash_func: ram.h says how).
void __not_in_flash_func(stars_make_colours)(bool wire, uint16_t *colours) {
    for (int shade = 0; shade <= STARS_SHADES; shade++) {
        // From a dim grey to white, with a little extra blue while dim. Each of red, green
        // and blue is 0 to 255. Red and green are the same "level": 101 for shade 1, rising
        // evenly to 255 for shade 7. Blue is 40 more, stopped at 255.
        int level = shade == 0 ? 0 : 76 + 179 * shade / STARS_SHADES;
        int blue = shade == 0 ? 0 : (level + 40 > 255 ? 255 : level + 40);
        uint16_t colour = draw_colour((uint8_t)level, (uint8_t)level, (uint8_t)blue);
        colours[shade] = wire ? draw_wire_colour(colour) : colour;
    }
}
