# pi_spi_ram

A demo on a 4" colour SPI screen, driven by a Raspberry Pi Pico 2 W, aiming for smooth 60 fps graphics.

The whole 480x320 screen can't be redrawn 60 times a second over SPI (the wire is too slow), so the trick is a
**256x192 window** (ZX Spectrum size) in the middle, drawn in RAM and sent whole every frame, with a still border
around it. Hence the name: Pi, SPI, RAM.

**Nothing is built yet.** The language (C/C++ or Rust) and the demo itself are still to be decided.

- The idea, the hardware, the planned wiring and the sums: [IDEA.md](IDEA.md)
- The screens, pin by pin, as their listings give them: [screens.md](screens.md)
- What's left to do, in order: [PLAN.md](PLAN.md)
- Progress, newest first: the [devlog](docs/index.md), published at https://mtg101.github.io/pi_spi_ram/

## Hardware

| Part | Details |
|---|---|
| Board | Raspberry Pi Pico 2 W (RP2350) |
| Screen | LAFVIN 4.0" TFT, 480x320, ST7796S chip, 4-wire SPI (as listed; not yet checked against the board) |
| Maybe later | Two DollaTek 1.8" TFTs, 128x160, ST7735 chip, SPI |

Sister projects: [pi2c_screen](https://github.com/mtg101/pi2c_screen) (an I2C OLED on a Pico) and
[mypi_blink](https://github.com/mtg101/mypi_blink).
