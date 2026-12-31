# pi_spi_ram: Plan

What's left to do, in order: only what's still to do. Done work goes to the [devlog](docs/index.md). The idea,
planned wiring and sums are in [IDEA.md](IDEA.md); what the listings say about the screens is in
[screens.md](screens.md).

## Questions for Russell

- **Which edge do you want the screen's pins on?** As it is now, the picture is the right way up with the screen
  on its side and the pins on the right. Pins on the left, or an upright screen (320 across, 480 down), is one
  number in `src/screen.c`.
- **What's printed on the Pico's breadboard where the photo didn't show?** [wiring.md](wiring.md)'s pictures
  now use the names printed on the real board, but six were hidden by wires and are guesses: on the top edge
  the four after 3e (drawn as 3V, Vr, 28, G), on the bottom edge 3, 4, 5 and the G after them.

## Do next, in order

### Now: reading back, then building frames

The screen shows whole pictures held in the Pico's RAM, clean at 75 MHz, the Pico's fastest: 43.2 ms a picture,
23 a second, measured (a plain fill is 33.0 ms; devlog, 31 Dec).

1. **Read something back from the screen** (Russell, 31 Dec: "it would be interesting to read something back and
   use it"). Check SDO's voltage, wire it to GP4, then in order: read the chip's ID (proves reading works at
   all); ask which line it's painting (command 45h) and see whether the answers sweep through a frame; if they
   do, try timing the sending by it to stop tearing. Passes when the devlog says what this board answers, with
   the numbers. It may answer nothing: that's a result too.
2. **Work out how sending only what changed and the chip's scrolling fit together,** from the measured numbers:
   how many dots can change in a frame at the speed found, and whether both can be used at once (the timings
   are the hard part). Both are wanted whatever the speed ([IDEA.md](IDEA.md)). Also to settle here: getting back the
   10 ms a picture now spent swapping each dot's two bytes before sending (keep the picture in wire order?), and
   letting the Pico's hardware do the sending (DMA) so the code is free to draw meanwhile. Passes when IDEA.md says how
   a frame is built and sent, and what the fps target is.
3. **A bouncing ball, anywhere on the whole screen,** then **the whole picture scrolling.** Each passes when its
   fps is measured and in the devlog; the target comes from the step before.
4. **Decide what to make,** and how to control it (no buttons chosen yet).

## Later

- **Use both cores** (Russell, 31 Dec: "we'll certainly want to try using both the cores at some point just to
  learn how it works"). A first try could be small: the second core flashing the LED or drawing half the picture.

- The two small 1.8" screens ([screens.md](screens.md)) added to the demo.
- The big screen's touch layer and SD card slot (not wired at first).
