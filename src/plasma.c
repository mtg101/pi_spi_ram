// plasma.c: plasma. See plasma.h.

#include "plasma.h"

#include "draw.h"
#include "ram.h"
#include "sine.h"

// A wave's height as a small number: the sine, times "height", over 32,767. Kept as 8 bits
// (a height below zero goes round to the top of the range, which is just what the sum wants).
static uint8_t __not_in_flash_func(wave)(uint32_t angle, int height) {
    return (uint8_t)(sine_at((uint16_t)angle) * height / 32767);
}

void __not_in_flash_func(plasma_make_waves)(plasma_t *plasma, uint32_t time) {
    // Each wave has its own length (the number its place is multiplied by: bigger is shorter),
    // its own speed and direction (what time is multiplied by), and its own height.
    //
    // How to read the numbers: an angle of 65,536 is one whole turn (sine.h). So a wave whose
    // place is multiplied by 330 is 65,536 / 330 = 199 dots long, and one whose time is
    // multiplied by 700 goes through a whole wave every 65,536 / 700 = 94 frames. None of the
    // numbers divides neatly into another, so the whole pattern only repeats after 32,768
    // frames, about nine and a half minutes.
    for (int i = 0; i < PLASMA_ACROSS + 2 * PLASMA_SWAY; i++) {
        plasma->across[i] = wave((uint32_t)i * 330u + time * 400u, 56);
    }
    for (int i = 0; i < PLASMA_DOWN; i++) {
        plasma->down[i] = wave((uint32_t)i * 260u - time * 300u, 56);
        plasma->sway[i] = (int8_t)(sine_at((uint16_t)((uint32_t)i * 300u + time * 700u)) * PLASMA_SWAY / 32767);
    }
    for (int i = 0; i < PLASMA_ACROSS + PLASMA_DOWN; i++) {
        plasma->rising[i] = wave((uint32_t)i * 210u + time * 520u, 48);
        plasma->falling[i] = wave((uint32_t)i * 390u - time * 250u, 48);
    }
}

void __not_in_flash_func(plasma_row)(const plasma_t *plasma, int x, int y, int count, const uint16_t *colours,
                                     uint16_t *dots) {
    if (y < 0 || y >= PLASMA_DOWN || x < 0 || count < 0 || x + count > PLASMA_ACROSS) {
        return;
    }
    // Where this row starts in each list. Along the row every list is read one step at a time.
    const uint8_t *across = plasma->across + PLASMA_SWAY + plasma->sway[y] + x;
    const uint8_t *rising = plasma->rising + x + y;
    const uint8_t *falling = plasma->falling + x + (PLASMA_DOWN - 1 - y);
    uint8_t down = plasma->down[y];
    for (int i = 0; i < count; i++) {
        dots[i] = colours[(uint8_t)(across[i] + rising[i] + falling[i] + down)];
    }
}

uint8_t __not_in_flash_func(plasma_at)(const plasma_t *plasma, int x, int y) {
    if (y < 0 || y >= PLASMA_DOWN || x < 0 || x >= PLASMA_ACROSS) {
        return 0;
    }
    return (uint8_t)(plasma->across[PLASMA_SWAY + plasma->sway[y] + x] + plasma->rising[x + y] +
                     plasma->falling[x + (PLASMA_DOWN - 1 - y)] + plasma->down[y]);
}

// One of red, green or blue for colour number i: a wave round the table. "turns" is how many
// whole waves fit round it (a whole number, so 255 joins on to 0), "start" where the wave
// begins (in 256ths of a turn), and the answer swings between low and high.
static uint8_t __not_in_flash_func(shade)(int i, int turns, int start, int low, int high) {
    int height = sine_at((uint16_t)((i * turns + start) * 256));
    return (uint8_t)(low + (high - low) * (height + 32767) / 65534);
}

void __not_in_flash_func(plasma_make_colours)(int scheme, bool wire, uint16_t *colours) {
    for (int i = 0; i < 256; i++) {
        uint8_t red, green, blue;
        if (scheme == 1) {          // neon: always some blue, red and green taking turns
            red = shade(i, 1, 0, 20, 255);
            green = shade(i, 2, 64, 0, 200);
            blue = shade(i, 1, 96, 120, 255);
        } else if (scheme == 2) {   // fire: red leads, green follows, blue barely shows
            red = shade(i, 1, 192, 0, 255);
            green = shade(i, 1, 176, 0, 230);
            green = (uint8_t)(green * red / 255);
            blue = (uint8_t)(shade(i, 1, 192, 0, 60) * green / 255);
        } else {                    // the rainbow: the three a third of a turn apart
            red = shade(i, 1, 0, 0, 255);
            green = shade(i, 1, 85, 0, 255);
            blue = shade(i, 1, 171, 0, 255);
        }
        uint16_t colour = draw_colour(red, green, blue);
        colours[i] = wire ? draw_wire_colour(colour) : colour;
    }
}

int __not_in_flash_func(plasma_half_width)(int radius, int dy) {
    if (dy < 0) {
        dy = -dy;
    }
    if (radius < 0 || dy > radius) {
        return -1;
    }
    // The biggest whole number whose square fits in what Pythagoras leaves: found by halving.
    int room = radius * radius - dy * dy;
    int low = 0, high = radius;
    while (low < high) {
        int middle = (low + high + 1) / 2;
        if (middle * middle <= room) {
            low = middle;
        } else {
            high = middle - 1;
        }
    }
    return low;
}
