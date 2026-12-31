# Pico 2 W + 4" SPI screen

## The idea

Drive a credit-card-sized colour screen from a Raspberry Pi Pico 2 W, and get smooth 60 fps graphics out of it.

The whole screen can't be redrawn at 60 fps over SPI. The trick is a **256x192 game window** (ZX Spectrum size) in the middle of the 480x320 screen, with a still border or scoreboard around it. The window is small enough to redraw completely, 60 times a second.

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

## Wiring (planned, not tested)

Check every name against the labels printed on the screen before connecting. Pico signals are 3.3V only.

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
- Leave SDO (MISO) and all the T_ (touch) pins unconnected. Never connect a 5V signal to a Pico GPIO.

## Speed budget (calculated, not measured)

RGB565 is 2 bytes per dot. One 60 fps frame lasts 16.7 ms.

| What is sent | Bytes | Time at 62.5 MHz | Best possible fps |
|---|---|---|---|
| Full screen, 480x320 | 307,200 | 39.3 ms | ~25 |
| Game window, 256x192 | 98,304 | 12.6 ms | ~79 |

Expect a bit less in real life: about 20-25 fps for the full screen.

RAM: one full-screen buffer is 307 KB, so two do not fit in 520 KB. Two window buffers are 197 KB and do fit.

## Suggested approach

- **Language not decided:** C/C++ with the Pico SDK (board `pico2_w`), or Rust with Embassy. The comparison is in [PLAN.md](PLAN.md); the approach below is the same in either.
- Two 256x192 buffers: draw into one while DMA sends the other.
- Draw the border once, then only redraw parts that change.
- Print the measured fps, draw time and send time through the debug probe.

## Gotchas

- **SPI speed comes in steps.** At a 150 MHz system clock the choices near the top are 75 or 37.5 MHz. At 125 MHz you can get 62.5 MHz, which should be within the screen chip's limit (check the ST7796S datasheet).
- **Changing the system clock can leave the SPI clock (`clk_peri`) on 48 MHz.** Set `clk_peri` to follow the system clock, then call `spi_init`, and print the speed it returns.
- **Start slow.** Get a picture at about 20 MHz before going faster. If it glitches, shorten the wires or slow down.
- **Colours wrong?** Check the byte order (the screen wants the high byte first) and the RGB/BGR setting.
- **The Pico 2 W's onboard LED is on the wireless chip**, not a normal GPIO, so ordinary blink code won't work.
- **Tearing:** there is no known sync pin on this board, so a faint line may appear during fast movement.

## Milestones

1. Build and flash a hello-world that prints over USB serial.
2. Wire the screen and fill it with red, green, then blue at about 20 MHz.
3. Raise the SPI speed to 62.5 MHz and measure the full-screen fps.
4. Add the 256x192 window with DMA and two buffers. Bounce a ball at a measured 60 fps.
5. Add full-window scrolling and check it holds 60 fps.
6. Decide what to make, and how to control it (buttons are not chosen yet).
