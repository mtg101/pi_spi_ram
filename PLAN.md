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
flat out and tearing, 30.3. A bouncing ball, sending only the rectangle that changed, runs at one frame for
every repaint, 58 a second, with no tearing. The chip's own scrolling moves the whole picture 58 steps a second
for three bytes a step, and can't tear (devlog, 31 Dec).

1. **Agree the frame design.** It's written as a proposal in [IDEA.md](IDEA.md) ("How a frame is built and
   sent"); the ball is built that way and works. Passes when Russell has said yes or changed it.
2. **Mix them: a scrolling ground with things moving over it.** How it should fit together, from what's been
   measured: each frame, send the new scroll position (three bytes; it can't tear), draw and send the few rows
   that are about to come round at the bottom (640 bytes a row), and redraw whatever sits over the ground (a
   thing that stays put on the screen has to move in the chip's memory as the ground scrolls). A strip held
   still at the top for the score or the frame rate. Passes when a ball bounces over an endless scrolling ground
   at one frame a repaint, with the numbers in the devlog.
3. **Decide what to make,** and how to control it (no buttons chosen yet).

## Later

- **Use both cores** (Russell, 31 Dec: "we'll certainly want to try using both the cores at some point just to
  learn how it works"). A first try could be small: the second core flashing the LED or drawing half the picture.

- The two small 1.8" screens ([screens.md](screens.md)) added to the demo.
- The big screen's touch layer and SD card slot (not wired at first).
