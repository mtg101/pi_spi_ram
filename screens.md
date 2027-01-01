# The screens

What the shop listings say about the two kinds of screen, read from saved copies of the pages on 31 Dec 2026,
and, for the big one, what has been tested on the real board since. **The tables at the top are "as listed";
whatever has been measured or tested says so, with its date.** The two small screens are untested. The
pictures the listings were read from are in
`reference/` on Russell's PC (not in git: they're the sellers' and customers' pictures).

## The big one: LAFVIN 4.0" TFT (Amazon UK B0CQ87KN3Q)

| | |
|---|---|
| Size and dots | 4.0", 480x320 |
| Colours | RGB, 65K (16 bits a dot) |
| Chip | ST7796S |
| Connection | 4-wire SPI |
| Power (VCC) | 3.3V to 5V |
| Touch | Resistive, with a stylus. The touch chip is marked XPT2046 in the picture of the back |
| SD card | A slot on the back, with its own 4 pads on the far edge: SD_CS, SD_MOSI, SD_MISO, SD_SCK |
| Board | 61.74 x 108.04 mm; picture area 55.68 x 83.52 mm; 71 g; printed "4.0'' TFT SPI 480X320 V1.1" |

### Its 14 pins, in order

Pin 1 (VCC) is at the end marked on the board; the labels are printed on the back.

| Pin | Label | What the listing says | Used at first? |
|---|---|---|---|
| 1 | VCC | 5V/3.3V power input | Yes |
| 2 | GND | Ground | Yes |
| 3 | CS | Chip select, low to enable | Yes |
| 4 | RESET | Reset, low to reset | Yes |
| 5 | DC/RS | Command or data (see the warning below) | Yes |
| 6 | SDI(MOSI) | Data into the screen | Yes |
| 7 | SCK | Clock | Yes |
| 8 | LED | Backlight: high is lit; connect to 3.3V for always on | Yes |
| 9 | SDO(MISO) | Data out of the screen: its answers when asked something | Yes |
| 10 | T_CLK | Touch clock | No |
| 11 | T_CS | Touch chip select, low to enable | No |
| 12 | T_DIN | Touch data in | No |
| 13 | T_DO | Touch data out | No |
| 14 | T_IRQ | Touch interrupt, low when touched | No |

This order matches the wiring table in [IDEA.md](IDEA.md).

**Checked against the real board, 31 Dec 2026** (Russell's photo of its back): all 14 labels are printed there in
exactly this order, and the board says "4.0 TFT SPI 480X320 V1.1". The SD card slot has its own four holes at the
other end (SD_CS, SD_MOSI, SD_MISO, SD_SCK), with no pins fitted, so it can't get in the way.

### Things to know

- **DC/RS: the listing has it the wrong way round.** It says "high level: command, low level: data" (so does the
  LCD Wiki page for this module). The chip's datasheet shows the opposite: low for a command, high for data.
  **Tested 31 Dec 2026: the datasheet is right.** With low for a command the screen starts and shows the right
  colours.
- **Backlight straight onto 3.3V** is what the listing itself suggests. Since 1 Jan 2027 a Pico pin (GP21)
  switches it: the LED pin is only a signal, taking 2.4 mA (measured), so the board has its own switch for
  the lamp's real current. High is lit, as the listing says (tested).
- **There's a small jumper marked J1** by the power chip on the back. Not explained in the listing. A guess, from
  the small screen below which labels its own: it is for running the board from 3.3V instead of 5V. Leave it alone.
- **The seller's example code** (seen in a customer's picture) is Arduino code using libraries called LCDWIKI_GUI,
  LCDWIKI_SPI and LCDWIKI_TOUCH, in a pack called "4.0inch_SPI_Module". So the board looks like the LCD Wiki
  4.0" SPI module, whose pages should have the chip's start-up commands. Not fetched yet.

### What the chip's datasheet says (ST7796S, Sitronix, V1.0, 2014/11)

Read 31 Dec 2026 from https://www.displayfuture.com/Display/datasheet/controller/ST7796s.pdf (a copy is in
`reference/`; it's marked confidential, so it isn't in git). Page numbers are the datasheet's. These are the
chip's facts; whether this board behaves the same is still to be tested.

