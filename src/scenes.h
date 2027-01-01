// scenes.h: the megademo's scenes, loaded one at a time into the same stretch of RAM.
//
// A hardware file. All of our code runs from RAM, but the megademo will have far more code
// than fits there. So each scene is kept in flash, and only the one that is running is in
// RAM: starting a scene copies it in from flash, over the top of the last one. Every scene is
// built to run from the same addresses (link/section_extra_post_data.incl). The old name for
// this is "overlays"; on an Amiga it was "insert disk 2".
//
// What stays in RAM all the time: this loader, the screen code, the drawing code, and later
// the music player. A scene may call any of those. It may not call another scene: that scene
// isn't there. The build fails if one tries.
//
// A scene is two functions and nothing else:
//
//   start   draws the scene's first picture into the Pico's picture (stage_picture). It sends
//           nothing: the loader sends the whole picture. It may switch on a screen trick the
//           scene wants (a strip held still, say).
//   frame   makes one frame: moves things on, draws, waits for its moment, sends what changed.
//
// The loader does the rest, the same way for every scene (scenes_run): it ends the last scene,
// cuts to this one, calls frame over and over until the time is up, and prints the status
// line. A scene never has to tidy up after itself.

#ifndef SCENES_H
#define SCENES_H

#include <stdint.h>

// Marks a function as part of a scene: SCENE_CODE(ball, move)(int x) puts function "move" in
// the scene called "ball". Every function in a scene's file is written this way (in place of
// __not_in_flash_func, which would keep it in RAM all the time).
#define SCENE_CODE(scene, name) __attribute__((section(".scene_" #scene ".code." #name))) name

// Marks a variable as part of a scene: static int SCENE_DATA(ball, x) = 160;
// It lives in the shared stretch too, so it takes no RAM while another scene plays, and it
// is back at its starting value every time the scene is loaded. Every variable a scene
// keeps between frames is written this way.
#define SCENE_DATA(scene, name) __attribute__((section(".scene_" #scene ".data." #name))) name

// The scenes, in the order they are shown.
#define SCENES 2

// Cuts to scene number "which" (0 to SCENES - 1) and plays it for so many seconds.
//
// The cut, the same for every scene:
//   1. the backlight goes off (if it was on), so nothing half-made is seen;
//   2. every screen trick the last scene may have left on is undone (screen_ordinary);
//   3. the stretch of RAM is wiped and this scene is copied into it from flash;
//   4. the scene's start draws its first picture, and the whole picture is sent;
//   5. the backlight comes back on.
// The screen is dark for about a twentieth of a second.
void scenes_run(unsigned which, uint32_t seconds);

// Each scene's two functions. Only scenes.c calls these, after loading the scene.
void scene_ball_start(void);
void scene_ball_frame(void);
void scene_scroll_start(void);
void scene_scroll_frame(void);

#endif
