"""The one command: every test there is, in order, with a summary at the end.

    python tools/run_tests.py            # everything that needs no board
    python tools/run_tests.py --board    # then the board test too (only when the board's plugged in)

What it runs:

    1. Pico build      the real program, built for the Pico with warnings as errors
    2. in RAM          the memory report: fails if a function of ours landed in flash
    3. PC build        the hardware-free files and their tests, built with the PC's compiler
    4. unit tests      tests/test_draw.c, test_mod.c, test_button.c, test_voice.c, test_pitch.c, test_player.c, test_bits.c, test_silhouette.c, test_tunes.c, test_packed.c, test_cues.c, test_sprites.c, test_scroller.c, test_plasma.c and test_stars.c (Unity)
    5. picture tests   frames drawn on the PC, compared with tests/expected/
    6. cppcheck        looks for likely mistakes without running anything
    7. comments        every function and variable has its comment, and no vague names (tools/comment_check.py)
    8. board test      only with --board: flash the Pico and check what it prints

Nothing here opens a window. The tools are found on the PATH, or where the Raspberry Pi
Pico extension for VS Code installs them (~/.pico-sdk). tests.md says more.
"""

import argparse
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build"
BUILD_TESTS = ROOT / "build-tests"
PICO_HOME = Path.home() / ".pico-sdk"

COLOUR = sys.stdout.isatty() or os.environ.get("GITHUB_ACTIONS") == "true"
GREEN, RED, YELLOW, BOLD, PLAIN = (
    ("\033[32m", "\033[31m", "\033[33m", "\033[1m", "\033[0m") if COLOUR else ("", "", "", "", "")
)


def newest(folder, *inside):
    """The newest version's folder under ~/.pico-sdk/<folder>, with 'inside' added, if it's there."""
    for version in sorted((PICO_HOME / folder).glob("*"), reverse=True):
        candidate = version.joinpath(*inside)
        if candidate.is_dir():
            return candidate
    return None


def environment():
    """The environment for the tools: the Pico extension's folders added where the PATH lacks them."""
    env = dict(os.environ)
    extra = []
    if not shutil.which("cmake"):
        extra.append(newest("cmake", "bin"))
    if not shutil.which("ninja"):
        extra.append(newest("ninja"))
    if not shutil.which("arm-none-eabi-gcc"):
        # Not the RISC-V toolchain that sits beside it.
        for version in sorted((PICO_HOME / "toolchain").glob("*"), reverse=True):
            if (version / "bin" / "arm-none-eabi-gcc.exe").exists() or (version / "bin" / "arm-none-eabi-gcc").exists():
                extra.append(version / "bin")
                break
    if not shutil.which("cppcheck"):
        local = Path(os.environ.get("LOCALAPPDATA", "")) / "Programs" / "cppcheck" / "PFiles" / "Cppcheck"
        for folder in (local, Path("C:/Program Files/Cppcheck")):
            if (folder / "cppcheck.exe").exists():
                extra.append(folder)
                break
    env["PATH"] = os.pathsep.join([str(folder) for folder in extra if folder] + [env.get("PATH", "")])
    if "PICO_SDK_PATH" not in env:
        sdk = newest("sdk")
        if sdk:
            env["PICO_SDK_PATH"] = str(sdk)
    return env


ENV = environment()


def run(*command):
    """Runs one tool, showing what it prints. True if it worked."""
    program = shutil.which(command[0], path=ENV["PATH"])
    if program is None:
        print(f"{RED}not found: {command[0]}{PLAIN}")
        return False
    print(f"> {' '.join(str(part) for part in command)}", flush=True)
    result = subprocess.run([program, *map(str, command[1:])], cwd=ROOT, env=ENV)
    return result.returncode == 0


def pico_build():
    if not (BUILD / "build.ninja").exists():
        if not run("cmake", "-S", ".", "-B", "build", "-G", "Ninja"):
            return False
    return run("ninja", "-C", "build")


def in_ram():
    # The build runs this too, but only when something was rebuilt: here it always runs.
    return run(sys.executable, "tools/mem_report.py", "--check", "--colour", "always" if COLOUR else "never")


