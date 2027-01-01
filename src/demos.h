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

// The megademo's box of tricks, tried one after another with a label saying which: things
// that change the whole screen for a few bytes sent, or none.
void demo_tricks(void);

// Two megademo scenes, turn about, each loaded from flash into the same stretch of RAM
// (scenes.h).
void demo_scenes(void);

// One scene alone, for a good look at it: each of its setups in turn (the last first, then 0
// upward), 20 seconds each, for ever. No tune, no pokes. The scene's number is one of those in cues.h.
void demo_look(unsigned which, int setups);

// The megademo's scenes cut to and poked by marks in a tune (effect 8: cues.h). No sound yet:
// the player keeps time silently.
void demo_cues(void);

// A measuring tool: how long the chip must be left alone after answering a question before it
// hears the next thing properly. The numbers come out in the status line.
void demo_quiet(void);

// A measuring tool: plays every tune in the program as fast as it can, with no sound, and
// says how much of a core the tracker player needs.
void demo_music(void);

#endif