| What | The datasheet says | Page |
|---|---|---|
| The chip's own picture memory | 320 x 480 dots, 18 bits each | 8 |
| Colours it can be sent over SPI | **16 bits a dot** (5 red, 6 green, 5 blue; 2 bytes; 65K colours) or **18 bits a dot** (6, 6, 6; 3 bytes; 262K colours). Nothing smaller: no 8-bit or 12-bit | 92-93 |
| 24 bits a dot | A setting exists, but the SPI pages show only 16 and 18, and the memory holds 18 anyway | 190 |
| Fastest clock when writing | One tick every 66 ns: **about 15 MHz** | 53 |
| Fastest clock when reading back | One tick every 150 ns: about 6.7 MHz | 53 |
| DC pin | Low for a command, high for data | 92 |
| How often it repaints the glass | 60 times a second by default; adjustable (command B1h) | 50, 213 |

**The speed limit, and what this board really does.** The datasheet promises 15 MHz. **Measured 31 Dec 2026:
this board shows clean plain colours at 75 MHz,** five times that and the fastest the Pico can make: the whole
screen sent in 33.0 ms, 30 times a second ([IDEA.md](IDEA.md) has the table). Pictures with the finest detail (one-dot stripes, a one-dot
chessboard) are clean at that speed too. It is "works here, with these wires", not a promise.

**Which way round the picture is** (seen 31 Dec 2026, with the direction command set to 28h): the picture is
480 across and 320 down, and its top-left corner is the corner at the far end from the pins on the right-hand
side, looking at the glass with the pins at the bottom. So the picture is the right way up, and not mirrored,
when the screen lies on its side **with the pins on the right.**

**Where the limit comes from:**

- **Not SPI itself:** SPI is just a clock wire and a data wire, with no speed of its own. The Pico can tick it at
  up to 75 MHz.
- **The chip's promise:** its input needs each bit held steady for a while, and Sitronix only guarantees 66 ns a
  tick. A hint that there's room: the same table asks for the clock to be high for only 15 ns and low for only
  15 ns, which is a 30 ns tick, about 33 MHz.
- **The wires:** 20 cm jumper wires smear fast signals. Shorter wires, faster clock.
- **Not the glass:** it's repainted from the chip's memory 60 times a second whatever we do. (Liquid crystal is a
  little slow to change, which blurs fast movement slightly: a different thing.)
- **The real root: one bit at a time.** The chip also has parallel inputs (8, 16 or 18 bits a tick) and a phone
  style fast link (MIPI), but this board only wires up SPI.

**What else the chip can do:**

- **Scrolling,** two commands (pages 178 and 185-186):
  - **33h, "set up the scrolling area"** (sent once): three numbers, in lines along the chip's 480-dot length: a
    fixed strip at one end, the scrolling band, a fixed strip at the other end. They must add up to 480.
  - **37h, "scroll to here"** (sent whenever the picture should move): one number, which line of the chip's
    memory is shown first in the band. Add 1 each frame and the band slides by one line. Three bytes in all.
  - The chip's memory doesn't change: the chip just starts reading it from a different line, wrapping round. So
    what slides off one end comes back on the other, and new scenery has to be painted into the strip that's
    about to appear.
  - One direction only, along the 480 length: sideways with the screen in landscape. The band is always the
    screen's full width the other way.
  - The datasheet says a new scroll position takes effect "at the next Panel Scan to avoid tearing effect": the
    chip waits for its own repaint, so **scrolling shouldn't tear.**
  - It wants the plain way of filling memory while scrolling (MADCTL's MV bit at 0), which affects how
    landscape drawing is done. To work out at the scrolling step.
- **These settings are for the whole screen, not per area:** 8-colour mode, invert, turning and mirroring,
  colour depth. The only ones that take an area are scrolling (a band) and partial mode (a band stays live, the
  rest goes blank).
- **Turning and mirroring** (36h): landscape or portrait, flipped either way, and red/blue swapped.
- **8-colour mode** (39h on, 38h off): shows only the top bit of each of red, green and blue. It changes what's
  shown, not how much is sent.
- **Partial mode** (30h, 12h): only a band of the screen stays live.
- **Invert** (21h, 20h), **display off/on** (28h, 29h), **sleep** (10h, 11h).
- **Reading back** (needs the SDO pin wired): the chip's ID (04h, D3h), and the colours in its memory (2Eh,
  always as 18 bits). Useful for board tests: the Pico can check the picture really arrived.
