# pi_spi_ram: Plan

What's left to do, in order: only what's still to do. Done work goes to the [devlog](docs/index.md). The idea,
planned wiring and sums are in [IDEA.md](IDEA.md); what the listings say about the screens is in
[screens.md](screens.md).

## Questions for Russell

- **What's printed on the Pico's breadboard where the photo didn't show?** [wiring.md](wiring.md)'s pictures
  now use the names printed on the real board, but six were hidden by wires and are guesses: on the top edge
  the four after 3e (drawn as 3V, Vr, 28, G), on the bottom edge 3, 4, 5 and the G after them.

## Do next, in order

### Now: full speed

The screen is wired and fills red, green and blue: 156 ms a fill at 18.75 MHz, measured (devlog, 31 Dec).

1. **Full speed.** First get rid of the pause between bytes (the Pico's SPI unit adds 1.5 clock ticks after every
   byte in the setting we use; the other setting the screen's chip accepts, "mode 3", should send them back to
   back: untested). Then raise the SPI speed to 62.5 MHz and measure the full-screen fps. Passes when the measured
   number is in the devlog beside IDEA.md's estimate (about 20-25).
2. **Which way up?** Draw something that isn't the same both ways round (a marker in one corner) to see whether
   the picture is mirrored, and settle with Russell which edge the pins are on.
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
