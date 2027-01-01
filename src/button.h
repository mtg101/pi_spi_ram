// button.h: making sense of a push button.
//
// Hardware-free: it is handed "is the button down right now?" and works out presses, so the
// same code is built on the PC and tested there (tests/).
//
// Why a button needs this. Inside a push button two bits of metal touch. They bounce: for a
// few thousandths of a second after a press (or a let-go) the contact flickers, made, broken,
// made... A program fast enough to see that would count one press as several. The cure is to
// look at the button at a steady pace and believe a change only once it has held for a few
// looks running ("debouncing").

#ifndef BUTTON_H
#define BUTTON_H

#include <stdbool.h>
#include <stdint.h>

// How many looks running the button must be seen changed before the change is believed.
// Looked at every 10 thousandths of a second, 3 looks is 30: longer than any bounce, and
// far quicker than a finger.
#define BUTTON_SURE 3

// What is known about one button. Start it as all zeros: up.
typedef struct {
    bool held_down;       // what is believed: is the button held down?
    uint8_t changed;   // how many looks running it has looked different from that
} button_t;

// Call at a steady pace with what the pin says right now. True once for each press, at the
// moment the press is believed; letting go gives nothing. (The detail is in button.c.)
bool button_pressed(button_t *button, bool held_down_now);

#endif
