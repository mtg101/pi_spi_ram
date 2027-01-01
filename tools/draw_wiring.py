"""Draw the wiring diagrams: an SVG, plus a PNG made from it, for each one, in diagrams/.

    python tools/draw_wiring.py                # all of them
    python tools/draw_wiring.py screen_pins    # only the ones named

    screen_pins      the back of the big screen: its 14 pins by number and name, and the SD card holes
    wiring           the Pico 2 W on a breadboard and the eight wires to the screen
    wiring_step1     the same, built in steps: the three power wires
    wiring_step2     then the five signal wires
    wiring_step3     then the one wire for reading back from the screen

Why a script: the wiring is a short list (WIRES, below), so changing a diagram means changing a
line, and git shows exactly what changed. Done the way the Catford Coding Club project draws its
breadboard diagrams.

The breadboard is the kind made for a Pico: instead of numbers it has the Pico's pin names printed
along both edges (BOARD_TOP and BOARD_BOTTOM, below). A hole is named by its line (a to j) and the
name printed at its end: "j at 19". The screen sits on a second breadboard of its own.

The PNG is made by Edge or Chrome in headless mode (no window). Plain Python 3, nothing to install.
"""

import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "diagrams"

# ---------------------------------------------------------------------------------------------
# The wiring. Change these to change the pictures.
# ---------------------------------------------------------------------------------------------

# The screen's 14 pins, in order from the corner, as printed on its back.
SCREEN_PINS = ["VCC", "GND", "CS", "RESET", "DC/RS", "SDI(MOSI)", "SCK", "LED",
               "SDO(MISO)", "T_CLK", "T_CS", "T_DIN", "T_DO", "T_IRQ"]
LATER = set()                                           # pins to be wired later (none now)
SD_HOLES = ["SD_CS", "SD_MOSI", "SD_MISO", "SD_SCK"]

# The Pico 2 W's pins. With the USB socket on the left: pins 1 to 20 along the bottom edge,
# left to right, and pins 40 down to 21 along the top edge, left to right.
PICO_BOTTOM = ["GP0", "GP1", "GND", "GP2", "GP3", "GP4", "GP5", "GND", "GP6", "GP7",
               "GP8", "GP9", "GND", "GP10", "GP11", "GP12", "GP13", "GND", "GP14", "GP15"]
PICO_TOP = ["VBUS", "VSYS", "GND", "3V3_EN", "3V3(OUT)", "VREF", "GP28", "GND", "GP27", "GP26",
            "RUN", "GP22", "GND", "GP21", "GP20", "GP19", "GP18", "GND", "GP17", "GP16"]

# What the breadboard has printed along its edges, left to right from the USB end: a short name for
# each Pico pin, then plain numbers 21 to 30 past the Pico's end. Read from a photo of the real board;
# the few hidden by wires in it were checked against the board by Russell (1 Jan 2027).
BOARD_TOP = ["5V", "Vs", "G", "3e", "3V", "Vr", "28", "G", "27", "26",
             "Rn", "22", "G", "21", "20", "19", "18", "G", "17", "16"]
BOARD_BOTTOM = ["TX", "RX", "G", "2", "3", "4", "5", "G", "6", "7",
                "8", "9", "G", "10", "11", "12", "13", "G", "14", "15"]

# Each wire: the screen's pin, the Pico pin's number, the wire's colour, what it's for, and its step.
WIRES = [
    ("VCC", 40, "red", "power for the screen: 5V from the USB cable", 1),
    ("GND", 38, "black", "ground, the shared \u201czero\u201d", 1),
    ("LED", 27, "purple", "the backlight: the Pico switches it on and off", 1),
    ("CS", 22, "orange", "\u201cI\u2019m talking to you\u201d", 2),
    ("RESET", 26, "brown", "restarts the screen\u2019s chip", 2),
    ("DC/RS", 21, "green", "says whether a byte is a command or picture data", 2),
    ("SDI(MOSI)", 25, "blue", "the data, Pico to screen", 2),
    ("SCK", 24, "yellow", "the clock that times each bit", 2),
    ("SDO(MISO)", 6, "grey", "the screen\u2019s answers, screen to Pico", 3),
]

