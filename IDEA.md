# Pico 2 W + 4" SPI screen

## The idea

Drive a credit-card-sized colour screen from a Raspberry Pi Pico 2 W, and get smooth 60 fps graphics out of it.

**The whole 480x320 screen is used** (Russell, 31 Dec 2026). The catch: the wire to the screen (SPI) is too slow to send every dot 60 times a second; the sums below say about 25 times at best. So smooth movement has to come from being clever about what is sent.

**Use whatever the screen's own hardware offers, however fast the wire turns out to be** (Russell, 31 Dec 2026): it can save RAM, or leave more time to work out effects. So both of these are wanted, not one or the other:

- **Sending only the parts that changed** (painting rectangles).
- **The screen chip's own scrolling** (the picture slides for three bytes sent).

Using both at once may be possible later "with clever timings or something". How a frame is built from them, and how smooth is smooth enough, is worked out after the real speed is measured.

What to build on top (which game or demo) is **not decided yet**. Get the screen running and measured first.

## How to work with me

- Explain electronics like I'm five: plain words, no unexplained jargon.
- Before any wiring step, tell me to unplug the USB, and give the wiring as a table.
- Say which numbers are measured and which are estimates.

## Hardware

| Part | Details |
|---|---|
| Board | Raspberry Pi Pico 2 W: RP2350, 2 cores at 150 MHz, 520 KB RAM, 4 MB flash |
| Screen | LAFVIN 4.0" TFT, 480x320, 65K colours (RGB565), ST7796S chip, 4-wire SPI |
| Screen power | 3.3V to 5V, according to the listing |
| Touch | Resistive. Not needed, so leave it unwired |
| SD card slot | On the screen board. Not needed at first |
| Debug probe | Russell has one for the Pico (31 Dec 2026): programs go on, and messages come back, through it |
| Wires | 8 female-to-female jumper wires, 20 cm or shorter |

The Pico has its header pins fitted (Russell, 31 Dec 2026). The screen's details as its listing gives them, pin by pin, and the two smaller screens: [screens.md](screens.md).

## Wiring (tested)

**Tested 31 Dec 2026:** wired as below, the screen fills red, green and blue, each the right colour. The names
were checked against the labels printed on the screen: they match ([screens.md](screens.md)).
Pico signals are 3.3V only. The same wiring drawn as it looks on a breadboard, hole by hole: [wiring.md](wiring.md).

| Screen pin | Pico pin | Physical pin |
|---|---|---|
| VCC | VBUS (5V from USB) | 40 |
| GND | GND | 38 |
| CS | GP17 | 22 |
| RESET | GP20 | 26 |
| DC / RS | GP16 | 21 |
| SDI (MOSI) | GP19 (SPI0 TX) | 25 |
| SCK | GP18 (SPI0 SCK) | 24 |
| LED (backlight) | 3V3(OUT) | 36 |

- VCC uses VBUS because the Pico has only one 3V3(OUT) pin, and the backlight uses it.
- Leave all the T_ (touch) pins unconnected. Never connect a 5V signal to a Pico GPIO.
- **SDO (MISO), the screen talking back, is wanted** (Russell, 31 Dec 2026) for reading things from the chip, starting with which line it is painting. Planned: SDO to GP4 (SPI0 RX, physical pin 6). **Not at the first picture, and not before checking SDO is a 3.3V signal** with the screen powered from 5V (a multimeter on the pin, nothing connected to it).
- **Colour: 16 bits a dot** (RGB565, 2 bytes), decided 31 Dec 2026. The chip's other choice, 18 bits, costs a third byte for a difference nobody would notice.

## Speed budget (calculated, not measured)

RGB565 is 2 bytes per dot. One 60 fps frame lasts 16.7 ms.

| What is sent | Bytes | Time at 62.5 MHz | Best possible fps |
|---|---|---|---|
| Full screen, 480x320 | 307,200 | 39.3 ms | ~25 |
| Half the screen | 153,600 | 19.7 ms | ~50 |
| The most that fits in one 60 fps frame | about 130,000 | 16.7 ms | 60 |

