// sine.h: the height of a wave at an angle, looked up in a table.
//
// Hardware-free. Nearly every demo effect is built on the sine: the smooth up-and-down of a
// wave, which is also how far up (or along) a point is as it goes round a circle. The Pico
// can work one out from scratch, but that takes a string of multiplications; an effect that
// wants a sine for every dot of the screen needs hundreds of thousands a frame, so they are
// looked up in a table made beforehand. A table also gives exactly the same answers on the
// PC as on the Pico, which the picture tests rely on.

#ifndef SINE_H
#define SINE_H

#include <stdint.h>

// Returns the height of the wave, -32,767 to 32,767, at an angle counted in 65,536ths of a
// whole turn. For a cosine, ask for the angle a quarter turn on: sine_at(angle + 16384).
int sine_at(uint16_t angle);

#endif
