# pi_spi_ram: Claude Code

Claude Code loads this file at the start of every session. What's here: [README.md](README.md). The idea, hardware,
wiring and sums: [IDEA.md](IDEA.md). The screens, pin by pin: [screens.md](screens.md). The wiring on a breadboard: [wiring.md](wiring.md) (its pictures are drawn by `tools/draw_wiring.py`: when the wiring changes, change its list and redraw). The sound boards to try: [sound.md](sound.md). The Pico 2 W itself (pins, the debug probe's wiring, official documents, what's tested): [pico2w.md](pico2w.md). What goes into the program at build time: `pictures/`, `sprites/` and `tunes/` (each has a README). How the code works, and the rules it keeps to (names, words, conventions): [code.md](code.md). What's left to do, and the list of effects to make: [PLAN.md](PLAN.md). Progress: the devlog,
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
- **code.md is the map of the code:** when a part, a scene or a convention changes, it changes too.
- **Names and comments are for a reader new to the code** (Russell, 1 Jan 2027, after misreading `whole_screen`
  as "blank the screen"): a function's name says what it does (one that only sets something up says so:
  `begin_...`, `set_...`), its comment says what it sends or changes and what must be true before calling, and
  a scene file's top comment says what it shows, its room, what it sends each frame, its setups, pokes and sums.
  The full rules are in code.md ("The rules the code keeps to") and `tools/comment_check.py` checks the part a
  program can (it runs in `tools/run_tests.py`). **When Russell misreads a name, add the word to the checker's
  list of vague names** and rename what it then catches. Passing the checker is the least, not the aim.
- **Before committing:** the docs are up to date (plan, devlog, README, IDEA, code.md).

## Tests

How testing works, and how to run it: [tests.md](tests.md). The rules:

- **A changed or new expected picture is Claude's to accept** (Russell, 1 Jan 2027: "i'll leave it up to you"): look at
  old and new first, accept only a change that was meant, and say in the message which pictures were accepted and why.
- **Board tests run only when Russell asks,** having said the board is wired and plugged in.
- **Run `python tools/run_tests.py` before saying anything's done** (everything but the board test; no window).
- Code lives in `src/`: hardware-free files (built on the PC too, and tested there) apart from hardware files.
  A new hardware-free function gets unit tests; something new to draw gets a picture test.

## Git and GitHub

- **Dependabot's pull requests:** when one's tests pass, squash-merge it and
  delete its branch (`gh pr merge <n> --squash --delete-branch`), `git pull --ff-only`, check `main` still passes.
  No need to tell Russell about updates that pass; if one fails, don't merge and tell him what failed.

- Solo project: commits go straight on `main`. Commit and push only when Russell says to, or after asking and
  getting a yes.
- Only ever add to the history: no force push, amend, rebase or reset.
- Nothing machine-specific or personal in what's committed. `build/` is never committed.
- **Licences:** code is MIT ([LICENSE](LICENSE)), docs and our own pictures CC BY-SA 4.0
  ([LICENSE-ASSETS.md](LICENSE-ASSETS.md)); the copyright name is "Kuro (https://github.com/mtg101)", not
  Russell's full name. When someone else's code or files come into the repo (Unity, a font), add them to the
  table in LICENSE-ASSETS.md in the same commit, and keep their own licence file with them.

## On the PC

- **The language is C with the Pico SDK** (chosen 31 Dec 2026: the project is for learning the Pico and hardware).
  Plain C, not C++. Comments explain the hardware in plain words: the code is part of the learning.
- **Our code runs from RAM:** every function of ours is declared with `__not_in_flash_func(name)`. The SDK and
  the wireless driver (kept for the onboard LED) stay in flash. The build fails if one of ours lands in flash.
  A megademo scene's functions are declared `SCENE_CODE(scene, name)` instead (`src/scenes.h`): kept in flash
  and copied into a shared stretch of RAM while that scene plays. The build fails if one scene calls another.
  A new scene goes in: `link/section_extra_post_data.incl`, the list in `src/cues.h`, `src/scenes.c` (two lines) and
  `src/scenes.h`, a cue in `src/cues.c`, the seconds in `src/demo_scenes.c`, and `CMakeLists.txt`.
- **Memory is watched:** every build runs `tools/mem_report.py`, which rewrites `memory-report.txt` (kept in
  git) and prints what changed since the last commit. When RAM or flash use changes, say by how much and why in
  the message, and commit the new report with the change that caused it.
- **A question is open until Russell says it's decided.** "What about X?" is him thinking aloud: answer it, keep
  the question in the plan, and don't rewrite the docs as if X were chosen.
- The Pico SDK (2.3.0) and its tools (compiler, cmake, ninja, openocd, picotool) are in `%USERPROFILE%\.pico-sdk`,
  installed by the Raspberry Pi Pico extension. To build without VS Code: put the toolchain, cmake and ninja
  folders from there on the PATH, set `PICO_SDK_PATH`, then `cmake -S . -B build -G Ninja` and `ninja -C build`.
  Build before saying a code change is done. Both builds need Python with Pillow.
- **GitHub's cppcheck is older than this PC's** and has failed a push that passed here (1 Jan 2027: it wanted a
  list given a starting value). Give a local list or struct a starting value where it is declared.
- **Never flash the board or wire anything yourself:** Russell does both. Say what to do and wait.
- `.vscode/` is committed (the extension needs it); keep the user's folder out of it (`${userHome}`).
- `reference/` holds pictures saved from the shop listings: on this PC only, never committed (they aren't ours).
  What they say is written up in screens.md.
- Sister projects in the folder beside this one: `pi2c_screen` (I2C OLED) and `mypi_blink`, both C with the Pico SDK.
