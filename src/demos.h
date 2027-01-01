// demos.h: the demos. Each one takes over and never comes back; main.c picks which.
// Call stage_start first.
//
// The megademo is demo_cues. The others are how it was built up, kept because each still
// shows or measures one thing on its own.
//
// Words used below (cues.h has the whole story): a MARK is a note in the tracker tune that
// makes no sound and carries a number. A mark is either a CUE, "cut to this scene", or a
// POKE, a number handed to the scene that is playing.
//
// None of them returns, and only demo_scenes_one takes anything. Each is explained at the top
// of its own file: demo_ball.c, demo_scroll.c and so on (demo_scenes_one is in demo_scenes.c).

#ifndef DEMOS_H
#define DEMOS_H

// A ball bouncing around the whole screen, sending only the rectangle that changed.
// Measured 31 Dec 2026: 58 frames a second (one for every repaint of the glass), no tearing.
void demo_ball(void);

// The whole picture scrolled by the chip's own scroll command: once the picture is up, moving
// it sends no dots at all. It also tests when the chip takes up a new scroll position.
void demo_scroll(void);

// A ball bouncing over an endless scrolling ground, with the frame rate in a strip held still
// at the top: the chip's scrolling and sending-what-changed, together.
void demo_mixed(void);

// The megademo's box of tricks, tried one after another with a label saying which: things
// that change the whole screen for a few bytes sent, or none.
void demo_tricks(void);

// Every megademo scene in turn by the clock, a few seconds each, the newest first: each
// loaded from flash into the same stretch of RAM (scenes.h). No tune, no pokes.
void demo_scenes(void);

// One scene alone, for a good look at it: each of its setups in turn (the last first, then 0
// upward), 20 seconds each, for ever. No tune, no pokes. scene is one of the scene numbers in
// cues.h; setups is how many setups that scene has. Nothing calls it: it is there to be put
// in main.c by hand, such as demo_scenes_one(SCENE_STARS, 2).
void demo_scenes_one(unsigned scene, int setups);

// The megademo's scenes cut to and poked by marks in a tune (effect 8: cues.h). No sound yet:
// the player keeps time silently.
void demo_cues(void);

// A measuring tool ("quiet" as in leaving the chip in peace, nothing to do with sound): how
// long the chip must be left alone after answering a question before it hears the next thing
// properly. The numbers come out in the status line.
void demo_quiet(void);

// A measuring tool: plays every tune in the program as fast as it can, with no sound, and
// says how much of a core the tracker player needs.
void demo_music(void);

#endif
