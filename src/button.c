// button.c: making sense of a push button. See button.h.

#include "button.h"

#include "ram.h"

bool __not_in_flash_func(button_pressed)(button_t *button, bool down_now) {
    if (down_now == button->down) {
        // As believed: any flicker seen so far was a bounce, so forget it.
        button->changed = 0;
        return false;
    }
    button->changed++;
    if (button->changed < BUTTON_SURE) {
        return false;
    }
    // It has looked different for long enough: believe it.
    button->down = down_now;
    button->changed = 0;
    return down_now;
}
