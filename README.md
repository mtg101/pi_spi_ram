# pi_spi_ram

A megademo in the making: scenes of old-school graphics effects on a 4" colour SPI screen, driven by a
Raspberry Pi Pico 2 W, in time with a tracker tune, aiming for smooth 60 fps.

Pictures are made in the Pico's RAM and sent to the screen over SPI. Hence the name: Pi, SPI, RAM. The wire is
too slow to send every dot 60 times a second (a whole screen goes 30 times a second, measured), so the
interesting part is being clever about what gets sent: only the parts that changed, the screen chip's own
scrolling, every other row, and sending each piece just behind the glass's repaint so nothing tears.

**So far** (1 Jan 2027): data goes down the wire to the screen at 75 million bits a second (an SPI clock of
75 MHz, the fastest this Pico can make), which is a whole screen's worth 30 times a second. That is the speed of
the wire, not of the picture: the glass itself repaints about 58 times a second. Ten scenes play on it, each
loaded from flash into the same stretch of RAM: a bouncing ball, a scroll, a one-bit block, a silhouette film of a
dancer, an interlaced wobble, still pictures unpacked from flash, animated sprites, a sine scroller, plasma and starfields.
Most run at one frame for every repaint of the glass, about 58 a second. A tracker player written here plays
MOD tunes, and marks in the tune say when each scene starts and what it does. **There is no sound yet:** the
sound boards haven't arrived, so the player keeps time silently.

- The idea, the hardware, the planned wiring and the sums: [IDEA.md](IDEA.md)
- The screens, pin by pin, as their listings give them: [screens.md](screens.md)
- The screen's wiring, drawn as it looks on a breadboard: [wiring.md](wiring.md)
- The sound boards to try (not here yet): [sound.md](sound.md)
- The Pico 2 W: what it is, its pins, the debug probe's wiring and the official documents: [pico2w.md](pico2w.md)
- How the code works: the parts, the linking tricks, the screen's SPI, the scenes and their sums, and the
  rules the code keeps to: [code.md](code.md)
- How it's tested, and the one command that runs every test: [tests.md](tests.md)
- Where the memory goes, byte by byte, rewritten by every build: [memory-report.txt](memory-report.txt)
- What goes into the program at build time: [pictures/](pictures/README.md), [sprites/](sprites/README.md) and [tunes/](tunes/README.md)
- What's left to do, in order, and the list of effects to make: [PLAN.md](PLAN.md)
- Progress, newest first: the [devlog](docs/index.md), published at https://mtg101.github.io/pi_spi_ram/

## Hardware

| Part | Details |
|---|---|
| Board | Raspberry Pi Pico 2 W (RP2350) |
| Screen | LAFVIN 4.0" TFT, 480x320, ST7796S chip, 4-wire SPI, used upright: 320 across, 480 down. Nine wires |
| A push button | Turns the screen's backlight off and on |
| Debug probe | Puts programs on the Pico and brings its messages back |
| On order | Two kinds of I2S sound board (PCM5102A, MAX98357A) and small speakers |
| Maybe later | Two DollaTek 1.8" TFTs, 128x160, ST7735 chip, SPI |

## Building and running

Written in C with the Raspberry Pi Pico SDK (2.3.0), using the official Raspberry Pi Pico extension for VS Code;
the board is `pico2_w`.

- **Build:** the extension's Compile button, or the "Compile Project" task. The result is in `build/`. Needs Python with Pillow (`pip install pillow`): the build packs the pictures in [pictures/](pictures/README.md).
- **Test:** `python tools/run_tests.py` ([tests.md](tests.md)).
- **Which demo runs** is one line in [src/main.c](src/main.c): the tune-driven one (`demo_cues`), the scenes
  taking turns by the clock (`demo_scenes`), one scene alone (`demo_scenes_one`), or one of the measuring tools
  ([src/demos.h](src/demos.h)).
- **Put it on the board:** the "Flash" task (through a debug probe), or hold BOOTSEL while plugging in the Pico and
  copy `build/pi_spi_ram.uf2` onto the drive that appears.
- **See its messages:** a serial monitor at 115200 baud, on the debug probe's port or the Pico's own USB port
  (the program prints to both).

The debug probe's wiring, and what to do when flashing fails: [pico2w.md](pico2w.md).

## Licence

Free and open source: the code is [MIT](LICENSE), the docs and original pictures
[CC BY-SA 4.0](LICENSE-ASSETS.md). Other people's parts keep their own licences, listed in
[LICENSE-ASSETS.md](LICENSE-ASSETS.md).

Sister projects: [pi2c_screen](https://github.com/mtg101/pi2c_screen) (an I2C OLED on a Pico) and
[mypi_blink](https://github.com/mtg101/mypi_blink).
