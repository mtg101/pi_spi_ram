"""Draws the four test pictures for packing: logos of made-up cyberpunk companies.

Each is 320 across and 480 down, the size of the screen, and uses at most 256 colours from
its own table. They go from easy to hard for the packer:

    1 nullwave   two flat colours, big plain shapes
    2 hexacore   a handful of flat colours, a fine grid, small writing
    3 sundial    smooth fades of colour, turned into speckle to fit 256 colours
    4 mirage     a rainy city at night: fades, glow, rain and hundreds of little windows

The companies are invented. The pictures are kept in pictures/ and committed: the lettering
comes from fonts on this PC, so another PC would draw them slightly differently. Run this
only to change the pictures:

    python tools/make_logos.py
"""

import math
import random
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

WIDTH, HEIGHT = 320, 480
FONTS = Path("C:/Windows/Fonts")
OUT = Path(__file__).resolve().parent.parent / "pictures"


def font(name, size):
    return ImageFont.truetype(str(FONTS / name), size)


def centred(draw, y, words, fnt, fill, spacing=0):
    """Writes words centred across the picture, with extra room between the letters."""
    widths = [draw.textlength(letter, font=fnt) for letter in words]
    x = (WIDTH - sum(widths) - spacing * (len(words) - 1)) / 2
    for letter, width in zip(words, widths):
        draw.text((round(x), y), letter, font=fnt, fill=fill)
        x += width + spacing


def fade(top, bottom, rows=HEIGHT):
    """A picture-wide strip fading from one colour at the top to another at the bottom."""
    t = np.linspace(0.0, 1.0, rows)[:, None, None]
    strip = np.array(top, float) * (1 - t) + np.array(bottom, float) * t
    return np.repeat(strip, WIDTH, axis=1)


def to_table(image, colours, speckle):
    """Cuts a full-colour picture down to a table of colours, speckled or flat."""
    table = image.quantize(colours, method=Image.Quantize.MEDIANCUT)
    dither = Image.Dither.FLOYDSTEINBERG if speckle else Image.Dither.NONE
    return image.quantize(palette=table, dither=dither)


def nullwave():
    """1: a crossed-out circle with a wave through it. Two colours, no soft edges."""
    image = Image.new("RGB", (WIDTH, HEIGHT), (0, 0, 0))
    draw = ImageDraw.Draw(image)
    draw.fontmode = "1"                                  # hard-edged letters: no in-between shades
    ink = (0, 255, 220)
    cx, cy, r = 160, 190, 110
    draw.ellipse((cx - r, cy - r, cx + r, cy + r), outline=ink, width=18)
    wave = [(x / 4, cy + 34 * math.sin((x / 4 - cx) / 28.0)) for x in range(4 * (cx - r - 30), 4 * (cx + r + 31))]
    for thick, colour in ((20, (0, 0, 0)), (7, ink)):    # the wave is a string of discs: a clean edge
        for x, y in wave:
            draw.ellipse((x - thick, y - thick, x + thick, y + thick), fill=colour)
    centred(draw, 350, "NULLWAVE", font("bahnschrift.ttf", 44), ink, 4)
    draw.rectangle((40, 412, 280, 417), fill=ink)
    return to_table(image, 2, False)


