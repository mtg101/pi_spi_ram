"""Writes tunes/cue_test.mod: a tiny MOD tune whose job is to carry marks for the megademo.

The megademo is worked from the tracker: effect 8 in a tune is a mark, and its value is a cue
(cut to a scene) or a poke (a number for the scene that's playing). See src/cues.h. Until there
is a real tune with marks in it, this makes one: eight patterns of a plain click track, 61
seconds long, with marks in channel 4. The newest scene is played first.

    pattern 7   (played first) cue 11: stars flying at you, behind the Nullwave logo.
                Row 12, poke 2: faster. Row 20, poke 3: faster still. Row 28, poke 0: as
                it began. Row 32, cue 12: three layers of stars sliding sideways; row 44,
                poke 2: faster; row 54, poke 3: back the other way.

    pattern 6   cue 0F: plasma through the round window in the Nullwave logo.
                Row 16, poke 0: rainbow colours. Row 32, cue 10: plasma over the whole
                screen, interlaced; row 48, poke 2: fire colours.

    pattern 5   cue 0E: the sine scroller following the leader over the city.
                Row 20, cue 0C: the wave travelling, over the sunset; row 32, poke 3: the wave
                tightens. Row 44, cue 0D: bigger letters over Nullwave; row 56, poke 0: flat.

    pattern 4   cue 09: sprites following a leader over the city. Row 16, poke 1:
                they form a ring. Row 32, cue 0A: orbs in a ring over the sun, then poke 2 on
                row 48: a snake.
    pattern 0   cue 05: the first logo. Pokes 1, 2, 3 on rows 16, 32, 48: the other three.
    pattern 1   cue 00: the ball. A poke every 8 rows: the ball changes colour.
    pattern 2   cue 03: the silhouette film. Row 32, cue 04: the interlaced wobble.
    pattern 3   cue 01: the scroll. Row 32, cue 02: the one-bit block.

The sound is a click on every beat (4 rows) in channel 1, and a higher click in channel 2 on
every row that has a mark: so once there's a sound board, ear and eye can check each other.

The tune is ours (no one else's samples), kept in git, and only made again by running this:

    python tools/make_cue_tune.py
"""

import sys
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "tunes" / "cue_test.mod"
ROWS, CHANNELS = 64, 4
LOW, HIGH = 428, 214        # the notes C-2 and C-3, as the Amiga's "periods"

# (pattern, row, mark's value)
MARKS = [(0, 0, 0x05), (0, 16, 0x81), (0, 32, 0x82), (0, 48, 0x83),
         (1, 0, 0x00)] + [(1, row, 0x80 + row // 8) for row in range(8, ROWS, 8)] + [
         (2, 0, 0x03), (2, 32, 0x04),
         (3, 0, 0x01), (3, 32, 0x02),
         (4, 0, 0x09), (4, 16, 0x81), (4, 32, 0x0A), (4, 48, 0x82),
         (5, 0, 0x0E), (5, 20, 0x0C), (5, 32, 0x83), (5, 44, 0x0D), (5, 56, 0x80),
         (6, 0, 0x0F), (6, 16, 0x80), (6, 32, 0x10), (6, 48, 0x82),
         (7, 0, 0x11), (7, 12, 0x82), (7, 20, 0x83), (7, 28, 0x80), (7, 32, 0x12), (7, 44, 0x82), (7, 54, 0x83)]
PATTERNS = 8
ORDER = [7, 6, 5, 4, 0, 1, 2, 3]     # the order the patterns are played in


def click():
    """The one sample: a square wave dying away, 256 bytes. The first two bytes are silent,
    as the Amiga's trackers expected of a sample that doesn't loop."""
    out = bytearray()
    for i in range(256):
        height = 100 * (256 - i) // 256
        out.append((height if (i // 8) % 2 == 0 else -height) & 0xFF)
    out[0] = out[1] = 0
    return bytes(out)


def cell(sample, period, effect, value):
    return bytes([(sample & 0xF0) | (period >> 8), period & 0xFF, ((sample & 0x0F) << 4) | effect, value])


def main():
    sample = click()
    out = bytearray(b"cue test".ljust(20, b"\0"))
    # 31 sample headings: a name, the length in 2-byte words, fine tuning, volume, and the loop.
    out += b"click".ljust(22, b"\0") + bytes([0, len(sample) // 2, 0, 40, 0, 0, 0, 1])
    for _ in range(30):
        out += bytes(22) + bytes([0, 0, 0, 0, 0, 0, 0, 1])
    # The song: how many positions, a byte nobody uses, then the order of the patterns.
    out += bytes([PATTERNS, 127]) + bytes(ORDER).ljust(128, b"\0") + b"M.K."
    for pattern in range(PATTERNS):
        for row in range(ROWS):
            marks = [value for p, r, value in MARKS if (p, r) == (pattern, row)]
            out += cell(1, LOW, 0, 0) if row % 4 == 0 else bytes(4)
            out += cell(1, HIGH, 0, 0) if marks else bytes(4)
            out += bytes(4)
            out += cell(0, 0, 0x8, marks[0]) if marks else bytes(4)
    out += sample
    OUT.write_bytes(out)
    print(f"make_cue_tune: {OUT.name}: {len(out):,} bytes, {len(MARKS)} marks")
    return 0


if __name__ == "__main__":
    sys.exit(main())