def pc_build():
    if not (BUILD_TESTS / "CMakeCache.txt").exists():
        if not run("cmake", "-S", "tests", "-B", "build-tests"):
            return False
    return run("cmake", "--build", "build-tests", "--config", "Debug")


def program(name):
    folder = BUILD_TESTS / "bin"
    return folder / (name + ".exe") if (folder / (name + ".exe")).exists() else folder / name


def unit_tests():
    # Every test program runs, even after one fails, so all the failures show at once.
    results = [run(program(name)) for name in ("test_draw", "test_mod", "test_button", "test_voice", "test_pitch", "test_player", "test_bits", "test_silhouette", "test_tunes", "test_packed", "test_cues", "test_sprites", "test_scroller", "test_plasma", "test_stars")]
    return all(results)


def picture_tests():
    frames = BUILD_TESTS / "frames"
    if frames.exists():
        shutil.rmtree(frames)
    frames.mkdir(parents=True)
    if not run(program("frames"), frames):
        return False
    return run(sys.executable, "tools/picture_check.py", "--frames", frames)


def cppcheck():
    return run(
        "cppcheck",
        "--error-exitcode=1",
        "--enable=warning,style,performance,portability",
        "--inline-suppr",
        "--std=c11",
        "--quiet",
        # Checked as the PC sees it: the Pico's own headers aren't there to read.
        "-DPICO_ON_DEVICE=0",
        "--suppress=missingInclude",
        "--suppress=missingIncludeSystem",
        # Unity is someone else's code.
        "--suppress=*:tests/unity/*",
        "-I", "src",
        "-I", "tests/unity",
        "src",
        "tests/test_draw.c", "tests/test_mod.c", "tests/test_button.c", "tests/test_voice.c", "tests/test_player.c", "tests/test_pitch.c", "tests/test_bits.c", "tests/test_silhouette.c", "tests/test_tunes.c", "tests/test_packed.c", "tests/test_cues.c", "tests/test_sprites.c", "tests/test_scroller.c", "tests/test_plasma.c", "tests/test_stars.c", "tests/mod_show.c", "tests/mod_sample.c", "tests/mod_play.c",
        "tests/frames.c",
    )


def comments():
    return run(sys.executable, "tools/comment_check.py")


def board_test():
    return run(sys.executable, "tools/board_test.py")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--board", action="store_true",
                        help="also flash the Pico and check what it prints (the board must be plugged in)")
    args = parser.parse_args()

    steps = [
        ("Pico build", pico_build, None),
        ("in RAM", in_ram, "Pico build"),
        ("PC build", pc_build, None),
        ("unit tests", unit_tests, "PC build"),
        ("picture tests", picture_tests, "PC build"),
        ("cppcheck", cppcheck, None),
        ("comments", comments, None),
    ]
    if args.board:
        steps.append(("board test", board_test, "Pico build"))

    results = {}
    for name, step, needs in steps:
        print(f"\n{BOLD}== {name} =={PLAIN}", flush=True)
        if needs and results[needs][0] != "pass":
            print(f"skipped: needs '{needs}', which didn't pass")
            results[name] = ("skipped", 0.0)
            continue
        start = time.monotonic()
        results[name] = ("pass" if step() else "FAIL", time.monotonic() - start)

    print(f"\n{BOLD}== summary =={PLAIN}")
    for name, (result, seconds) in results.items():
        colour = {"pass": GREEN, "FAIL": RED, "skipped": YELLOW}[result]
        print(f"  {colour}{result:<8}{PLAIN} {name:<14} {seconds:5.1f} s")
    if not args.board:
        print(f"  {YELLOW}{'not run':<8}{PLAIN} board test     (only with --board)")
    passed = sum(1 for result, _ in results.values() if result == "pass")
    all_passed = passed == len(results)
    print(f"{GREEN if all_passed else RED}{passed} of {len(results)} passed{PLAIN}")
    return 0 if all_passed else 1


if __name__ == "__main__":
    sys.exit(main())