- **Brightness commands** (51h, 53h, 55h) exist, but on this board the backlight is wired to the LED pin, so they
  probably do nothing here (a guess). Dimming is done by the Pico pulsing the LED pin (tested 1 Jan 2027: below).

**Tearing and "vblank":**

- The chip has a signal for exactly this, called TE (tearing effect): it pulses when the chip finishes painting
  the glass (commands 35h, 34h, 44h). **This board doesn't bring the TE signal out to a pin,** so it can't be
  used as an interrupt.
- **A way round it:** the chip can be asked which line it's painting right now (command 45h, "get scanline").
  That needs the SDO pin wired (one more wire) and a slow read.

### What the screen says when asked (measured 31 Dec 2026)

SDO wired to GP4, read at 3.9 MHz (the datasheet promises answers up to 6.7 MHz).

| Question | Answer | Meaning |
|---|---|---|
| D3h, who are you? | 7796 | An ST7796, as the listing says |
| 0Ch, colour depth? | 55 | The 16 bits a dot we set, read back |
| 0Ah, power mode? | 9C | Awake, picture on |
| 04h, the older "who are you?" | FF FF FF | Never filled in at the factory |
| 45h, which line are you painting? | 0 to 483, sweeping | **It works on this board** |

Three things the datasheet doesn't make plain:

- **An answer longer than one byte arrives one clock tick late:** the chip sends one empty tick first, so the
  bits have to be shifted along by one.
- **After a long answer the chip mis-hears what comes next.** For a thousandth of a second or two after
  answering D3h or 45h, the next thing said to it goes wrong: a question gets the answer 0, and a picture sent
  then put the chip to sleep (white screen; its power mode read 0C, not 9C). A thousandth of a second was too
  short a wait, two was enough; the code waits two and a half. Why isn't known.
- **The glass is painted in 484 steps:** lines 0 to 479, then 4 more as a short rest, starting at the end away
  from the pins.
- **It repaints 57.74 times a second** (measured over a third of a second), not the datasheet's default 60.

**The chip's own scrolling** (seen 31 Dec 2026, screen upright). Command 37h says which line of the chip's
memory to show first, and the picture moves up the glass with what leaves the top coming round at the bottom:
58 steps a second for three bytes a step, no dots sent. Command 33h holds lines still at the top and bottom
while the rest scrolls: a 48-line label strip stayed put over a scrolling card.

