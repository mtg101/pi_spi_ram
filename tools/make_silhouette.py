"""Makes the silhouette scene's animation: a looping two-colour film, packed as changes only.

The film here is a stand-in made by sums: a few discs drifting round and merging, 320 dots
across and 480 down. What matters is the packing, which would suit any two-colour film.

Each frame is stored only as what differs from the frame before: a list of "runs", each
saying "on row y, from column x, this many dots become ink" (or paper). The scene sends
just those dots to the screen. Each run is one 32-bit number:

    bits 0-8    x, the first column
    bits 9-17   y, the row
    bits 18-26  how many dots (1 to 320)
    bit 27      1 for ink, 0 for paper

The runs of a frame are in order, top row first, so they can be sent chasing the glass's
painting down the screen.

Writes a C file (into the build folder: it is made again at every build, never committed):

    silhouette_runs[]     every run of every step, one after another
    silhouette_starts[]   where each step's runs begin: step 0 draws frame 0 on blank paper;
                          step n (1 to FRAMES) turns frame n-1 into frame n, and frame FRAMES
                          is frame 0 again, so the film loops. One more entry marks the end.

    python tools/make_silhouette.py build/silhouette_data.c
"""

import math
import sys

ACROSS, DOWN = 320, 480
FRAMES = 120

# The discs: radius, then how far each swings across and down, how many times it goes round
# in one loop of the film, and where in its swing it starts (as a part of a whole turn).
DISCS = [
    (58, 95, 150, 1, 1, 0.00, 0.25),
    (44, 110, 170, 1, 2, 0.30, 0.10),
    (36, 100, 180, 2, 1, 0.55, 0.70),
    (50, 70, 120, 1, 1, 0.80, 0.45),
]

ALL = (1 << ACROSS) - 1


def frame(number):
    """One frame: for every row, a whole number whose bit x is 1 where column x is ink."""
    turn = 2 * math.pi * (number % FRAMES) / FRAMES
    rows = [0] * DOWN
    for radius, swing_x, swing_y, rounds_x, rounds_y, start_x, start_y in DISCS:
        centre_x = round(ACROSS / 2 + swing_x * math.sin(rounds_x * turn + 2 * math.pi * start_x))
        centre_y = round(DOWN / 2 + swing_y * math.sin(rounds_y * turn + 2 * math.pi * start_y))
        for y in range(max(0, centre_y - radius), min(DOWN, centre_y + radius + 1)):
            half = math.isqrt(radius * radius - (y - centre_y) ** 2)
            left, right = max(0, centre_x - half), min(ACROSS - 1, centre_x + half)
            if left <= right:
                rows[y] |= ((1 << (right - left + 1)) - 1) << left
    return rows


def runs_of(bits):
    """The runs of 1 bits in a whole number: (first bit, how many), lowest first."""
    runs = []
    while bits:
        first = (bits & -bits).bit_length() - 1
        length = ((~(bits >> first)) & ((bits >> first) + 1)).bit_length() - 1
        runs.append((first, length))
        bits &= ~(((1 << length) - 1) << first)
    return runs


def step(before, after):
    """The runs that turn one frame into another, top row first, left to right."""
    packed = []
    for y in range(DOWN):
        changed = before[y] ^ after[y]
        if not changed:
            continue
        found = [(x, n, 1) for x, n in runs_of(changed & after[y])]
        found += [(x, n, 0) for x, n in runs_of(changed & ~after[y] & ALL)]
        for x, n, ink in sorted(found):
            packed.append(x | (y << 9) | (n << 18) | (ink << 27))
    return packed


def apply(rows, packed):
    """What the scene does with a step, done here to check the packing."""
    for run in packed:
        x, y, n, ink = run & 511, (run >> 9) & 511, (run >> 18) & 511, (run >> 27) & 1
        mask = ((1 << n) - 1) << x
        rows[y] = (rows[y] | mask) if ink else (rows[y] & ~mask)


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    frames = [frame(number) for number in range(FRAMES)]
    steps = [step([0] * DOWN, frames[0])]
    steps += [step(frames[number - 1], frames[number % FRAMES]) for number in range(1, FRAMES + 1)]

    # Check: playing the steps gives every frame back, and ends where it began.
    rows = [0] * DOWN
    for number, packed in enumerate(steps):
        apply(rows, packed)
        if rows != frames[number % FRAMES]:
            print(f"make_silhouette: step {number} does not give frame {number % FRAMES}")
            return 1

    starts, total = [], 0
    for packed in steps:
        starts.append(total)
        total += len(packed)
    starts.append(total)

    out = [
        "// Made by tools/make_silhouette.py at every build. Don't edit by hand.",
        '#include "silhouette.h"',
        "",
        f'_Static_assert(SILHOUETTE_FRAMES == {FRAMES}, "silhouette.h and tools/make_silhouette.py disagree");',
        "",
        f"const uint32_t silhouette_starts[SILHOUETTE_FRAMES + 2] = {{",
    ]
    out += ["    " + ", ".join(str(n) for n in starts[i:i + 12]) + "," for i in range(0, len(starts), 12)]
    out += ["};", "", f"const uint32_t silhouette_runs[{total}] = {{"]
    everything = [run for packed in steps for run in packed]
    out += ["    " + ", ".join(f"0x{n:07X}" for n in everything[i:i + 10]) + "," for i in range(0, total, 10)]
    out += ["};", ""]
    with open(sys.argv[1], "w", encoding="utf-8", newline="\n") as file:
        file.write("\n".join(out))

    per_step = [len(packed) for packed in steps[1:]]
    dots = [sum((run >> 18) & 511 for run in packed) for packed in steps[1:]]
    print(f"make_silhouette: {FRAMES} frames, {total:,} runs, {total * 4:,} bytes. A step: "
          f"{min(per_step)} to {max(per_step)} runs (mean {sum(per_step) // len(per_step)}), "
          f"{min(dots)} to {max(dots)} dots (mean {sum(dots) // len(dots)})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