def hexacore():
    """2: nested hexagons over a fine grid, with small writing. About ten flat colours."""
    image = Image.new("RGB", (WIDTH, HEIGHT), (10, 6, 30))
    draw = ImageDraw.Draw(image)
    draw.fontmode = "1"
    for x in range(0, WIDTH, 16):
        draw.line((x, 0, x, HEIGHT), fill=(30, 20, 70))
    for y in range(0, HEIGHT, 16):
        draw.line((0, y, WIDTH, y), fill=(30, 20, 70))
    cx, cy = 160, 185

    def hexagon(r, turn=0.0):
        return [(cx + r * math.cos(math.radians(60 * i + 30 + turn)),
                 cy + r * math.sin(math.radians(60 * i + 30 + turn))) for i in range(6)]

    for r, colour in ((128, (255, 0, 140)), (112, (10, 6, 30)), (98, (255, 220, 0)),
                      (84, (10, 6, 30)), (66, (0, 230, 255)), (40, (10, 6, 30))):
        draw.polygon(hexagon(r), fill=colour)
    draw.polygon(hexagon(22, 30), fill=(255, 255, 255))
    for i in range(6):                                   # circuit tracks running off the corners
        a = math.radians(60 * i + 30)
        x0, y0 = cx + 128 * math.cos(a), cy + 128 * math.sin(a)
        x1, y1 = cx + 156 * math.cos(a), cy + 156 * math.sin(a)
        draw.line((x0, y0, x1, y1), fill=(0, 230, 255), width=3)
        draw.ellipse((x1 - 5, y1 - 5, x1 + 5, y1 + 5), fill=(255, 255, 255))
    draw.rectangle((0, 338, WIDTH, 398), fill=(255, 0, 140))
    centred(draw, 346, "HEXA-CORE", font("impact.ttf", 40), (10, 6, 30), 3)
    centred(draw, 408, "INDUSTRIES", font("consolab.ttf", 22), (255, 220, 0), 6)
    small = font("consola.ttf", 11)
    centred(draw, 442, "HEAVY LOGIC // ORBITAL FOUNDRY 7", small, (0, 230, 255), 1)
    centred(draw, 458, "SERIAL 2A-77-F3  *  EST. 2087", small, (140, 120, 200), 1)
    for y in range(0, 24, 4):                            # a warning stripe along the top
        draw.rectangle((0, y, WIDTH, y + 1), fill=(255, 220, 0))
    return to_table(image, 16, False)


def sundial():
    """3: a striped sun setting over a floor of lines. Smooth fades, speckled to 256 colours."""
    sky = fade((20, 0, 60), (255, 60, 130), 300)
    dots = np.zeros((HEIGHT, WIDTH, 3))
    dots[:300] = sky
    dots[300:] = fade((40, 0, 70), (5, 0, 20), HEIGHT - 300)
    image = Image.fromarray(dots.clip(0, 255).astype(np.uint8), "RGB")
    draw = ImageDraw.Draw(image)
    rng = random.Random(3)
    for _ in range(90):                                  # stars
        x, y = rng.randrange(WIDTH), rng.randrange(170)
        shade = rng.randrange(120, 256)
        draw.point((x, y), fill=(shade, shade, 255))
    # The sun: yellow at the top fading to hot pink, with gaps that widen towards the bottom.
    cx, cy, r = 160, 210, 105
    sun = fade((255, 240, 80), (255, 40, 150), 2 * r)
    for row in range(2 * r):
        y = cy - r + row
        if y >= 300:
            break
        gap = (row - 90) // 5
        if row > 90 and (row - 90) % 18 < gap:
            continue
        half = int(math.sqrt(max(0, r * r - (row - r) ** 2)))
        for x in range(cx - half, cx + half + 1):
            image.putpixel((x, y), tuple(int(v) for v in sun[row, x]))
    # The floor: lines running to a point on the skyline, and lines across getting closer.
    for i in range(-14, 15):
        draw.line((160 + i * 6, 300, 160 + i * 60, HEIGHT), fill=(0, 255, 255), width=1)
    y, step = 300.0, 3.0
    while y < HEIGHT:
        draw.line((0, int(y), WIDTH, int(y)), fill=(0, 255, 255), width=1)
        y += step
        step *= 1.32
    glow = image.filter(ImageFilter.GaussianBlur(4))
    image = Image.blend(image, glow, 0.35)
    draw = ImageDraw.Draw(image)
    centred(draw, 30, "SUNDIAL", font("impact.ttf", 56), (255, 255, 255), 6)
    centred(draw, 96, "O R B I T A L", font("bahnschrift.ttf", 22), (0, 255, 255), 2)
    centred(draw, 452, "daylight, delivered", font("consolai.ttf", 14), (255, 200, 230), 1)
    return to_table(image, 256, True)