Expect a bit less in real life: about 20-25 fps for the full screen.

So at 60 fps, about 4 dots in every 10 (roughly 42% of the screen) can change each frame, less a little for the commands that say where each piece goes.

RAM: one full-screen buffer is 307 KB and fits in the Pico's 520 KB, leaving about 200 KB. Two do not fit.

## Suggested approach

- **C with the Pico SDK** (board `pico2_w`), chosen 31 Dec 2026. Russell: the project is for learning the Pico and hardware, and C has the best support and is easiest. Rust was considered.
- **Our code runs from RAM, not flash** (Russell, 31 Dec 2026: for the challenge, and it's the fastest). Flash is where it's stored and loaded from at power-on. If things get too big, loading extra things from flash can be looked at later, with the core effects still in RAM.
  - How: every function of ours is marked `__not_in_flash_func(...)`. A test checks none was missed ([tests.md](tests.md)).
  - **The Pico SDK and the wireless chip's driver stay in flash,** because Russell wants the onboard LED kept (a simple "is it on?" check) and the LED hangs off the wireless chip, whose firmware is about 223 KiB: measured, it does not fit in RAM beside the picture.
  - Not yet in RAM: our text strings and other constants (the compiler puts them in flash). Tables the effects need fast will be put in RAM by hand.
- **RAM budget (measured from the build, 31 Dec 2026):** the main block is 512 KiB. The other 8 KiB of the 520 is two side blocks for the stacks: the first core's is 2 KiB; the second core gets one only when it's used. The hello-world uses 10.7 KiB. A 300 KiB picture leaves about 201 KiB. The live numbers are in [memory-report.txt](memory-report.txt), rewritten by every build.
- **The ARM cores** (the chip also has RISC-V ones; ARM is what the build uses, and mypi_blink found RISC-V had trouble starting the wireless chip). There are two; using the second is not planned yet.
- One full-screen buffer in RAM holding the picture; DMA sends it (or pieces of it) to the screen while the program gets on with drawing.
- Movement is kept smooth by sending only what changed and by the chip's scrolling (see The idea, above); how they fit together is a step in [PLAN.md](PLAN.md).
- Print the measured fps, draw time and send time through the debug probe (UART on GP0 and GP1, which the screen doesn't use).

## Gotchas

- **SPI speed comes in steps.** At a 150 MHz system clock the choices near the top are 75 or 37.5 MHz. At 125 MHz you can get 62.5 MHz. **The ST7796S datasheet only promises about 15 MHz** (checked 31 Dec 2026: [screens.md](screens.md)); faster is common in practice but has to be found by trying. The sums in the speed budget assume 62.5 MHz, so they are the hopeful case.
- **Changing the system clock can leave the SPI clock (`clk_peri`) on 48 MHz.** Set `clk_peri` to follow the system clock, then call `spi_init`, and print the speed it returns.
- **Start slow.** Get a picture at about 20 MHz before going faster. If it glitches, shorten the wires or slow down.
- **Colours wrong?** Check the byte order (the screen wants the high byte first) and the RGB/BGR setting.
- **The Pico 2 W's onboard LED is on the wireless chip**, not a normal GPIO, so ordinary blink code won't work.
- **Tearing:** the chip has a sync signal (TE) but this board doesn't bring it out to a pin, so a faint line may appear during fast movement. A possible way round (asking the chip which line it's painting, over the SDO pin) is in [screens.md](screens.md).

## Milestones

1. Build and flash a hello-world that prints over USB serial.
2. Wire the screen and fill it with red, green, then blue at about 20 MHz.
3. Raise the SPI speed to 62.5 MHz and measure the full-screen fps.
4. Read something back from the screen, then work out how sending only what changed and the chip's scrolling fit together, from the measured numbers.
5. Bounce a ball around the whole screen, then scroll the whole picture, each with its fps measured.
6. Decide what to make, and how to control it (buttons are not chosen yet).
