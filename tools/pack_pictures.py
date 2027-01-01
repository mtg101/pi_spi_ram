"""Packs the still pictures for flash: 256 colours from a table, squeezed the LZ4 way.

Each PNG in pictures/ must already use a table of at most 256 colours (one number for every
dot). For each, this writes into a C file:

  - the table: 256 colours, 16 bits each, as the screen wants them (draw_colour's form);
  - the picture's numbers, one byte a dot, packed.

The packing is the "LZ4 block" form. The packed bytes are a string of pieces, and each piece
says: "here are so many new bytes; then copy so many bytes from so far back in what you have
already unpacked". A picture is full of things seen before (a flat sky, a repeating pattern),
so most of it turns into short "copy from back there" notes. Unpacking is then nearly all
copying, which is why it is fast on the Pico (src/packed.c does it).

The C file goes in the build folder: made again at every build, never committed.

    python tools/pack_pictures.py build/packed_data.c pictures/1_one.png --sprites sprites/1_one.png

Files after --sprites are sprite sheets (src/sprites.h): packed the same way, but into a table
of their own. A sheet is one frame tall and a whole number of frames wide.

Needs Pillow (pip install pillow).
"""

import sys
from pathlib import Path

from PIL import Image

# How many earlier places with the same four bytes are tried, to find the longest copy.
TRIES = 32
# A copy is never shorter than this: a shorter one would cost more to describe than it saves.
SHORTEST = 4


def length(count):
    """The extra bytes that carry a length too big for its 4 bits (15 means "and more")."""
    out = bytearray()
    if count >= 15:
        count -= 15
        while count >= 255:
            out.append(255)
            count -= 255
        out.append(count)
    return out


def piece(new_bytes, back, copy):
    """One piece: the new bytes, then (unless it is the last piece) the copy."""
    first = min(len(new_bytes), 15) << 4
    if copy:
        first |= min(copy - SHORTEST, 15)
    out = bytearray([first]) + length(len(new_bytes)) + new_bytes
    if copy:
        out += bytes([back & 0xFF, back >> 8]) + length(copy - SHORTEST)
    return out


def same(data, a, b, end):
    """How many bytes from place a are the same as those from place b (b stops at end)."""
    n = 0
    while b + n + 64 <= end and data[a + n:a + n + 64] == data[b + n:b + n + 64]:
        n += 64
    while b + n < end and data[a + n] == data[b + n]:
        n += 1
    return n


def pack(data):
    """Packs bytes as one LZ4 block."""
    data = bytes(data)
    out = bytearray()
    seen = {}                   # four bytes -> every place they have started, oldest first
    # The form's own rules: the last copy starts at least 12 bytes from the end, and the last
    # 5 bytes are always sent as new bytes.
    last_start, copy_end = len(data) - 12, len(data) - 5
    done = at = 0               # done: everything before here is already in "out"
    while at < last_start:
        key = data[at:at + 4]
        best, best_back = 0, 0
        places = seen.setdefault(key, [])
        for place in reversed(places[-TRIES:]):
            if at - place > 65535:
                break           # a copy can reach back only as far as two bytes can say
            n = same(data, place, at, copy_end)
            if n > best:
                best, best_back = n, at - place
        places.append(at)
        if best < SHORTEST:
            at += 1
            continue
        out += piece(data[done:at], best_back, best)
        for inside in range(at + 1, min(at + best, last_start)):
            seen.setdefault(data[inside:inside + 4], []).append(inside)
        at += best
        done = at
    out += piece(data[done:], 0, 0)
    return bytes(out)


def unpack(packed):
    """The same unpacking as src/packed.c, to check every picture before it goes in."""
    out = bytearray()
    at = 0
    while at < len(packed):
        first = packed[at]
        at += 1
        count = first >> 4
        if count == 15:
            while True:
                count += packed[at]
                at += 1
                if packed[at - 1] != 255:
                    break
        out += packed[at:at + count]
        at += count
        if at == len(packed):
            break
        back = packed[at] | packed[at + 1] << 8
        at += 2
        count = first & 15
        if count == 15:
            while True:
                count += packed[at]
                at += 1
                if packed[at - 1] != 255:
                    break
        for _ in range(count + SHORTEST):
            out.append(out[-back])
    return bytes(out)


def table(values):
    return ["    " + ", ".join(str(v) for v in values[i:i + 24]) + "," for i in range(0, len(values), 24)]


def pack_table(out, paths, table_name, count_name, sprites):
    """Packs a list of files into one C table. Returns False if a file is no good."""
    rows = []
    for path in paths:
        number = len([line for line in out if line.startswith("static const uint16_t colours_")])
        image = Image.open(path)
        if image.mode != "P":
            print(f"pack_pictures: {path.name} has no table of colours: save it with at most 256 colours")
            return False
        if sprites and (image.width % image.height != 0):
            print(f"pack_pictures: {path.name} is not a whole number of square frames side by side")
            return False
        numbers = image.tobytes()
        rgb = list(image.getpalette()) + [0] * 768
        colours = [((rgb[3 * i] >> 3) << 11) | ((rgb[3 * i + 1] >> 2) << 5) | (rgb[3 * i + 2] >> 3) for i in range(256)]
        packed = pack(numbers)
        if unpack(packed) != numbers:
            print(f"pack_pictures: {path.name} did not unpack to what was packed: a fault in this tool")
            return False
        name = path.stem.lstrip("0123456789_")      # "1_nullwave" is called "nullwave"
        out.append(f"static const uint16_t colours_{number}[256] = {{")
        out += table(colours) + ["};"]
        out.append(f"static const uint8_t packed_{number}[{len(packed)}] = {{")
        out += table(packed) + ["};", ""]
        rows.append(f'    {{"{name}", {image.width}, {image.height}, colours_{number}, packed_{number}, sizeof packed_{number}}},')
        print(f"pack_pictures: {name}: {len(numbers):,} bytes packed to {len(packed):,} "
              f"({100 * len(packed) / len(numbers):.1f}%)")
    out.append(f"const int {count_name} = {len(paths)};")
    out.append(f"const packed_t {table_name}[{len(paths) or 1}] = {{")
    out += (rows or ['    {"", 0, 0, 0, 0, 0},']) + ["};", ""]
    return True


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    args = sys.argv[2:]
    split = args.index("--sprites") if "--sprites" in args else len(args)
    pictures = sorted(Path(arg) for arg in args[:split])
    sheets = sorted(Path(arg) for arg in args[split + 1:])
    out = ["// Made by tools/pack_pictures.py at every build. Don't edit by hand.", '#include "packed.h"', ""]
    if not pack_table(out, pictures, "packed_pictures", "packed_pictures_count", False):
        return 1
    if not pack_table(out, sheets, "packed_sprites", "packed_sprites_count", True):
        return 1
    Path(sys.argv[1]).write_text("\n".join(out), encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
