# pi_spi_ram: Plan

What's left to do, in order: only what's still to do. Done work goes to the [devlog](docs/index.md). The idea,
planned wiring and sums are in [IDEA.md](IDEA.md); what the listings say about the screens is in
[screens.md](screens.md).

## Questions for Russell

- **Where do the megademo's silhouette films come from?** The scene and its packing take any two-colour
  film; the one showing is a stand-in made by sums (`tools/make_silhouette.py`: a jointed figure rave dancing, as
  Russell asked, "the sort of thing we'll want to show for the real demo"). Drawn
  frames, traced video, 3D shapes turned by a PC tool: not chosen.
- **Try for a round 30?** The glass repaints about 57.74 times a second (it varies: see Later), so in step is 28.9. The chip has a setting
  for its repaint rate (command B1h): nudged up to 60, in step would be 30.0, with even less time to spare
  (two repaints 33.3 ms, a picture 32.8 ms). Untested.
- **What's printed on the Pico's breadboard where the photo didn't show?** [wiring.md](wiring.md)'s pictures
  now use the names printed on the real board, but six were hidden by wires and are guesses: on the top edge
  the four after 3e (drawn as 3V, Vr, 28, G), on the bottom edge 3, 4, 5 and the G after them.

## Do next, in order

### Now: the megademo

The screen is sent whole pictures from the Pico's RAM down a wire clocked at 75 MHz (75 million bits a second, the
Pico's fastest: the wire's speed, not the picture's), and answers questions over a
ninth wire. Sent in step with the glass's repaint, a whole picture shows with no tearing 28.9 times a second;
flat out and tearing, 30.3. A bouncing ball, sending only the rectangle that changed, runs at one frame for
every repaint, 58 a second, with no tearing. The chip's own scrolling moves the whole picture 58 steps a second
for three bytes a step, and can't tear. Mixed together, a ball bounces over an endless scrolling ground under
a strip held still, at 56 frames a second for 5,243 bytes a frame (devlog, 31 Dec).

1. **The megademo** (decided 1 Jan 2027: [IDEA.md](IDEA.md), "What it's going to be"). Ten scenes already
   swap for ever, each loaded from flash into the same stretch of RAM and each with a picture of its own
   kind: a ball, a scroll, a one-bit block, a silhouette film, an interlaced wobble, four still
   pictures unpacked from flash, animated sprites over a picture, a sine scroller, plasma, and starfields (`demo_scenes`; devlog, 1 Jan). Next:
   1. **Cues from the tune.** Decided: effect 8 marks in the tune, half of the values cues and half
      pokes ([IDEA.md](IDEA.md), [src/cues.h](src/cues.h)). Built: the player notes the marks, the loader
      cuts and pokes, and a click track with marks (`tunes/cue_test.mod`) works the scenes with no sound
      (`demo_cues`). Seen on the board: marks are acted on 1 to 24 ms late (devlog, 1 Jan). Left, with a
      sound board (step 2): checking by ear that cuts land on the beat (a cut is dark for 41 to 110 ms:
      a cue may need to sit a row early).
2. **Sound: try two sound boards** (Russell, 1 Jan 2027: "let's plan to try both"). Both take I2S (three
   signal wires, 3.3V, any free pins). A PCM5102A board: stereo out of a 3.5 mm socket, into Russell's powered
   speaker. A MAX98357A board: its own small amplifier driving a bare speaker, one channel, for a standalone
   demo. The boards and their pins are written up in [sound.md](sound.md) (from makers' pages and shop
   listings; nothing tested yet). Both kinds and the speakers are ordered, due Sunday 3 January. Next, when
   they arrive: check the purple PCM5102A boards' four solder pads, solder the pins on, then a test tone. Passes when
   each plays a steady test tone while the mixed demo runs, with no stutter.
