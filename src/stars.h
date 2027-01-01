// stars.h: starfields, flying at you (3D) and sliding past (2D).
//
// Hardware-free. A starfield is the cheapest effect there is for a screen fed down a slow
// wire: a few hundred dots move each frame, and nothing else changes. So the whole screen can
// be covered at one frame for every repaint of the glass.
//
// THE 3D FIELD. Each star has a place in space: x (left and right), y (up and down) and z,
// how far away it is. Every frame z shrinks: the star comes nearer. Where it shows on the
// screen is the oldest trick in 3D: divide by the distance.
//
//     screen x = middle + x * STARS_ZOOM / z          (and the same for y)
//
// A far star (big z) sits near the middle and barely moves; as z shrinks the same x is
// divided by less, so the star slides outward faster and faster, which is exactly what
// flying through space looks like. Near stars are drawn brighter and bigger. One that leaves
// the screen, or gets too close, starts again far away.
//
// THE 2D FIELD. Three layers of stars sliding sideways: the near layer fast, big and bright,
// the far layer slow, small and dim ("parallax": how the near hedge rushes past a train
// window while the far hills crawl). A star that leaves one edge comes back at the other.
//
// A star is the same three numbers either way: in the 2D field x and y are its place on the
// screen and z is its layer, 1 (far) to 3 (near).
//
// Each frame the scene asks where every star shows now (a "spot"), and stars_list_changes
// turns "where they were" and "where they are" into a list of short runs of dots to send: rub
// out, then draw, in order down the screen so they can be sent just behind the glass's
// painting.
//
// WHERE THE DETAIL IS. Below, each function has a line or two saying what it is for. What
// each parameter means and what comes back are in the comment above the function itself, in
// stars.c.

#ifndef STARS_H
#define STARS_H

#include <stdbool.h>
#include <stdint.h>

// The 3D field's numbers. x, y and z are all counted in the same made-up unit of space; only
// their sizes next to each other matter.
//
// A star is born with x up to STARS_WIDE either side and y up to STARS_HIGH, at distance
// STARS_FAR. There it shows at most 448 x 256 / 1024 = 112 dots either side of the middle
// across, and 672 x 256 / 1024 = 168 dots either side down: the middle 70% of a 320 x 480
// screen each way. So plenty of stars are still on the screen when they get near and bright.
#define STARS_ZOOM 256     // the zoom: a star at distance 256 shows x dots from the middle
#define STARS_FAR 1024      // the distance a new star starts at: the furthest there is
#define STARS_NEAR 24       // a star that gets this close (or closer) starts again far away
#define STARS_WIDE 448      // the most a new star's x can be, either side of 0
#define STARS_HIGH 672      // the most a new star's y can be, either side of 0

// How many brightnesses a star can have: 1 (dimmest) to STARS_SHADES.
#define STARS_SHADES 7

// One star. The same three numbers mean different things in the two fields.
typedef struct {
    int16_t x;  // 3D: place in space left (below 0) or right of the middle, -STARS_WIDE to
                //     STARS_WIDE. 2D: the screen column of its left edge, 0 to width - 2.
    int16_t y;  // 3D: place in space above (below 0) or below the middle, -STARS_HIGH to
                //     STARS_HIGH. 2D: the screen row of its top edge, 0 to height - 2.
    int16_t distance_or_layer;  // 3D: how far away, STARS_NEAR + 1 to STARS_FAR. 2D: its layer, 1 (far, slow,
                //     dim), 2, or 3 (near, fast, bright).
} star_t;

// Where a star shows on the screen: a square of dots.
typedef struct {
    int16_t x, y;       // the square's top left corner: column x of row y
    uint8_t size;       // dots each way: 1 or 2. 0 means the star isn't on the screen
    uint8_t shade;      // its brightness, 1 (dimmest) to STARS_SHADES; 0 when size is 0
} stars_spot_t;

// One run of dots to send.
typedef struct {
    int16_t x, y;       // where the run starts: column x of row y
    uint8_t count;      // how many dots: 1 or 2
    uint8_t shade;      // 0 means rub out (put the background back); anything else means
                        // draw stars' dots of that brightness
} stars_run_t;

// Returns a number that looks random. The same starting state always gives the same numbers,
// so a field can be made again exactly (and tested).
uint32_t stars_random(uint32_t *random_state);

// The 3D field: scatters stars through the whole depth; moves them nearer (starting again far
// away any that pass STARS_NEAR or leave the screen); and says where one shows.
void stars_scatter_3d(star_t *stars, int star_count, uint32_t *random_state);
void stars_move_3d(star_t *stars, int star_count, int speed, int width, int height, uint32_t *random_state);
void stars_project_3d(const star_t *star, int width, int height, stars_spot_t *spot);

// The 2D field: scatters stars over the screen in three layers; slides them sideways, the
// near layers faster than the far; and says where one shows.
void stars_scatter_2d(star_t *stars, int star_count, int width, int height, uint32_t *random_state);
void stars_move_2d(star_t *stars, int star_count, int speed, int width);
void stars_project_2d(const star_t *star, stars_spot_t *spot);

// Makes the list of runs that turns the screen from where the stars were into where they are,
// in order down the screen. Returns how many runs there are.
int stars_list_changes(const stars_spot_t *old_spots, const stars_spot_t *new_spots, int star_count, int width,
                       int height, stars_run_t *runs, stars_run_t *spare, uint16_t *runs_per_row);

// Fills a table with the stars' colours, one for each brightness, from dim bluish grey to white.
void stars_make_colours(bool wire, uint16_t *colours);

#endif