- **A new scroll position is not taken up at once.** The chip notes it and takes it up once in each repaint,
  at about the moment the painting starts again from the top. Found by sending two positions every repaint
  and seeing which one showed: the second command at line 440 or 481 gave a steady picture; at line 4 the
  picture flashed between the two, so that is where the chip looks. (In an earlier run 481 flashed too: the
  Pico's idea of the line is only good to a few lines.)
- **So scrolling cannot tear,** whenever in the repaint the command is sent. To be sure which repaint it lands
  in, send it well before the bottom: by line 440 or so.

**Sending in step with the repaint stops tearing** (seen 31 Dec 2026). With the screen upright, the picture's
rows are the lines the glass is painted by. Start each send when the painting is just past the top (line 8) and
the painting stays ahead all the way down; its next lap doesn't catch up, because a whole picture takes 32.8 ms
to send and two repaints take 34.6 ms. One picture for every two repaints: 28.9 a second, with no tear.

SDO's voltage was checked before wiring: T_IRQ, which rests at the board's own "high", read 3.3V; SDO itself
about 1V, drifting, as the chip lets go of it when not answering.
- Without either, the Pico can still keep the chip's repaint rate and its own sending in a known relation, and
  small changed pieces tear far less than a whole-screen redraw.

### Tricks for the megademo (tested 1 Jan 2027)

Ways to change the whole picture for a few bytes down the wire, or none. All nine were run one after another
on the board by `demo_tricks` ([src/demo_tricks.c](src/demo_tricks.c)), a still card of colour bars and
ramps with a label naming each. Russell, watching: "that all looks good". Reading back was checked over the
serial line.

| Trick | What it does | Cost | Tested |
|---|---|---|---|
| **Backlight strobe** | The whole screen dark and lit, by switching the LED pin (GP21). Tried at twice a second | Nothing on the wire | Works |
| **Backlight dimming** | Fades the whole screen, the Pico pulsing the LED pin a thousand times a second (`screen_dim`) | Nothing on the wire | Works |
| **Invert** (21h on, 20h off) | Every colour flips to its opposite | 1 byte | Works |
| **Show only a band** (30h sets the first and last row, 12h switches it on, 13h off) | Only those rows are shown; growing the band is a curtain opening. Rows only, like scrolling | 5 bytes, then 1 | Works |
| **8-colour mode** (39h on, 38h off) | The picture drops to 8 harsh colours | 1 byte | Works |
| **Swap red and blue** (36h with 40h, where normal is 48h) | Every colour changes tint | 2 bytes | Works |
| **Brightness curves** (26h with 1, 2, 4 or 8) | The chip's four built-in curves: the whole picture lighter, darker or more contrasty. The chip's own curve tables (E0h, E1h) aren't tried | 2 bytes | Works |
| **Scroll jumps** (37h) | Screen shake up and down, and the two halves swapping places, with the label strip held still | 3 bytes | Works |
| **Read the picture back** (2Eh, after saying where with 2Ah and 2Bh) | The chip's memory gives the dots back: one spare byte, then two bytes a dot, the same 16 bits that were sent. Sent FFFF FFFF FFE0 FFE0 FFE0, read FFFF FFFF FFE0 FFE0 FFE0. Slow (about 4 MHz) | | Works (measured) |

Not noted in this first look, for when a scene uses one: what colour the blanked rows are in band mode, how
different the four curves look, and how the dimming looks at its darkest.

- **Every other row (interlacing): tested 1 Jan 2027, works.** Send the even rows one frame and the odd
  rows the next, as old televisions did, for full-screen motion at one half-picture a repaint. Each row sent
  alone needs its own "this is for row y" message (6 bytes, with the width said once). Measured: a row costs
  72.2 millionths of a second (68.3 for its 640 bytes of dots, 3.9 for the message and the Pico's own fuss),
  so 240 rows take 17.34 ms against a repaint of 17.27 to 17.33 ms. It slips slowly behind the painting and
  gives up one repaint every few seconds: 57.65 half-frames a second. Seen by Russell: smooth, no tearing.
  - **The sending fills the whole repaint,** so there's no time to draw. A scene using it needs an effect
    with no drawing, or its drawing done elsewhere meanwhile (the second core, or sending by DMA).
  - **Thin horizontal lines flicker and show double** (seen: "strobing lines" on a card with one-row lines;
    gone when they were rubbed out). A one-row line that moves an odd number of rows is drawn on this
    frame's rows while its old place waits for the next frame. Big shapes and soft shading are fine.
  - **A little narrower would buy margin:** at 304 dots wide each row saves 3.4 millionths of a second (sums).
- **What the Amiga had that this screen hasn't: colour cycling.** There, changing one colour in the table
  changed every dot using it, for free. Here a changed colour means sending those dots again.
- **Leave the chip's voltage settings alone** (contrast and flicker: C5h and its neighbours). Wrong values can
  leave marks on the panel.
- **Strobes: short and not too fast.** Fast full-screen flashing is unpleasant, and dangerous for people with
  photosensitive epilepsy. Say so wherever the demo is shown.

## The small ones: DollaTek 1.8" TFT (Amazon UK B07F9JH2LN), two bought

| | |
|---|---|
| Size and dots | 1.8", 128x160 |
| Colours | 65K |
| Chip | ST7735 |
| Connection | SPI |
| Board | 5 x 4.3 x 1.3 cm, printed "1.8 SPI 128X160" and "1.8 TFT MODULE" |
| Touch | None |
| SD card | A slot on the back, on a separate row of 16 holes with no pins fitted |

### Its 8 pins, in order (the fitted yellow header)

| Pin | Label | What it is |
|---|---|---|
| 1 | RST | Reset |
| 2 | CS | Chip select |
| 3 | D/C | Command or data |
| 4 | DIN | Data into the screen (MOSI) |
| 5 | CLK | Clock |
| 6 | VCC | Power |
| 7 | BL | Backlight |
| 8 | GND | Ground |

### Things to know

- **Power jumper J1,** printed on the back: "VCC=5V: J1 OPEN" and "VCC=3V: J1 SHORT". As delivered it's presumably
  open (for 5V); check before wiring.
- No way to read data back on the 8-pin header (no MISO pin), which is fine: nothing needs reading.
- The other row (16 holes) repeats the screen's pins and adds the SD card's (CS, MOSI, MISO, CLK).