# The debug probe's message wires, already in place (pico2w.md): Pico pin, colour.
PROBE = [(1, "yellow"), (2, "orange"), (3, "black")]

STEP_TITLES = {
    None: "The big screen on a breadboard",
    1: "Step 1: the three power wires",
    2: "Step 2: the five signal wires",
    3: "Step 3: the wire for reading back",
}

# ---------------------------------------------------------------------------------------------
# The drawing.
# ---------------------------------------------------------------------------------------------

P = 24                      # breadboard hole spacing (0.1 inch) in picture units
WIDTH = 900
COLS = 30
BB_W = 30 + (COLS - 1) * P + 30
BB_X = (WIDTH - BB_W) / 2
BB_Y = 620
ROW_Y = {"top-": BB_Y + 40, "top+": BB_Y + 64}
for i, letter in enumerate("jihgf"):
    ROW_Y[letter] = BB_Y + 120 + i * P
for i, letter in enumerate("edcba"):
    ROW_Y[letter] = ROW_Y["f"] + 3 * P + i * P       # the gap down the middle is 0.3 inch
ROW_Y["bot-"] = ROW_Y["a"] + 56
ROW_Y["bot+"] = ROW_Y["a"] + 80
BB_H = ROW_Y["bot+"] + 30 - BB_Y

# The screen, face up above the breadboard: only its bottom end is in the picture.
MM = P / 2.54                                        # picture units in a millimetre
SCR_W = 61.74 * MM
SCR_X = 56
SCR_TOP = 96
SCR_BOTTOM = 372
SCR_PIN_X0 = SCR_X + 104                             # pin 1 (VCC)
SCR_PIN_Y = SCR_BOTTOM - 24

# The screen's own breadboard: the screen lies on it, pins pushed in, and three holes of each pin's
# strip show beyond the screen's edge.
B2_X, B2_Y, B2_W = 20, 250, 860
B2_ROWS = [SCR_BOTTOM + 24 + i * P for i in range(3)]
B2_RAIL = B2_ROWS[-1] + 44
B2_H = B2_RAIL + 26 - B2_Y
B2_COLS = range(-5, 30)                              # counted from the screen's pin 1

COLOURS = {
    "red": "#d62828", "black": "#222222", "purple": "#8e44ad", "orange": "#f08c00",
    "brown": "#7a4a21", "green": "#2e9e44", "blue": "#2a6fdb", "yellow": "#f2c200", "grey": "#b8bec6",
}
FONT = "font-family:'Segoe UI',Arial,sans-serif"


def col_x(col):
    return BB_X + 30 + (col - 1) * P


def pico_hole(pin):
    """The breadboard column a Pico pin is in, and whether it's on the top edge."""
    return (pin, False) if pin <= 20 else (41 - pin, True)


def board_label(col, top):
    """What's printed on the breadboard at the end of a column of holes."""
    if col > 20:
        return str(col)
    return (BOARD_TOP if top else BOARD_BOTTOM)[col - 1]


def hole_words(pin, bold=("<tspan font-weight='bold'>", "</tspan>")):
    """A hole in words: "j at 19", or for a G (there are several) "j at G, the 3rd label along"."""
    col, top = pico_hole(pin)
    label = board_label(col, top)
    words = f"{bold[0]}{'j' if top else 'a'} at {label}{bold[1]}"
    if label == "G":
        words += f" (label {col} along)"
    return words


def pico_name(pin):
    return PICO_BOTTOM[pin - 1] if pin <= 20 else PICO_TOP[40 - pin]


def text(x, y, words, size=14, fill="#222", anchor="middle", weight="normal", rotate=None, extra=""):
    turn = f' transform="rotate({rotate} {x:.1f} {y:.1f})"' if rotate is not None else ""
    return (f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" fill="{fill}" text-anchor="{anchor}" '
            f'font-weight="{weight}" style="{FONT}"{turn}{extra}>{words}</text>')


