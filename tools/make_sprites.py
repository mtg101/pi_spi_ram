"""Draws the test sprite sheets for the megademo's sprites scene.

A sprite sheet is one PNG holding every frame of a small moving thing, side by side: each
frame is a square as tall as the sheet. It uses a table of at most 256 colours, and colour
number 0 means "see-through": the picture behind shows there.

    1 diamond   a gem turning, 8 frames of 32 x 32
    2 orb       a glowing ball with a ring pulsing out of it, 8 frames of 32 x 32

Both are ours, made here, kept in sprites/ and committed. Run this only to change them:

    python tools/make_sprites.py
"""

import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parent.parent / "sprites"
SIZE, FRAMES = 32, 8
BIG = 8                     # each frame is drawn this many times too big, then shrunk: smooth edges
SEE_THROUGH = (255, 0, 255)  # what colour 0 is given in the file: never shown


def diamond(draw, frame):
    """A gem with four sides round its waist, turned a little further each frame. Four sides
    look the same every quarter turn, so 8 frames of a quarter turn spin for ever."""
    turn = math.radians(90 * frame / FRAMES)
    s = SIZE * BIG
    top, bottom = (s / 2, s * 0.04), (s / 2, s * 0.96)
    waist = [(math.cos(turn + math.radians(90 * k)), math.sin(turn + math.radians(90 * k))) for k in range(4)]
    for k in range(4):
        (x0, depth0), (x1, depth1) = waist[k], waist[(k + 1) % 4]
        if depth0 + depth1 <= 0:
            continue        # this side faces away
        # How squarely the side faces us decides how bright it is.
        facing = abs(x1 - x0) / 1.42
        light = 0.35 + 0.65 * facing
        a = (s / 2 + x0 * s * 0.42, s / 2)
        b = (s / 2 + x1 * s * 0.42, s / 2)
        draw.polygon([top, a, b], fill=(int(60 * light), int(255 * light), int(250 * light), 255))
        draw.polygon([bottom, a, b], fill=(int(255 * light), int(50 * light), int(190 * light), 255))
        draw.line([top, a, bottom], fill=(255, 255, 255, 255), width=BIG // 2)
        draw.line([top, b, bottom], fill=(255, 255, 255, 255), width=BIG // 2)


def orb(draw, frame):
    """A ball that swells and shrinks, with a ring growing out of it and fading."""
    s = SIZE * BIG
    c = s / 2
    phase = frame / FRAMES
    ring = s * (0.20 + 0.27 * phase)
    fade = 1 - 0.6 * phase
    draw.ellipse((c - ring, c - ring, c + ring, c + ring),
                 outline=(int(255 * fade), int(120 * fade + 40), int(255 * fade), 255), width=int(BIG * 1.5))
    r = s * (0.20 + 0.05 * math.sin(2 * math.pi * phase))
    for step in range(6):   # the ball: rings of colour from orange at the edge to white in the middle
        t = step / 5
        rr = r * (1 - 0.8 * t)
        draw.ellipse((c - rr, c - rr, c + rr, c + rr), fill=(255, int(150 + 105 * t), int(40 + 215 * t), 255))


def sheet(draw_frame):
    frames = []
    for frame in range(FRAMES):
        big = Image.new("RGBA", (SIZE * BIG, SIZE * BIG), (0, 0, 0, 0))
        draw_frame(ImageDraw.Draw(big), frame)
        frames.append(big.resize((SIZE, SIZE), Image.LANCZOS))
    whole = Image.new("RGBA", (SIZE * FRAMES, SIZE), (0, 0, 0, 0))
    for frame, image in enumerate(frames):
        whole.paste(image, (frame * SIZE, 0))
    # A dot is either there or see-through: no half measures, or it would leave a fringe.
    dots = np.asarray(whole)
    there = dots[:, :, 3] >= 128
    colours = whole.convert("RGB").quantize(255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    numbers = np.asarray(colours).astype(np.uint8) + 1      # colour 0 is kept for "see-through"
    numbers[~there] = 0
    out = Image.fromarray(numbers, "P")
    out.putpalette(list(SEE_THROUGH) + colours.getpalette()[:765])
    return out


def main():
    OUT.mkdir(exist_ok=True)
    for number, (name, draw_frame) in enumerate((("diamond", diamond), ("orb", orb)), start=1):
        image = sheet(draw_frame)
        path = OUT / f"{number}_{name}.png"
        image.save(path, optimize=True)
        print(f"make_sprites: {path.name}: {FRAMES} frames of {SIZE} x {SIZE}, {len(image.getcolors(256))} colours")
    return 0


if __name__ == "__main__":
    sys.exit(main())
