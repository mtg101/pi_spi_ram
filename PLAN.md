# pi_spi_ram: Plan

What's left to do, in order: only what's still to do. Done work goes to the [devlog](docs/index.md). The idea,
planned wiring and sums are in [IDEA.md](IDEA.md); what the listings say about the screens is in
[screens.md](screens.md).

## Questions for Russell

None open.

## Do next, in order

### Now: hello world, on the board

The program is written and builds (`pi_spi_ram.c`). What's left is Russell's, at the desk. Passes when the onboard
LED flashes and the PC shows the "pi_spi_ram hello" lines counting up.

1. Wire the debug probe to the Pico 2 W (table in [README.md](README.md)), everything unplugged while wiring.
2. Plug in the probe's USB and the Pico's USB.
3. In VS Code: the **Flash** task (Terminal, Run Task), which puts the program on through the probe.
4. Open the Serial Monitor on the probe's port at 115200 baud and watch the lines.

### Then

0. **Talk through the screen** (Russell, 31 Dec: before more is built; the test plan is now settled):
   how the screen works, how SPI works, colour depths, and what follows from them for this project. Plain words.
   What's learned goes into IDEA.md and screens.md.
1. **The tests set up,** as decided in [tests.md](tests.md): the code split into hardware-free files (drawing)
   and hardware files (the screen), one first test of each kind, the one command, and the GitHub run. Passes when
   the one command is green here and the run is green on GitHub.
   - Install cppcheck on this PC (ask Russell before installing).
   - Unity copied into `tests/unity/`, its version and licence noted.
   - The memory report (built: it runs in every build) added to the one command and the GitHub run.
   - `tools/run_tests.py`, the picture tool, the board-test script (`--board`, tried when the board's wired).
   - The GitHub workflow, and Dependabot set to watch it.
2. **First picture.** Check every pin label on the screen against IDEA.md's wiring table, wire it (USB unplugged),
   and fill the screen red, green, then blue at about 20 MHz. Passes when all three colours are right. If it stays
   blank, swap the DC level first ([screens.md](screens.md) says why).
3. **Full speed.** Raise the SPI speed to 62.5 MHz and measure the full-screen fps. Passes when the measured number
   is in the devlog beside IDEA.md's estimate (about 20-25).
4. **Read something back from the screen** (Russell, 31 Dec: "it would be interesting to read something back and
   use it"). Check SDO's voltage, wire it to GP4, then in order: read the chip's ID (proves reading works at
   all); ask which line it's painting (command 45h) and see whether the answers sweep through a frame; if they
   do, try timing the sending by it to stop tearing. Passes when the devlog says what this board answers, with
   the numbers. It may answer nothing: that's a result too.
5. **Work out how sending only what changed and the chip's scrolling fit together,** from the measured numbers:
   how many dots can change in a frame at the speed found, and whether both can be used at once (the timings
   are the hard part). Both are wanted whatever the speed ([IDEA.md](IDEA.md)). Passes when IDEA.md says how
   a frame is built and sent, and what the fps target is.
6. **A bouncing ball, anywhere on the whole screen,** then **the whole picture scrolling.** Each passes when its
   fps is measured and in the devlog; the target comes from the step before.
7. **Decide what to make,** and how to control it (no buttons chosen yet).

## Later

- **Use both cores** (Russell, 31 Dec: "we'll certainly want to try using both the cores at some point just to
  learn how it works"). A first try could be small: the second core flashing the LED or drawing half the picture.

- The two small 1.8" screens ([screens.md](screens.md)) added to the demo.
- The big screen's touch layer and SD card slot (not wired at first).
