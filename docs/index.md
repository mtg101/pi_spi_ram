---
layout: default
title: Devlog
---

# Devlog

Notes on [pi_spi_ram](https://github.com/mtg101/pi_spi_ram): a demo on a 4" colour SPI screen driven by a
Raspberry Pi Pico 2 W, aiming for 60 fps. Newest first. Pictures go in `docs/media/`.

<!-- New entries go at the top, under this line. Template:

## YYYY-MM-DD: Short title

What changed, what was learned, what's next.

![caption](media/YYYY-MM-DD-name.webp)
-->

## 2027-01-01: Making the code readable

Ten scenes in, Russell sat down to read the code and tripped on the first function he opened:
`whole_screen`, in the file that talks to the screen. He took it to mean "blank the whole screen". It
sends no dots at all: it tells the chip that the dots sent next fill the whole screen. The name was a
noun, and the comment described what came after it. Fair cop.

So the code was read through, all 66 files, as someone who knows C but has never written for a small
board. What changed:

- **Names say what a thing does.** About 60 functions renamed: `whole_screen` is now
  `begin_whole_screen_dots`, `screen_row` is `screen_send_row`, `screen_all_columns` (which sends nothing)
  is `screen_rows_begin`, `stars_spot_3d` is `stars_project_3d`, and so on. Inside the scenes, `ground`,
  `key`, `was` and `now` became `background`, `see_through`, `old_spots` and `new_spots`.
- **The screen file says how the screen works,** at the top: the chip has the picture, we only change
  its memory. Its five copies of "which columns, which rows" are one small function, and the chip's
  commands have names in place of bare numbers.
- **Traps are written down:** a colour has two byte orders and the compiler can't tell them apart; the
  chip forgets "full-width rows" as soon as anything else is sent.
- **Comments that had gone stale or were wrong** are fixed, about 40 of them. The worst was mine: "the
  wire carries about 60,000 dots in one repaint, a fifth of the screen". It carries about 81,000, just
  over half (a whole screen takes 32.8 ms, measured, and a repaint is 17.3).
- **Every scene's file starts the same way:** what it shows, what's in its room, what it sends each
  frame, its setups, its pokes, its sums.
- **A map of the whole thing:** [code.md](https://github.com/mtg101/pi_spi_ram/blob/main/code.md). How
  the parts fit, the linking that runs our code from RAM and lets scenes share it, the screen's SPI,
  each scene and its sums, and the rules the code keeps to.

How it was checked: renaming changes no behaviour, so the built program should come out the same, byte
for byte, and it did, except for 2 bytes in the scroller scene, where the compiler made a different
choice when nothing but names had changed. The one real change to code is in the screen file, and is 96
bytes more RAM.

What the read-through found and left alone is in the plan, under "Code tidying left".

**Later the same day: a checker, so it stays that way.** The rename pass wasn't enough: Russell opened
`screen_send` and found a variable called `down`, which turned out to be the picture's height, and most
functions still had no comment where their code was. Asking him to keep complaining isn't a method, so
there is now a rule and a program that checks it:

- **The rule** (in code.md): every function has a comment above its body, in one fixed form with the
  same labels every time: the name and what it is for, "What it does", "Parameters" (each one, with the
  values it may take and what happens with any other), "Returns" and "Runs from" (RAM, or the scenes'
  stretch of RAM, and which marker says so). The first try was comments in ordinary sentences; Russell
  read `void __not_in_flash_func(screen_dim)(uint8_t level)` and wanted every part of that line
  answered, in the same place each time, so the labels came in. Every variable outside a function has
  a comment too, and a name used all through a file can't be a word like `down`, `row`, `count` or `size`.
- **The checker** (`tools/comment_check.py`, now the seventh part of the tests, so it runs on GitHub
  too): it found 264 things to put right. It can't tell a good comment from a bad one, only a missing
  one, but it does check the labels, that every parameter is named under "Parameters", and that "Runs
  from" names the marker the function really has. When a name gets misread, the word goes on its list.
- **The pass:** all 63 files brought up to it, 206 functions. The program that comes out is the same size to the byte. `down` and `across` are `picture_height`
  and `picture_width`; the screen's `SCREEN_WIDTH` and `SCREEN_HEIGHT` (480 and 320, which are the wrong
  way round once the screen is upright) are `SCREEN_LONG_SIDE` and `SCREEN_SHORT_SIDE`. Headers now say
  what each function is for in a line, and the detail is written once, beside the code.

Every sine in the sprites and plasma now has its sum beside it ("multiplied by 330, so the wave is
65,536 / 330 = 199 dots long"). Writing the comments turned up a few small faults.

**Later still: the faults mended, and the names other files use.** The labelled comments make a
function say what happens with every value it can be given, and writing that down showed where the
answer was "it goes wrong". Eleven such places were listed. Read against the code:

- **Eight were real, and are mended:** the music player read through an empty pointer when a tune
  used effect 9 (start a sample part-way in) on a sample with no sound; a vibrato before any note
  gave a nonsense pitch; three test cards divided by nought on a picture one dot wide or one row
  tall; two rectangle sums could overflow an int; the frames-a-second sum could divide by nought;
  `scenes_run` with a scene number that doesn't exist waited its time out anyway; and a sprite sheet
  narrower than it is tall made the sprites scene divide by nought. None of our tunes or pictures
  set any of them off. Five new unit tests (178 in all). The program grew by 144 bytes.
- **Two weren't faults:** the scroller's letter size is already held to 9 inside the functions it
  is given to, and the screen remembering the speed asked for (not the one it got) is right, since
  asking again gives the same answer. One was a wrong comment: wobble shape 3 is a square wave, as
  it was on the Amiga.

Then the names. Sizes are `width` and `height` everywhere now: `across` and `down` were used for
both sizes and the two plasma waves, and `down` was also "the button is held down". So
`STAGE_ACROSS` is `STAGE_WIDTH`, a rectangle has a `width` and a `height`, and the button has
`held_down`. In the tune reader `mod_note` (which gave a whole cell, not a note) is `mod_cell_at`;
`pitch_note` and `pitch_of_note` are `pitch_note_of_period` and `pitch_period_of_note`; the
player's `made`, `waiting`, `target`, `offset` and `delay` are `numbers_made`, `late_period`,
`glide_target`, `sample_offset` and `row_delay`; a star's `z` is `distance_or_layer`; `cues_find` is
`cues_cue_of_mark`; `bits_get` is `bits_is_ink`. About 600 places in 64 files (an estimate: it was done by a script), and the built
program is the same to the byte before and after, which is the check that a rename changed
nothing. (One thing the rename script did change and shouldn't have: the scroller's message,
"480 DOTS DOWN ONE WIRE", became "DOTS HEIGHT ONE WIRE". The program coming out 8 bytes longer
gave it away.)

## 2027-01-01: Starfields, flying at you and sliding past

The cheapest effect there is for a screen fed down a slow wire: only the stars change, a few hundred
dots out of 153,600. So where plasma had to pick between a small window and half speed, stars get the
whole screen at full speed.

![Stars flying at you behind the Nullwave logo, and three layers sliding past](media/2027-01-01-stars.webp)

Two setups, 240 stars each:

- **3D (cue 11).** Each star has a place in space, and every frame it comes a little nearer. Where it
  shows is the oldest trick in 3D: divide by the distance. A far star sits near the middle and barely
  moves; as it nears, the same sideways place is divided by less and less, so it slides outward faster
  and faster. Near stars are brighter, and the nearest are two dots wide. They pass *behind* the
  Nullwave logo: a star is drawn only where the picture is its background colour.
- **2D (cue 12).** Three layers sliding sideways over black, the near layer big, bright and four times
  as fast as the far one: how the hedge rushes past a train window while the hills crawl.

A poke from the tune changes the speed (the 2D field's last speed runs backwards).

Each frame the scene makes a list of what changed: rub out where each star was, draw where it is, as
runs of one or two dots, put in order down the screen. Each run is sent just after the glass's painting
has passed its row. If the sending falls behind the painting, that is safe too: it sends flat out
until it has caught up.

| Measured on the board | 3D behind the logo (cue 11) | 2D, three layers (cue 12) |
|---|---|---|
| Frames a second | 58.0 to 58.3 | 58.0 |
| Sent each frame | 445 to 500 runs, about 1,000 bytes of dots | 640 runs, 1,920 bytes of dots |
| The cut | dark for 48 ms | dark for 43 ms |

Every run also costs 11 bytes saying where it goes, so a frame is about 6,500 to 9,000 bytes on the
wire (worked out, not measured): a fortieth of a whole screen. The scene's code is 1,016 bytes, loaded
in 55 millionths of a second; its room is 171,576 bytes, mostly the picture at one byte a dot. Neither
setup lost a frame to the status line, which the scroller and plasma both do.

One small flaw left in: a star that crosses another that is standing still can rub it out until that
one next moves. Only the farthest stars are ever still, and on the screen it doesn't show.

Ten scenes now, and the test tune is 61 seconds with 36 marks, the stars first.

## 2027-01-01: Plasma, through a window and over everything

The slow swirl of colour every demo has had since 1990. Each dot gets a number by adding up waves that
run in different directions and drift at different speeds; the number picks a colour from a table of
256 that joins up all the way round.

![Plasma inside the Nullwave logo's ring, and over the whole screen](media/2027-01-01-plasma.webp)

A sine for every wave at every dot would be 600,000 sines a frame. The trick: each of our four waves
depends on one number only (x, y, x + y or x - y), so each is worked out once a frame as a short list,
about 2,500 look-ups in the sine table in all. A dot is then three look-ups and three additions. A
fifth small wave slides the "across" list left and right from row to row, which bends the straight
lines into curves.

Plasma changes every dot it covers, and the wire carries only about 81,000 dots in one repaint, just over half the screen, before any time is spent working them out. So
there are two setups:

| Measured on the board | In the Nullwave ring (cue 0F) | The whole screen, interlaced (cue 10) |
|---|---|---|
| Frames a second | 58.2 | 29.2 half-frames |
| Sent each frame | 185 rows of a circle, 53,130 bytes | 240 rows, 153,600 bytes |
| Time to make and send | 11.2 ms of a 17.3 ms repaint | 25.6 ms: two repaints |

- **In the ring,** one colour of the packed picture is made see-through inside a circle: plasma shows
  wherever the logo is its background colour, so the logo's wave floats in front. Each row is sent just
  as wide as the circle is there. It would work on any packed picture.
- **Over the whole screen,** even rows one frame and odd rows the next. Sending 240 rows fills a repaint
  by itself (the interlace scene measured 17.3 ms); making them adds 8.3 ms, 35 millionths of a second
  a row, so each half takes two repaints.

Russell, of both: "looked good". Plasma is all soft shapes, which is what interlacing is kind to. A poke
from the tune changes the colours: rainbow, neon or fire. Plasma now plays first in the test tune.

## 2027-01-01: The sine scroller

No demo is a demo without one: a message in big letters crawling from right to left for ever, riding a
wave. Ours runs over the packed pictures, with the letters shaded from top to bottom.

![The message bending over the sunset, and following the leader over the city](media/2027-01-01-scroller.webp)

It's worked out a column at a time. Each of the screen's 320 columns gets two things every frame: a
*mask* (which dots of the message fall in that column, as 64 bits) and a *top* (how high the wave puts
it). Any row of the screen can then be made by asking each column "is this row inside your slice, and
is that dot ink?". No picture of the message is ever kept. Only the band of rows the letters can reach
is sent, each row made (the picture's dots through its colour table, then the letters over them) and
sent just behind the glass's painting.

Three setups, each a cue the tune can call:

| Cue | Behind | The wave |
|---|---|---|
| 0C | the sunset | travels through the message: each letter bobs as it goes by |
| 0D | Nullwave, bigger letters | the same, tighter and quicker |
| 0E | the city | stands still like a track: follow the leader |

Follow the leader was Russell's ask: the first version's wave ran through the text, so nothing followed
anything. The fix is almost nothing, a wave that doesn't turn, so the message flows along a track and
every letter goes over the humps the one in front went over. It was tried two ways on the board: each
letter kept whole and upright, stepping over the humps as a block, and each column bending on its own.
Russell: the bending one "looks better". So that's the one in the setup; the whole-letter code stays,
tested, for a scene that wants blocky letters. A poke from the tune changes the wave: flat, half, full,
or twice as tight.

| Measured on the board | |
|---|---|
| Frames a second | 58.2 to 58.4 for two setups; 56.4 for the sunset one |
| Sent each frame | one band of 101 to 110 rows, 64,640 to 70,400 bytes |
| Time to make and send the band | 12.7 to 13.5 ms of a 17.3 ms repaint |

The sunset setup's 56.4 is one frame lost every half second, when the status line is printed (which
also asks the chip where its painting is, and takes several thousandths of a second): its band is low
on the screen and the pause makes it miss its moment. Russell didn't see it. It's a cost of measuring,
not of the effect, but it says the scroller has only 4 ms to spare.

Also new: the sine table has a file of its own (`src/sine.c`), since everything is going to want it;
and `demo_look` shows one scene alone, 20 seconds a setup, for a good look at it. The font is still our
one set of block capitals: other fonts are on the list. The scroller now plays first in the test tune.

## 2027-01-01: Sprites: a dozen animated things over a picture, at full speed

The first scene from the new list of effects to make (in the plan), and the first to use a cue's
*setup* properly. Twelve animated sprites fly over one of the packed logos, and the cue says which
background, which sprites, which path:

![Gems following a leader over the city; orbs in a ring over the sunset](media/2027-01-01-sprites.webp)

- **The sprites** are two sheets drawn by a script: a turning gem and a pulsing orb, 8 frames of 32 x 32
  each, 256 colours with number 0 meaning see-through. They're packed into flash like the pictures.
- **The paths** are sums on a sine table: follow the leader round a looping curve, a ring that turns and
  breathes, and a snake riding a wave off one edge and on at the other. A poke from the tune changes
  path in mid-flight.

There's no RAM for a whole 16-bit picture beside the background, and no need. The room holds the
background at one byte a dot and the sheet; each frame, only the rectangle around where each sprite was
and is gets made (a row at a time: background through its table, sprites laid over) and sent, just after
the glass's painting has passed it.

| Measured on the board | |
|---|---|
| Frames a second | 58.2 to 58.7 mostly; 56.0 at worst, when the sprites are strung from top to bottom |
| Sent each frame | 12 rectangles, 26,000 to 30,000 bytes (a whole screen is 307,200) |
| Time sending, with the waits for the painting | 6.8 to 13.7 ms of a 17.3 ms repaint |
| The scene's code, and its room | 2,016 bytes loaded in 101 millionths of a second; 172,256 bytes |

The scene now plays first in the test tune, which is 38 seconds long.

## 2027-01-01: The tune takes charge: cues and pokes from the tracker

What says when a scene starts? Russell chose: the tune itself, from inside the tracker ("allowing you to
control everything from the tracker"). A MOD's effect 8 did nothing on the Amiga, so it's free to be a
**mark**: a two-digit value dropped on any row, which the pictures act on when the tune gets there.

The 256 values are split in two:

- **00 to 7F, a cue: cut to a scene.** The value is a line in a table in the program, and the line names
  a scene and a *setup* number the scene reads as it starts. So one scene's code can be many cues: the
  logos scene is already four of them, one for each picture. Later, "sprites over a picture, with this
  picture and these sprites" is just another line.
- **80 to FF, a poke: a number from 0 to 127 for the scene that's playing,** to do what it likes with.
  The logos scene changes picture; the ball changes colour. This is what will make things flash on the
  snare.

There's no sound board yet, so the test runs silently but in time: the player is kept up with the clock
and its sound thrown away. The tune is a click track made by a script, 31 seconds long with 16 marks.
On the board, over 39 marks in a row, every one did what it should:

| Measured on the board | |
|---|---|
| How late a mark was acted on | 1.0 to 24.3 ms, mostly under 17 |
| Then, for a cue, the dark of the cut | 41 to 110 ms, as before |
| For a poke that changes a whole picture | 4 to 18 ms to unpack, 42 ms to send |

The lateness is one frame of the scene: a mark can't be seen while a frame is being made and sent. A row
of the tune lasts 120 ms, so a poke lands well inside its row. A cut is about half a row of dark, so a
cue that must hit the beat may want to sit a row early: that's for ears to judge, when there's sound.

One thing to know: OpenMPT plays effect 8 as panning, so a tune with marks in it pans about when played
there. Our player, like the Amiga, leaves the sound alone (a test checks the numbers are identical with
and without a mark).

## 2027-01-01: Still pictures, packed small and unpacked in a blink

A megademo wants still pictures: logos, title cards, backdrops. A whole 16-bit picture is 307,200 bytes
and the flash holds 4 million, so they have to be packed. Russell chose the form: 256 colours from a
table (one byte a dot, which halves it), then squeezed the LZ4 way. LZ4's packed bytes are a string of
notes saying "here are some new bytes; now copy so many from so far back in what you've already
unpacked". Unpacking is nearly all copying, so it should be quick. Now it's measured.

The test pictures are four logos of made-up cyberpunk companies (Russell's idea), drawn by a script and
made harder for the packer one by one:

![Four logos: Nullwave, Hexa-Core Industries, Sundial Orbital, Mirage District Systems](media/2027-01-01-logos.webp)

| Picture | Colours | In flash (from 153,600 bytes) | Unpacked on the Pico in |
|---|---|---|---|
| Nullwave: two flat colours | 2 | 5,528 bytes (3.6%) | 5.2 ms |
| Hexa-Core: flat colours, a fine grid, small writing | 7 | 7,711 bytes (5.0%) | 3.9 ms |
| Sundial: smooth fades, speckled to fit 256 colours | 238 | 43,556 bytes (28.4%) | 13.1 ms |
| Mirage: a city in the rain, glow and windows | 255 | 87,773 bytes (57.1%) | 18.0 ms |

All measured on the board. My guess beforehand was 10 to 30 ms, so it's at the quick end: even the worst
is about one repaint of the glass. The flattest logo is slower than the second because it is nearly all
"copy the byte just before, thousands of times", which has to go a byte at a time.

What it means for the demo: a flat logo costs a few thousand bytes of flash, so there can be hundreds. A
busy picture costs most of a hundred thousand, so about forty would fill the flash. Speckle is what
hurts: the fades in the third and fourth pictures are turned into a scatter of dots to fit 256 colours,
and a scatter has little in it that's been seen before.

How it's built: `tools/pack_pictures.py` packs every PNG in `pictures/` into the program at each build
(and unpacks each again to check itself); `src/packed.c` is our own unpacker, 356 bytes of code, tested
on the PC with good data and with nonsense (it never writes outside the memory it's given). The sixth
scene in the test demo unpacks each logo into its room, one byte a dot, and turns each row into real
colours through the table as it's sent.

Sending is now the slow part: 41.6 ms for a whole picture, 8 ms more than a picture that's already 16-bit
(the look-up in the table, a row at a time). That's over two repaints, so when one logo replaces another
with the light on, old and new share the screen for a repaint or two.

## 2027-01-01: Interlacing: the whole screen at full speed, by a hair

A whole picture takes two repaints of the glass to send, so anything that changes every dot was stuck at
29 pictures a second. The old television answer is interlacing: send the even rows one frame and the odd
rows the next. Half the bytes, and by sums it would just fit in one repaint. Russell chose it over drawing
at half size: "let's just stick with interlacing to get the appearance of 60fps".

It does fit, just. The test wobbles a still card like jelly, an effect that needs no drawing: every screen
row changes every frame, but each is only a different row of the same picture in RAM.

| Measured on the board | |
|---|---|
| Half-frames a second | 57.65, with the glass repainting 57.70 to 57.91 times |
| Time to send 240 rows | 17.34 ms |
| One repaint of the glass | 17.27 to 17.33 ms |
| One row | 72.2 millionths of a second: 68.3 for its dots, 3.9 for saying which row it is |

So it slips slowly behind the painting and gives up one repaint every few seconds. And the sending fills
the whole repaint: nothing is left for drawing. A real full-screen effect will need its drawing done
somewhere else while the sending goes on.

The first try showed nothing useful, which was Claude's mistake: the picture chosen was plain blue with
thin lines across, so a wobble had no shapes to bend. Russell filmed it, and the frames of his videos
(pulled out with ffmpeg) showed what words couldn't. With a better card the wobble was plain to see, and
so was interlacing's weakness: the card's one-row-thick lines strobed and showed double. A line that moves
an odd number of rows is drawn on this frame's rows while its old place waits for the next frame. With
those lines rubbed out: "that all looks good now". So interlacing is a trick for scenes of big shapes and
soft shading, and it's now the fifth scene in the test demo.

Also decided today: still pictures in flash will be 256 colours from a table, packed the LZ4 way; a
full-colour picture is packed the same way and accepted as big. Nothing of that is built yet.

## 2027-01-01: The tracker player runs on the Pico (silently)

The sound boards aren't here yet, but the player needn't wait. Its four files went into the Pico's build
unchanged: they were written hardware-free and tested on the PC. The Pico has no files, so a small tool
turns each MOD in `tunes/` into a table of bytes at build time; the tunes sit in flash and are played
straight from there.

A measuring demo played each tune once through as fast as the Pico could go, throwing the sound away, and
timed every piece (441 numbers for each side: a fiftieth of a second at 22,050 a second).

| Tune | Length | Made in | A 20 ms piece took | Share of one core | Fingerprint, Pico and PC |
|---|---|---|---|---|---|
| aardvark_anomaly | 37.4 s | 0.94 s | 504 µs (longest 602) | 2.5% | 817805D2 |
| covid19-sux | 67.4 s | 1.70 s | 503 µs (longest 599) | 2.5% | 9C967196 |
| deadline_returns | 59.9 s | 1.53 s | 508 µs (longest 604) | 2.5% | 1AB55700 |
| helmetguy3 | 160.8 s | 4.12 s | 512 µs (longest 618) | 2.6% | C7836146 |

All measured on the board. The player runs about forty times faster than the music plays, so it will take
a fortieth of one core: far less than the 9% worst case worked out by sums before it was written.

The fingerprint is one number summing up every value the player made for the whole tune. The PC's player
prints it too, and all four match: the Pico makes exactly the sound Russell listened to and approved on
the PC, to the last bit. A different processor, a different compiler, the same numbers.

Next, when the boards arrive: the sound itself.

## 2027-01-01: The film is a rave dancer

Russell: "it would be good if our silhouette movie was of someone rave dancing - as that's the sort of
thing we'll want to show for the real demo". So the stand-in film changed from drifting discs to a dancer:
a jointed figure seen from the front, still made by sums in the PC tool. Hips bounce on the beat and sway,
arms pump overhead one higher than the other, legs step-touch, four beats to a loop of 120 frames. Every
limb is a fat round-ended line, and every joint's swing fits a whole number of times into the loop, so the
last frame runs into the first.

![The dancer, arms up, in black on orange](media/2027-01-01-dancer.webp)

| Measured | Discs | Dancer |
|---|---|---|
| Runs in a frame | about 600 | about 950, at most 1,164 |
| Bytes of dots in a frame | about 10,000 | about 4,700 |
| Time to send a frame | up to 15.8 ms | 11.9 ms, at most 12.4 |
| Frames a second | one a repaint | one a repaint (58.2, glass at 57.9) |
| The film in flash | 288 KB | 461 KB |

The dancer has far more outline than the discs, most of it creeping a dot or two a frame: nearly twice the
runs for half the dots. It still keeps pace with the glass's painting. The film is stored as plain tables in
the program: every run one 32-bit number (column, row, how many dots, ink or paper), and a table of where
each frame's runs begin. Most runs are one to three dots, so a tighter format could halve it; not needed
while 3.4 MB of flash is free. Russell: "yep dancer looks good".

## 2027-01-01: A silhouette film, and a fault run to ground

**The film.** The fourth scene is a two-colour film, the Amiga-demo kind: black shapes on orange. It keeps
no picture in RAM at all. A PC tool makes the film at build time (a stand-in for now: four discs drifting
and merging, 120 frames) and packs each frame as only the runs of dots that differ from the frame before:
"row 200, from column 57, 3 dots become ink". The scene reads a frame's runs from flash and sends them
straight to the screen. They go top to bottom, and a row's runs are held back until the glass's painting
has passed that row, so nothing tears.

![The film's first frame: four black discs on orange](media/2027-01-01-silhouette.webp)

| Measured on the board | |
|---|---|
| Frames a second | 55.0 to 56.6, with the glass repainting 56.27 times: one frame a repaint |
| Runs sent in a frame | about 600, at most 750 |
| Bytes of dots in a frame | 8,300 to 10,600 (a whole picture is 307,200) |
| The scene's room in RAM | 1,280 bytes: one row of ink and one of paper |
| The whole film in flash | 288,016 bytes |

Russell: "basically looks good - silhouette works".

**The fault.** Three odd things had been seen, each only once: the ball scene drawn over the scroll scene's
card; a read-back check answering `0000`; and tonight the scroll scene's title scrolling away with the card,
when it should be held still. Each is the chip not hearing one command. And each came straight after a
question to the chip.

This chip mis-hears whatever is said next for a while after one of its longer answers: found on 31 Dec, when
a wait of 2 thousandths of a second cured it and the code was given 2.5. A measuring tool (`demo_quiet.c`)
asked, waited, asked again, a hundred times at each wait:

| Wait after the first question | Wrong second answers in 100 |
|---|---|
| 2.0 ms and under | 100, every round |
| 2.5 ms | 100 in the first round after starting; 0 in every later round |
| 3.0 ms and over | 0, every round |

So the edge is sharp, it moves, and 2.5 was sitting on it. The bad starts were all ones where the glass
repainted slowly (about 56.2 a second, not 57.9): the chip's own clock seems to run slower on some starts,
and the quiet it needs stretches with it. The wait is now 5 thousandths of a second. Why the chip's clock
differs from start to start still isn't known.

Next: cues from the tune, which needs the music player on the Pico.

## 2027-01-01: A scene owns its picture

Until now one 307,200-byte picture sat in RAM for everything to draw in. Now there isn't one. Each scene has
a "room" as big as it needs, and the rooms all share one place in RAM, as long as the biggest. Nothing of a
room is kept in flash: the loader fills it with zeros at each cut. A scene's "start" now sends its own first
picture, in whatever way suits how it keeps it.

A third scene proves the point. It keeps its picture at one bit a dot, ink or paper, in 19,200 bytes: a
sixteenth of the others'. A block slides about over a card of rings and a chessboard, flipping the dots
under it. The screen still wants 16 bits for every dot, so each row of the changed rectangle is turned into
real colours just before it's sent, through one row's worth of memory.

![The one-bit scene's card: rings, a chessboard and stripes in two colours](media/2027-01-01-mono-card.webp)

| Measured on the board | Ball | Scroll | One-bit |
|---|---|---|---|
| Code and variables, loaded from flash | 388 bytes | 184 bytes | 484 bytes |
| Room | 307,200 bytes | 307,200 bytes | 19,840 bytes |
| Screen dark for the cut | 44 ms | 42 to 45 ms | 110 ms |
| Frames a second | 57.2 to 57.5 | 57.0 to 57.1 | 56.9 to 57.4 |

The one-bit scene's cut is dark for longer because its whole picture is turned into colours a dot at a time:
fine for a small rectangle each frame, slow for a whole screen. Working a byte at a time is the fix, before
the silhouette scene needs it. Russell: "scenes all look good".

A bug caught by the memory report before it reached the board: the linker first put the Pico's spare memory
inside the rooms, because the last room it was told about was the small one. The report showed RAM use
falling by 286 KB, which couldn't be true.

The fault watch caught its fault again, with the bytes this time: one cut in twelve read back `0000` where
`180D` was sent. Both bad starts so far are ones where the glass's repaint rate measured an odd 56.22.

Next: a silhouette scene.

## 2027-01-01: Insert disk 2: two scenes share one stretch of RAM

The megademo's first machinery works. Two scenes, a bouncing ball and a scrolling card, take turns every
six seconds, and only the one that's playing is in RAM. Each is kept in flash; at its turn the loader wipes
a stretch of RAM and copies the scene in, over the top of the last one. Both are built to run from the same
addresses.

The linker (the program that decides where every function lives) does the hard part with one word,
OVERLAY: "these pieces all want the same place in RAM, and each its own place in flash". The Pico SDK's
linker script leaves an empty file for a project to add exactly this. A second word, NOCROSSREFS, makes the
build fail if one scene calls into another, which would be a jump into code that isn't there. Tried: it
fails, naming both scenes.

A scene is two functions: "start" draws its first picture, "frame" makes one frame. The loader does
everything else, the same for every scene (Russell: "we need a standard way to end one scene and move to
the next"): backlight off, every screen trick undone, the new scene loaded, its first picture sent whole,
backlight on. A scene never tidies up after itself.

| Measured on the board | Ball | Scroll |
|---|---|---|
| Size in the shared stretch (code and variables) | 380 bytes | 184 bytes |
| Time to load from flash | 10 to 20 millionths of a second | 11 millionths |
| Screen dark for the cut | 43.0 ms | 43.9 ms |

The load is nothing: the cut's time is all in sending the new picture. Russell: the swaps are clean and
"blink is fine". Before the standard cut, going from scroll to ball flashed (the card snapping back to its
unscrolled place for a couple of repaints).

One fault isn't explained. Once, the ball scene's first picture didn't arrive and the ball drew over the
scroll's card. A check that reads dots back from the chip after each cut then caught one start where six
cuts in a row read back wrong, and nineteen other starts with none. The check now stays in the loader and
reports in the status line. A bug caught before it reached the board: the linker had moved the stretch four
bytes along to a round address, and the loader would have copied each scene to the wrong place.

Next: a scene that keeps a smaller picture of its own, or none.

## 2027-01-01: It's a megademo, and a box of screen tricks

Decided: the thing to make is a megademo, "like a 5 disk amiga demo" (Russell). Several scenes in time with
a tracker tune, each scene's code copied from flash into the same stretch of RAM when its cue comes: this
machine's "insert disk 2". The flash has room for nearly four and a half Amiga floppies. Each scene chooses
how to keep its picture: not every one needs the full 307 KB. Two-colour silhouette animations, packed small
and sending only the edges that moved, look like the cheapest and fastest thing this screen can do.

Then the tricks: ways to change the whole screen for a few bytes down the wire, or none. Nine were tried one
after another on a still card of colour bars and ramps, and all nine work:

| Trick | Cost |
|---|---|
| Strobe, by switching the backlight pin | Nothing sent |
| Fade, by pulsing the backlight pin a thousand times a second | Nothing sent |
| Invert every colour | 1 byte |
| Show only a band of rows (a curtain opening) | 5 bytes |
| Drop to 8 colours | 1 byte |
| Swap red and blue | 2 bytes |
| The chip's four brightness curves | 2 bytes |
| Jump the scroll position (shake, or swap the two halves) | 3 bytes |
| Read the picture back out of the chip's memory | Slow, but it works |

The last isn't an effect but a find: the chip gives back the very dots it was sent, so a scene could keep no
picture of its own and ask the chip what's on the screen. The strobe is kept slow, two flashes a second:
fast full-screen flashing is unpleasant, and dangerous for some people.

## 2027-01-01: The first tune

Our own player plays a whole tune, on the PC for now, into a sound file. Two more pieces made it.

**A voice: one sample at one pitch.** A sample is a list of numbers, where the speaker cone should be at each
moment. Hand them out fast and the note is high, slowly and it is low: a note is only a speed for walking
through the recording. The Amiga's sound chip counted down from a number called the period between one byte
and the next, so tunes are written in periods, and a smaller period is a higher note. Our sound goes out at one
fixed pace (22,050 numbers a second), so a voice moves through its sample by a fraction of a byte each time:

    step = 3,546,895 / period / 22,050        (the C in the middle, period 428: 0.376 of a byte)

Played as a scale, a 272-byte sample sounded right to Russell: eight notes from one recording.

**The player: rows in time.** A tracker's beat is the tick, 50 a second on the Amiga, one for each repaint of
the television picture, the one steady clock every Amiga had. A row lasts 6 ticks unless the tune says
otherwise. With no television to count, the player counts numbers sent out: 441 to a tick. On a row's first
tick each of the four cells can name a sample, start a note, and give an effect; so far only "set volume" and
"set speed", which these tunes need to be in time and to stop their notes.

**Left and right.** The Amiga wired channels 1 and 4 to the left speaker and 2 and 3 to the right, nothing in
between. Copied faithfully it was harsh (Russell: "i prefer mpt's version", OpenMPT's), so each channel now
plays three quarters on its own side and a quarter on the other.

CityXen's four chiptunes came out recognisable and in time.

**Then the effects those tunes use.** Things that happen once happen on a row's first tick; things that
happen smoothly take a small step on each of the other ticks, which is why a tick is the unit of time.

- **Arpeggio:** the pitch changes every tick, the note, then a few semitones up, then a few more, round and
  round. Fast enough, three notes in turn sound like a chord from a single channel: the sound of a chiptune.
- **Slides:** the period steps down (pitch up) or up (pitch down) on every tick but the first.
- **Jump and pattern break:** carry on from another place in the song, or end a pattern early. A jump back
  is how a tune loops for ever.
- **Fine tuning:** a sample recorded a touch sharp or flat gets slightly shifted notes. The Amiga kept a
  table for each of 16 tunings; ours are worked out by a sum, and are now and then one away from the Amiga's.

With those, the four sound right to Russell.

**And the rest of ProTracker's usual effects,** written and tested by sums but not yet heard in a tune: glide
to a note, vibrato and tremolo (the pitch or the volume wobbling, by a 32-entry table of a wave's heights, as
the Amiga's trackers did it: looking a height up is far quicker than working it out), volume slides, starting
a sample part-way in, and the "E" effects: fine slides, striking a note again for a drum roll, cutting it
short, striking it late, repeating part of a pattern, holding a row, and the treble filter (a real switch in
the Amiga's hardware that tunes flipped for effect; here a small sum that smooths quick changes away). Only
one of ProTracker's effects is left out: "invert loop", which rewrites the sample as it plays, and on the Pico
the tune sits in flash, which can't be written.

## 2027-01-01: A button for the screen's light

A bright screen running a demo beside the keyboard is a distraction when the work is somewhere else, and the
only way to stop it was to pull the plug. Now a push button turns the backlight off and on, in every demo.

The screen's LED pin had been wired to 3.3V: always lit. A multimeter in that wire read 2.4 thousandths of an
amp: the pin is only a signal, and the board switches the lamp's real current itself. A Pico pin can give
that, so the wire moved to one (GP21), and the button sits between another pin (GP15) and ground.

Two things learned:

- **Buttons bounce.** The metal contacts flicker for a few thousandths of a second as they close, and a fast
  program would count several presses. So the Pico looks at the button every 10 thousandths of a second and
  believes a change only after three looks running.
- **A timer does the looking.** The Pico's timer interrupts whatever demo is running, for a few millionths of
  a second, so no demo needs to know the button exists. The demo draws and sends in the dark just the same:
  56 frames a second before the button went in, 56 after.

## 2027-01-01: Reading a tracker tune

The music will be old-school tracker tunes, played by a player written here from nothing, a piece at a time,
because how tracker players work is one of the things to learn. MOD first (the Amiga's own format), then S3M
and XM.

Piece one is the reader. A MOD file is two kinds of thing: up to 31 **samples** (short recorded sounds), and
**patterns**, grids of 64 rows by 4 channels where each cell says "start this sample at this pitch" and gives
one effect. The reader opens a tune and hands back its samples, the order its patterns play in, and any cell.
It makes no sound yet.

Four chiptunes by CityXen (CXN) are the first tunes to test with, used under their terms: free to use, with
credit ([tunes](https://github.com/mtg101/pi_spi_ram/tree/main/tunes)). They show how little a chiptune
needs: the biggest is 13,262 bytes, and most of their looping "samples" are 34 to 130 bytes, one wiggle of a
wave played round and round. A few rows of Aardvark Anomaly as our reader sees them (note, sample, effect, for
each channel):

```
03 | A-1 01 ... | ... .. C00 | ... .. ... | ... .. ... |
12 | F-1 01 10A | ... .. ... | ... .. ... | ... .. ... |
19 | A-1 01 ... | ... .. ... | ... .. ... | D#3 02 047 |
```

`C00` sets the volume to nothing (the note stops), `10A` slides the pitch up, `047` is an arpeggio: three
notes swapped so fast they sound like a chord. Next: playing one sample at one pitch into a sound file on the
PC.

## 2027-01-01: Is running from RAM worth it? And a plan for sound

All our own code runs from the Pico's RAM, not from flash where programs normally live: a rule made on day one
on the guess that flash would be much slower. Russell asked whether that was too strict, so it was measured.
A build switch leaves our code in flash, and the ball-over-scrolling-ground demo ran both ways for about ten
seconds each:

| | From RAM | From flash |
|---|---|---|
| Drawing a frame | 180 millionths of a second | 181 |
| Sending it | 598 | 599 |
| Frames a second (lines sending the same bytes) | 56.0 | 53.9 |
| RAM the code takes | 5,052 bytes | none |

The work itself is no slower from flash. The Pico keeps the last 16 KiB it read from flash in a fast cache,
and all our code is 5 KiB, so after the first time round it's all there. (The first frame after a status line
did take 227 against 184: the cache filling up again.)

The frame rate is the odd one: the flash build lost one more repaint around each twice-a-second status line.
Why isn't known yet; that part of the loop takes about as long as a repaint, so a small delay can tip it over.
It's the kind of now-and-then hitch the rule is there to prevent, and the rule costs 1% of the RAM, so it
stays for now. The switch stays too, to measure again when there's more code.

**Sound.** Demos want music, and an Amiga-style tracker tune fits easily: tunes are 50 to 300 KB and 3.9 MB of
flash is free. The Pico has no sound output, so two small sound boards are going to be tried: one with a
socket for a powered speaker, in stereo, and one with its own amplifier for a bare speaker. What they are and
what to buy: [sound.md](https://github.com/mtg101/pi_spi_ram/blob/main/sound.md).

## 2026-12-31: A ball over an endless scrolling ground

The pieces put together: a chessboard ground of two blues scrolls up the screen without end, a yellow ball
bounces around over it, and a strip at the top stays still and shows the frame rate. Russell: "smooth, no
tearing, strip stable and clean, can't see any seams".

Each frame the Pico does three things:

1. **Draws in its own copy of the picture:** mends the ground where the ball was, draws the two rows of ground
   that are about to come round at the bottom, and draws the ball in its new place.
2. **Sends the new scroll position** (three bytes) while the glass's painting is near the top. The chip takes
   it up at the next repaint, so it can't tear.
3. **Sends what changed:** the two new rows and one small rectangle round the ball, each once the painting has
   passed below it.

Measured on the board:

| What | Number |
|---|---|
| Frames a second | 55.98 (the glass repaints 57.87 a second) |
| Drawing one frame | 181 millionths of a second |
| Bytes sent each frame | 5,243 (a whole picture is 307,200) |
| Sending them | 597 millionths of a second |

So a frame's work takes under 0.8 ms of the 17.3 ms each repaint allows. The two frames a second short of the
glass's rate are the Pico printing its status line and re-checking the glass's beat twice a second (about
20 ms each time); Russell couldn't see the hitch.

How the ground goes on for ever: the chip's memory below the strip is used as a ring of 432 rows. Row number
N of the endless ground lives in ring row N mod 432, and the scroll position says which ring row is shown
first. The ball stays put on the glass while the ground slides under it, so in the chip's memory the ball has
to be redrawn two rows further on every frame, and where it straddles the join of the ring it is drawn in two
pieces.

## 2026-12-31: Scrolling for three bytes a frame

The screen's chip can scroll by itself. Tell it which line of its memory to show first and the whole picture
moves up the glass, what leaves the top coming round at the bottom. No dots are sent: one command, three bytes.
A test card (two slanting stripes, a ball, a square) glided up the screen at 58 steps a second, smooth, at one
line a step and at four.

The question that mattered for mixing scrolling with everything else: when does the chip act on a new
position? At once, part-way down a repaint, would mean a tear. So the Pico sent two positions in every repaint,
"half-way down the card" in the middle and "the top of the card" later, and moved that second command about
to see which position won:

| Second command sent at | Seen |
|---|---|
| Line 440 | A steady picture |
| Line 481, in the glass's short rest | A steady picture |
| Line 4, just after the top | Flashing between the two |

Never the top half of the card shown twice, which is what acting at once would look like. So the chip notes
the position and takes it up once a repaint, at the top; the flashing is the second command arriving right at
that moment, sometimes just before and sometimes just after. **Scrolling can't tear on this screen.**

Also in this step:

- **Lines held still.** The chip can keep strips at the top and bottom fixed while the rest scrolls. The test
  ran with a 48-line label strip that stayed put over the moving card.
- **Letters.** The three still spells looked alike and couldn't be told apart (Russell: "can we have a letter
  to indicate please"), so the project now has its own block letters: capitals, digits, full stop and colon,
  5 dots by 7, any size. They'll put the frame rate on the screen later.
- **The program is in pieces now:** the shared start-up and status line in one file, each demo in its own
  (the ball, the scroll test), and one line that picks which runs.

## 2026-12-31: A bouncing ball, 58 times a second

The first moving thing built the way the rest will be: draw into the Pico's own copy of the picture, then send
only what changed. A yellow ball bounces around the whole screen over a backdrop of deepening blue with pale
lines across it.

For each new position the Pico mends the backdrop where the ball was, draws the ball where it is, and sends one
small rectangle holding both places: 3,960 bytes, where the whole picture is 307,200. It sends it just after
the glass's painting has passed below that rectangle, so the painting never meets a change half-made.

| | This morning's base | The ball |
|---|---|---|
| Frames a second | 23 | 58: one for every repaint of the glass |
| Tearing | Yes | None |
| Sent each frame | 307,200 bytes, 43 ms | 3,960 bytes, 0.45 ms |
| Drawing each frame | 2.7 ms | 0.11 ms |

All measured by the Pico. On the screen (Russell): smooth, the ball always whole and round, the backdrop
untouched behind it, every edge reached. The wire now sits idle for 97% of each frame, which is the room
everything else will be built in.

- **The backdrop is worked out, not stored.** There's no room in RAM for a second copy of the picture to mend
  from, so the backdrop is a rule: each dot's colour depends only on where it is. Any rectangle of it can be
  drawn again on demand.
- **A bug the numbers caught:** the first version showed 112 frames a second in bursts. When the ball moved up
  the screen, the line to wait for moved up too, the wait saw "only just past it" and let a second position
  through in the same repaint. Now it never goes twice in one repaint.
- **The glass's clock drifts.** It measured 57.74 repaints a second earlier and 57.90 an hour later, most
  likely warming up. The Pico measures it at every start and checks twice a second.
- **It does hit a corner.** A sum on the PC says dead on, bottom right, 39 seconds after starting, then a bottom
  corner again every 2 minutes 53 seconds.

## 2026-12-31: No more tearing

A white bar sliding across the screen, sent as fast as the wire allows, tears: somewhere along it, one part of
the bar is a step ahead of the rest, and the break wanders. That's the glass being repainted (57.74 times a
second, measured) while a new picture is only part-way in.

The cure is to send in step. The chip says which line it is painting, so: ask, work out when the painting will
next be just past the top, and start sending then. The painting runs down the glass about twice as fast as the
picture arrives, so it stays ahead all the way; and its next lap never catches the sending up, because a whole
picture takes 32.8 ms to send and two repaints take 34.6. Every repaint then shows one whole picture, old or
new, never half of each. **Seen on the screen: free-running, the bar tears; in step, it doesn't.**

| Way | Frames a second (measured) | Tears? |
|---|---|---|
| The base from this morning (bytes swapped as it sends) | 23.1 | Yes |
| Picture kept in RAM in the wire's byte order, sent flat out | 30.3 | Yes |
| The same, in step with the glass | 28.9 (27.9 with a status line printed twice a second) | No |

What it took:

- **The picture is kept in the wire's byte order.** Swapping each dot's two bytes during the send cost 10 ms a
  picture, and at 43 ms the painting's next lap would catch up. Drawn with the bytes already changed over, the
  picture goes out exactly as it sits in RAM: 32.8 ms, the wire's own limit.
- **The screen is upright for this,** 320 across and 480 down, so the picture's rows are the very lines the
  glass is painted by.
- **The Pico keeps the beat itself.** It asks the chip only twice a second and counts the time in between on
  its own clock, having first measured the repaint to a fine figure (two readings a third of a second apart).

Two bugs on the way, both worth remembering:

- **A white screen.** The chip had gone to sleep. It turns out that for a moment after one of its longer answers
  the chip mis-hears whatever comes next, and "here comes a picture" was heard as "sleep". Found without anyone
  looking at the screen: the Pico asked the chip its power mode after each stage of starting up, and it said
  awake, awake, asleep. Cure: a pause of 2.5 thousandths of a second after each long answer.
- **A tear that sat still, a tenth of the way from the pins end.** That pause was being counted as part of
  "when the chip answered", so every send started 2.5 thousandths of a second late: just late enough for the
  painting's next lap to catch the last tenth. A tear that stays put means steady timing that's off by a fixed
  amount, and where it sits says by how much.

## 2026-12-31: The screen answers back

A ninth wire: SDO, the screen's own "talking" wire, to the Pico's GP4. First a check with a multimeter that the
screen talks at 3.3V and not 5V, since a Pico pin can't take 5V: the board's resting "high" level read 3.3V.
Then the Pico asked questions, slowly (3.9 MHz), and the screen answered:

- **"Who are you?" 7796.** The chip is the ST7796 the listing said.
- **"What colour depth?" 55.** The very setting we sent it earlier, coming back. Proof that reading works.
- **"Which line are you painting?" 282, 340, 398, 456...** asked 2 ms apart. The chip repaints the glass line by
  line and will say where it has got to. This was the one that might not have worked on this board. It does.

Two quirks, found by experiment:

- **Longer answers arrive one clock tick late.** "7796" first showed up as "3BCB", which is the same bits moved
  along by one. The chip sends one empty tick before it starts.
- **After a long answer the chip mis-hears what comes next.** At first only one ask in eight got an answer; the
  rest got 0. Asking four different ways changed nothing. Pauses did: two thousandths of a second of quiet and
  it answers. (What the quiet is really for turned up in the next entry, the hard way.)

From the answers: the glass is painted in 484 steps (480 lines and a short rest), a little under 60 times a
second. That's the clock a moving picture has to keep time with to avoid tearing. Next: try to.

## 2026-12-31: Real pictures

Plain colours were an easy test, so next: a whole picture held in the Pico's RAM (307,200 bytes, one 16-bit
colour for each of the 153,600 dots) and sent to the screen at 75 MHz. The Pico draws the very same test
pictures the PC tests draw, with the same code, so what's on the glass can be checked by eye against a known
picture: colour bars, smooth ramps, rectangles, and a new one made to answer "which way up?": a white line
round the edge, a red square in the top-left corner, a big yellow F, and two patches of the finest detail
there is, one-dot stripes and a one-dot chessboard.

All four show well, the fine patches included. So 75 MHz holds for real pictures, not just fills.

- **Which way up:** held upright with the pins at the bottom, the red square is top-right. So the picture is
  the right way up, and not mirrored, with the screen on its side and the pins on the right.
- **A picture takes 43.2 ms to send, measured: 23 a second, not the fill's 30.** The wire isn't slower. The
  picture in RAM keeps each dot as one number, and the wire wants that number's two bytes the other way round,
  so every row gets swapped just before it goes. A fill did that once; a picture does it 320 times. That's
  10 ms to win back later.
- **The base to beat: 23 frames a second.** Sending the same picture back to back, flat out: 23.1 a second.
  Drawing the whole picture afresh before each send (2.7 ms): 21.8. Both measured. The wire's own limit is 30.5.
  Everything from here on is measured against those.
- **Drawing is quick:** 2.3 to 7.4 ms for these pictures, the slowest being the ramps (1,920 thin rectangles).
- **RAM:** with the picture in place, 321,492 bytes are used and 202,796 are free.

## 2026-12-31: Full speed: 30 whole screens a second

How fast will the wire go? The Pico makes its SPI clock by dividing its own 150 MHz clock by an even number, so
near the top there are only four speeds to pick from: 18.75, 25, 37.5 and 75 MHz. (The 62.5 MHz in the first
sums belongs to the older Pico, whose clock is 125 MHz.) Rather than flash four programs, one program tries
them all: each round of red, green and blue runs at the next speed up, and the Pico times every fill.

| Wire speed | Full screen sent in (measured) | Full screens a second |
|---|---|---|
| 18.75 MHz | 131.5 ms | 7.6 |
| 25 MHz | 98.7 ms | 10.1 |
| 37.5 MHz | 65.9 ms | 15.2 |
| 75 MHz | 33.0 ms | 30.3 |

All four gave clean, solid colours on the screen, the wipe visibly quicker at each step. 75 MHz is five times
what the chip's datasheet promises, down ordinary breadboard wires. The first sums hoped for 20 to 25 full
screens a second; it's 30, and half the screen's dots can change in a 60-a-second frame.

Two things behind those numbers:

- **The pause between bytes is gone.** The first picture took 156.0 ms a fill at 18.75 MHz because the Pico's
  SPI unit paused after every byte. One setting changed ("mode 3": the clock wire rests high, not low; the
  screen reads the data on the same edge either way) and the same fill takes 131.5 ms. The times now match the
  plain sum, 8 ticks a byte, to within half a millisecond.
- **Plain colours are an easy test.** Every dot is the same, so some kinds of mistake can't show. A real
  picture with fine detail, sent at 75 MHz, is next.

## 2026-12-31: The first picture: red, green, blue

The screen is wired and it works, first try. Eight wires on two breadboards (the Pico on one, the screen on the
other; [the wiring, drawn](https://github.com/mtg101/pi_spi_ram/blob/main/wiring.md)). Power first: with only
the Pico's USB plugged in the screen lit up bright white, which is the backlight on and the chip not yet told
anything. Then the program: start the chip, and fill the whole screen red, then green, then blue, a second each.
All three came out the right colour.

What that settled:

- **The command-or-data wire is low for a command,** as the chip's datasheet says. The shop listing has it
  backwards.
- **The colour settings are right for this glass:** 16 bits a dot, red and blue the right way round.
- **A fill takes 156 ms, measured** by the Pico's own clock (156,033 millionths of a second, the same to within
  one each time), at a wire speed of 18.75 MHz: we asked for 20 MHz and that's the nearest the Pico can make
  without going over. So about 6 full screens a second for now.
- **The sum said 131 ms, and the extra 25 ms has a reason.** 307,200 bytes of 8 bits at 18.75 MHz is 131 ms.
  But in the setting we used, the Pico's SPI unit pauses for 1.5 clock ticks after every byte, so each byte
  costs 9.5 ticks, not 8: that sum gives 155.6 ms, which is what we measured. There's another setting the screen
  should accept that sends bytes back to back. Next step.
- **You can watch it draw.** Each new colour wipes across the screen as the bytes arrive. Held upright with the
  pins at the bottom the wipe runs right to left: the code treats the screen as lying on its side (480 across,
  320 down), so the picture's top edge is that right-hand edge. Not yet known: whether it's also mirrored. A
  plain colour can't tell us.

The code is small: the chip needs a restart, a "wake up", two settings and a "picture on" before it will show
anything, then three commands for each picture (which columns, which rows, here come the dots). It cost 2,984
bytes of RAM, 1,920 of them one row of the screen held ready to send; 510,300 bytes are still free.

Also: the wiring pictures were redrawn. The breadboard is one made for a Pico, with the pin names printed along
its edges, not numbers, so the pictures now show those names.

## 2026-12-31: Tests, before there's much to test

Before any screen code: a way to know it works. One command, `python tools/run_tests.py`, now does six things
and says pass or fail for each:

- builds the real program for the Pico, with every compiler warning about our own files counted as an error;
- checks every function of ours ended up in RAM, not flash;
- builds the drawing code a second time **for the PC**, and runs unit tests on it there
  ([Unity](https://github.com/ThrowTheSwitch/Unity));
- draws three whole 480x320 frames on the PC and compares them, dot for dot, with pictures kept in the repo;
- runs cppcheck, which reads the code looking for likely mistakes.

A seventh, only when asked: put the program on the real board and check what it prints. Its first try failed
for a homely reason: the serial monitor in VS Code had the probe's port open, and only one program can have a
serial port at a time. Now it says so and listens on the Pico's own USB port instead. With that, 7 of 7 pass: the
Pico itself reports that red is 0xF800, worked out by the same drawing code the PC tests check.

That works because the code is now split in two: files that touch the Pico's hardware, and files that only do
sums on a picture in memory. The second kind doesn't care what computer it's on, so it can be tested in a
second on the PC, with no board plugged in. The first drawing code is small: make a 16-bit colour, fill the
picture, fill a rectangle (cut to fit if it hangs off an edge). It costs 52 bytes of RAM on the Pico.

The same command runs on GitHub at every push; its first run there passed all six, in 1 minute 38 seconds.
GitHub's own scan of the C (CodeQL) found nothing.

Caught on the very first run, which is the point:

- the test I'd written had a wrong sum in it (the dimmest colour that shows is 0x0821, not 0x0841);
- cppcheck spotted a parameter that could be marked read-only;
- the Pico's compiler refused a header the PC had been happy with.

## 2026-12-31: The project is set up

The screen has arrived (a LAFVIN 4.0" TFT, 480x320) and the aim is smooth movement across the whole of
it. The sums say the wire can carry the full screen about 25 times a second at best, or about 4 dots in every 10
at 60 fps, so the trick will be in what gets sent; none of that is measured yet.

Today: the repo, the plan and this devlog. The language is C with the Pico SDK: Rust was tempting, but this
project is for learning the Pico and hardware, and C has the best support. There's a hello-world that builds
(a counted line and a flashing LED); it hasn't been on the board yet. The two
listings were read and written up in [screens.md](https://github.com/mtg101/pi_spi_ram/blob/main/screens.md): the
big screen's 14 pins are in the order the wiring plan expected, and the listing's note on the DC pin looks back
to front, which is worth knowing before the first blank screen. 
Then the chip's datasheet (ST7796S), which changed the picture:

- Over SPI it takes 16 or 18 bits a dot and nothing smaller. 16 it is: a third byte for colours nobody would
  notice isn't worth it.
- It only promises a clock of about 15 MHz, a quarter of the 62.5 the sums assumed. People run it faster, and
  its own timing table hints at room, but the real figure for this board has to be measured.
- It can scroll its picture by itself for three bytes, without tearing, in one direction.
- It has a "finished painting" signal, but this board doesn't bring it out. It can be asked which line it's
  painting, though, over the one wire we weren't going to connect. That's now a step in the plan.

Whatever speed turns up, the plan is to use what the screen's hardware offers: send only what changed, and let
the chip do the scrolling. How the tests will work is settled too
([tests.md](https://github.com/mtg101/pi_spi_ram/blob/main/tests.md)), though none are built.

And a rule for the code: ours runs from RAM, not flash, for the challenge and the speed. The Pico SDK and the
wireless chip's driver stay in flash, because the onboard LED hangs off that chip and its firmware (about 221 KiB)
won't fit in RAM beside a 300 KiB picture. To stop memory creeping up unseen, every build now ends with a report
of where each byte went (RAM and flash, ours and everyone else's), kept in git as
[memory-report.txt](https://github.com/mtg101/pi_spi_ram/blob/main/memory-report.txt), and the build fails if a
function of ours lands in flash. Today: 10.7 KiB of RAM used, of 512.

**And it runs.** The hello-world went onto the Pico 2 W through the debug probe ("Verified OK"), the onboard LED
flashes twice a second, and the PC shows the lines counting up, with the first measured number of the project:
the system clock is 150,000,000 Hz.

- The first try at flashing failed with "unable to find a matching CMSIS-DAP device": the probe's USB cable
  wasn't the one plugged in. With both powered it worked first time.
- OpenOCD prints an error about a device "0x1b1c:0x0c32" on every run, working or not. It's another USB device on
  the PC that it can't read while looking for the probe. Ignore it.
- The messages arrived over the Pico's own USB at first, and nothing through the probe's serial port: its second
  socket (UART) wasn't wired. Three wires later (GP0, GP1, GND), the same lines arrive through the probe too.

Next: finish talking through the screen, then set up the tests.
