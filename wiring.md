# Wiring, on a breadboard

How the big screen is wired to the Pico 2 W, drawn the way it looks on a breadboard from above.

**Not wired or tested yet** (drawn 31 Dec 2026). The pin names are checked against the labels on the real screen
([screens.md](screens.md)); which wire goes where is the plan from [IDEA.md](IDEA.md).

**Before touching any wire: unplug both USB cables,** the Pico's and the debug probe's.

## The screen's pins

The back of the screen, lying face down with its pins at the top: the way its labels read.

![The back of the screen: its 14 pins numbered and named, the SD card slot and its four holes](diagrams/screen_pins.png)

| Pin | Label | Wired? |
|---|---|---|
| 1 | VCC | Yes |
| 2 | GND | Yes |
| 3 | CS | Yes |
| 4 | RESET | Yes |
| 5 | DC/RS | Yes |
| 6 | SDI(MOSI) | Yes |
| 7 | SCK | Yes |
| 8 | LED | Yes |
| 9 | SDO(MISO) | Later |
| 10 to 14 | T_CLK, T_CS, T_DIN, T_DO, T_IRQ | No: the touch layer |
| (four holes) | SD_CS, SD_MOSI, SD_MISO, SD_SCK | No: the SD card slot, no pins fitted |

## The whole thing

Seen from above: the Pico across the breadboard's middle gap with its USB socket off the left end, and the
screen lying face up beyond it, pins toward the breadboard.

![The Pico 2 W on a breadboard with eight coloured wires to the screen's pins](diagrams/wiring.png)

A breadboard hole is named by its letter then its number: **j16** is line j, number 16. The five holes f to j
with the same number are joined together inside, and so are a to e, so a wire in j16 (or i16) is connected to
the Pico pin sitting in h16.

| Screen pin | Screen label | Breadboard hole | Which is Pico pin | What it's for |
|---|---|---|---|---|
| 1 | VCC | j1 | 40, VBUS | Power for the screen: 5V from the USB cable |
| 2 | GND | j3 | 38, GND | Ground, the shared "zero" |
| 3 | CS | j19 | 22, GP17 | "I'm talking to you" |
| 4 | RESET | j15 | 26, GP20 | Restarts the screen's chip |
| 5 | DC/RS | j20 | 21, GP16 | Says whether a byte is a command or picture data |
| 6 | SDI(MOSI) | j16 | 25, GP19 | The data, Pico to screen |
| 7 | SCK | j17 | 24, GP18 | The clock that times each bit |
| 8 | LED | j5 | 36, 3V3(OUT) | Backlight, always on |

## Step by step

Three wires, then five: the new ones glow, the ones already in are faded.

![Step 1: the three power wires](diagrams/wiring_step1.png)

![Step 2: the five signal wires](diagrams/wiring_step2.png)

## Take care

- **j1 is 5V.** It goes to the screen's VCC and nowhere else. The Pico's numbered GP pins take 3.3V only: 5V on
  one of them can break the Pico.
- **j1 and j2 are both power pins, side by side** (VBUS and VSYS). The screen's wire goes in j1.
- **j18 is a ground, in the middle of the signal wires:** j15, j16, j17, skip j18, then j19 and j20.
- **Read the names on the back of the screen before pushing a wire on.** Face up with the pins toward you, VCC
  is on the left; turn the screen round and it's on the right.
- The wire colours are only the picture's: any colour works. Red for VCC and black for GND make mistakes easier
  to spot.

## What the pictures assume

- **The Pico starts at number 1,** USB socket off the end. Its pins go in lines c and h (it only fits that way:
  its two rows of pins are 7 holes apart). If yours starts further along, add the difference to every number.
- **The screen's wires have a socket on one end,** pushed onto the screen's pins, and a pin on the other for the
  breadboard. The other way is the screen's own pins pushed into a longer breadboard, each pin on its own
  number; that isn't drawn. Open question in [PLAN.md](PLAN.md).
- **The breadboard is drawn with 30 numbers.** A longer one is the same, with more to the right.

## The debug probe

Already wired, and unchanged by any of this ([pico2w.md](pico2w.md) has the detail): its three message wires are
in holes a1, a2 and a3 (GP0, GP1, GND), and its debug plug goes on the three pins marked DEBUG in the middle of
the Pico, which aren't on the breadboard at all.

## Later: the screen talking back

SDO(MISO), screen pin 9, is planned to go to GP4: Pico pin 6, so **hole a6 or b6.** Not until it's been checked
that the screen sends 3.3V on that pin and not 5V ([PLAN.md](PLAN.md)).

## After wiring

Plug both USB cables back in. The backlight should light straight away, before any new program: a blank glow
means the power and LED wires are right.

## Changing the pictures

They're drawn by `python tools/draw_wiring.py` from a short list of wires at the top of that file, into
`diagrams/` (an SVG and a PNG each). Change the list, run it, and the pictures follow.
