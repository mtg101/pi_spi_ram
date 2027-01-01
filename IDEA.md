# Pico 2 W + 4" SPI screen

## The idea

Drive a credit-card-sized colour screen from a Raspberry Pi Pico 2 W, and get smooth 60 fps graphics out of it.

**The whole 480x320 screen is used** (Russell, 31 Dec 2026). The catch: the wire to the screen (SPI) is too slow to send every dot 60 times a second: a whole screen goes 30 times a second (measured, below). So smooth movement has to come from being clever about what is sent.

**Use whatever the screen's own hardware offers, however fast the wire turns out to be** (Russell, 31 Dec 2026): it can save RAM, or leave more time to work out effects. So both of these are wanted, not one or the other:

- **Sending only the parts that changed** (painting rectangles).
- **The screen chip's own scrolling** (the picture slides for three bytes sent).

Using both at once was a hope at first ("with clever timings or something"); it works (31 Dec 2026: a ball bouncing over a scrolling ground). How a frame is built from them is in "How a frame is built and sent", below.

What to build on top: **a megademo** (decided 1 Jan 2027: "What it's going to be", below).

## How to work with me

- Explain electronics like I'm five: plain words, no unexplained jargon.
- Before any wiring step, tell me to unplug the USB, and give the wiring as a table.
- Say which numbers are measured and which are estimates.

## Hardware

| Part | Details |
|---|---|
| Board | Raspberry Pi Pico 2 W: RP2350, 2 cores at 150 MHz, 520 KB RAM, 4 MB flash |
| Screen | LAFVIN 4.0" TFT, 480x320, 65K colours (RGB565), ST7796S chip, 4-wire SPI |
| Screen power | 3.3V to 5V, according to the listing |
| Touch | Resistive. Not needed, so leave it unwired |
| SD card slot | On the screen board. Not needed at first |
| Debug probe | Russell has one for the Pico (31 Dec 2026): programs go on, and messages come back, through it |
| Wires | 9 female-to-female jumper wires to the screen, 20 cm or shorter |
| Push button | Between GP15 and ground: turns the screen's backlight off and on |
| Sound | Two kinds of I2S sound board and small speakers, ordered 1 Jan 2027, not here yet: [sound.md](sound.md) |

The Pico has its header pins fitted (Russell, 31 Dec 2026). The screen's details as its listing gives them, pin by pin, and the two smaller screens: [screens.md](screens.md).

## Wiring (tested)

**Tested 31 Dec 2026:** wired as below, the screen fills red, green and blue, each the right colour. The names
were checked against the labels printed on the screen: they match ([screens.md](screens.md)).
Pico signals are 3.3V only. The same wiring drawn as it looks on a breadboard, hole by hole: [wiring.md](wiring.md).

| Screen pin | Pico pin | Physical pin |
|---|---|---|
| VCC | VBUS (5V from USB) | 40 |
| GND | GND | 38 |
| CS | GP17 | 22 |
| RESET | GP20 | 26 |
| DC / RS | GP16 | 21 |
| SDI (MOSI) | GP19 (SPI0 TX) | 25 |
| SCK | GP18 (SPI0 SCK) | 24 |
| LED (backlight) | GP21 | 27 |
| SDO (MISO) | GP4 (SPI0 RX) | 6 |

- The backlight is switched by the Pico (tested 1 Jan 2027): the LED pin takes 2.4 mA (measured), which a Pico pin can give. A push button between GP15 (pin 20) and ground turns it off and on in every demo; after a flash it starts lit. At first the LED pin was on 3V3(OUT), always lit.
- Leave all the T_ (touch) pins unconnected. Never connect a 5V signal to a Pico GPIO.
- **SDO (MISO), the screen talking back, is wired to GP4 and works** (31 Dec 2026): the chip gives its name, and says which line it is painting. Its voltage was checked first (3.3V signals). What it answers, and the quirks: [screens.md](screens.md).
- **The screen is used upright:** 320 across, 480 down (Russell, 31 Dec 2026: "portrait mode is fine"). Then the picture's rows are the lines the glass is painted by, which is what tear-free sending needs.
- **Colour: 16 bits a dot** (RGB565, 2 bytes), decided 31 Dec 2026. The chip's other choice, 18 bits, costs a third byte for a difference nobody would notice.

## Speed budget (the full screen measured, the rest worked out from it)

RGB565 is 2 bytes per dot, so the full screen is 307,200 bytes. One 60 fps frame lasts 16.7 ms.