def mirage():
    """4: a city in the rain, all glow and windows. The hard one for the packer."""
    rng = random.Random(4)
    dots = fade((4, 6, 26), (90, 20, 110))
    haze = np.array([rng.random() for _ in range(64 * 96)]).reshape(96, 64)
    haze = np.asarray(Image.fromarray((haze * 255).astype(np.uint8)).resize((WIDTH, HEIGHT), Image.BICUBIC), float)
    dots += (haze[:, :, None] - 128) * np.array([0.10, 0.12, 0.25])
    image = Image.fromarray(dots.clip(0, 255).astype(np.uint8), "RGB")
    draw = ImageDraw.Draw(image)
    lights = [(255, 210, 120), (120, 230, 255), (255, 90, 200), (255, 255, 230)]
    for layer, (shade, low, high) in enumerate((((30, 22, 60), 150, 260), ((16, 12, 38), 210, 330), ((6, 5, 16), 270, 400))):
        x = -rng.randrange(20)
        while x < WIDTH:
            wide = rng.randrange(26, 60)
            top = rng.randrange(low, high)
            draw.rectangle((x, top, x + wide, HEIGHT), fill=shade)
            if rng.random() < 0.4:                       # a mast on the roof with a red lamp
                mx = x + wide // 2
                draw.line((mx, top - rng.randrange(10, 40), mx, top), fill=shade)
                draw.point((mx, top - 1), fill=(255, 40, 40))
            for wy in range(top + 5, HEIGHT - 4, 7):     # windows, most of them dark
                for wx in range(x + 4, x + wide - 4, 6):
                    if rng.random() < 0.16 + 0.10 * layer:
                        colour = rng.choice(lights)
                        dim = rng.uniform(0.35, 1.0)
                        draw.rectangle((wx, wy, wx + 2, wy + 3), fill=tuple(int(c * dim) for c in colour))
            x += wide + rng.randrange(0, 6)
    # The company's sign: glowing letters in a glowing frame, hung over the city.
    sign = Image.new("RGB", (WIDTH, HEIGHT), (0, 0, 0))
    sdraw = ImageDraw.Draw(sign)
    sdraw.rectangle((24, 44, 296, 150), outline=(255, 40, 190), width=3)
    centred(sdraw, 52, "MIRAGE", font("impact.ttf", 60), (80, 255, 250), 8)
    centred(sdraw, 122, "DISTRICT SYSTEMS", font("bahnschrift.ttf", 18), (255, 230, 90), 3)
    sdraw.polygon([(160, 168), (196, 228), (124, 228)], outline=(255, 40, 190), width=3)
    sdraw.ellipse((148, 198, 172, 222), outline=(80, 255, 250), width=3)
    blur = np.asarray(sign.filter(ImageFilter.GaussianBlur(9)), float) * 1.6
    blur += np.asarray(sign.filter(ImageFilter.GaussianBlur(3)), float) * 0.8
    dots = np.asarray(image, float) + blur + np.asarray(sign, float)
    # Rain: thin slanting streaks, brighter near the sign's light.
    rain = Image.new("L", (WIDTH, HEIGHT), 0)
    rdraw = ImageDraw.Draw(rain)
    for _ in range(420):
        x, y = rng.randrange(-20, WIDTH), rng.randrange(HEIGHT)
        length = rng.randrange(6, 20)
        rdraw.line((x, y, x + length // 4, y + length), fill=rng.randrange(40, 130))
    dots += np.asarray(rain, float)[:, :, None] * np.array([0.5, 0.6, 0.8])
    # The street: the sign's light smeared down a wet road.
    street = dots[:430].mean(axis=0, keepdims=True)
    for y in range(430, HEIGHT):
        dots[y] = street[0] * (0.9 - (y - 430) / 90) + (rng.random() - 0.5) * 14
    image = Image.fromarray(dots.clip(0, 255).astype(np.uint8), "RGB")
    return to_table(image, 256, True)


def main():
    OUT.mkdir(exist_ok=True)
    for number, (name, draw) in enumerate((("nullwave", nullwave), ("hexacore", hexacore),
                                           ("sundial", sundial), ("mirage", mirage)), start=1):
        image = draw()
        path = OUT / f"{number}_{name}.png"
        image.save(path, optimize=True)
        used = len(image.getcolors(256))
        print(f"make_logos: {path.name}: {used} colours, {path.stat().st_size:,} bytes as a PNG")
    return 0


if __name__ == "__main__":
    sys.exit(main())
