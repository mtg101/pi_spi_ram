# pi_spi_ram: Plan

What's left to do, in order: only what's still to do. Done work goes to the [devlog](docs/index.md). The idea,
hardware, planned wiring and sums are in [IDEA.md](IDEA.md).

## Questions for Russell

- **Which language?** Recommended: **C with the Pico SDK** (2.3.0 is already installed on this PC, and pi2c_screen
  and mypi_blink are both C). Reason: 60 fps needs DMA and exact control of the SPI clock, which MicroPython makes
  hard. IDEA.md suggests C++; plain C does the same job and matches the sister projects. C++ is fine too if wanted.
- **The screen listings.** Amazon refused both pages (HTTP 503, 31 Dec), so nothing in IDEA.md's hardware table is
  checked against the listing. Wanted from the 4" screen's page (B0CQ87KN3Q): the pin names in order, the chip, the
  voltage, and any driver or wiki link. The same for the small screens (B07F9JH2LN) when they matter.
- **Does the Pico 2 W have header pins fitted?** The jumper wires need them.

## Do next, in order

### Now: decide the language

Nothing's being built until the first question above is answered.

### Then

1. **Hello world.** A project made with the official Raspberry Pi Pico extension, board `pico2_w`, that builds,
   flashes and prints over USB serial. Passes when the PC shows the text.
2. **First picture.** Check every pin label on the screen against IDEA.md's wiring table, wire it (USB unplugged),
   and fill the screen red, green, then blue at about 20 MHz. Passes when all three colours are right.
3. **Full speed.** Raise the SPI speed to 62.5 MHz and measure the full-screen fps. Passes when the measured number
   is in the devlog beside IDEA.md's estimate (about 20-25).
4. **The window.** The 256x192 window with DMA and two buffers; a bouncing ball. Passes at a measured 60 fps.
5. **Scrolling.** The whole window scrolling. Passes if it holds a measured 60 fps.
6. **Decide what to make,** and how to control it (no buttons chosen yet).

## Later

- The smaller screens (B07F9JH2LN) added to the demo.
- The screen's touch layer and SD card slot (not wired at first).
