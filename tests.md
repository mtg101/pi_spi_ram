# Tests

How pi_spi_ram is tested. Decided and built 31 Dec 2026.

## Running them

```
python tools/run_tests.py            # everything that needs no board
python tools/run_tests.py --board    # then the board test too
```

In VS Code: Terminal, Run Task, "Run Tests". Run it before calling anything done. It needs no window and nothing on the PATH: it finds the Pico tools where
the Raspberry Pi Pico extension for VS Code puts them. It ends with a summary, one line for each part:

| Part | What it does | Fails when |
|---|---|---|
| Pico build | Builds the real program for the Pico | The compiler has any warning about our own files |
| in RAM | Runs the memory report ([memory-report.txt](memory-report.txt)) | A function of ours landed in flash |
| PC build | Builds the hardware-free files and their tests with the PC's compiler | Any warning, again |
| unit tests | Runs `tests/test_draw.c`, `test_mod.c`, `test_button.c`, `test_voice.c`, `test_pitch.c`, `test_player.c`, `test_bits.c`, `test_silhouette.c`, `test_tunes.c`, `test_packed.c`, `test_cues.c`, `test_sprites.c`, `test_scroller.c`, `test_plasma.c` and `test_stars.c` | A sum gives the wrong answer |
| picture tests | Draws whole frames and compares them with `tests/expected/` | A single dot differs, or a picture is new |
| cppcheck | Reads the code looking for likely mistakes | It finds one |
| comments | Reads every file in `src/` for the commenting and naming rules in [code.md](code.md) (`tools/comment_check.py`) | A function or a variable has no comment, a comment leaves out a parameter or what is returned, or a name is on the list of vague ones |
| board test | Only with `--board`: flashes the Pico and reads what it prints | The lines are missing or wrong |

**Needs on the PC:** the Pico extension's tools, Visual Studio 2022 (the C compiler), Python with Pillow and
pyserial (`pip install pillow pyserial`; Pillow is also needed by every build, to pack the pictures), and cppcheck. cppcheck 2.23.0 is unpacked, without an installer, in
`%LOCALAPPDATA%\Programs\cppcheck`; the one command looks there.

## The idea

The code in `src/` is split in two:

- **Hardware-free files:** plain C that never touches the Pico, so the same files also build and run on the PC.
  Drawing and letters (`draw.c`, `text.c`, `pictures.c`, `bits.c`), the effects' sums (`sine.c`, `sprites.c`,
  `scroller.c`, `plasma.c`, `stars.c`, `silhouette.c`), unpacking pictures (`packed.c`), the tune's marks (`cues.c`), the
  tracker player (`mod.c`, `voice.c`, `pitch.c`, `player.c`, `tunes.c`) and the button's logic (`button.c`).
- **Hardware files:** only run on the Pico. `main.c`, the screen over SPI (`screen.c`), what every demo shares
  (`stage.c`), the scene loader (`scenes.c`), every scene (`scene_*.c`) and every demo (`demo_*.c`).

The first kind gets tested on the PC, quickly and without the board. The second kind can only be tested on the
board. No simulator (Russell, 31 Dec).

`src/ram.h` is what lets one file be both: on the Pico, `__not_in_flash_func(name)` puts a function in RAM; on
the PC, where there's no flash, it does nothing.

**A new hardware-free file** goes in three lists: `OUR_FILES` in `CMakeLists.txt`, `OUR_FILES` in
`tests/CMakeLists.txt`, and its tests get a new `tests/test_<name>.c` added to `tests/CMakeLists.txt` and to
`unit_tests` and `cppcheck` in `tools/run_tests.py`.

**Some of what's tested is made at build time** by Python tools, into C files in the build folder: the
silhouette film (`tools/make_silhouette.py`), the tunes (`tools/embed_tunes.py`) and the packed pictures and
sprite sheets (`tools/pack_pictures.py`). Both builds, the Pico's and the PC tests', run them.

## Unit tests

