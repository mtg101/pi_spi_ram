# How the code works

A tour of `src/` for someone who knows C but hasn't written for a small board before. It says how the
parts fit, why they are shaped the way they are, and the rules the code keeps to. The detail lives in
the comments of each file; this is the map.

Other documents: what the project is for ([IDEA.md](IDEA.md)), the screen chip ([screens.md](screens.md)),
the wiring ([wiring.md](wiring.md)), the tests ([tests.md](tests.md)), what's left to do ([PLAN.md](PLAN.md)).

Numbers marked *measured* were measured on the board; the rest are worked out.

## 1. The one fact that shapes everything

The screen is 320 dots across and 480 down: 153,600 dots, two bytes each, so a whole picture is
307,200 bytes. The wire to the screen carries 75 million bits a second, and the glass is repainted
about 58 times a second (*measured*: 57.7 to 58.0).

| | |
|---|---|
| A whole picture down the wire | 32.8 thousandths of a second (*measured*) |
| One repaint of the glass | 17.3 thousandths of a second (*measured*) |
| So, dots the wire can carry in one repaint | about 81,000: just over half the screen |

So **no scene can send the whole screen every frame**. Every scene is a different way round that: send
only the part that changed, send every other row, or get the chip to move the picture itself. That is
why the scenes look so different inside.

## 2. What runs, from power-on

```
main()                       src/main.c
  stage_start()              src/stage.c    printf, the LED, the screen, the button's timer
  demo_cues()                src/demo_cues.c   never returns
    loop for ever:
      bring the tune's player up to the clock     src/player.c
      for each mark the tune has reached:          src/cues.c
        a cue  -> scenes_cut(scene, setup)         src/scenes.c
        a poke -> scenes_poke(number)
      scenes_frame()                               one frame of the scene that is playing
```

