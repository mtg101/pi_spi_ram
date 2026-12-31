---
layout: default
title: Devlog
---

# Devlog

Notes on [pi_spi_ram](https://github.com/mtg101/pi_spi_ram): a demo on a 4" colour SPI screen driven by a
Raspberry Pi Pico 2 W, aiming for 60 fps. Newest first. Pictures go in `docs/media/`.

<!-- New entries go at the top, under this line. Template:

## YYYY-MM-DD: Short title

What changed, what was learned, what's next.

![caption](media/YYYY-MM-DD-name.webp)
-->

## 2026-12-31: The project is set up

The screen has arrived (a LAFVIN 4.0" TFT, 480x320) and there's an idea: a 256x192 window, ZX Spectrum size,
redrawn whole 60 times a second, because the full screen is too much to send that fast. The sums say the full
screen manages about 25 fps at best and the window about 79; none of that is measured yet.

Today: the repo, the plan and this devlog. No code yet, and the language isn't chosen: C/C++ or Rust. The two
listings were read and written up in [screens.md](https://github.com/mtg101/pi_spi_ram/blob/main/screens.md): the
big screen's 14 pins are in the order the wiring plan expected, and the listing's note on the DC pin looks back
to front, which is worth knowing before the first blank screen. Next: choose the language, then a hello-world through the debug probe.
