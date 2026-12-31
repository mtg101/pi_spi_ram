"""Board test: puts the program on the real Pico and checks what it says.

Only run when asked, with the board plugged in: the debug probe on its own USB cable, its
D socket on the Pico's debug pins and its U socket on GP0/GP1 (pico2w.md has the wiring).

    python tools/board_test.py              # flash build/pi_spi_ram.elf, then listen and check
    python tools/board_test.py --no-flash   # only listen (the program is already on the board)

It flashes through the probe with openocd, then reads the probe's serial port for a few
seconds and checks the lines the program prints. Needs pyserial (pip install pyserial).
"""

import argparse
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

import serial
from serial.tools import list_ports

ROOT = Path(__file__).resolve().parent.parent
ELF = ROOT / "build" / "pi_spi_ram.elf"

# USB identities: the Raspberry Pi Debug Probe, and the Pico's own USB serial port.
# The program prints the same lines to both.
PROBE_VID, PROBE_PID = 0x2E8A, 0x000C
PICO_VID, PICO_PID = 0x2E8A, 0x0009

# What the program prints every half second (src/main.c).
LINE = re.compile(r"pi_spi_ram hello (\d+): system clock (\d+) Hz, LED (on|off), red 0x([0-9A-F]{4})")


def find_openocd():
    """openocd and its scripts folder: on the PATH, or where the Pico extension installs it."""
    found = shutil.which("openocd")
    if found:
        return Path(found), None
    for folder in sorted((Path.home() / ".pico-sdk" / "openocd").glob("*"), reverse=True):
        for exe in (folder / "openocd.exe", folder / "openocd"):
            if exe.exists():
                return exe, folder / "scripts"
    return None, None


def flash():
    openocd, scripts = find_openocd()
    if openocd is None:
        print("board test: openocd not found")
        return False
    if not ELF.exists():
        print(f"board test: {ELF} not built yet")
        return False
    command = [str(openocd)]
    if scripts:
        command += ["-s", str(scripts)]
    command += ["-f", "interface/cmsis-dap.cfg", "-f", "target/rp2350.cfg",
                "-c", f'adapter speed 5000; program "{ELF.as_posix()}" verify reset exit']
    result = subprocess.run(command, capture_output=True, text=True, timeout=120)
    if result.returncode != 0:
        print("board test: flashing failed. openocd said:")
        print(result.stderr.strip() or result.stdout.strip())
        return False
    print("  flashed and verified")
    return True


def find_ports():
    """The serial ports the program's lines arrive on: the probe's first, then the Pico's own."""
    ports = list(list_ports.comports())
    found = [port.device for port in ports if (port.vid, port.pid) == (PROBE_VID, PROBE_PID)]
    found += [port.device for port in ports if (port.vid, port.pid) == (PICO_VID, PICO_PID)]
    return found


def open_port(port_names, tries=10):
    """Opens the first port that will open. Only one program can have a serial port open at a
    time, so a port a serial monitor is using is skipped. The Pico's own port also vanishes
    for a second or two when the Pico restarts, hence the tries."""
    said = set()
    for _ in range(tries):
        for name in port_names or find_ports():
            try:
                return serial.Serial(name, 115200, timeout=0.2)
            except serial.SerialException:
                if name not in said:
                    said.add(name)
                    print(f"  {name} won't open (is a serial monitor using it?)")
        time.sleep(0.5)
    return None


def listen(port, seconds):
    """Every whole line that arrives on the open port in the time given."""
    lines = []
    with port:
        end = time.monotonic() + seconds
        pending = b""
        while time.monotonic() < end:
            pending += port.read(256)
            while b"\n" in pending:
                line, pending = pending.split(b"\n", 1)
                lines.append(line.decode("ascii", errors="replace").strip())
    return lines


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--no-flash", action="store_true", help="don't flash, only listen")
    parser.add_argument("--port", help="the probe's serial port (found by itself if left out)")
    parser.add_argument("--seconds", type=float, default=4.0, help="how long to listen")
    args = parser.parse_args()

    if not args.no_flash and not flash():
        return 1

    port = open_port([args.port] if args.port else None)
    if port is None:
        print("board test: no serial port to listen on. Is the probe's USB cable in, and is a serial")
        print("            monitor holding its port? Close the monitor (or stop its monitoring) and try again.")
        return 1
    port_name = port.port

    lines = listen(port, args.seconds)
    hellos = [LINE.search(line) for line in lines]
    hellos = [match for match in hellos if match]
    print(f"  {port_name}: {len(lines)} lines in {args.seconds:g} s, {len(hellos)} of them hello lines")
    if lines:
        print(f"  last line: {lines[-1]}")

    problems = []
    # One line every half second: allow for the first second being lost to the restart.
    wanted = int(args.seconds * 2) - 3
    if len(hellos) < wanted:
        problems.append(f"only {len(hellos)} hello lines, expected at least {wanted}")
    counts = [int(match.group(1)) for match in hellos]
    if any(b != a + 1 for a, b in zip(counts, counts[1:])):
        problems.append(f"the count doesn't go up one at a time: {counts}")
    if any(match.group(2) != "150000000" for match in hellos):
        problems.append("the system clock isn't 150,000,000 Hz")
    if any(match.group(4) != "F800" for match in hellos):
        problems.append("draw_colour(255, 0, 0) on the Pico isn't 0xF800")
    if len({match.group(3) for match in hellos}) < 2 and len(hellos) >= 2:
        problems.append("the LED never changes between on and off")

    for problem in problems:
        print(f"  WRONG: {problem}")
    if problems:
        return 1
    print("board test: the program runs and says the right things")
    return 0


if __name__ == "__main__":
    sys.exit(main())