There is no operating system and no threads. One loop does everything, and one timer interrupts it
every 10 thousandths of a second to look at the push button (an *interrupt*: the processor stops what
it's doing, runs a short function, and carries on where it was).

`main.c` runs one *demo*. The megademo is `demo_cues`; the others in [src/demos.h](src/demos.h) are
earlier steps and measuring tools, and any can be run by changing the one call in `main.c`.

## 3. The files

Two kinds, and the split matters:

- **Hardware-free files** use nothing of the Pico. They are built for the Pico *and* for the PC, where
  the unit tests and picture tests run them. All the sums live here.
- **Hardware files** touch pins, timers or the SPI unit, and are built only for the Pico.

| Hardware-free (tested on the PC) | What it does |
|---|---|
| `draw` | A picture in RAM: colours, filled rectangles and discs, sums on rectangles |
| `text` | Letters, 5 by 7 dots, at any whole-number size |
| `pictures` | Test cards and backdrops drawn with `draw` |
| `bits` | A picture at one bit a dot |
| `packed` | Unpacks the still pictures (LZ4), and turns colour numbers into colours |
| `silhouette` | Takes apart the two-colour film's runs |
| `sine` | The sine table |
| `sprites`, `scroller`, `plasma`, `stars` | The sums for those four scenes |
| `cues` | What the tune's marks mean |
| `mod`, `pitch`, `voice`, `player`, `tunes` | Reads and plays tracker tunes (MOD files) |
| `button` | Decides when a bouncy push button has really been pressed |

| Hardware (Pico only) | What it does |
|---|---|
| `screen` | The only file that talks to the screen |
| `stage` | Starts everything; the status line |
| `scenes` | Loads a scene from flash into RAM and runs it |
| `scene_*.c` | The ten scenes |
| `demo_*.c` | The demos `main.c` can run |
| `main` | Starts up and runs one demo |

Three more files are **made when the program is built**, by Python programs in `tools/`, and are never
in git: `silhouette_data.c` (the film), `tunes_data.c` (each file in `tunes/`), `packed_data.c` (each
picture in `pictures/` and `sprites/`). They are in the `build/` folder. That is where `tunes[]`,
`packed_pictures[]` and `silhouette_runs[]` come from.

## 4. Where code lives: flash, RAM and the linker

The Pico has two kinds of memory:

- **Flash**, 4 MB. Keeps its contents with the power off. The program is stored here. Code can run
  straight from it, but it is read over a slow wire through a small cache, so its speed is uneven.
- **RAM**, 512 KiB. Fast and steady, empty at power-on.

The **linker** is the last step of a build: it decides the address of every function and variable. It
works with **sections**, named bins that the compiler puts things in, and a **linker script** that says
where each bin goes. The Pico SDK supplies the script; we add to it.

### Our code runs from RAM

Every function of ours is written like this ([src/ram.h](src/ram.h)):

```c
void __not_in_flash_func(draw_fill)(const picture_t *picture, uint16_t colour) { ... }
```

`__not_in_flash_func` is the SDK's macro. It wraps the function's *name* and expands to the name with a
label on it, roughly `__attribute__((section(".time_critical.draw_fill"))) draw_fill`. The SDK's script
puts that bin in RAM, and the Pico's start-up code copies it there from flash before `main` runs. The
function is still called as plain `draw_fill(...)`. On the PC the macro is defined as just the name.

The SDK's own code and the wireless chip's driver (needed only for the onboard LED) stay in flash.
Tables of constants (`const`) stay in flash too: the letters' shapes, the sine table, the packed pictures.

After every build, `tools/mem_report.py` reads the linker's map of where everything went, writes
[memory-report.txt](memory-report.txt), and fails the build if a function of ours landed in flash.

### Scenes share one stretch of RAM

The megademo will have far more code than fits in RAM. So each scene is kept in flash and only the one
that is playing is in RAM: starting a scene copies it in over the last one. The old name for this is
**overlays**.

A scene's functions and variables use three markers ([src/scenes.h](src/scenes.h)):

```c
static void    SCENE_CODE(stars, send_run)(const stars_run_t *run) { ... }   // a function
static int     SCENE_DATA(stars, speed_number) = 0;                                   // a small variable
static uint8_t SCENE_ROOM(stars, background)[320 * 480];                      // big working memory
```

Each expands to the name with a section label: `SCENE_CODE(stars, send_run)` puts `send_run` in a bin
called `.scene_stars.code.send_run`. (`#scene` inside a macro turns the word into text.)

The linker is told what to do with those bins in [link/section_extra_post_data.incl](link/section_extra_post_data.incl):

| In the linker file | Meaning |
|---|---|
| `OVERLAY` | Every scene's piece is given the **same address in RAM**, but its own place in flash |
| `NOCROSSREFS` | Fail the build if one scene uses anything in another (the other isn't in RAM) |
| `> RAM AT> RAM_STORE` | Built to run in RAM; its bytes kept in flash |
| the rooms, `NOLOAD` | Each scene's `SCENE_ROOM` memory, all at one address too, with nothing kept in flash |

The linker also makes names such as `__load_start_scene_stars`. They aren't variables, only addresses,
and C code can use them to find where a scene is kept.

**The loader**, `scenes_cut` in [src/scenes.c](src/scenes.c), is then short:

1. Backlight off, so nothing half-made is seen.
2. Undo any trick the last scene left on in the chip (`screen_undo_tricks`).
3. `memcpy` the scene from flash to the shared stretch; fill its room with zeros.
4. Call the scene's `start`, which draws and sends its first picture.
5. Backlight on.

The stars scene is 1,016 bytes and loads in 55 millionths of a second; a cut is dark for 41 to 110
thousandths of a second (*measured*).

What a scene is, to the loader: a line in a table with its name, three function pointers (`start`,
`frame`, and `poke` if it wants one) and where it is kept.

## 5. Talking to the screen

All of it is in [src/screen.c](src/screen.c); [src/screen.h](src/screen.h) lists what it offers.

### The wires

SPI sends bytes down a wire one bit at a time. Four wires matter:

| Wire | What it's for |
|---|---|
| SCK, the clock | Ticks once for each bit |
| SDI, the data | Carries the bit; the screen reads it on each tick |
| CS | Held low while we are talking to the screen |
| DC | Says what the byte being sent is: low, a command; high, data |

The Pico has an SPI unit built in: hand it bytes (`spi_write_blocking`) and it shifts the bits out by
itself. CS and DC are ordinary pins that our code sets high and low.

### The chip has the picture

The screen's chip (an ST7796S) has a memory of its own holding the whole picture, and repaints the
glass from it 58 times a second. **We never draw on the glass.** We change dots in the chip's memory,
and the glass follows at the next repaint. So a still picture costs nothing to keep up, and changing a
small part costs only that part.

To change some dots, three commands:

1. **Set the columns** (`0x2A`): the first and last column, two bytes each.
2. **Set the rows** (`0x2B`): the first and last row.
3. **Write dots** (`0x2C`): then two bytes of colour for every dot of that rectangle, left to right,
   top row first.

In `screen.c` that is `set_rectangle` and `begin_rectangle_dots`. Everything that sends dots is built
on them:

| Function | Sends |
|---|---|
| `screen_send_wire_picture` | A whole picture |
| `screen_send_part` | One rectangle out of a picture in RAM |
| `screen_part_begin`, `_dots`, `_end` | A rectangle, handed over a row at a time as it is made |
| `screen_send_run` | A few dots along one row (11 bytes of "where", then the dots) |
| `screen_rows_begin`, `screen_send_row` | Whole rows in any order (6 bytes of "which row" each) |

### A colour, and its two byte orders

A dot is 16 bits: 5 of red, 6 of green, 5 of blue. `draw_colour(red, green, blue)` makes one.

The Pico keeps the low byte of a number first in memory; the wire wants the high byte first. Swapping
every dot as it is sent costs 10 thousandths of a second a picture. So pictures are drawn with the bytes
**already swapped** (`draw_wire_colour`), and go out exactly as they sit in RAM. The catch: both kinds
are a plain `uint16_t`, and the compiler can't tell them apart. Get it wrong and the colours are simply
wrong. `screen.h` says which kind each function wants. In the scenes, anything about to be sent is in
wire order.

### Keeping time with the glass

The chip repaints the glass line by line, top to bottom. If a row is changed just as the painting
crosses it, half shows old and half new for one repaint: a **tear**. So scenes send each piece when the
painting is somewhere else, usually just after it has passed.

The Pico can ask the chip which line it is painting, but the answer takes 5 thousandths of a second. So
it measures the length of a repaint once at the start, asks where the painting is twice a second, and
works out the rest from its own clock.

| Function | What it gives |
|---|---|
| `screen_wait_for_line(line)` | Waits for the painting to reach a line. Once a frame, it also keeps a scene to one frame a repaint |
| `screen_when_last_at_line(line)` | The moment the painting was last there |
| `screen_ns_per_line()` | How long the painting takes per line (about 35,800 thousand-millionths of a second) |

A repaint is 484 lines: 480 of picture and 4 of rest (`SCREEN_LINES_PER_REPAINT`).

The chip can also do things to the whole picture for a few bytes: scroll it, hold strips still, invert
it. `screen_scroll_area` and `screen_scroll_to` are the ones in use; [screens.md](screens.md) has the rest.

## 6. The tune is in charge

A tracker tune (a MOD file) is rows of notes played at a steady pace. One of its effects, number 8,
makes no sound here: it is a **mark**, and carries a number ([src/cues.h](src/cues.h)).

- `00` to `7F` is a **cue**: cut to a scene. The number is a line in the table in
  [src/cues.c](src/cues.c), which names a scene and a **setup**: a number the scene reads as it starts,
  meaning whatever it likes (which picture, which path).
- `80` to `FF` is a **poke**: a number from 0 to 127 handed to the scene that's playing.

So the tracker says *when*, and the table says *what*. There is no sound board yet, so
`demo_cues` runs the player silently but in time with the clock, and acts on each mark as the player
reaches it (*measured*: 1 to 48 thousandths of a second late, mostly the length of one frame).

## 7. The scenes

Every scene file has the same shape: its room, then `start`, `poke` if it has one, and `frame`. Each
file's top comment says what it shows, what is in its room, what it sends each frame, and what its
setups and pokes mean.

| Scene | Its way round the wire | Its room | Frames a second (about; *measured*) |
|---|---|---|---|
| ball | Sends only the rectangle round the ball's old and new places | A whole 16-bit picture | 58 |
| scroll | Sends nothing: the chip scrolls its own memory | A whole 16-bit picture | 58 |
| mono | Picture kept at one bit a dot; colours made as the rows are sent | 19,840 bytes | 58 |
| silhouette | A film stored as runs that changed; sends just those | 1,280 bytes | 58 |
| interlace | Even rows one frame, odd rows the next | A whole 16-bit picture | 58 half-frames |
| logos | A still picture: sent once, then nothing | 154,752 bytes | (still) |
| sprites | Only the rectangles the sprites touched | 172,256 bytes | 58 |
| scroller | Only the band of rows the letters can reach | 158,080 bytes | 56 to 58 |
| plasma | A round window; or the whole screen, interlaced | 158,180 bytes | 58; 29 half-frames |
| stars | Only the dots that changed, as runs of one or two | 171,576 bytes | 58 |

### The ideas they share

**A picture at one byte a dot.** A 16-bit picture of the whole screen is 307,200 bytes, most of the
RAM. So a background is kept as one byte a dot, a number from 0 to 255, with a table of 256 colours
beside it: 154,112 bytes. A row is turned into real colours just before it is sent
(`packed_colour_row`). In flash the picture is squeezed further by LZ4 packing, which replaces repeats
with "copy so many bytes from so far back".

**See-through.** One colour number means "nothing here". A sprite's number 0 lets the background show.
The plasma and the stars are drawn only where the logo's number is its background's, which is how they
pass *behind* the logo.

**Make a row, send a row.** Scenes without a whole 16-bit picture make one row of colours at a time in
a small buffer and send it, so their working memory is one row.

### The sums

Most effects are built from four small ideas.

**1. The sine table** ([src/sine.h](src/sine.h)). `sine_at(angle)` gives the height of a wave.

- An angle is a 16-bit number where **65,536 is one whole turn**. A `uint16_t` wraps round by itself,
  so angles never need bringing back into range.
- The answer runs from -32,767 to 32,767. For a wave that swings 30 dots either way:
  `30 * sine_at(angle) / 32767`.
- Reading the multipliers: if an angle is `x * 200`, the wave is 65,536 / 200 = 328 dots long. If it is
  `frame * 900`, the wave goes round once every 65,536 / 900 = 73 frames.

Why a table, when the processor can do fractions? A sine by the maths library takes far longer than a
look-up, whole numbers give exactly the same answer on the Pico and on the PC (so the tests can compare
pictures dot for dot), and a scene can need thousands a frame.

**2. Waves make paths and shapes.**

- *A circle:* x = middle + radius × cosine(angle), y = middle + radius × sine(angle). (Cosine is sine a
  quarter turn ahead.) The sprites' ring.
- *A looping figure:* one wave for x and a quicker one for y. The sprites' follow-the-leader, where
  each sprite is at the place the leader was a few frames ago.
- *A wavy line of text:* column x sits at `rest_row + swing × sine(angle_now + x × angle_per_column)`.
  Add to `angle_now` each frame and the wave travels; leave it and the text flows along a still track.
- *Plasma:* each dot's number is four waves added together, on x, on y, on x + y and on x - y, and the
  number picks a colour from a table that joins up end to end. Because each wave depends on one number
  only, each is worked out once a frame as a short list, and a dot is three look-ups and three additions.

**3. Divide by the distance** ([src/stars.h](src/stars.h)). All of 3D perspective:

```
screen x = middle + x * 256 / z          (and the same for y)
```

A star at `x = 100`, `z = 512` shows 50 dots right of the middle. At `z = 256`, 100 dots. Each frame
`z` shrinks, so the same star slides outward faster and faster: flying through space. The 256 is the
zoom (`STARS_ZOOM`). In the code a star's z is the field `distance_or_layer`: the 2D field uses the
same number for which layer the star is in.

**4. Only send what changed.** Keep where each thing was last frame. This frame, rub out the old
place (put the background back) and draw the new, and send just those dots. The ball and the sprites
do it with rectangles; the stars with runs of one or two dots, sorted into order down the screen so
each can be sent just behind the painting.

## 8. The rules the code keeps to

**Names**

- A function's name starts with its file's name: `screen_send_run` is in `screen.c`. A `static`
  function, used only inside its own file, has no such prefix.
- A function's name says what it *does*. One that only sets something up says so: `screen_rows_begin`
  sends no dots.
- Plain words over jargon: dots (pixels), a picture (frame buffer), a run (a span along one row), a
  room (a scene's working memory), the painting (the chip's repaint of the glass, line by line).
- `width` and `height` are sizes counted in dots (a screen, a picture, a rectangle); `x` and `y` are
  places: column x of row y. Rows count down from the top.
- Units are in the name where it helps: `_us` millionths of a second, `_ns` thousand-millionths,
  `_hz` ticks a second, `_x100` a number times a hundred (so 5774 means 57.74).

**Comments** (checked by `tools/comment_check.py`, which is part of `python tools/run_tests.py`)

- **Every function has a comment directly above it, where its body is** (in the `.c` file), in one
  fixed form, so that no part can be left out without it showing:

  ```c
  // screen_send_run: sends a few dots along one row.
  //
  // What it does: changes count dots of the chip's memory, starting at column x of row y. The
  //   quickest way to change a few dots: 11 bytes on the wire saying where, then the dots.
  // Parameters:
  //   x       the first column: 0 to 319 (upright)
  //   y       the row: 0 to 479 (upright)
  //   count   how many dots: 1 or more, and the run must not go past the end of the row
  //           (not checked)
  //   dots    the dots to send, count of them, in the wire's byte order
  // Returns: nothing (void).
  // Runs from: RAM (__not_in_flash_func: ram.h says how).
  // Before calling: not between screen_part_begin and screen_part_end.
  void __not_in_flash_func(screen_send_run)(int x, int y, int count, const uint16_t *dots) {
  ```

  | Part | What it says |
  |---|---|
  | First line | The function's name, and what it is for in a few words |
  | What it does | What happens, in plain words: what is sent, drawn, changed or worked out |
  | Parameters | Each one by name: what it means, its units, **which values are allowed, and what happens with any other** ("not checked", "draws nothing", "taken as 1"). A function with none says "Parameters: none." |
  | Returns | What comes back, its units and range; or "nothing (void)" |
  | Runs from | Where the code is while it runs. "RAM (`__not_in_flash_func`: ram.h says how)", or for a scene's function "the scenes' stretch of RAM, only while this scene plays (`SCENE_CODE`: scenes.h says how)" |
  | After those, only where there is something to say | "Before calling:" what must be true first. "Leaves:" what it changes that outlasts it. "Why:" or "Measured:" as needed |

  Only what has been checked against the code goes in. Where what happens with a bad value isn't
  known, the comment says "not checked" and stops there.

- **A header says what each function is for, in a line or two,** and gives the overview: how the
  file's functions fit together. The detail is not repeated there, so it can't drift apart.
- **Every variable and `#define` outside a function has a comment:** above it, above the group it is
  in, or at the end of its line. It says what the thing holds and in what units.
- **A file starts with a comment** saying what the file is for and how it fits with the others.
- **Inside a function, comments say why,** and explain the hardware and the sums in plain words: the
  code is meant to be learned from.

**Names that aren't allowed**

A name used all through a file (anything outside a function) must say what it holds by itself. The
checker refuses `down`, `across`, `row`, `count`, `data`, `size`, `time`, `state`, `value` and the like
there, and anything under three letters; and a parameter that is a single letter other than `x` or `y`.
The list is in `tools/comment_check.py`. **When a name is misread, it goes on the list.**

Inside a function a short name is fine if what it holds is plain from the few lines around it.

**Words worth knowing**

| Word | Here it means |
|---|---|
| row, line | A row of the picture; a line of the glass as it is repainted. The same thing while the screen is upright |
| wire order | A colour with its two bytes swapped, ready to send |
| a number (in a picture) | A dot's colour number, 0 to 255, looked up in a table of colours |
| a number (in sound) | One value of the sound wave: what most books call a sample. "Sample" is kept for a recorded instrument |
| cue, poke, mark, setup | Section 6 |
| piece, stretch, room | A scene's code as kept in flash; the RAM every scene runs from; a scene's working memory |

**Code**

- Plain C, not C++. No `malloc`: every size is fixed and known to the build.
- Every function of ours is `__not_in_flash_func(name)`; a scene's are `SCENE_CODE(scene, name)`. The
  build fails otherwise.
- A scene's variables are `SCENE_DATA` (small, with a starting value) or `SCENE_ROOM` (big, starts as
  zeros). A scene never calls another scene.
- Whole numbers only in anything that is drawn, so the Pico and the PC agree exactly.
- Little on the stack (the first core has 2 KiB): anything big is `static`.
- A local list or struct is given a starting value where it is declared (an older checker on GitHub
  insists).
- A new hardware-free function gets unit tests; something new to draw gets a picture test
  ([tests.md](tests.md)).

**Adding a scene.** Seven places, listed at the end of the comment in
[link/section_extra_post_data.incl](link/section_extra_post_data.incl).

## 9. Where to start reading

1. [src/main.c](src/main.c) and [src/stage.c](src/stage.c): start-up.
2. [src/screen.h](src/screen.h), then the top of [src/screen.c](src/screen.c) down to `screen_send_run`.
3. [src/scenes.h](src/scenes.h) and `scenes_cut` in [src/scenes.c](src/scenes.c): the loader.
4. [src/scene_ball.c](src/scene_ball.c): the simplest scene, with all the parts.
5. [src/stars.h](src/stars.h) and [src/scene_stars.c](src/scene_stars.c): sums in one file, sending in the other.
6. [src/demo_cues.c](src/demo_cues.c) and [src/cues.h](src/cues.h): the tune in charge.
