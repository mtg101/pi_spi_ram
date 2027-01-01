"""Memory report: where every byte of the Pico's RAM and flash goes.

Reads the linker's map file (build/pi_spi_ram.elf.map), which lists every piece of the
program, where it was put and which source file it came from, and adds it up by owner:
ours, the Pico SDK, the wireless chip's driver and firmware, the C library.

    python tools/mem_report.py            # print a wide report, save the tall one as memory-report.txt
    python tools/mem_report.py --tall     # print the tall report instead
    python tools/mem_report.py --check    # also fail if any function of ours is in flash

memory-report.txt is kept in git, so a change in memory use shows up in the diff, and the
report prints what changed since the last commit.
"""

import argparse
import re
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPORT = ROOT / "memory-report.txt"

# The Pico 2 W's memory, from the linker's "Memory Configuration" (checked when read).
FLASH = (0x10000000, 0x00400000)
RAM = (0x20000000, 0x00080000)
SCRATCH_X = (0x20080000, 0x1000)
SCRATCH_Y = (0x20081000, 0x1000)

# Our own things in RAM at least this big are listed by name (the picture buffer, tables).
NAME_OURS_FROM = 1024

STUBS = "RAM-to-flash stepping stones"

# The megademo's scenes all run from the same stretch of RAM, one at a time (src/scenes.h).
# The map lists every scene at those same addresses, so they are counted once, as the stretch.
STRETCH = "the scenes' shared stretch (code and variables)"
ROOM = "the scenes' shared room (pictures)"

OURS, SDK, USB, WIRELESS, FIRMWARE, CLIB, PADDING = (
    "ours",
    "Pico SDK",
    "USB serial (in the SDK)",
    "wireless chip's driver",
    "wireless chip's firmware",
    "C library",
    "padding between pieces",
)


def owner_of(section, path):
    """Who a piece belongs to, from its section name and the file it came from."""
    p = path.replace("\\", "/").lower()
    if "w43439" in section or "wifi_nvram" in section:
        return FIRMWARE
    if p == "linker stubs":
        # RAM and flash are too far apart for an ordinary call, so the linker adds a
        # little stepping stone for each function called across the gap.
        return STUBS
    if "cyw43" in p:
        return WIRELESS
    if "tinyusb" in p or "stdio_usb" in p:
        return USB
    if "pico-sdk/sdk" in p or "/pico-sdk/" in p or p.startswith("pico-sdk/"):
        return SDK
    if "/lib/gcc/" in p or "arm-none-eabi/lib" in p or p.endswith(".a") or ".a(" in p:
        return CLIB
    return OURS


def kind_of(section, in_ram):
    """What sort of piece it is, from the section name the compiler gave it."""
    if section.startswith(".rodata.str"):
        return "text strings"
    if section.startswith((".text", ".time_critical", ".vectors", ".reset", ".boot", ".init", ".fini")):
        return "code"
    if section.startswith(".bss") or section == "COMMON":
        return "variables"
    if section.startswith(".data"):
        return "variables"
    if section.startswith(".rodata"):
        return "constants"
    return "variables" if in_ram else "other"


def within(addr, region):
    return region[0] <= addr < region[0] + region[1]


LINE_FULL = re.compile(r"^ (\S+)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)(?:\s+(\S.*))?$")
LINE_NAME = re.compile(r"^ (\S+)$")
LINE_REST = re.compile(r"^\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)(?:\s+(\S.*))?$")
SYMBOL = re.compile(r"^\s+0x([0-9a-f]+)\s+(?:PROVIDE \()?(\w+) = ")
SCENE = re.compile(r"^\.scene(room)?_(\w+)(?:\s+0x[0-9a-f]+\s+0x([0-9a-f]+))?")


def read_map(map_path):
    """Returns (pieces, symbols, scenes): pieces are (section, address, size, source file);
    scenes are (name, size)."""
    lines = map_path.read_text(encoding="utf-8", errors="replace").splitlines()
    start = next(i for i, l in enumerate(lines) if l.startswith("Linker script and memory map"))
    pieces, symbols, scenes, pending = [], {}, [], None
    for line in lines[start:]:
        if "(size before relaxing)" in line:
            continue
        m = SCENE.match(line)
        if m and m.group(2) != "space":
            # A long name is on a line by itself, with its address and size on the next.
            size = m.group(3) or lines[lines.index(line) + 1].split()[1]
            scenes.append((m.group(2) + (": room" if m.group(1) else ": code and variables"), int(size, 16)))
        m = SYMBOL.match(line)
        if m:
            symbols[m.group(2)] = int(m.group(1), 16)
        m = LINE_FULL.match(line)
        if m:
            pieces.append((m.group(1), int(m.group(2), 16), int(m.group(3), 16), m.group(4) or ""))
            pending = None
            continue
        m = LINE_NAME.match(line)
        if m:
            pending = m.group(1)
            continue
        m = LINE_REST.match(line)
        if m and pending:
            pieces.append((pending, int(m.group(1), 16), int(m.group(2), 16), m.group(3) or ""))
        pending = None
    return pieces, symbols, scenes


