# pi_spi_ram: Plan

What's left to do, in order: only what's still to do. Done work goes to the [devlog](docs/index.md). The idea,
planned wiring and sums are in [IDEA.md](IDEA.md); what the listings say about the screens is in
[screens.md](screens.md).

## Questions for Russell

- **What's printed on the Pico's breadboard where the photo didn't show?** [wiring.md](wiring.md)'s pictures
  now use the names printed on the real board, but six were hidden by wires and are guesses: on the top edge
  the four after 3e (drawn as 3V, Vr, 28, G), on the bottom edge 3, 4, 5 and the G after them.

## Do next, in order

### Now: a real picture

The screen is wired and fills with plain colours at 75 MHz, the Pico's fastest: the whole screen in 33.0 ms,
30 times a second, measured (devlog, 31 Dec).

1. **A real picture, and which way up?** Hold a whole 480x320 picture in RAM and send it: the test pictures
   (colour bars, ramps, rectangles) and a marker in one corner. Shows whether 75 MHz is still clean with fine
   detail (plain colours are an easy test), whether the picture is mirrored, and lets Russell settle which
   edge the pins are on. Passes when the devlog says what was seen at 75 MHz and which way up we chose.
2. **Read something back from the screen** (Russell, 31 Dec: "it would be interesting to read something back and
   use it"). Check SDO's voltage, wire it to GP4, then in order: read the chip's ID (proves reading works at
   all); ask which line it's painting (command 45h) and see whether the answers sweep through a frame; if they
   do, try timing the sending by it to stop tearing. Passes when the devlog says what this board answers, with
   the numbers. It may answer nothing: that's a result too.
3. **Work out how sending only what changed and the chip's scrolling fit together,** from the measured numbers:
   how many dots can change in a frame at the speed found, and whether both can be used at once (the timings
   are the hard part). Both are wanted whatever the speed ([IDEA.md](IDEA.md)). Passes when IDEA.md says how
   a frame is built and sent, and what the fps target is.
4. **A bouncing ball, anywhere on the whole screen,** then **the whole picture scrolling.** Each passes when its
   fps is measured and in the devlog; the target comes from the step before.
5. **Decide what to make,** and how to control it (no buttons chosen yet).

## Later

- **Use both cores** (Russell, 31 Dec: "we'll certainly want to try using both the cores at some point just to
  learn how it works"). A first try could be small: the second core flashing the LED or drawing half the picture.

- The two small 1.8" screens ([screens.md](screens.md)) added to the demo.
- The big screen's touch layer and SD card slot (not wired at first).
