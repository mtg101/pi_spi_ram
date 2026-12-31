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