def draw_breadboard(out, used_top, used_bottom):
    out.append(f'<rect x="{BB_X}" y="{BB_Y}" width="{BB_W}" height="{BB_H}" rx="10" fill="#f2f2ee" stroke="#cfcfc8"/>')
    out.append(f'<rect x="{BB_X}" y="{ROW_Y["f"] + 18}" width="{BB_W}" height="{3 * P - 36}" fill="#dcdcd6"/>')
    # The power rails along the top and bottom: not used here.
    for name, colour, sign in (("top-", "#2a6fdb", "\u2212"), ("top+", "#d62828", "+"),
                               ("bot-", "#2a6fdb", "\u2212"), ("bot+", "#d62828", "+")):
        y = ROW_Y[name]
        line_y = y - 22 if name.endswith("-") else y + 22
        out.append(f'<line x1="{BB_X + 24}" y1="{line_y}" x2="{BB_X + BB_W - 24}" y2="{line_y}" stroke="{colour}" stroke-width="2"/>')
        for x in (BB_X + 12, BB_X + BB_W - 12):
            out.append(text(x, y + 6, sign, 18, colour, weight="bold"))
        for col in range(1, COLS + 1):
            if col % 6:
                out.append(hole(col_x(col), y))
    # The shaded strips: the five holes joined to each pin in use.
    for col in used_top:
        out.append(f'<rect x="{col_x(col) - 10}" y="{ROW_Y["j"] - 12}" width="20" height="{4 * P + 24}" rx="4" fill="#c9ecd0"/>')
    for col in used_bottom:
        out.append(f'<rect x="{col_x(col) - 10}" y="{ROW_Y["e"] - 12}" width="20" height="{4 * P + 24}" rx="4" fill="#c9ecd0"/>')
    for letter in "jihgfedcba":
        for x in (BB_X + 14, BB_X + BB_W - 14):
            out.append(text(x, ROW_Y[letter] + 5, letter, 13, "#888"))
        for col in range(1, COLS + 1):
            out.append(hole(col_x(col), ROW_Y[letter]))
    for col in range(1, COLS + 1):
        used = col in used_bottom
        out.append(text(col_x(col), ROW_Y["a"] + 28, board_label(col, False), 11, "#222" if used else "#777",
                        weight="bold" if used else "normal"))


def draw_screen_board(out, used):
    """The second breadboard, drawn before the screen that lies on it. used: screen pins, counted from 0."""
    out.append(f'<rect x="{B2_X}" y="{B2_Y}" width="{B2_W}" height="{B2_H}" rx="10" fill="#f2f2ee" stroke="#cfcfc8"/>')
    for k in used:
        out.append(f'<rect x="{SCR_PIN_X0 + k * P - 10}" y="{SCR_BOTTOM + 6}" width="20" height="{B2_ROWS[-1] - SCR_BOTTOM + 6}" rx="4" fill="#c9ecd0"/>')
    y = B2_ROWS[0]
    while y > B2_Y + 20:
        y -= P
    while y <= B2_ROWS[-1]:
        if y > B2_Y + 20:
            for k in B2_COLS:
                out.append(hole(SCR_PIN_X0 + k * P, y))
        y += P
    out.append(f'<line x1="{B2_X + 24}" y1="{B2_RAIL + 14}" x2="{B2_X + B2_W - 24}" y2="{B2_RAIL + 14}" stroke="#d62828" stroke-width="2"/>')
    for k in B2_COLS:
        if (k + 5) % 6:
            out.append(hole(SCR_PIN_X0 + k * P, B2_RAIL))
    out.append(text(SCR_X + SCR_W + 16, B2_ROWS[1] + 5, "the screen\u2019s own breadboard", 14, "#444", "start", "bold",
                    extra=' stroke="#f2f2ee" stroke-width="6" paint-order="stroke"'))


def hole(x, y):
    return f'<rect x="{x - 4}" y="{y - 4}" width="8" height="8" fill="#555"/>'