def build_report(map_path):
    pieces, symbols, scenes = read_map(map_path)
    stretch = (symbols.get("__scenes_start", 0), symbols.get("__scenes_end", 0))
    rooms = (symbols.get("__rooms_start", 0), symbols.get("__rooms_end", 0))
    flash = defaultdict(int)  # (owner, kind) -> bytes
    ram = defaultdict(int)
    named = []  # our big things in RAM: (name, bytes)
    ours_in_flash = []  # functions of ours that landed in flash: (name, bytes)

    for section, addr, size, path in pieces:
        if size == 0:
            continue
        in_ram = within(addr, RAM) or within(addr, SCRATCH_X) or within(addr, SCRATCH_Y)
        in_flash = within(addr, FLASH)
        if not (in_ram or in_flash):
            continue  # debug information and the like: not on the Pico at all
        if stretch[0] <= addr < stretch[1] or rooms[0] <= addr < rooms[1]:
            continue  # inside a scene: the stretch and the room are each counted once, below
        if section == "*fill*":
            (ram if in_ram else flash)[(PADDING, "")] += size
            continue
        if section.startswith(".stack"):
            continue  # the stacks are reported from the linker's own symbols, below
        if section == ".heap":
            continue  # a placeholder: the real free space is worked out below
        owner = owner_of(section, path)
        kind = kind_of(section, in_ram)
        if kind == "text strings":
            # The linker merges identical strings from every file into one pile, so they
            # can't be shared out between owners.
            owner = "everyone's"
        (ram if in_ram else flash)[(owner, kind)] += size
        if owner == OURS and in_ram and size >= NAME_OURS_FROM:
            named.append((section.split(".", 2)[-1], size))
        if owner == OURS and in_flash and kind == "code":
            ours_in_flash.append((section.split(".", 2)[-1], size))

    if stretch[1] > stretch[0]:
        ram[(OURS, STRETCH)] += stretch[1] - stretch[0]
    if rooms[1] > rooms[0]:
        ram[(OURS, ROOM)] += rooms[1] - rooms[0]
    ram_end = RAM[0] + RAM[1]
    used_end = symbols.get("__end__", symbols.get("end", RAM[0]))
    stack0 = symbols.get("__StackTop", 0) - symbols.get("__StackBottom", 0)
    stack1 = symbols.get("__StackOneTop", 0) - symbols.get("__StackOneBottom", 0)
    flash_end = symbols.get("__flash_binary_end", FLASH[0])
    # The linker script also lines things up on round addresses, leaving small gaps
    # that it doesn't list: whatever the pieces don't account for.
    gaps = (used_end - RAM[0]) - sum(n for (o, k), n in ram.items())
    if gaps > 0:
        ram[(PADDING, "")] += gaps

    return {
        "flash": flash,
        "ram": ram,
        "named": sorted(named, key=lambda x: -x[1]),
        "scenes": scenes,
        "ours_in_flash": ours_in_flash,
        "ram_used": used_end - RAM[0],
        "ram_free": ram_end - used_end,
        "stack0": stack0,
        "stack1": stack1,
        "flash_used": flash_end - FLASH[0],
    }


def kib(n):
    return f"{n / 1024:.1f} KiB"


def both(n):
    """A size written both ways: bytes and KiB (1 KiB = 1,024 bytes)."""
    return f"{n:,} bytes ({kib(n)})"


def row(label, n, indent=2):
    label = " " * indent + label
    return f"{label:<52}{n:>9,} bytes  {kib(n):>11}"


def order(table):
    owners = [OURS, "everyone's", SDK, USB, WIRELESS, FIRMWARE, CLIB, STUBS, PADDING]
    return sorted(table.items(), key=lambda kv: (owners.index(kv[0][0]) if kv[0][0] in owners else 99, kv[0][1]))


