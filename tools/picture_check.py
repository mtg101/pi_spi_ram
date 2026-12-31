"""Picture tests, part two: compares drawn frames, dot for dot, with the expected pictures.

tests/frames.c draws whole frames with the real drawing code and saves each as a .raw file.
This turns each into a PNG and compares it with the PNG of the same name in tests/expected/.

    python tools/picture_check.py                  # compare every frame
    python tools/picture_check.py --accept ramps   # make the new 'ramps' the expected one
    python tools/picture_check.py --accept all     # the same for every new or changed picture

When a picture is new or has changed, nothing is accepted by itself: the new PNG is saved
in build-tests/pictures/ (with a "_changed" PNG marking the dots that differ in red), the
check fails, and a person looks at old and new before running --accept.

Needs Pillow (pip install pillow).
"""

import argparse
import shutil
import struct
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
FRAMES = ROOT / "build-tests" / "frames"
PICTURES = ROOT / "build-tests" / "pictures"
EXPECTED = ROOT / "tests" / "expected"


def read_frame(path):
    """A .raw frame as a Pillow picture: width, height, then a 16-bit colour for every dot."""
    data = path.read_bytes()
    width, height = struct.unpack_from("<II", data, 0)
    if len(data) != 8 + width * height * 2:
        raise ValueError(f"{path.name}: {len(data)} bytes, expected {8 + width * height * 2} for {width}x{height}")
    dots = struct.unpack_from(f"<{width * height}H", data, 8)
    rgb = bytearray(width * height * 3)
    for i, dot in enumerate(dots):
        # 16-bit colour is 5 bits of red, 6 of green, 5 of blue. Stretch each to 8 bits
        # the way a screen does, so full red is 255 and not 248.
        red, green, blue = dot >> 11, (dot >> 5) & 0x3F, dot & 0x1F
        rgb[i * 3] = (red << 3) | (red >> 2)
        rgb[i * 3 + 1] = (green << 2) | (green >> 4)
        rgb[i * 3 + 2] = (blue << 3) | (blue >> 2)
    return Image.frombytes("RGB", (width, height), bytes(rgb))


def differences(new, old):
    """How many dots differ, and a picture marking them in red on a dimmed copy of the new one."""
    if new.size != old.size:
        return None, None
    new_dots, old_dots = new.tobytes(), old.tobytes()
    marked = bytearray(value // 4 for value in new_dots)
    count = 0
    for i in range(0, len(new_dots), 3):
        if new_dots[i:i + 3] != old_dots[i:i + 3]:
            count += 1
            marked[i:i + 3] = b"\xff\x00\x00"
    return count, Image.frombytes("RGB", new.size, bytes(marked))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--frames", type=Path, default=FRAMES, help="folder of .raw frames")
    parser.add_argument("--accept", metavar="NAME", action="append", default=[],
                        help="make this new picture the expected one ('all' for every one); only on a person's yes")
    args = parser.parse_args()

    raws = sorted(args.frames.glob("*.raw"))
    if not raws:
        print(f"picture check: no frames in {args.frames} (run tools/run_tests.py, which makes them)")
        return 1

    PICTURES.mkdir(parents=True, exist_ok=True)
    EXPECTED.mkdir(parents=True, exist_ok=True)
    for stale in PICTURES.glob("*.png"):
        stale.unlink()

    unknown = set(args.accept) - {"all"} - {raw.stem for raw in raws}
    if unknown:
        print(f"picture check: no such frame to accept: {', '.join(sorted(unknown))}")
        return 1

    failed = 0
    for raw in raws:
        name = raw.stem
        new = read_frame(raw)
        expected_path = EXPECTED / f"{name}.png"
        new_path = PICTURES / f"{name}.png"
        accept = "all" in args.accept or name in args.accept

        if expected_path.exists():
            old = Image.open(expected_path).convert("RGB")
            count, marked = differences(new, old)
            if count == 0:
                print(f"  same      {name}")
                continue
            if count is None:
                what = f"size changed from {old.size[0]}x{old.size[1]} to {new.size[0]}x{new.size[1]}"
            else:
                what = f"{count:,} of {new.size[0] * new.size[1]:,} dots differ"
            status = "CHANGED"
        else:
            what, marked, status = "no expected picture yet", None, "NEW"

        new.save(new_path)
        if accept:
            shutil.copyfile(new_path, expected_path)
            print(f"  accepted  {name} ({what}): now {expected_path.relative_to(ROOT)}")
            continue

        failed += 1
        print(f"  {status:<9} {name}: {what}")
        print(f"            new: {new_path}")
        if expected_path.exists():
            print(f"            old: {expected_path}")
        if marked is not None:
            marked_path = PICTURES / f"{name}_changed.png"
            marked.save(marked_path)
            print(f"            differing dots in red: {marked_path}")

    # An expected picture that nothing draws any more is a mistake too.
    drawn = {raw.stem for raw in raws}
    for orphan in sorted(EXPECTED.glob("*.png")):
        if orphan.stem not in drawn:
            failed += 1
            print(f"  MISSING   {orphan.stem}: tests/expected has it but no frame is drawn for it")

    if failed:
        print(f"picture check: {failed} of {len(raws)} need a person to look; "
              "accept with: python tools/picture_check.py --accept <name>")
        return 1
    print(f"picture check: all {len(raws)} match")
    return 0


if __name__ == "__main__":
    sys.exit(main())
