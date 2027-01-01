# pi_spi_ram: Plan

What's left to do, in order: only what's still to do. Done work goes to the [devlog](docs/index.md). The idea,
planned wiring and sums are in [IDEA.md](IDEA.md); what the listings say about the screens is in
[screens.md](screens.md).

## Questions for Russell

- **Try for a round 30?** The glass repaints 57.74 times a second, so in step is 28.9. The chip has a setting
  for its repaint rate (command B1h): nudged up to 60, in step would be 30.0, with even less time to spare
  (two repaints 33.3 ms, a picture 32.8 ms). Untested.
- **Music from an Amiga-style tracker?** (Russell, 1 Jan 2027: "demos work best with music".) There's room:
  about 3.9 MB of flash is free and a tracker tune is usually 50 to 300 KB; mixing four channels is light work
  for the Pico (an estimate, not measured). Decided so far: the sound goes out through a small sound board,
  and two kinds get tried (step 3 below). Still to choose: whether the player is written here or borrowed, and
  which tunes (this repo is public, so they must be ours or freely licensed).
- **What's printed on the Pico's breadboard where the photo didn't show?** [wiring.md](wiring.md)'s pictures
  now use the names printed on the real board, but six were hidden by wires and are guesses: on the top edge
  the four after 3e (drawn as 3V, Vr, 28, G), on the bottom edge 3, 4, 5 and the G after them.

## Do next, in order

### Now: building frames

The screen shows whole pictures from the Pico's RAM at 75 MHz, the Pico's fastest, and answers questions over a
ninth wire. Sent in step with the glass's repaint, a whole picture shows with no tearing 28.9 times a second;
flat out and tearing, 30.3. A bouncing ball, sending only the rectangle that changed, runs at one frame for
every repaint, 58 a second, with no tearing. The chip's own scrolling moves the whole picture 58 steps a second
for three bytes a step, and can't tear. Mixed together, a ball bounces over an endless scrolling ground under
a strip held still, at 56 frames a second for 5,243 bytes a frame (devlog, 31 Dec).

1. **Agree the frame design.** It's written as a proposal in [IDEA.md](IDEA.md) ("How a frame is built and
   sent"); the ball and the mixed demo are built that way and work. Passes when Russell has said yes or
   changed it.
2. **Decide what to make,** and how to control it (no buttons chosen yet).
3. **Sound: try two sound boards** (Russell, 1 Jan 2027: "let's plan to try both"). Both take I2S (three
   signal wires, 3.3V, any free pins). A PCM5102A board: stereo out of a 3.5 mm socket, into Russell's powered
   speaker. A MAX98357A board: its own small amplifier driving a bare speaker, one channel, for a standalone
   demo. The boards, their pins and what to buy are written up in [sound.md](sound.md) (from makers' pages;
   nothing bought or tested yet). Next: Russell buys them (and a small speaker), then a test tone. Passes when
   each plays a steady test tone while the mixed demo runs, with no stutter.

## Later

- **Use both cores** (Russell, 31 Dec: "we'll certainly want to try using both the cores at some point just to
  learn how it works"). A first try could be small: the second core flashing the LED or drawing half the picture.

- The two small 1.8" screens ([screens.md](screens.md)) added to the demo.
- The big screen's touch layer and SD card slot (not wired at first).
