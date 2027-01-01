// scenes.h: the megademo's scenes, loaded one at a time into the same stretch of RAM.
//
// A hardware file. All of our code runs from RAM, but the megademo will have far more code
// than fits there. So each scene is kept in flash, and only the one that is running is in
// RAM: starting a scene copies it in from flash, over the top of the last one. Every scene is
// built to run from the same addresses (link/section_extra_post_data.incl). The old name for
// this is "overlays"; on an Amiga it was "insert disk 2".
//
// What stays in RAM all the time: this loader, the screen code, the drawing code, the music
// player, and the hardware-free sums the scenes share (sine.c, plasma.c, stars.c and so on).
// A scene may call any of those. It may not call another scene: that scene isn't there. The
// build fails if one tries.
//
// A scene is two functions, and a third if it wants one:
//
//   start   draws the scene's first picture and sends it to the screen (the backlight is off
//           while it does). It may switch on a screen trick the scene wants. It may ask which
//           setup it was started with (scenes_setup_given).
//   frame   makes one frame: moves things on, draws, waits for its moment, sends what changed.
//   poke    (only if the scene wants pokes) is handed a number from 0 to 127 that the tune
//           sent, between frames, and does what it likes with it.
//
// The loader does the rest, the same way for every scene: it ends the last scene, cuts to
// this one, calls frame over and over, and prints the status line. A scene never has to tidy
// up after itself.
//
// What says when to cut is the tune (cues.h): a mark in the tune is a cue, which names a
// scene and a setup, or a poke for the scene that is playing (demo_cues.c). Until the tune
// was in charge the scenes simply took turns by the clock (scenes_run, demo_scenes.c).
//
// A scene owns its picture. There is no picture that every scene must use: each keeps what it
// needs in its own room (SCENE_ROOM), in whatever form suits it. A full 16-bit picture is
// 307,200 bytes; one bit a dot is 19,200; a scene that works its dots out as it sends them
// needs none. The rooms all share one place in RAM, as long as the biggest.
//
// WHERE THE DETAIL IS. Below, each function has a line or two saying what it is for. What
// each parameter means, what comes back and what must be true before calling are in the
// comment above the function itself, in scenes.c.

#ifndef SCENES_H
#define SCENES_H

#include <stdint.h>

#include "cues.h"
#include "draw.h"

// THE THREE MARKERS. Each wraps a NAME where the thing is defined, and expands to that name
// with a label stuck on: the "section", a named bin the compiler puts the thing in. The
// linker file gathers each scene's bins into one piece. (#scene, in a macro, turns the word
// given into text: SCENE_CODE(ball, move) makes the section name ".scene_ball.code.move".)
// The first word must be the scene's name exactly as the linker file spells it.
//
// Marks a function as part of a scene:
//
//     static void SCENE_CODE(ball, move)(int x) { ... }
//
// defines an ordinary function called move, called as move(3), whose code is in the "ball"
// scene's piece. Every function in a scene's file is written this way (in place of
// __not_in_flash_func, which would keep it in RAM all the time).
#define SCENE_CODE(scene, name) __attribute__((section(".scene_" #scene ".code." #name))) name

// Marks a small variable as part of a scene: static int SCENE_DATA(ball, x) = 160;
// It lives in the shared stretch too, and is back at its starting value every time the
// scene is loaded. Every variable a scene keeps between frames is written this way or as
// SCENE_ROOM. (A table of constants, static const, needs no marker: it stays in flash and is
// read from there.)
#define SCENE_DATA(scene, name) __attribute__((section(".scene_" #scene ".data." #name))) name

// Marks a big variable, such as the scene's picture, as part of the scene's ROOM: its big
// working memory.
//
//     static uint16_t SCENE_ROOM(ball, dots)[320 * 480];
//
// Nothing of a room is kept in flash, so it can't be given a starting value: the loader fills
// every room with zeros before the scene starts. All the scenes' rooms share one place in RAM.
#define SCENE_ROOM(scene, name) __attribute__((section(".sceneroom_" #scene "." #name))) name

// --- For whatever is running the megademo (demo_cues.c, demo_scenes.c) ---

// Cuts to a scene, by its number in cues.h, with a setup (or -1 for none): the backlight
// goes off, the chip's tricks are undone, the scene is copied from flash into the shared
// stretch of RAM, its start shows its first picture, and the backlight comes back on.
void scenes_cut(unsigned scene, int setup);

// One frame of the scene that is playing (nothing, if none has been cut to yet), and the
// status line when it is due.
void scenes_frame(void);

// Hands the scene that is playing a number from the tune, 0 to 127. Nothing happens if the
// scene takes no pokes.
void scenes_poke(uint8_t poke_number);

// Cuts to a scene with no setup and plays it for so many seconds, returning when they are up.
void scenes_run(unsigned scene, uint32_t seconds);

// --- For a scene to call ---

// At any time while a scene plays: returns the setup it was started with, or -1 if none was
// given.
int scenes_setup_given(void);

// For a scene's start, when its picture is an ordinary 16-bit one: sends the whole picture,
// then reads a few dots back from the screen to check it arrived (a watch on a fault seen
// once; the count of bad ones is in the status line).
void scenes_send_first_picture(const picture_t *picture);

// For a scene's frame, if it wants its sending counted in the status line: how many separate
// pieces it sent, how many bytes of dots, and how long the sending took.
void scenes_count_sent(uint32_t pieces, uint32_t bytes, uint32_t took_us);

// --- The scenes themselves ---

// Each scene's functions: start, frame, and poke if it takes pokes (value is the poke's
// number, 0 to 127). Each is explained in its own file, scene_ball.c and so on. Only
// scenes.c calls these, after loading the scene.
void scene_ball_start(void);
void scene_ball_frame(void);
void scene_ball_poke(uint8_t poke_number);
void scene_scroll_start(void);
void scene_scroll_frame(void);
void scene_mono_start(void);
void scene_mono_frame(void);
void scene_silhouette_start(void);
void scene_silhouette_frame(void);
void scene_interlace_start(void);
void scene_interlace_frame(void);
void scene_logos_start(void);
void scene_logos_frame(void);
void scene_logos_poke(uint8_t poke_number);
void scene_sprites_start(void);
void scene_sprites_frame(void);
void scene_sprites_poke(uint8_t poke_number);
void scene_scroller_start(void);
void scene_scroller_frame(void);
void scene_scroller_poke(uint8_t poke_number);
void scene_plasma_start(void);
void scene_plasma_frame(void);
void scene_plasma_poke(uint8_t poke_number);
void scene_stars_start(void);
void scene_stars_frame(void);
void scene_stars_poke(uint8_t poke_number);

#endif
