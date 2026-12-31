# pi_spi_ram

A demo on a 4" colour SPI screen, driven by a Raspberry Pi Pico 2 W, aiming for smooth 60 fps graphics.

The picture for the whole 480x320 screen is drawn in the Pico's RAM and sent to the screen over SPI. Hence the
name: Pi, SPI, RAM. The wire is too slow to send every dot 60 times a second (about 25 at best, by the sums), so
the interesting part is being clever about what gets sent.

**So far:** a hello-world in C (Pico SDK) that prints a counted line and flashes the onboard LED. No screen code
yet, and the demo itself is still to be decided.

- The idea, the hardware, the planned wiring and the sums: [IDEA.md](IDEA.md)
- The screens, pin by pin, as their listings give them: [screens.md](screens.md)
- How it's tested (decided, mostly not built yet): [tests.md](tests.md)
- Where the memory goes, byte by byte, rewritten by every build: [memory-report.txt](memory-report.txt)
- What's left to do, in order: [PLAN.md](PLAN.md)
- Progress, newest first: the [devlog](docs/index.md), published at https://mtg101.github.io/pi_spi_ram/

## Hardware

| Part | Details |
|---|---|
| Board | Raspberry Pi Pico 2 W (RP2350) |
| Screen | LAFVIN 4.0" TFT, 480x320, ST7796S chip, 4-wire SPI (as listed; not yet checked against the board) |
| Maybe later | Two DollaTek 1.8" TFTs, 128x160, ST7735 chip, SPI |

## Building and running

Written in C with the Raspberry Pi Pico SDK (2.3.0), using the official Raspberry Pi Pico extension for VS Code;
the board is `pico2_w`.

- **Build:** the extension's Compile button, or the "Compile Project" task. The result is in `build/`.
- **Put it on the board:** the "Flash" task (through a debug probe), or hold BOOTSEL while plugging in the Pico and
  copy `build/pi_spi_ram.uf2` onto the drive that appears.
- **See its messages:** a serial monitor at 115200 baud, on the debug probe's port or the Pico's own USB port
  (the program prints to both).

### Wiring the debug probe (planned, not tested here)

Unplug both USB cables before wiring. The probe has two sockets: **D** (debug: puts programs on) and **U**
(UART: carries the messages).

| Probe socket | Probe wire | Goes to on the Pico 2 W |
|---|---|---|
| D | The 3-pin cable | The Pico's 3-pin debug connector (SWCLK, GND, SWDIO) |
| U | Orange (probe's TX) | GP1, physical pin 2 (the Pico listens here) |
| U | Yellow (probe's RX) | GP0, physical pin 1 (the Pico talks here) |
| U | Black (GND) | GND, physical pin 3 |

The wire colours are from memory of the official cable: check them against the mypi_blink setup, which worked.

## Licence

Free and open source: the code is [MIT](LICENSE), the docs and original pictures
[CC BY-SA 4.0](LICENSE-ASSETS.md). Other people's parts keep their own licences, listed in
[LICENSE-ASSETS.md](LICENSE-ASSETS.md).

Sister projects: [pi2c_screen](https://github.com/mtg101/pi2c_screen) (an I2C OLED on a Pico) and
[mypi_blink](https://github.com/mtg101/mypi_blink).
