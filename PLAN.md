# pi_spi_ram: Plan

What's left to do, in order: only what's still to do. Done work goes to the [devlog](docs/index.md). The idea,
planned wiring and sums are in [IDEA.md](IDEA.md); what the listings say about the screens is in
[screens.md](screens.md).

## Questions for Russell

- **Try for a round 30?** The glass repaints 57.74 times a second, so in step is 28.9. The chip has a setting
  for its repaint rate (command B1h): nudged up to 60, in step would be 30.0, with even less time to spare
  (two repaints 33.3 ms, a picture 32.8 ms). Untested.
- **What's printed on the Pico's breadboard where the photo didn't show?** [wiring.md](wiring.md)'s pictures
  now use the names printed on the real board, but six were hidden by wires and are guesses: on the top edge
  the four after 3e (drawn as 3V, Vr, 28, G), on the bottom edge 3, 4, 5 and the G after them.

## Do next, in order

### Now: building frames

The screen shows whole pictures from the Pico's RAM at 75 MHz, the Pico's fastest, and answers questions over a
ninth wire. Sent in step with the glass's repaint, a whole picture shows with no tearing 28.9 times a second;
flat out and tearing, 30.3 (devlog, 31 Dec).

1. **Work out how sending only what changed and the chip's scrolling fit together,** from the measured numbers:
   how many dots can change in a frame at the speed found, and whether both can be used at once (the timings
   are the hard part). Both are wanted whatever the speed ([IDEA.md](IDEA.md)). Known now: in step, a whole picture
   leaves under 2 ms for drawing, so drawing must happen while sending (the Pico's hardware doing the sending, DMA,
   or the second core drawing), or less than the whole screen must be sent. Also to settle: 60 a second needs
   about half the screen or less sent each time; and the test pictures and `screen_send` still use the slow
   byte order. Passes when IDEA.md says how
   a frame is built and sent, and what the fps target is.
2. **A bouncing ball, anywhere on the whole screen,** then **the whole picture scrolling.** Each passes when its
   fps is measured and in the devlog; the target comes from the step before.
3. **Decide what to make,** and how to control it (no buttons chosen yet).

## Later

- **Use both cores** (Russell, 31 Dec: "we'll certainly want to try using both the cores at some point just to
  learn how it works"). A first try could be small: the second core flashing the LED or drawing half the picture.

- The two small 1.8" screens ([screens.md](screens.md)) added to the demo.
- The big screen's touch layer and SD card slot (not wired at first).
