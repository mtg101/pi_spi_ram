# Tests

How pi_spi_ram is tested. **Decided 31 Dec 2026; not built yet** (it's a step in [PLAN.md](PLAN.md)). When it is
built, this page becomes how to run it.

## The idea

The code is split in two:

- **Hardware-free files** (drawing into the picture in RAM, colour sums, scrolling): plain C that never touches
  the Pico, so the same files also build and run on the PC.
- **Hardware files** (SPI, DMA, the screen's commands): only run on the Pico.

The first kind gets tested on the PC, quickly and without the board. The second kind can only be tested on the
board.

## The kinds of test

| Kind | What it checks | Where it runs |
|---|---|---|
| Unit tests | The hardware-free code gives the right answers | This PC, GitHub |
| Picture tests | A drawn frame is, dot for dot, the picture it should be | This PC, GitHub |
| Board tests | The real thing: it starts, and the measured speeds (fps, send time) | The Pico, through the debug probe |
| Checks without running | Likely mistakes in the code | This PC, GitHub |
| The "in RAM" check | Every function of ours ended up at a RAM address, none in flash (added 31 Dec 2026) | This PC, GitHub |

No simulator (Russell, 31 Dec).

## What was decided

- **Unit test framework: Unity** (ThrowTheSwitch), a copy of its files kept in `tests/unity/` with its version
  and licence (MIT) noted, so a build needs no internet.
- **PC compiler: Visual Studio 2022's,** already on this PC. It isn't the Pico's compiler (gcc), so the GitHub run
  builds the tests with gcc to cover the difference.
- **The tests have their own small CMake project in `tests/`,** building only the hardware-free files.
- **Picture tests:** the C test writes each frame as raw bytes; a Python tool (Pillow) turns it into a PNG and
  compares it with the expected PNG in `tests/expected/`, kept in git. When one differs, the new PNG is saved
  beside the old; **Russell looks at both and it's accepted only on his yes.**
- **Board tests:** a Python script flashes through the probe (openocd), reads the probe's serial port (pyserial)
  and checks lines the program prints, such as `fps=24.8`. The program is the demo itself, not a special test
  program. **Run only when Russell asks** (`--board`), having said the board is wired and plugged in.
- **Checks without running:** the compiler's warnings as errors on our own files (`-Wall -Wextra -Werror`), and
  **cppcheck** (to be installed on this PC).
- **The memory report and the "in RAM" check (built 31 Dec 2026):** `tools/mem_report.py` runs at the end of
  every build. It reads the linker's map file and adds up where every byte went: RAM and flash, split into
  ours, the Pico SDK, USB serial, the wireless chip's driver and firmware, the C library; the stacks; our own
  big things in RAM by name (the picture buffer will show there).
  - It saves the result as [memory-report.txt](memory-report.txt), which is kept in git, and prints what changed
    since the last commit: memory can't creep up unnoticed, and each commit's diff shows its cost.
  - **Any function of ours that landed in flash fails the build** (a forgotten `__not_in_flash_func`). RAM
    addresses start 0x20, flash addresses start 0x10.
  - Text strings can't be shared out between owners: the linker merges everyone's into one pile.
- **On GitHub, every push:** build the Pico program, run the unit and picture tests, run cppcheck. CodeQL scans
  the C. Board tests can't run there.
- **Dependabot's updates to the GitHub run are merged when their tests pass,** without asking; Russell hears only
  when one fails.
- **One command for everything:** `python tools/run_tests.py` (build, warnings, unit tests, picture tests,
  cppcheck; `--board` adds the board tests). Run before anything is called done.
