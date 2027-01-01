// button.c: making sense of a push button. See button.h.

#include "button.h"

#include "ram.h"

// button_pressed: works out presses from a steady run of looks at a button.
//
// What it does: takes one look at the button and counts how many looks running it has been
//   different from what is believed. A change is believed only at the third such look
//   (BUTTON_SURE); a look that agrees with what is believed sets the count back to nothing,
//   so a bounce is forgotten.
// Parameters:
//   button     what is known about this button so far. Start it as all zeros (believed
//              up); this function reads it and keeps it up to date. Must not be NULL (not
//              checked).
//   held_down_now   what the pin says at this moment: true if the button is down, false if up
// Returns: true once for each press, on the look at which the press is believed: the third
//   look running (BUTTON_SURE) that shows the button down. False on every other look: while
//   nothing changes, while a change is not yet believed, and when a let-go is believed.
// Runs from: RAM (__not_in_flash_func: ram.h says how).
// Before calling: call it at a steady pace (every 10 thousandths of a second, say), once for
//   each look.
// Leaves: button holding what is now believed, and the count of looks that differ.
bool __not_in_flash_func(button_pressed)(button_t *button, bool held_down_now) {
    if (held_down_now == button->held_down) {
        // As believed: any flicker seen so far was a bounce, so forget it.
        button->changed = 0;
        return false;
    }
    button->changed++;
    if (button->changed < BUTTON_SURE) {
        return false;
    }
    // It has looked different for long enough: believe it.
    button->held_down = held_down_now;
    button->changed = 0;
    return held_down_now;
}
