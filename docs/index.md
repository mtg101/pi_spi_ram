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
