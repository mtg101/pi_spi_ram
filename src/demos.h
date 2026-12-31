// demos.h: the demos. Each one takes over and never comes back; main.c picks which.
// Call stage_start first.

#ifndef DEMOS_H
#define DEMOS_H

// A ball bouncing around the whole screen, sending only the rectangle that changed.
// Measured 31 Dec 2026: 58 frames a second (one for every repaint of the glass), no tearing.
void demo_ball(void);

// The whole picture scrolled by the chip's own scroll command: no dots are sent at all.
void demo_scroll(void);

// A ball bouncing over an endless scrolling ground, with the frame rate in a strip held still
// at the top: the chip's scrolling and sending-what-changed, together.
void demo_mixed(void);

#endif