**Measured on the board, 31 Dec 2026** (the Pico timing a fill of the whole screen with one colour; SPI mode 3):

| Wire speed | Full screen sent in | Full screens a second |
|---|---|---|
| 18.75 MHz | 131.5 ms | 7.6 |
| 25 MHz | 98.7 ms | 10.1 |
| 37.5 MHz | 65.9 ms | 15.2 |
| 75 MHz | 33.0 ms | 30.3 |

All four showed clean, solid colours. **75 MHz is the fastest this Pico can make** (its 150 MHz clock divided by
two), and five times what the chip's datasheet promises, so it is "works on this board with these wires", not a
guarantee. Real pictures are clean at 75 MHz too, down to one-dot stripes and a one-dot chessboard (seen
31 Dec 2026).

**A real picture takes longer than a plain fill: 43.2 ms, measured, so 23 a second, not 30.** The extra 10.2 ms
is not the wire: the picture in RAM holds each dot as one 16-bit number, and the wire wants its two bytes the
other way round, so every row is swapped just before it is sent. Keeping the picture in RAM in wire order would
get the 10 ms back (not tried).

**The base to beat** (measured 31 Dec 2026): whole pictures sent back to back, flat out, at 75 MHz, with the
simplest code (the Pico waits while each one goes).

| Way | Each picture | Frames a second |
|---|---|---|
| The wire's limit (a sum: 307,200 bytes at 75 MHz) | 32.8 ms | 30.5 |
| Send only: the same picture again and again | 43.2 ms sending | 23.1 |
| Draw and send: the whole picture drawn afresh each time | 2.7 ms drawing + 43.2 ms sending | 21.8 |

Those count drawing and sending time only. Printing the half-second status line costs about 3% more (22.4 and
21.1 by counting pictures against the clock).

**Better than the base, measured the same day:**

| Way | Each picture | Frames a second | Tears? |
|---|---|---|---|
| The picture kept in RAM in the wire's byte order, sent flat out | 32.8 ms | 30.3 | Yes |
| The same, each send started in step with the glass's repaint | 32.8 ms, then a wait | 28.9 (half the glass's 57.74) | **No** |

In step needs the screen upright (320 across, 480 down), so the picture's rows are the lines the glass is
painted by, and leaves under 2 ms between pictures for drawing. How: [screens.md](screens.md).

A round 30 was thought of and turned down (Russell, 1 Jan 2027: "let's not bother"): the chip has a setting
for its repaint rate (command B1h), and nudged up to 60 a second, in step would be 30.0. It would leave even
less time to spare (two repaints 33.3 ms, a picture 32.8 ms). Never tested.

**Worked out from the fill, at 75 MHz** (not measured):

| What is sent | Bytes | Time | Best possible fps |
|---|---|---|---|
| Full screen, 480x320 | 307,200 | 33.0 ms (measured) | 30 |
| Half the screen | 153,600 | 16.5 ms | 60 |
| The most that fits in one 60 fps frame | about 155,000 | 16.7 ms | 60 |

So at 60 fps, about half the screen's dots can change each frame, less a little for the commands that say where each piece goes.

RAM: one full-screen picture is 307,200 bytes. Measured with it in place (31 Dec 2026): 321,492 bytes used, 202,796 free. Two do not fit.

## Suggested approach

