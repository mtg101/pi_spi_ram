"""Makes the silhouette scene's animation: a looping two-colour film, packed as changes only.

The film here is a stand-in made by sums: a jointed figure dancing to a beat, 320 dots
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

WIDTH, HEIGHT = 320, 480
FRAMES = 120

ALL = (1 << WIDTH) - 1

# The film loops after FRAMES frames, and the dancer moves to a beat: four beats to the loop.
# At 58 frames a second that is about 116 beats a minute.
BEATS = 4


def add_limb(rows, start, start_radius, end, end_radius):
    """Inks a limb: a fat line from one point to another, round at both ends, that may be
    fatter at one end. Its outline is the two end discs and the four-cornered piece joining
    them. On any one row all of that is a single stretch of ink, from its leftmost point to
    its rightmost."""
    (ax, ay), (bx, by) = start, end
    length = math.hypot(bx - ax, by - ay)
    # The four corners of the joining piece: out to each side of both ends.
    corners = []
    if length > 0:
        side_x, side_y = -(by - ay) / length, (bx - ax) / length
        corners = [(ax + side_x * start_radius, ay + side_y * start_radius),
                   (bx + side_x * end_radius, by + side_y * end_radius),
                   (bx - side_x * end_radius, by - side_y * end_radius),
                   (ax - side_x * start_radius, ay - side_y * start_radius)]
    top = max(0, math.ceil(min(ay - start_radius, by - end_radius)))
    bottom = min(HEIGHT - 1, math.floor(max(ay + start_radius, by + end_radius)))
    for y in range(top, bottom + 1):
        found = []
        for cx, cy, radius in ((ax, ay, start_radius), (bx, by, end_radius)):
            if abs(y - cy) <= radius:
                half = math.sqrt(radius * radius - (y - cy) ** 2)
                found += [cx - half, cx + half]
        for i in range(len(corners)):
            (x1, y1), (x2, y2) = corners[i], corners[(i + 1) % len(corners)]
            if y1 != y2 and min(y1, y2) <= y <= max(y1, y2):
                found.append(x1 + (x2 - x1) * (y - y1) / (y2 - y1))
        if not found:
            continue
        left, right = max(0, math.ceil(min(found))), min(WIDTH - 1, math.floor(max(found)))
        if left <= right:
            rows[y] |= ((1 << (right - left + 1)) - 1) << left


def frame(number):
    """One frame: for every row, a whole number whose bit x is 1 where column x is ink.

    The dancer is a jointed figure seen from the front. Every joint's angle is a sum of
    smooth swings that fit a whole number of times into the loop, so the last frame runs
    straight into the first."""
    turn = 2 * math.pi * (number % FRAMES) / FRAMES
    beat = BEATS * turn             # once round for every beat
    half = BEATS / 2 * turn         # once round for every two beats: left, right
    rows = [0] * HEIGHT

    def along(point, angle, length, side):
        """The point "length" away from "point". The angle is 0 for straight down and swings
        outwards and up as it grows; side is -1 for the dancer's left-hand limbs, 1 for right."""
        return (point[0] + side * length * math.sin(angle), point[1] + length * math.cos(angle))

    # The hips bounce down on every beat and sway from side to side; the body leans with the sway.
    hips = (160 + 14 * math.sin(half), 292 + 9 * math.cos(beat))
    lean = 0.13 * math.sin(half) + 0.04 * math.sin(beat)
    chest = (hips[0] + 88 * math.sin(lean), hips[1] - 88 * math.cos(lean))
    neck = (chest[0] + 16 * math.sin(lean), chest[1] - 16 * math.cos(lean))
    nod = lean * 1.6 + 0.10 * math.sin(beat + 0.8)
    head = (neck[0] + 30 * math.sin(nod), neck[1] - 30 * math.cos(nod))

    add_limb(rows, hips, 25, chest, 29)             # the body
    add_limb(rows, chest, 10, head, 10)             # the neck
    add_limb(rows, head, 25, head, 25)              # the head

    for side in (-1, 1):
        # One arm is high while the other is lower, and both pump on the beat.
        swing = math.sin(half) * side
        shoulder = (chest[0] + side * 33 * math.cos(lean), chest[1] + side * 33 * math.sin(lean) - 4)
        upper = 2.15 + 0.55 * swing + 0.22 * math.sin(beat)
        elbow = along(shoulder, upper, 50, side)
        fore = upper + 0.55 + 0.45 * math.sin(beat + 1.0) - 0.25 * swing
        hand = along(elbow, fore, 46, side)
        add_limb(rows, chest, 14, shoulder, 13)     # the shoulder
        add_limb(rows, shoulder, 13, elbow, 10)     # the upper arm
        add_limb(rows, elbow, 10, hand, 8)          # the forearm
        add_limb(rows, hand, 11, hand, 11)          # the hand

        # Step-touch: each leg in turn swings out and bends at the knee.
        lift = max(0.0, swing)
        hip = (hips[0] + side * 14, hips[1] + 6)
        thigh = 0.16 + 0.30 * lift + 0.05 * math.cos(beat)
        knee = along(hip, thigh, 70, side)
        shin = thigh - 0.42 * lift - 0.10 * (1 + math.cos(beat)) / 2
        ankle = along(knee, shin, 68, side)
        toe = (ankle[0] + side * 22, ankle[1] + 3)
        add_limb(rows, hip, 16, knee, 13)           # the thigh
        add_limb(rows, knee, 13, ankle, 9)          # the shin
        add_limb(rows, ankle, 9, toe, 7)            # the foot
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
    for y in range(HEIGHT):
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
    steps = [step([0] * HEIGHT, frames[0])]
    steps += [step(frames[number - 1], frames[number % FRAMES]) for number in range(1, FRAMES + 1)]

    # Check: playing the steps gives every frame back, and ends where it began.
    rows = [0] * HEIGHT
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
