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
//     screen x = middle + x * STARS_FOCAL / z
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
// Each frame the scene asks where every star shows now (a "spot"), and stars_runs turns "where
// they were" and "where they are" into a list of short runs of dots to send: rub out, then
// draw, in order down the screen so they can be sent just behind the glass's painting.

#ifndef STARS_H
#define STARS_H

#include <stdbool.h>
#include <stdint.h>

// The 3D field's numbers. A star is born with x up to STARS_WIDE either side and y up to
// STARS_HIGH, at distance STARS_FAR: there it shows in the middle two thirds of a 320 x 480
// screen, so that plenty of stars are still on the screen when they get near and bright.
#define STARS_FOCAL 256
#define STARS_FAR 1024
#define STARS_NEAR 24
#define STARS_WIDE 448
#define STARS_HIGH 672

// How many brightnesses a star can have: 1 (dimmest) to STARS_SHADES.
#define STARS_SHADES 7

typedef struct {
    int16_t x, y, z;
} star_t;

// Where a star shows on the screen: the top left corner of a square "size" dots each way.
// Size 0 means it isn't on the screen.
typedef struct {
    int16_t x, y;
    uint8_t size;
    uint8_t shade;
} stars_spot_t;

// One run of dots to send, on row y from column x. shade 0 means rub out (put the background
// back); anything else means draw stars' dots of that brightness.
typedef struct {
    int16_t x, y;
    uint8_t count;
    uint8_t shade;
} stars_run_t;

// A number that looks random, from a state that must not be 0. The same state always gives
// the same numbers, so a field can be made again exactly (and tested).
uint32_t stars_random(uint32_t *state);

// The 3D field: scatters stars through the whole depth; moves them "speed" nearer (starting
// again far away any that pass STARS_NEAR or leave an across x down screen); and says where
// one shows.
void stars_scatter_3d(star_t *stars, int count, uint32_t *state);
void stars_fly(star_t *stars, int count, int speed, int across, int down, uint32_t *state);
void stars_spot_3d(const star_t *star, int across, int down, stars_spot_t *spot);

// The 2D field: scatters stars over the screen in three layers; slides them sideways, layer
// 1 by "speed" dots, layer 2 by twice that and layer 3 by four times (a speed below zero
// slides them the other way); and says where one shows.
void stars_scatter_2d(star_t *stars, int count, int across, int down, uint32_t *state);
void stars_drift(star_t *stars, int count, int speed, int across);
void stars_spot_2d(const star_t *star, stars_spot_t *spot);

// Makes the list of runs that turns the screen from "was" into "now" (count spots each): for
// every star that moved, its old square rubbed out and its new one drawn, cut off at the
// screen's edges. The list comes back in order down the screen, and within a row every
// rubbing-out comes before any drawing, so one star's rubbing out can't leave a hole in
// another. runs and spare each need room for 4 x count runs (a star is at most 2 rows, twice);
// rows needs down + 1 numbers. Returns how many runs there are.
int stars_runs(const stars_spot_t *was, const stars_spot_t *now, int count, int across, int down,
               stars_run_t *runs, stars_run_t *spare, uint16_t *rows);

// The stars' colours: a table of STARS_SHADES + 1, from black (0, never used to draw) up to
// a slightly blue white. wire true: bytes changed over, ready to send.
void stars_colours(bool wire, uint16_t *colours);

#endif