def draw_pico(out, used_pins):
    left, right = col_x(1) - 14, col_x(20) + 14
    top, bottom = ROW_Y["h"] - 13, ROW_Y["c"] + 13
    middle = (top + bottom) / 2
    out.append(f'<rect x="{left}" y="{top}" width="{right - left}" height="{bottom - top}" rx="6" fill="#1f7a45" stroke="#145530" stroke-width="2"/>')
    # The USB socket hangs off the left end.
    out.append(f'<rect x="{left - 12}" y="{middle - 36}" width="46" height="72" rx="4" fill="#c9c9c9" stroke="#8d8d8d" stroke-width="2"/>')
    out.append(text(left + 11, middle + 4, "USB", 11, "#555", rotate=-90, weight="bold"))
    # Landmarks on top of the board: the button, the main chip, the debug pins, the wireless chip's can.
    out.append(f'<rect x="{col_x(3) - 2}" y="{middle - 14}" width="30" height="28" rx="3" fill="#e8e8e8" stroke="#999"/>')
    out.append(f'<circle cx="{col_x(3) + 13}" cy="{middle}" r="7" fill="#fff" stroke="#999"/>')
    out.append(text(col_x(3) + 13, middle - 20, "BOOTSEL", 8, "#d7f0df"))
    out.append(f'<rect x="{col_x(8) - 4}" y="{middle - 20}" width="40" height="40" fill="#111"/>')
    out.append(text(col_x(8) + 16, middle + 4, "RP2350", 8, "#aaa"))
    for i in range(3):
        out.append(f'<circle cx="{col_x(12) - 14 + i * 14}" cy="{middle + 4}" r="4.5" fill="#d4af37" stroke="#7d6a1c"/>')
    out.append(text(col_x(12), middle - 8, "DEBUG", 8, "#d7f0df"))
    out.append(f'<rect x="{col_x(14) + 6}" y="{middle - 24}" width="{4 * P}" height="48" rx="3" fill="#cfd3d6" stroke="#8d9296" stroke-width="2"/>')
    out.append(text(col_x(16) + 6, middle + 4, "wireless", 10, "#555"))
    out.append(text(col_x(5) + 14, middle + 5, "Pico 2 W", 13, "#d7f0df", weight="bold"))
    for col in range(1, 21):
        for pin, y, into, anchor in ((col, ROW_Y["c"], -12, "start"), (41 - col, ROW_Y["h"], 12, "end")):
            x = col_x(col)
            used = pin in used_pins
            out.append(f'<circle cx="{x}" cy="{y}" r="6" fill="#d4af37" stroke="#7d6a1c"/>')
            out.append(text(x + 4, y + into, pico_name(pin), 10.5 if used else 9.5, "#ffe45c" if used else "#bfe3cb",
                            anchor, "bold" if used else "normal", rotate=-90))
    # The pin numbers at the four corners, outside the board.
    for pin, col, y in ((1, 1, ROW_Y["c"]), (20, 20, ROW_Y["c"]), (40, 1, ROW_Y["h"]), (21, 20, ROW_Y["h"])):
        if col == 1:      # left of the breadboard, clear of everything
            out.append(text(BB_X - 8, y + 4, f"pin {pin}", 12, "#333", "end", "bold"))
            out.append(f'<line x1="{BB_X - 4}" y1="{y}" x2="{left - 2}" y2="{y}" stroke="#333" stroke-width="1.5"/>')
        else:             # a small tag just right of the board
            x = right + 8
            out.append(f'<rect x="{x}" y="{y - 11}" width="52" height="22" rx="5" fill="#fff" stroke="#333" stroke-width="1.5"/>')
            out.append(text(x + 26, y + 4, f"pin {pin}", 12, "#333", weight="bold"))


