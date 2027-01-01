// stars.c: starfields. See stars.h.

#include "stars.h"

#include "draw.h"
#include "ram.h"

uint32_t __not_in_flash_func(stars_random)(uint32_t *state) {
    // "Xorshift": three shifts and exclusive-ors scramble the number thoroughly enough for
    // scattering stars, and it never lands on 0 unless it starts there.
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

// A random whole number from -reach to reach.
static int16_t __not_in_flash_func(either_way)(uint32_t *state, int reach) {
    return (int16_t)((int)(stars_random(state) % (uint32_t)(2 * reach + 1)) - reach);
}

void __not_in_flash_func(stars_scatter_3d)(star_t *stars, int count, uint32_t *state) {
    for (int i = 0; i < count; i++) {
        stars[i].x = either_way(state, STARS_WIDE);
        stars[i].y = either_way(state, STARS_HIGH);
        stars[i].z = (int16_t)(STARS_NEAR + 1 + stars_random(state) % (STARS_FAR - STARS_NEAR));
    }
}

void __not_in_flash_func(stars_project_3d)(const star_t *star, int across, int down, stars_spot_t *spot) {
    spot->size = 0;
    spot->shade = 0;
    spot->x = spot->y = 0;
    if (star->z < 1) {
        return;
    }
    // Divide by the distance. Near stars are two dots each way.
    int size = star->z < STARS_FAR / 3 ? 2 : 1;
    int x = across / 2 + star->x * STARS_FOCAL / star->z;
    int y = down / 2 + star->y * STARS_FOCAL / star->z;
    if (x < 0 || y < 0 || x + size > across || y + size > down) {
        return;
    }
    // Full brightness by half way in: most stars are far off at any moment, and would all be dim.
    int shade = 1 + (STARS_FAR - star->z) * 2 * STARS_SHADES / STARS_FAR;
    spot->x = (int16_t)x;
    spot->y = (int16_t)y;
    spot->size = (uint8_t)size;
    spot->shade = (uint8_t)(shade > STARS_SHADES ? STARS_SHADES : shade);
}

void __not_in_flash_func(stars_move_3d)(star_t *stars, int count, int speed, int across, int down, uint32_t *state) {
    for (int i = 0; i < count; i++) {
        int z = stars[i].z - speed;
        stars_spot_t spot = {0, 0, 0, 0};
        if (z > STARS_NEAR) {
            stars[i].z = (int16_t)z;
            stars_project_3d(&stars[i], across, down, &spot);
        }
        if (spot.size == 0) {
            // Too close, or off the edge: a new star, far away.
            stars[i].x = either_way(state, STARS_WIDE);
            stars[i].y = either_way(state, STARS_HIGH);
            stars[i].z = STARS_FAR;
        }
    }
}

void __not_in_flash_func(stars_scatter_2d)(star_t *stars, int count, int across, int down, uint32_t *state) {
    for (int i = 0; i < count; i++) {
        stars[i].z = (int16_t)(1 + i % 3);      // the layers take turns: a third of the stars each
        // A near star is two dots each way: kept a dot clear of the right and bottom edges.
        stars[i].x = (int16_t)(stars_random(state) % (uint32_t)(across - 1));
        stars[i].y = (int16_t)(stars_random(state) % (uint32_t)(down - 1));
    }
}

void __not_in_flash_func(stars_move_2d)(star_t *stars, int count, int speed, int across) {
    int track = across - 1;     // the columns a star's left edge can be in
    for (int i = 0; i < count; i++) {
        int step = speed * (stars[i].z >= 3 ? 4 : stars[i].z == 2 ? 2 : 1);
        int x = (stars[i].x - step) % track;
        stars[i].x = (int16_t)(x < 0 ? x + track : x);
    }
}

void __not_in_flash_func(stars_project_2d)(const star_t *star, stars_spot_t *spot) {
    spot->x = star->x;
    spot->y = star->y;
    spot->size = star->z >= 3 ? 2 : 1;
    spot->shade = star->z >= 3 ? STARS_SHADES : star->z == 2 ? 4 : 2;
}

// Adds the runs for one spot to the list (one run for each of its rows that is on the
// screen), counting them by row as it goes. Returns the new length of the list.
static int __not_in_flash_func(add_spot)(const stars_spot_t *spot, uint8_t shade, int across, int down,
                                         stars_run_t *runs, int n, uint16_t *rows) {
    int left = spot->x < 0 ? 0 : spot->x;
    int right = spot->x + spot->size > across ? across : spot->x + spot->size;
    if (right <= left) {
        return n;
    }
    for (int y = spot->y; y < spot->y + spot->size; y++) {
        if (y < 0 || y >= down) {
            continue;
        }
        runs[n].x = (int16_t)left;
        runs[n].y = (int16_t)y;
        runs[n].count = (uint8_t)(right - left);
        runs[n].shade = shade;
        rows[y]++;
        n++;
    }
    return n;
}

int __not_in_flash_func(stars_list_changes)(const stars_spot_t *was, const stars_spot_t *now, int count, int across,
                                    int down, stars_run_t *runs, stars_run_t *spare, uint16_t *rows) {
    for (int y = 0; y <= down; y++) {
        rows[y] = 0;
    }
    // Every rubbing-out first, then every drawing, into the spare list.
    int n = 0;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < count; i++) {
            bool same = was[i].size == now[i].size && was[i].shade == now[i].shade &&
                        (was[i].size == 0 || (was[i].x == now[i].x && was[i].y == now[i].y));
            if (same) {
                continue;   // it looks exactly as it did: nothing to send
            }
            if (pass == 0) {
                n = add_spot(&was[i], 0, across, down, spare, n, rows);
            } else {
                n = add_spot(&now[i], now[i].shade, across, down, spare, n, rows);
            }
        }
    }
    // Then into order down the screen, by counting: rows[y] becomes where row y's runs start
    // in the finished list, and each run is dropped into its row's next free place. Runs of
    // one row keep the order they had, so rubbing-out stays ahead of drawing.
    uint16_t start = 0;
    for (int y = 0; y <= down; y++) {
        uint16_t here = rows[y];
        rows[y] = start;
        start = (uint16_t)(start + here);
    }
    for (int i = 0; i < n; i++) {
        runs[rows[spare[i].y]++] = spare[i];
    }
    return n;
}

void __not_in_flash_func(stars_make_colours)(bool wire, uint16_t *colours) {
    for (int shade = 0; shade <= STARS_SHADES; shade++) {
        // From a dim grey to white, with a little extra blue while dim.
        int level = shade == 0 ? 0 : 76 + 179 * shade / STARS_SHADES;
        int blue = shade == 0 ? 0 : (level + 40 > 255 ? 255 : level + 40);
        uint16_t colour = draw_colour((uint8_t)level, (uint8_t)level, (uint8_t)blue);
        colours[shade] = wire ? draw_wire_colour(colour) : colour;
    }
}
