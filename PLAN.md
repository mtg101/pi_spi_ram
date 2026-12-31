# pi_spi_ram: Plan

What's left to do, in order: only what's still to do. Done work goes to the [devlog](docs/index.md). The idea,
planned wiring and sums are in [IDEA.md](IDEA.md); what the listings say about the screens is in
[screens.md](screens.md).

## Questions for Russell

- **Which language: C/C++ or Rust?** Not decided (Russell, 31 Dec). Both can do the job; the debug probe works
  with either.

  | | C/C++ with the Pico SDK | Rust with Embassy |
  |---|---|---|
  | On this PC | Ready: SDK 2.3.0 and the VS Code extension | Rust is installed; needs the RP2350 target and `probe-rs` |
  | What carries over | pi2c_screen and mypi_blink: the build, the habits | Nothing: a fresh start |
  | Examples for this screen and DMA | Plenty, and the official docs are written for C | Fewer, and the crates change often |
  | Drawing into one buffer while the other is sent | Simple | Fussier: Rust checks who owns each buffer |
  | Mistakes with memory | Found when the program misbehaves | Mostly found when it's built |
  | Why pick it | The shortest road to 60 fps on the screen | To learn Rust on real hardware |

  Recommendation: **C if the demo is the point, Rust if learning Rust is part of the point.** Reason: nothing here
  needs Rust, so it's worth its slower start only if it's wanted for itself.

## Do next, in order

### Now: decide the language

Nothing's being built until the question above is answered.

### Then: hello world

A project that builds, goes onto the Pico 2 W through the debug probe and prints a message back. Passes when the
PC shows the text. Wiring the probe (USB unplugged, a wiring table first) is the same in either language.

- If C/C++: a project from the Raspberry Pi Pico extension, board `pico2_w`.
- If Rust: add the RP2350 target (`thumbv8m.main-none-eabihf`), install `probe-rs`, and check the current Embassy
  crates and their Pico 2 W example before writing anything.

### After that

1. **First picture.** Check every pin label on the screen against IDEA.md's wiring table, wire it (USB unplugged),
   and fill the screen red, green, then blue at about 20 MHz. Passes when all three colours are right. If it stays
   blank, swap the DC level first ([screens.md](screens.md) says why).
2. **Full speed.** Raise the SPI speed to 62.5 MHz and measure the full-screen fps. Passes when the measured number
   is in the devlog beside IDEA.md's estimate (about 20-25).
3. **The window.** The 256x192 window with DMA and two buffers; a bouncing ball. Passes at a measured 60 fps.
4. **Scrolling.** The whole window scrolling. Passes if it holds a measured 60 fps.
5. **Decide what to make,** and how to control it (no buttons chosen yet).

## Later

- The two small 1.8" screens ([screens.md](screens.md)) added to the demo.
- The big screen's touch layer and SD card slot (not wired at first).
