# pi_spi_ram: Plan

What's left to do, in order: only what's still to do. Done work goes to the [devlog](docs/index.md). The idea,
planned wiring and sums are in [IDEA.md](IDEA.md); what the listings say about the screens is in
[screens.md](screens.md).

## Questions for Russell

- **How long is the breadboard, and how will the screen join it?** [wiring.md](wiring.md)'s pictures assume the
  Pico at number 1 with the USB off the end, and wires with sockets pushed onto the screen's pins. The other
  way (the screen's pins in a longer breadboard) isn't drawn. The answer says whether the pictures need redrawing.

## Do next, in order

### Now: the first picture

The hello-world is on the board and working, with its messages arriving through the debug probe, and the tests
are set up: `python tools/run_tests.py` ([tests.md](tests.md); devlog, 31 Dec).

1. **First picture.** The pin labels are checked (they match). Wire it on the breadboard as [wiring.md](wiring.md) shows (USB unplugged),
   and fill the screen red, green, then blue at about 20 MHz. Passes when all three colours are right. If it stays
   blank, swap the DC level first ([screens.md](screens.md) says why).
2. **Full speed.** Raise the SPI speed to 62.5 MHz and measure the full-screen fps. Passes when the measured number
   is in the devlog beside IDEA.md's estimate (about 20-25).
3. **Read something back from the screen** (Russell, 31 Dec: "it would be interesting to read something back and
   use it"). Check SDO's voltage, wire it to GP4, then in order: read the chip's ID (proves reading works at
   all); ask which line it's painting (command 45h) and see whether the answers sweep through a frame; if they
   do, try timing the sending by it to stop tearing. Passes when the devlog says what this board answers, with
   the numbers. It may answer nothing: that's a result too.
4. **Work out how sending only what changed and the chip's scrolling fit together,** from the measured numbers:
   how many dots can change in a frame at the speed found, and whether both can be used at once (the timings
   are the hard part). Both are wanted whatever the speed ([IDEA.md](IDEA.md)). Passes when IDEA.md says how
   a frame is built and sent, and what the fps target is.
5. **A bouncing ball, anywhere on the whole screen,** then **the whole picture scrolling.** Each passes when its
   fps is measured and in the devlog; the target comes from the step before.
6. **Decide what to make,** and how to control it (no buttons chosen yet).

## Later

- **Use both cores** (Russell, 31 Dec: "we'll certainly want to try using both the cores at some point just to
  learn how it works"). A first try could be small: the second core flashing the LED or drawing half the picture.

- The two small 1.8" screens ([screens.md](screens.md)) added to the demo.
- The big screen's touch layer and SD card slot (not wired at first).