- **C with the Pico SDK** (board `pico2_w`), chosen 31 Dec 2026. Russell: the project is for learning the Pico and hardware, and C has the best support and is easiest. Rust was considered.
- **Our code runs from RAM, not flash** (Russell, 31 Dec 2026: for the challenge, and it's the fastest). Flash is where it's stored and loaded from at power-on. If things get too big, loading extra things from flash can be looked at later, with the core effects still in RAM.
  - How: every function of ours is marked `__not_in_flash_func(...)`. A test checks none was missed ([tests.md](tests.md)).
  - **What the rule is worth, measured 1 Jan 2027** (the mixed demo built both ways, about 10 seconds each): drawing a frame took 180 millionths of a second from RAM and 181 from flash, sending it 598 and 599: no real difference, because code this small (5 KiB) sits in the flash's 16 KiB cache. But the flash build ran about 2 frames a second slower (53.9 against 56.0 on like-for-like lines), one more repaint missed around each status line; why isn't known. The rule costs 5,052 bytes of RAM. Russell: "keep the rule for now". To measure again when the code has grown: build with `-DOUR_CODE_IN_FLASH=ON`.
  - **The Pico SDK and the wireless chip's driver stay in flash,** because Russell wants the onboard LED kept (a simple "is it on?" check) and the LED hangs off the wireless chip, whose firmware is about 223 KiB: measured, it does not fit in RAM beside the picture.
  - Not in RAM: our text strings and other constants (the compiler puts them in flash). That includes the tables the effects look things up in (the sine table, the letters' shapes), and the packed pictures, sprites, film and tunes, which belong there. Moving a table the effects need fast into RAM by hand hasn't been needed or tried: small ones sit in the flash's 16 KiB cache.
- **RAM budget (measured from the build, 31 Dec 2026):** the main block is 512 KiB. The other 8 KiB of the 520 is two side blocks for the stacks: the first core's is 2 KiB; the second core gets one only when it's used. The first hello-world used 10.7 KiB. Now (1 Jan 2027) about 335 KiB is used, 300 KiB of it the scenes' shared room, which is as big as the biggest scene's picture. The live numbers are in [memory-report.txt](memory-report.txt), rewritten by every build.
- **The ARM cores** (the chip also has RISC-V ones; ARM is what the build uses, and mypi_blink found RISC-V had trouble starting the wireless chip). There are two; only one is used so far. Trying the second is in the plan, under Later.
- At first: one full-screen picture in RAM, and the Pico waits while each piece is sent. In the megademo each scene keeps its own kind of picture (below). Sending in the background (DMA) while the program draws is not built: the plan, under Later.
- Movement is kept smooth by sending only what changed and by the chip's scrolling (see The idea, above); how they fit together is a step in [PLAN.md](PLAN.md).
- The measured fps and sending times are printed twice a second, through the debug probe (UART on GP0 and GP1, which the screen doesn't use) and the Pico's own USB.

## How a frame is built and sent (proposed 31 Dec 2026; agreed by Russell 1 Jan 2027; partly untested)

| Question | Answer | Standing |
|---|---|---|
| The fps target | One new frame for every repaint of the glass. The glass's rate has measured 56.25, 57.8 and 59.5 a second on different starts (why isn't known: [PLAN.md](PLAN.md)), so the code measures it at each start and never assumes a number | Target |
| The Pico's picture | The Pico's copy of what the screen shows; everything is drawn there first. So far one whole picture in RAM (307,200 bytes); in the megademo each scene chooses its own (below) | In use |
| Byte order | Everything is drawn in the wire's byte order, so nothing is swapped while sending | Measured: 32.8 ms a whole picture, against 43.2 |
| What's sent each frame | Only the rectangles that changed. For a moving thing: one rectangle holding where it was and where it is | Seen working: a ball at 58 a second, 3,960 bytes a frame |
| Avoiding tears | A rectangle is sent when the painting isn't inside it. Less than half the screen wide (it goes down the screen faster than the painting): once the painting has passed its bottom. Wider: just after the painting passes its top | Both seen working |
| Keeping time | The Pico's own clock, corrected by asking the chip where the painting is twice a second | Seen working |
| Mending the ground behind a moving thing | The backdrop is something that can be worked out again for any rectangle, so no second copy of the picture is needed (there's no room for one) | Seen working |
| Scrolling | The chip's own scroll command moves the whole picture; only the newly uncovered rows are sent. Upright, that is up and down. Strips at the top and bottom can be held still | Seen working at 58 steps a second. The chip takes up a new position once a repaint, at the top, so it cannot tear ([screens.md](screens.md)). Mixed with a moving ball and a still strip: seen working at 56 frames a second, 5,243 bytes a frame, drawn in 0.18 ms and sent in 0.6 ms (measured). The chip's memory below the strip is used as a ring: endless row N lives in ring row N mod 432 |
| When too much changes for one repaint | One frame for every two repaints (28.87 a second), still without tearing. About 253 full-width lines fit in one repaint | Sums; the whole-screen case seen working |
| Drawing time | Small changes leave most of each 17.3 ms free. Big ones need the sending done in the background (DMA) or the second core drawing | Not started |

## What it's going to be: a megademo (decided 1 Jan 2027)

Russell: "i'm thinking megademo... it's like a 5 disk amiga demo", then "this is what i want to make".
Several scenes, one after another, in time with a tracker tune. Built so far (1 Jan 2027): the scene loader, ten scenes, and the tune's marks working them, with no sound yet. The list of effects still to make is in [PLAN.md](PLAN.md).

| Question | Answer | Standing |
|---|---|---|
| Where it all lives | In flash: about 3.9 MB free, nearly four and a half Amiga floppies (880 KB each) | Measured |
| How a scene runs | Every scene is built to run from the same stretch of RAM; starting one copies its code in from flash over the last ("overlays": this machine's "insert disk 2"). So all our code still runs from RAM, however much there is. The linker's OVERLAY does it ([src/scenes.h](src/scenes.h)); the build fails if one scene calls another | Built 1 Jan 2027, first with two scenes, now ten, and seen swapping on the board: a load takes 12 to 101 millionths of a second for 184 to about 2,000 bytes (measured) |
| How one scene gives way to the next | The same for every scene, done by the loader: backlight off, every screen trick undone, the new scene loaded, its first picture drawn and sent whole, backlight on. A scene is just two functions, "start" and "frame" (and "poke" if it wants the tune's pokes), and never tidies up | Built 1 Jan 2027: dark for 41 to 70 ms for most scenes, 110 ms for the one-bit scene (measured). Russell: "we need a standard way to end one scene and move to the next" |
| What stays in RAM throughout | The scene loader, the screen code, the music player, and the hardware-free code the scenes share (drawing, letters, the unpacker, sprites, the scroller, plasma, stars) | Built: 18.0 KiB of code (measured: [memory-report.txt](memory-report.txt)) |
| What starts a scene | The tune, from inside the tracker (decided by Russell, 1 Jan 2027: "allowing you to control everything from the tracker"). Effect 8, which does nothing to the sound, is a mark. Values 00 to 7F are **cues**: a line in a table in the program (`src/cues.c`) naming a scene and a setup number the scene reads as it starts (which picture, which sprites), so one scene's code can be many cues: up to 128. Values 80 to FF are **pokes**: a number from 0 to 127 handed to the scene that's playing, to do what it likes with. One catch: OpenMPT plays effect 8 as panning, so a tune with marks pans about when played there | Decided. Built on the PC with tests (the player notes each mark and its moment); on the Pico, a silent click track with marks works the scenes (`demo_cues`): seen on the board 1 Jan 2027, each mark acted on 1 to 24 ms after its moment (measured over 39 marks). Not yet heard |
| A scene's picture | **Each scene chooses** (Russell: "not every scene has to have a full 300k screen buffer"): the full 16-bit picture (307,200 bytes), 8 bits a dot with a table of 256 colours (153,600), 1 bit a dot (19,200), or none. A scene with its own picture format brings its own code to send it | Built 1 Jan 2027: each scene has a "room" of its own size, all rooms sharing one place in RAM. Seen on the board with 16-bit scenes (room 307,200 bytes), scenes at 8 bits a dot with a table (about 155,000 to 172,000 with their other things), a one-bit scene (19,840) and a silhouette scene with no picture at all (1,280) |
| What no format changes | The wire: the screen takes 16 bits for every dot sent, whatever the Pico keeps. A whole screen is 307,200 bytes and 29 a second in step, however it's stored. Faster needs fewer dots sent, not smaller dots | Measured (the speed budget above) |
| Strobes and fades | By the backlight, which is on a Pico pin (GP21): flicking it strobes the whole screen and pulsing it fast dims it, with nothing sent down the wire (Russell: "that is a nice hack to strobe - let's keep it") | Decided, and tested 1 Jan 2027: both work ([screens.md](screens.md)) |
| Silhouette animations | Two colours, frames kept packed in flash as runs ("17 dark, 40 light..."). From one frame to the next only the edges move, so only those dots are sent | Built and seen on the board 1 Jan 2027 with a stand-in film of 120 frames, a rave dancer made by sums (461 KB in flash, 4 bytes a run): one frame for every repaint, about 1,000 runs and 4,700 bytes of dots a frame, no picture kept in RAM at all (measured). Where real films come from isn't chosen |
| Still pictures kept in flash | Decided by Russell, 1 Jan 2027: the usual form is 256 colours from a table (one byte a dot), then packed the LZ4 way ("copy these bytes, then repeat so many from so far back"), unpacked into the scene's room at the cut. A full-colour picture, when one is wanted, is packed the same way and just accepted as big | Built and measured on the board 1 Jan 2027 with four test logos (`pictures/`, packed at build time by `tools/pack_pictures.py`, unpacked by `src/packed.c`). From 153,600 bytes each: a flat two-colour logo packs to 5,528 bytes and unpacks in 5.2 ms; a flat logo with a fine grid, 7,711 bytes and 3.9 ms; smooth fades speckled to 256 colours, 43,556 bytes and 13.1 ms; a busy city in the rain, 87,773 bytes and 18.0 ms. Sending one to the screen through its table takes 41.6 ms. Full colour not tried |

## Music (decided 1 Jan 2027; the player built and measured, nothing heard from the Pico yet)

Russell: "demos work best with music". An old-school tracker tune plays alongside the pictures.

| Question | Answer |
|---|---|
| Where the tunes live | In flash: about 3.9 MB is free (measured) and a tune is usually 50 to 300 KB. Read straight from there, not copied to RAM |
| How sound leaves the Pico | Through a small I2S sound board. Two kinds are tried: [sound.md](sound.md) |
| Tune formats | All three: MOD (the Amiga's own, 4 channels), S3M and XM (the later PC trackers'). MOD first |
| The player | Written here, not borrowed (Russell: "i'd like to understand how tracker players were/are written"). Hardware-free, so tested on the PC |
| Left and right | The Amiga put channels 1 and 4 hard left and 2 and 3 hard right. Ours are blended, as OpenMPT plays them (Russell, on hearing both: "i prefer mpt's version"): each channel three quarters on its own side, one quarter on the other. The exact share is ours, by ear, not copied from OpenMPT |
| The tunes | Russell has OpenMPT, which saves all three formats, so they can be his own. Which tunes isn't chosen. The repo is public: anything else needs a licence that allows it |

Measured on the Pico, 1 Jan 2027, with no sound board yet: the player makes exactly the same numbers as on
the PC (the same fingerprint for all four test tunes) and takes 0.5 thousandths of a second to make each
fiftieth of a second of sound at 22,050 samples a second: 2.5% of one core, 3.1% at its busiest. The tunes
are built into the program as tables of bytes and played straight from flash.

Proposed, not agreed or tested: 22,050 samples a second to begin with; the sound handed to the board a
buffer at a time by DMA, so it never waits for the screen; the second core filling the buffers.

## Gotchas

- **SPI speed comes in steps.** At a 150 MHz system clock the choices near the top are 75 or 37.5 MHz. **The ST7796S datasheet only promises about 15 MHz** (checked 31 Dec 2026: [screens.md](screens.md)); 75 MHz works on this board all the same (measured: the speed budget above).
- **Use SPI mode 3, not the default mode 0.** In mode 0 the Pico's SPI unit pauses 1.5 ticks after every byte (measured: a fill took 156.0 ms at 18.75 MHz, against 131.5 ms in mode 3). The screen reads the data on the same clock edge in both.
- **Changing the system clock can leave the SPI clock (`clk_peri`) on 48 MHz.** Set `clk_peri` to follow the system clock, then call `spi_init`, and print the speed it returns.
- **If the picture glitches,** shorten the wires or slow down: 37.5 MHz is the next speed below 75.
- **Colours wrong?** Check the byte order (the screen wants the high byte first) and the RGB/BGR setting.
- **The Pico 2 W's onboard LED is on the wireless chip**, not a normal GPIO, so ordinary blink code won't work.
- **Tearing:** the chip has a sync signal (TE) but this board doesn't bring it out to a pin. The way round works (31 Dec 2026): the Pico asks the chip which line it's painting, over the SDO pin, and keeps count in between ([screens.md](screens.md)).
- **The chip needs quiet after answering a question:** 5 thousandths of a second before the next command, or it can mis-hear it (found and measured 1 Jan 2027: the devlog).

## Milestones

1. Build and flash a hello-world that prints over USB serial. Done, 31 Dec 2026.
2. Wire the screen and fill it with red, green, then blue at about 20 MHz. Done, 31 Dec 2026.
3. Raise the SPI speed and measure the full-screen fps. Done, 31 Dec 2026: 75 MHz, 30 a second.
4. Read something back from the screen, then work out how sending only what changed and the chip's scrolling fit together, from the measured numbers. Done, 31 Dec 2026.
5. Bounce a ball around the whole screen (done, 31 Dec 2026: 58 a second, no tearing), then scroll the whole picture (done the same day: 58 steps a second), each with its fps measured.
6. Decide what to make, and how to control it. Done, 1 Jan 2027: a megademo, run by marks in its tune; one button, for the backlight.
7. The megademo itself: [PLAN.md](PLAN.md).