3. **Music: our own tracker player** (decided 1 Jan 2027: [IDEA.md](IDEA.md), "Music"). Hardware-free code,
   so it starts on the PC, before any board arrives:
   1. A MOD player that turns a tune into a sound file (.wav) on the PC, built up a piece at a time so each
      piece is understood. Done: reading the file, one sample at a pitch, stepping down the rows with all
      four channels, and the effects CityXen's four tunes use (arpeggio, pitch slides, jump, pattern break,
      set volume, set speed) with fine tuning: the four sound right to Russell (devlog, 1 Jan). The rest
      of ProTracker's effects are written and unit-tested but **not yet heard**: glide to a note, vibrato,
      tremolo, volume slides, sample offset, and the E-effects (the treble filter, fine slides, glide by
      notes, wave shapes, retune, pattern loop, retrigger, note cut, note delay, pattern delay). Next:
      Russell listens to a tune that uses them (one of his from OpenMPT, or any MOD in
      `reference/tunes/`). Left out, with the reason in [src/player.h](src/player.h): EF (invert loop). Effect 8
      is the megademo's mark (step 1).
      Test tunes:
      [tunes/](tunes/README.md); `mod_play` in the PC tests' build turns one into a .wav.
      Passes when they sound right to Russell, and a tiny test tune made in the tests gives the same numbers
      every run.
   2. The same player on the Pico, through a sound board, with the scenes running. The player is in the
      Pico's build and measured there with no sound (`demo_music`; devlog, 1 Jan): it makes exactly the
      PC's sound and needs 2.5% of a core. Left: the sound itself (I2S to a board, step 2), and the
      player running alongside the scenes.
   3. S3M tunes, then XM tunes (each a bigger job than the last).
   4. Pictures in time with the music: built without sound (step 1: the tune's marks). To come: scenes
      that react to what the player is doing (each channel's volume and note), from the list below.

## Scenes and effects to make

The megademo's shopping list. Three are started (marked below); the order of the rest isn't chosen. What shapes every one of
them: the wire carries a whole screen 29 times a second, or 58 with every other row
(interlacing); anything that changes only part of the screen can run at 58.

### Russell's list (1 Jan 2027)

- **Scrolling text with effects:** sine waves, colours, different fonts. **Started:** a sine scroller
  over a packed picture, shaded letters, the wave travelling or standing still (follow the leader), at
  58 frames a second (devlog, 1 Jan). Still to try: other fonts (there is one, block capitals with no
  punctuation but a full stop and a colon), colours that move, letters that grow or spin.
- **Plasma.** **Started:** four drifting waves and three colour tables; through a round window in a
  logo at 58 frames a second, and over the whole screen interlaced at 29 half-frames (devlog, 1 Jan).
  Still to try: the whole screen quicker (made at half width, or drawn on the second core while the
  first sends), other shapes of window, plasma that reacts to the tune.
- **Tunnels.**
- **Starfields,** 2D and 3D. **Started:** 240 stars flying at you behind a logo, and three layers
  sliding sideways, both over the whole screen at 58 frames a second (devlog, 1 Jan). Still to try:
  colours, streaks at warp speed, turning while flying, stars behind a scroller or sprites.
- **Sprites** that move (maths tricks, follow the leader) and animate (frames). **Started:** twelve
  animated sprites over a packed picture on three paths, at 58 frames a second (devlog, 1 Jan). Still to
  try: more and bigger sprites (how many before it drops below 58?), other paths, sprites that react to
  the tune.
- **Reacting to the tracker:** volume, the sound's waves, which tracks and notes are playing. For
  oscilloscopes, moving sprites, backgrounds pulsing to the volume.
- **2D effects on a picture:** stretch, warp, rotate, fade.
- **Procedural generation** for... something.

### Claude's suggestions (for Russell to pick from; none chosen)

Cheap for this screen, because little changes each frame:

- **Dots:** dot tunnels, a spinning dot ball, a dot landscape, Lissajous curves. A few hundred dots a frame.
- **Vectors:** a wireframe cube and other 3D shapes turning, then filled and see-through ("glenz") ones.
- **Vector balls:** sprites placed in 3D, turning as one shape.
- **Bobs that are never rubbed out** ("unlimited bobs", "shade bobs"): only the new bob is sent.
- **Moire:** two sets of rings sliding over each other, in one-bit colour.
- **Parallax scrolling:** layers at different speeds, on top of the chip's own scroll.
- **The boing ball:** the Amiga's own first demo.
- **Game of Life,** and other patterns that grow by rules (one answer to "procedural... something").

Whole-screen, so 29 a second or interlaced:

- **Rotozoomer:** a picture turning and zooming at once.
- **Fire.**
- **Raster bars and the twister:** effects worked out a row at a time, so they're quick to draw.
- **Metaballs:** blobs that melt into each other.
- **Colour cycling:** a still picture brought to life by turning its table of 256 colours (our packed
  pictures already have the table).
- **A lens or water ripple** moving over a picture.
- **Fractal zoom** (Mandelbrot, Julia) and a **voxel landscape** flown over.

The parts between the effects:

- **Transitions:** wipes, dissolves, and fades and strobes by the backlight (which we have).
- **The set pieces every demo has:** a title, greetings, credits, an end scroller.
- **Made by sums at the start of a scene** to save flash: textures for the tunnel and plasma, skylines,
  star maps (another answer to "procedural").

## Code tidying left

Found by the read-through of 1 Jan 2027 (devlog) and not done, because each changes what the program does
or is a bigger job than a rename:

- **One shared "send this once the painting has passed row y".** The silhouette, interlace, sprites and
  stars scenes each have their own copy of that wait, with slack of 2 lines in some and 4 in others.
- **Plasma's round window waits once, then sends without checking each row.** Its top rows are a few dots
  wide and may go faster than the painting (not seen on the board). The shared wait would rule it out.
- **Setups as named fields.** The sprites and scroller scenes keep theirs as bare lists of 4 and 8 numbers.
- **A press of the button during a cut is lost** (the loader puts the light back as it was before the cut).
- **A mark's printed row can be wrong** after a long cut: `demo_cues` prints where the player is now, not
  where the mark was.
- **`demo_tricks` gives the ramps card 216 rows; it wants 320,** so the grey band never shows.
- **Names other files use, still unclear** (the comment pass of 1 Jan left public names alone): `mod_note`
  holds a whole cell of a pattern, not a note; `pitch_note` and `pitch_of_note` are easy to mix up;
  `player_t`'s `made`, `waiting`, `target`, `offset`, `delay`; `plasma_t`'s `across` and `down` are lists of
  wave heights, not sizes; `star_t.z` is a distance in 3D and a layer in 2D; `STARS_FOCAL`; `cues_find`;
  `bits_get`; a poke's `value`; and `width`/`height` in `picture_t`, `bits_t` and `packed_t` where the rest
  of the code says across and down. The checker doesn't look inside structs yet.
- **Small faults the comment pass found, now written beside the code but not mended:** a picture 1 dot wide
  or 1 row tall makes three of the test cards divide by zero; `vibrato` on a channel that has never played a
  note can wrap round (harmless: nothing is sounding); the player treats wobble shape 3 as a square though
  the header lists only 2; `scenes_run` with a bad scene number still waits its time out.
- **A fault in the player, found by the same pass, not mended:** a cell with a note, effect 9 (start the
  sample part-way in) and a sample that has no sound reads through an empty pointer (`play_row` in
  `src/player.c`: striking an empty sample leaves the voice with none, and effect 9 then asks for its
  length). Our tunes don't do it. The mending is one check, with a unit test.
- **More small faults, written beside the code but not mended:** `stage_fps_x100` divides by zero if no time
  has passed; `screen_start` and `screen_set_speed` remember the speed asked for, not the one the Pico
  really gives; a sprite sheet narrower than it is tall gives 0 frames and the sprites scene divides by it;
  the scroller scene doesn't hold its letter size to `SCROLLER_MOST_SIZE` (10 or more would write past a
  list of 64); a scene's start carries on if its picture fails to unpack; `bits_rect` does its edge sums in
  an int where `draw_rect` uses 64 bits.
- **Does a still picture's old tail linger?** `scene_logos.c` says the last rows show the old picture for
  one repaint; whether they do depends on the measured sending time (41.6 ms is 2.4 repaints). Work it out.

## Later

- **Why does the glass's repaint rate change from start to start?** Measured 57.74 to 57.91 a second on most
  starts, but 56.2 to 56.3 on some and 59.5 once, with the same code. The chip's own clock seems to run at
  a different speed on those starts: on a 56.3 start the quiet it needs after answering a question was longer
  too (devlog, 1 Jan). Why it differs isn't known. Russell, 1 Jan: leave it until more of the demo engine is
  in place. A test for then: from cold, print the rate every few seconds for ten minutes, light on and then
  off.
- **The one-bit scene's slow start.** Turning a whole one-bit screen into colours takes about 70 ms as
  written (a dot at a time: `bits_row_to_colours` in `src/bits.c`). Working a byte at a time would make it several
  times quicker. Only the cut is slow (dark for 110 ms); its frames keep up.
- **How much more could a silhouette frame send?** The dancer's frames (about 1,000 runs) fit in a repaint, but
  the time measured is mostly waiting for the painting. To find the limit: time a frame's sending with no
  waiting, and try merging nearby runs into fewer, bigger pieces (each run costs 11 bytes to say where it goes).
- **The status line costs a frame.** Printing it (and asking the chip where its painting is) takes
  several ms twice a second. A scene with little time to spare loses a frame each time: the scroller's
  sunset setup runs at 56.4 for that reason (devlog, 1 Jan). The finished demo won't print one; until
  then, it could be printed less often or without asking the chip.
- **A still picture's change without the join.** A whole picture takes 41.6 ms to send, more than two
  repaints, so when one still picture replaces another in the light, old and new share the screen for a
  repaint or two (devlog, 1 Jan). Ways round it if it shows: change in the dark, or send only the rows
  that differ.
- **A full-colour still picture** hasn't been tried: the packing takes any bytes, but the tool and the
  scene only do 256 colours so far.

- **Drawing while sending.** An interlaced scene's sending fills the whole repaint (devlog, 1 Jan), so a
  full-screen effect that has to be drawn needs the drawing done meanwhile: on the second core, or with the
  Pico's hardware doing the sending in the background (DMA). The interlace result is the reason to do one.
- **Use both cores** (Russell, 31 Dec: "we'll certainly want to try using both the cores at some point just to
  learn how it works"). A first try could be small: the second core flashing the LED or drawing half the picture.

- The two small 1.8" screens ([screens.md](screens.md)) added to the demo.
- The big screen's touch layer and SD card slot (not wired at first).
