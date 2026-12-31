# pi_spi_ram: Claude Code

Claude Code loads this file at the start of every session. What's here: [README.md](README.md). The idea, hardware,
planned wiring and sums: [IDEA.md](IDEA.md). What's left to do: [PLAN.md](PLAN.md). Progress: the devlog,
[docs/index.md](docs/index.md), published by GitHub Pages at https://mtg101.github.io/pi_spi_ram/.

## Working with Russell on hardware

- Explain electronics like he's five: plain words, no unexplained jargon.
- Before any wiring step, say to unplug the USB, and give the wiring as a table.
- Say which numbers are measured and which are estimates.
- Pico GPIO pins are 3.3V only: never suggest connecting a 5V signal to one.

## Docs

- **PLAN.md holds only what's left, and stays short.** When something's done it comes out of the plan: what happened
  and what was learned go in the devlog (a new entry at the top of `docs/index.md`, pictures as `.webp` in
  `docs/media/`). A question Russell answers comes out of the plan too; the answer goes in IDEA.md or the README.
- **IDEA.md is the design:** when a planned thing there is tested (wiring, a speed), mark it measured and correct it.
- **Before committing:** the docs are up to date (plan, devlog, README, IDEA).

## Git and GitHub

- Solo project: commits go straight on `main`. Commit and push only when Russell says to, or after asking and
  getting a yes.
- Only ever add to the history: no force push, amend, rebase or reset.
- Nothing machine-specific or personal in what's committed. `build/` is never committed.

## On the PC

- The Pico SDK (2.3.0) and its tools are in `%USERPROFILE%\.pico-sdk`, installed by the Raspberry Pi Pico extension.
- Sister projects in the folder beside this one: `pi2c_screen` (I2C OLED) and `mypi_blink`, both C with the Pico SDK.