def render(r):
    out = [
        "pi_spi_ram: where the memory goes",
        "Made by tools/mem_report.py from the build's map file. Don't edit by hand.",
        "Every size is given in bytes and in KiB (1 KiB = 1,024 bytes).",
        "",
    ]

    out.append(f"RAM: the main block is {both(RAM[1])}")
    for (owner, kind), n in order(r["ram"]):
        out.append(row(f"RAM, {owner}: {kind}".rstrip(": "), n))
    out.append(row("RAM used", r["ram_used"], 0))
    out.append(row("RAM free", r["ram_free"], 0))
    out.append("")

    out.append(f"Our own big things in RAM ({both(NAME_OURS_FROM)} or more), counted in the lines above")
    if r["named"]:
        for name, n in r["named"]:
            out.append(row(f"big: {name}", n))
    else:
        out.append("  none yet (the picture buffer will show here)")
    out.append("")

    if r["scenes"]:
        out.append("Scenes: one at a time in RAM. Code and variables are copied from flash; a room is filled with zeros")
        for name, n in r["scenes"]:
            out.append(row(f"scene: {name}", n))
        out.append("")

    out.append(f"Stacks: outside the main block, in two side blocks of {both(SCRATCH_X[1])} each")
    out.append(row("stack, first core", r["stack0"]))
    out.append(row("stack, second core (0 until that core is used)", r["stack1"]))
    out.append("")

    out.append(f"Flash: the chip holds {both(FLASH[1])}")
    for (owner, kind), n in order(r["flash"]):
        out.append(row(f"flash, {owner}: {kind}".rstrip(": "), n))
    out.append(row("flash used (with the copy of what loads into RAM)", r["flash_used"], 0))
    out.append("")

    if r["ours_in_flash"]:
        out.append("WARNING: functions of ours running from flash, not RAM (missing __not_in_flash_func):")
        for name, n in r["ours_in_flash"]:
            out.append(row(f"in flash: {name}", n))
    else:
        out.append("All of our functions run from RAM.")
    return "\n".join(out) + "\n"


# --- The wide, coloured version for the terminal (the saved file stays plain and tall) ---

COLOURS = {
    OURS: "92",  # bright green
    "everyone's": "37",  # white
    SDK: "96",  # bright cyan
    USB: "94",  # bright blue
    WIRELESS: "95",  # bright magenta
    FIRMWARE: "35",  # magenta
    CLIB: "93",  # bright yellow
    STUBS: "90",  # grey
    PADDING: "90",
}
COLUMNS = [
    ("RAM: code", "ram", ("code", STRETCH)),
    ("RAM: variables", "ram", ("variables", "", ROOM)),
    ("flash: code", "flash", ("code",)),
    ("flash: constants, strings, other", "flash", ("constants", "text strings", "other", "")),
]


def paint(text, code, colour):
    return f"\033[{code}m{text}\033[0m" if colour else text


def cell(n):
    return f"{n:>9,} bytes {n / 1024:>7.1f} KiB" if n else f"{'-':>27}"


def bar(parts, total, width, colour):
    """A strip showing how a block of memory is shared out; parts are (owner, bytes)."""
    if not colour:
        used = sum(n for _, n in parts)
        filled = round(width * used / total)
        return "[" + "#" * filled + "." * (width - filled) + "]"
    strip, drawn = "", 0
    for owner, n in parts:
        # Anything that exists gets at least one block, so small things stay visible.
        blocks = max(1, round(width * n / total)) if n else 0
        blocks = min(blocks, width - drawn)
        strip += paint("#" * blocks, COLOURS.get(owner, "37"), True)
        drawn += blocks
    return strip + paint("." * (width - drawn), "90", True)