def draw_screen(out):
    """The screen face up, its pins at the bottom edge. Only that end fits in the picture."""
    out.append(f'<rect x="{SCR_X}" y="{SCR_TOP}" width="{SCR_W:.1f}" height="{SCR_BOTTOM - SCR_TOP}" fill="#c8102e" stroke="#8a0a1f" stroke-width="2"/>')
    glass_x, glass_bottom = SCR_X + 3 * MM, SCR_BOTTOM - 12 * MM
    out.append(f'<rect x="{glass_x:.1f}" y="{SCR_TOP}" width="{SCR_W - 6 * MM:.1f}" height="{glass_bottom - SCR_TOP:.1f}" fill="#15171c" stroke="#000"/>')
    # A torn edge along the top, to show the screen carries on.
    points = " ".join(f"{SCR_X - 4 + i * 20},{SCR_TOP - 8 + (10 if i % 2 else 0)}" for i in range(int(SCR_W // 20) + 3))
    out.append(f'<polygon points="{SCR_X - 4},{SCR_TOP - 12} {points} {SCR_X + SCR_W + 24:.0f},{SCR_TOP - 12}" fill="#fff"/>')
    out.append(text(SCR_X + SCR_W / 2, SCR_TOP + 70, "the screen, face up, on its own breadboard", 20, "#9aa3b5"))
    out.append(text(SCR_X + SCR_W / 2, SCR_TOP + 98, "(this is its bottom end: the rest is off the picture)", 13, "#727b8c"))
    for x, y in ((SCR_X + 22, SCR_BOTTOM - 22), (SCR_X + SCR_W - 22, SCR_BOTTOM - 22)):
        out.append(f'<circle cx="{x:.1f}" cy="{y}" r="9" fill="#fff" stroke="#8a0a1f" stroke-width="2"/>')
    wired = {wire[0] for wire in WIRES}
    for i, name in enumerate(SCREEN_PINS):
        x = SCR_PIN_X0 + i * P
        used = name in wired
        out.append(f'<rect x="{x - 6}" y="{SCR_PIN_Y - 6}" width="12" height="12" fill="#d4af37" stroke="#7d6a1c"/>')
        out.append(text(x + 4, SCR_PIN_Y - 12, name, 11.5 if used else 10, "#fff" if used else "#f0a3b0",
                        "start", "bold" if used else "normal", rotate=-90))
    out.append(text(SCR_PIN_X0 - 24, SCR_PIN_Y + 4, "pin 1", 10, "#fff", "end"))
    out.append(text(SCR_PIN_X0 + 13 * P + 22, SCR_PIN_Y + 4, "pin 14", 10, "#fff", "start"))


def draw_wire(out, x0, y0, x1, y1, colour, faded, glow):
    path = f"M{x0:.1f},{y0:.1f} C{x0:.1f},{y0 + 80:.1f} {x1:.1f},{y1 - 110:.1f} {x1:.1f},{y1:.1f}"
    opacity = ' opacity="0.22"' if faded else ""
    out.append(f"<g{opacity}>")
    if glow:
        out.append(f'<path d="{path}" fill="none" stroke="#fff27a" stroke-width="15" stroke-linecap="round" opacity="0.9"/>')
    out.append(f'<path d="{path}" fill="none" stroke="#111" stroke-width="8" stroke-linecap="round"/>')
    out.append(f'<path d="{path}" fill="none" stroke="{COLOURS[colour]}" stroke-width="5" stroke-linecap="round"/>')
    out.append(f'<rect x="{x0 - 7}" y="{y0 - 7}" width="14" height="14" rx="2" fill="#111"/>')       # the plug in the screen's breadboard
    out.append(f'<rect x="{x1 - 7}" y="{y1 - 7}" width="14" height="14" rx="2" fill="#111"/>')       # the plug in the hole
    out.append("</g>")


def swatch(out, y, colour):
    out.append(f'<line x1="74" y1="{y - 5}" x2="112" y2="{y - 5}" stroke="#111" stroke-width="9" stroke-linecap="round"/>')
    out.append(f'<line x1="74" y1="{y - 5}" x2="112" y2="{y - 5}" stroke="{COLOURS[colour]}" stroke-width="6" stroke-linecap="round"/>')


def finish(out, height, width=WIDTH):
    out.insert(0, f'<rect width="{width}" height="{height}" fill="#fff"/>')
    out.insert(0, f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}">')
    out.append("</svg>")
    return "\n".join(out), height


def build_wiring(step=None):
    """The breadboard picture. step None is the finished thing; 1 and 2 are the steps."""
    out = [text(WIDTH / 2, 48, STEP_TITLES[step], 26, weight="600")]
    shown = [wire for wire in WIRES if step is None or wire[4] <= step]
    used_pins = {wire[1] for wire in shown} | {pin for pin, _ in PROBE}
    draw_screen_board(out, [SCREEN_PINS.index(wire[0]) for wire in shown])
    draw_screen(out)
    top_cols = [pico_hole(wire[1])[0] for wire in shown if wire[1] > 20]
    bottom_cols = [wire[1] for wire in shown if wire[1] <= 20]
    draw_breadboard(out, top_cols, bottom_cols + [pin for pin, _ in PROBE])
    draw_pico(out, used_pins)
    # The probe's wires leave off the bottom of the picture.
    for pin, colour in PROBE:
        x, y, end = col_x(pin), ROW_Y["a"], BB_Y + BB_H + 34
        out.append(f'<g opacity="0.55"><line x1="{x}" y1="{y}" x2="{x}" y2="{end}" stroke="#111" stroke-width="8" stroke-linecap="round"/>'
                   f'<line x1="{x}" y1="{y}" x2="{x}" y2="{end}" stroke="{COLOURS[colour]}" stroke-width="5" stroke-linecap="round"/>'
                   f'<rect x="{x - 7}" y="{y - 7}" width="14" height="14" rx="2" fill="#111"/></g>')
    out.append(text(col_x(3) + 22, BB_Y + BB_H + 30, "to the debug probe (already wired)", 13, "#555", "start"))
    # Earlier steps' wires first and faded, so the new ones sit on top.
    for wire in sorted(shown, key=lambda w: (step is not None and w[4] == step, WIRES.index(w))):
        name, pin, colour, _, wire_step = wire
        col, _ = pico_hole(pin)
        x0 = SCR_PIN_X0 + SCREEN_PINS.index(name) * P
        draw_wire(out, x0, B2_ROWS[0], col_x(col), ROW_Y["j"] if pin > 20 else ROW_Y["a"], colour,
                  faded=step is not None and wire_step != step, glow=step is not None and wire_step == step)

    # The names printed along the top go on last, each right above its holes. One with a wire gets a
    # white tag, so the wire can't hide it.
    # The names printed along the bottom again, on tags, for the columns with a wire.
    for pin in bottom_cols + [pin for pin, _ in PROBE]:
        x, y = col_x(pin), ROW_Y["a"] + 28
        out.append(f'<rect x="{x - 11}" y="{y - 12}" width="22" height="16" rx="4" fill="#fff" stroke="#333" stroke-width="1.2"/>')
        out.append(text(x, y, board_label(pin, False), 11, "#111", weight="bold"))
    wired_cols = set(top_cols)
    for col in range(1, COLS + 1):
        x, y = col_x(col), ROW_Y["j"] - 22
        if col in wired_cols:
            out.append(f'<rect x="{x - 11}" y="{y - 12}" width="22" height="16" rx="4" fill="#fff" stroke="#333" stroke-width="1.2"/>')
            out.append(text(x, y, board_label(col, True), 11, "#111", weight="bold"))
        else:
            out.append(text(x, y, board_label(col, True), 11, "#777"))

    y = BB_Y + BB_H + 96
    out.append(text(64, y, "The wires" if step is None else "The new wires", 20, anchor="start", weight="600"))
    for name, pin, colour, what, wire_step in WIRES:
        if step is not None and wire_step != step:
            continue
        y += 31
        col, _ = pico_hole(pin)
        swatch(out, y, colour)
        out.append(text(128, y, f"<tspan font-weight='bold'>Screen {name}</tspan> to hole {hole_words(pin)}"
                                f" (Pico pin {pin}, {pico_name(pin)}): {what}.", 15, anchor="start"))
    y += 40
    notes = [
        ("warn", "Unplug both USB cables before touching a wire."),
        ("warn", "The hole at 5V goes to the screen\u2019s VCC and nowhere else: 5V on a GP pin can break the Pico."),
        (None, "The names along the breadboard\u2019s edges are the ones printed on it. A number is a GP pin: 19 is GP19."),
        (None, "At the screen, each wire goes in a hole in line with its pin (shaded). The screen is face up with its pins"),
        (None, "toward the Pico, so VCC is on the left. Check against the names on its back (the other picture)."),
        (None, "The G between 18 and 17 is a ground in the middle of the signal wires: skip it. Any colour of wire works."),
        (None, "Shaded: the holes joined to a pin in use. A wire can go in line i or j of the same column."),
    ]
    for kind, words in notes:
        if kind == "warn":
            out.append(f'<polygon points="74,{y + 2} 112,{y + 2} 93,{y - 26}" fill="#ffd400" stroke="#222" stroke-width="2" stroke-linejoin="round"/>')
            out.append(text(93, y - 3, "!", 16, weight="bold"))
            out.append(text(128, y - 4, words, 15, "#b00020", "start", "bold"))
            y += 38
        else:
            out.append(text(64, y, words, 14, "#333", "start"))
            y += 24
    return finish(out, round(y + 16))


def build_screen_pins():
    """The back of the screen, as it looks lying face down with its pins at the top."""
    width = 900
    board_w = 440
    mm = board_w / 61.74
    pitch = 2.54 * mm
    board_h = 108.04 * mm
    bx, by = (width - board_w) / 2, 300
    out = [text(width / 2, 48, "The big screen\u2019s pins, from the back", 26, weight="600"),
           text(width / 2, 78, "As it looks lying face down, pins at the top. Pin 1 (VCC) is nearest the left corner.", 15, "#444")]
    out.append(f'<rect x="{bx}" y="{by}" width="{board_w}" height="{board_h:.1f}" rx="4" fill="#c8102e" stroke="#8a0a1f" stroke-width="2"/>')
    for cx, cy in ((22, 22), (board_w - 22, 22), (22, board_h - 22), (board_w - 22, board_h - 22)):
        out.append(f'<circle cx="{bx + cx}" cy="{by + cy:.1f}" r="9" fill="#fff" stroke="#8a0a1f" stroke-width="2"/>')
    # The 14 pins on their yellow strip, each with its number and name standing above it.
    x0 = bx + 0.445 * board_w - 6.5 * pitch
    out.append(f'<rect x="{x0 - pitch / 2:.1f}" y="{by - 8}" width="{14 * pitch:.1f}" height="20" fill="#f4d000" stroke="#b39a00"/>')
    wired = {wire[0] for wire in WIRES}
    for i, name in enumerate(SCREEN_PINS):
        x = x0 + i * pitch
        colour = "#1d7a35" if name in wired else "#c46a00" if name in LATER else "#8a8a8a"
        out.append(f'<rect x="{x - 2.5:.1f}" y="{by - 40}" width="5" height="46" fill="#b9b9b9" stroke="#777" stroke-width="0.7"/>')
        out.append(f'<circle cx="{x:.1f}" cy="{by - 54}" r="8.5" fill="{colour}"/>')
        out.append(text(x, by - 50, i + 1, 10, "#fff", weight="bold"))
        out.append(text(x + 5, by - 70, name, 15, colour, "start", "bold", rotate=-90))
        out.append(text(x + 3, by + 22, name, 6.5, "#fff", "end", rotate=-90))       # as printed on the board, tiny
    # Things on the board that help tell which way up it is.
    out.append(f'<rect x="{bx + 0.46 * board_w}" y="{by + 0.13 * board_h:.1f}" width="26" height="34" fill="#111"/>')
    out.append(text(bx + 0.90 * board_w, by + 0.52 * board_h, "4.0  TFT  SPI  480X320  V1.1", 15, "#fff", rotate=-90))
    sx, sy, sw, sh = bx + 0.07 * board_w, by + 0.44 * board_h, 0.29 * board_w, 0.29 * board_h
    out.append(f'<rect x="{sx:.1f}" y="{sy:.1f}" width="{sw:.1f}" height="{sh:.1f}" rx="3" fill="#cfd3d6" stroke="#8d9296" stroke-width="2"/>')
    out.append(text(sx + sw / 2, sy + sh / 2 - 4, "SD card", 14, "#555"))
    out.append(text(sx + sw / 2, sy + sh / 2 + 14, "slot", 14, "#555"))
    hx0 = bx + 0.445 * board_w
    for i, name in enumerate(SD_HOLES):
        x = hx0 + i * pitch
        out.append(f'<circle cx="{x:.1f}" cy="{by + board_h - 16:.1f}" r="5" fill="#fff" stroke="#d4af37" stroke-width="2.5"/>')
        out.append(text(x + 4, by + board_h - 28, name, 11, "#fff", "start", rotate=-90))

    y = by + board_h + 50
    for colour, words in (("#1d7a35", "Pins 1 to 9: wired. Pin 9, SDO(MISO), is the screen talking back to the Pico."),
                          ("#8a8a8a", "Pins 10 to 14, the T_ pins: the touch layer. Not used.")):
        out.append(f'<circle cx="88" cy="{y - 5:.1f}" r="9" fill="{colour}"/>')
        out.append(text(110, y, words, 15, anchor="start"))
        y += 30
    out.append(f'<circle cx="88" cy="{y - 5:.1f}" r="6" fill="#fff" stroke="#d4af37" stroke-width="3"/>')
    out.append(text(110, y, "The four SD_ holes: the SD card slot\u2019s own wires. No pins fitted. Not used.", 15, anchor="start"))
    y += 38
    out.append(text(64, y, "Turned face up with the pins toward you, the order flips: VCC is then on the left, as the breadboard", 14, "#333", "start"))
    out.append(text(64, y + 22, "picture shows.", 14, "#333", "start"))
    return finish(out, round(y + 44), width)


DIAGRAMS = {
    "screen_pins": build_screen_pins,
    "wiring": lambda: build_wiring(None),
    "wiring_step1": lambda: build_wiring(1),
    "wiring_step2": lambda: build_wiring(2),
    "wiring_step3": lambda: build_wiring(3),
}


def find_browser():
    for path in (r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
                 r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
                 r"C:\Program Files\Google\Chrome\Application\chrome.exe"):
        if Path(path).exists():
            return path
    for name in ("msedge", "google-chrome", "chromium", "chrome"):
        if shutil.which(name):
            return shutil.which(name)
    return None


def make_png(svg_path, png_path, height, width=WIDTH):
    browser = find_browser()
    if not browser:
        print("no Edge or Chrome found, so no PNG (the SVG is fine on its own)")
        return
    png_path.unlink(missing_ok=True)   # so a PNG left from before can't pass for a new one
    for _ in range(3):                 # Edge now and then returns without writing it: try again
        # Its own throwaway profile: without one, a browser already open can take the job and write nothing.
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:
            subprocess.run([browser, "--headless", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=2",
                            f"--user-data-dir={profile}", f"--window-size={width},{height}", f"--screenshot={png_path}",
                            svg_path.as_uri()], capture_output=True)
            for _ in range(20):
                if png_path.exists():
                    break
                time.sleep(0.5)
        if png_path.exists():
            break
    if not png_path.exists():
        raise SystemExit(f"the browser didn't write {png_path}")
    print(f"wrote {png_path}")


def main():
    only = set(sys.argv[1:])
    unknown = only - set(DIAGRAMS)
    if unknown:
        raise SystemExit(f"no such diagram: {', '.join(sorted(unknown))}")
    OUT.mkdir(exist_ok=True)
    for name, build in DIAGRAMS.items():
        if only and name not in only:
            continue
        svg, height = build()
        svg_path = OUT / f"{name}.svg"
        svg_path.write_text(svg, encoding="utf-8", newline="\n")
        print(f"wrote {svg_path}")
        make_png(svg_path, OUT / f"{name}.png", height)


if __name__ == "__main__":
    main()