[Unity](https://github.com/ThrowTheSwitch/Unity) (ThrowTheSwitch), version 2.7.0: a copy of its three files is
in `tests/unity/` with its licence (MIT), so a build needs no internet. The tests have their own small CMake
project in `tests/`, which knows nothing of the Pico SDK.

The PC's compiler is Visual Studio 2022's. It isn't the Pico's compiler (gcc), so the GitHub run builds the same
tests with gcc to cover the difference.

## Picture tests

`tests/frames.c` draws whole frames with the real drawing code (480x320, and 320x480 for the screen upright, as
the scenes use it) and saves each as raw bytes. A scene's own file can't run on the PC, so a scene's picture is
made here from the same hardware-free pieces the scene uses.
`tools/picture_check.py` turns each into a PNG and compares it, dot for dot, with the PNG of the same name in
`tests/expected/`, which is kept in git.

When a picture is new or has changed, the test fails and the new PNG is saved in `build-tests/pictures/`, with a
second PNG marking the differing dots in red. **Someone looks at old and new before it's accepted.** Since 1 Jan 2027 that is
Claude's job (Russell: "i'll leave it up to you"): only a change that was meant is accepted, and the message
says which pictures and why:

```
python tools/picture_check.py --accept ramps    # or: --accept all
```

## Board tests

`tools/board_test.py` flashes `build/pi_spi_ram.elf` through the debug probe (openocd), then reads the probe's
serial port for a few seconds (pyserial) and checks the lines the program prints: the counted hello line,
the 150 MHz clock, the LED changing, and a colour worked out by the drawing code on the Pico itself. The rest of
each line is the running demo's own measurements (frames a second, bytes sent, how long the sending took), which
are read by eye, not checked. The program is the demo itself, not a special test program. The measuring tools
(`demo_music`, `demo_quiet`) print fewer lines than it expects, and it says so.

Only one program can have a serial port open at a time. If a serial monitor is holding the probe's port, the
test says so and listens on the Pico's own USB port instead (the program prints the same lines to both). Tried on
the board 31 Dec 2026.

**Run only when Russell asks,** having said the board is wired and plugged in ([pico2w.md](pico2w.md) has the
probe's wiring).

## Checks without running

- **The compiler's warnings as errors** on our own files (`-Wall -Wextra -Werror` for the Pico and on GitHub,
  `/W4 /WX` in Visual Studio). The SDK's and Unity's files keep their own settings.
- **cppcheck,** on `src/` and the tests.
- **The comment check,** on `src/`: it can't tell a good comment from a bad one, only a missing one. What a
  good one says is in [code.md](code.md).
- **CodeQL,** GitHub's own scan of the C, on GitHub.

## The memory report and the "in RAM" check

`tools/mem_report.py` runs at the end of every build, and again in the one command. It reads the linker's map
file and adds up where every byte went: RAM and flash, split into ours, the Pico SDK, USB serial, the wireless
chip's driver and firmware, the C library; the stacks; our own big things in RAM by name; and each megademo
scene's code and room (all scenes share one stretch of RAM and one room, each counted once). It describes the
demo that `src/main.c` runs: code no demo in use calls is left out of the program.

- It saves the result as [memory-report.txt](memory-report.txt), which is kept in git, and prints what changed
  since the last commit: memory can't creep up unnoticed, and each commit's diff shows its cost.
- **Any function of ours that landed in flash fails the build** (a forgotten `__not_in_flash_func`). RAM
  addresses start 0x20, flash addresses start 0x10.
- Text strings can't be shared out between owners: the linker merges everyone's into one pile.

## On GitHub

Every push runs the same one command on GitHub's own Linux machine (`.github/workflows/tests.yml`): it fetches
the Pico SDK (2.3.0), builds the Pico program, and runs everything but the board test. Its compilers are
Ubuntu's gcc, not this PC's, so its memory numbers differ a little from memory-report.txt; only this PC's are
kept. When a picture test fails there, the new pictures can be downloaded from the run's page.

**Dependabot** watches the actions that run uses. Its updates are merged when their tests pass, without asking;
Russell hears only when one fails.