def render_wide(r, change_lines, colour):
    owners = [OURS, "everyone's", SDK, USB, WIRELESS, FIRMWARE, CLIB, STUBS, PADDING]
    name_w, cell_w = 32, 27
    head = f"{'':<{name_w}}" + "".join(f"  {title:>{cell_w}}" for title, _, _ in COLUMNS)
    out = [paint("pi_spi_ram: where the memory goes", "1", colour), paint(head, "1", colour)]
    totals = [0] * len(COLUMNS)
    per_owner = {"ram": defaultdict(int), "flash": defaultdict(int)}
    for owner in owners:
        cells = []
        for i, (_, where, kinds) in enumerate(COLUMNS):
            n = sum(v for (o, k), v in r[where].items() if o == owner and k in kinds)
            cells.append(n)
            totals[i] += n
            per_owner[where][owner] += n
        if any(cells):
            line = f"{owner:<{name_w}}" + "".join(f"  {cell(n)}" for n in cells)
            out.append(paint(line, COLOURS[owner], colour))
    out.append(paint(f"{'total':<{name_w}}" + "".join(f"  {cell(n)}" for n in totals), "1", colour))
    out.append("")

    width = 60
    ram_parts = [(o, per_owner["ram"][o]) for o in owners]
    flash_parts = [(o, per_owner["flash"][o]) for o in owners]
    out.append(
        f"RAM   {bar(ram_parts, RAM[1], width, colour)}  used {both(r['ram_used'])}, "
        f"free {both(r['ram_free'])}, of {both(RAM[1])}"
    )
    out.append(
        f"flash {bar(flash_parts, FLASH[1], width, colour)}  used {both(r['flash_used'])} "
        f"with the copy of what loads into RAM, of {both(FLASH[1])}"
    )
    big = ", ".join(f"{name} {both(n)}" for name, n in r["named"]) or "none yet (the picture buffer will show here)"
    if r["scenes"]:
        out.append("Scenes (one at a time in RAM): "
                   + ", ".join(f"{name} {both(n)}" for name, n in r["scenes"]))
    out.append(
        f"Stacks (in side blocks, outside the main RAM block): first core {both(r['stack0'])}, "
        f"second core {both(r['stack1'])}.   Our big things in RAM: {big}"
    )
    if r["ours_in_flash"]:
        names = ", ".join(f"{name} {both(n)}" for name, n in r["ours_in_flash"])
        out.append(paint(f"WARNING: functions of ours in flash, not RAM (missing __not_in_flash_func): {names}", "1;91", colour))
    else:
        out.append(paint("All of our functions run from RAM.", "92", colour))
    out.append("")
    out.extend(paint_changes(change_lines, colour))
    return "\n".join(out)


CHANGE = re.compile(r"^  (.+): ([\d,]+ bytes .+?) -> (.+), (change [+-].+)$")


def paint_changes(change_lines, colour):
    """The changes since the last commit, lined up. Each row's name is in its owner's colour (the
    table's colours); the change is red when memory use grew and green when it shrank."""
    rows = [CHANGE.match(line) for line in change_lines]
    name_w = max((len(m.group(1)) for m in rows if m), default=0)
    num_w = max((len(g) for m in rows if m for g in m.group(2, 3)), default=0)
    out = []
    for line, m in zip(change_lines, rows):
        if not m:
            out.append(paint(line, "1", colour))        # the heading, or "no change"
            continue
        label, before, after, change = m.groups()
        owner = label.split(", ", 1)[-1].split(":")[0]
        grew = "change +" in change
        if label.endswith("free"):                      # less free memory is the same news as more used
            grew = not grew
        out.append("  " + paint(f"{label:<{name_w}}", COLOURS.get(owner, "1"), colour)
                   + f"  {before:>{num_w}}  ->  {after:>{num_w}}  "
                   + paint(change, "1;91" if grew else "1;92", colour))
    return out


ROW = re.compile(r"^\s*(.+?)\s+([\d,]+) bytes")


def numbers(text):
    return {m.group(1): int(m.group(2).replace(",", "")) for m in map(ROW.match, text.splitlines()) if m}


def committed_report():
    try:
        got = subprocess.run(
            ["git", "show", "HEAD:memory-report.txt"], cwd=ROOT, capture_output=True, text=True, check=False
        )
        return got.stdout if got.returncode == 0 else ""
    except OSError:
        return ""


def changes(new_text):
    old = numbers(committed_report())
    if not old:
        return ["(No committed memory-report.txt to compare with yet.)"]
    new = numbers(new_text)
    lines = []
    for label in sorted(set(old) | set(new)):
        a, b = old.get(label, 0), new.get(label, 0)
        if a != b:
            lines.append(f"  {label}: {both(a)} -> {both(b)}, change {b - a:+,} bytes ({(b - a) / 1024:+.1f} KiB)")
    return ["Changed since the last commit:"] + lines if lines else ["No change in memory use since the last commit."]


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--map", type=Path, default=ROOT / "build" / "pi_spi_ram.elf.map")
    parser.add_argument("--check", action="store_true", help="fail if any function of ours is in flash")
    parser.add_argument("--tall", action="store_true", help="print the tall plain report (as saved), not the wide one")
    parser.add_argument("--colour", choices=["auto", "always", "never"], default="auto")
    args = parser.parse_args()

    if not args.map.exists():
        print(f"No map file at {args.map}: build the project first.")
        return 2
    report = build_report(args.map)
    text = render(report)
    REPORT.write_text(text, encoding="utf-8", newline="\n")
    if args.tall:
        print(text)
        print("\n".join(changes(text)))
    else:
        colour = args.colour == "always" or (args.colour == "auto" and sys.stdout.isatty())
        print(render_wide(report, changes(text), colour))
    if args.check and report["ours_in_flash"]:
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
