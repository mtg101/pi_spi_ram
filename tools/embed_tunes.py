"""Puts the tunes into the program: turns each MOD file into a C table of its bytes.

The Pico has no files. So each tune in tunes/ becomes a table of numbers in a C file, which
the compiler puts in the read-only part of the program, in flash. The player reads the tune
straight from there. The C file goes in the build folder: made again at every build, never
committed.

    python tools/embed_tunes.py build/tunes_data.c tunes/one.mod tunes/two.mod
"""

import sys
from pathlib import Path


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    paths = sorted(Path(arg) for arg in sys.argv[2:])
    out = ["// Made by tools/embed_tunes.py at every build. Don't edit by hand.", '#include "tunes.h"', ""]
    for number, path in enumerate(paths):
        data = path.read_bytes()
        out.append(f"static const uint8_t tune_{number}[{len(data)}] = {{")
        out += ["    " + ", ".join(str(byte) for byte in data[i:i + 24]) + "," for i in range(0, len(data), 24)]
        out += ["};", ""]
    out.append(f"const int tunes_count = {len(paths)};")
    out.append(f"const tune_t tunes[{len(paths)}] = {{")
    out += [f'    {{"{path.stem}", tune_{number}, sizeof tune_{number}}},' for number, path in enumerate(paths)]
    out += ["};", ""]
    Path(sys.argv[1]).write_text("\n".join(out), encoding="utf-8", newline="\n")
    print(f"embed_tunes: {len(paths)} tunes, {sum(path.stat().st_size for path in paths):,} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
