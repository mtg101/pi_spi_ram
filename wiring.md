# Wiring, on a breadboard

How the big screen is wired to the Pico 2 W, drawn the way it looks on a breadboard from above.

**Wired and tested, 31 Dec 2026:** with the first eight wires the screen fills red, green and blue, each the right
colour. The pin names match the labels on the real screen ([screens.md](screens.md)); the same wiring as a
plain table is in [IDEA.md](IDEA.md).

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
| 9 | SDO(MISO) | Yes (the ninth wire: step 3) |
| 10 to 14 | T_CLK, T_CS, T_DIN, T_DO, T_IRQ | No: the touch layer |
| (four holes) | SD_CS, SD_MOSI, SD_MISO, SD_SCK | No: the SD card slot, no pins fitted |

## The whole thing

Seen from above: the Pico across its breadboard's middle gap with its USB socket off the left end, and beyond
it the screen, lying face up on a second breadboard of its own, pins toward the Pico.

![The Pico 2 W on a breadboard with nine coloured wires to the screen's pins](diagrams/wiring.png)

The Pico's breadboard is the kind made for a Pico: along both edges it has a short name printed for each Pico
pin, not numbers. **A number is a GP pin** (19 is GP19); TX and RX are GP0 and GP1; G is a ground; 5V is VBUS,
Vs is VSYS, 3e is 3V3_EN, Rn is RUN. Past the Pico's end the names turn into plain numbers, 21 to 30.

A hole is named here by its line and the name printed at the end of its column: **j at 19** is line j, in the
column marked 19. The five holes f to j of a column are joined together inside, and so are a to e, so a wire in
j at 19 (or i at 19) is connected to the Pico pin sitting in line h of that column.

At the screen's end, each wire goes into the screen's breadboard in a hole in line with the screen's pin.

| Screen pin | Screen label | Breadboard hole | Which is Pico pin | What it's for |
|---|---|---|---|---|
| 1 | VCC | j at 5V | 40, VBUS | Power for the screen: 5V from the USB cable |
| 2 | GND | j at G (label 3 along) | 38, GND | Ground, the shared "zero" |
| 3 | CS | j at 17 | 22, GP17 | "I'm talking to you" |
| 4 | RESET | j at 20 | 26, GP20 | Restarts the screen's chip |
| 5 | DC/RS | j at 16 | 21, GP16 | Says whether a byte is a command or picture data |
| 6 | SDI(MOSI) | j at 19 | 25, GP19 | The data, Pico to screen |
| 7 | SCK | j at 18 | 24, GP18 | The clock that times each bit |
| 8 | LED | j at 21 | 27, GP21 | Backlight: the Pico switches it on and off |
| 9 | SDO(MISO) | a at 4 (label 6 along, on the TX/RX edge) | 6, GP4 | The screen's answers, screen to Pico |

## The button for the screen's light

A push button turns the screen's backlight off and on, whatever the program is showing (moved, added
and tested 1 Jan 2027: one press darkens the screen, the next lights it).

- **The LED wire moved** from 3V3 to GP21: **j at 21**, the column next to RESET's at 20. Measured first with a
  multimeter: the LED pin takes 2.4 thousandths of an amp, which a Pico pin can give.
- **The button** sits anywhere on the breadboard, between ground and GP15. It isn't in the pictures.

| Button leg | Breadboard hole | Which is Pico pin |
|---|---|---|
| One side | Any hole in a column marked G | Ground |
| The other side | a at 15 (the last column on the TX/RX edge) | 20, GP15 |

No resistor is needed: the Pico holds the pin gently at 3.3V from inside, and the button pulls it to ground.

## Step by step

Three wires, then five: the new ones glow, the ones already in are faded.

![Step 1: the three power wires](diagrams/wiring_step1.png)

![Step 2: the five signal wires](diagrams/wiring_step2.png)

Then one more, for the screen to answer back:

![Step 3: the wire for reading back](diagrams/wiring_step3.png)

## Take care

- **The hole at 5V is 5V.** It goes to the screen's VCC and nowhere else. The Pico's numbered GP pins take 3.3V
  only: 5V on one of them can break the Pico.
- **5V and Vs are both power pins, side by side** (VBUS and VSYS). The screen's wire goes in the one at 5V, the
  first column.
- **There's a G in the middle of the signal wires:** 20, 19, 18, skip the G, then 17 and 16.
- **Read the names on the back of the screen before pushing a wire on.** Face up with the pins toward you, VCC
  is on the left; turn the screen round and it's on the right.
- The wire colours are only the picture's: any colour works. Red for VCC and black for GND make mistakes easier
  to spot.

## What the pictures assume

Drawn from a photo of the real setup (31 Dec 2026):

- **The Pico is at the end of its breadboard,** USB socket off the end, so each pin sits beside its printed
  name. Its pins are in lines c and h.
- **The screen is on a second breadboard,** its pins pushed in, so every wire has a pin on both ends.
- **The printed names in the pictures are the real board's.** Most were read from a photo; the eight hidden
  by wires in it (on the top edge 3V, Vr, 28 and G after 3e, on the bottom edge 3, 4, 5 and the G after
  them) were drawn from the Pico's pin order, and Russell checked them against the board (1 Jan 2027).

## The debug probe

Already wired, and unchanged by any of this ([pico2w.md](pico2w.md) has the detail): its three message wires are
in line a at TX, RX and the first G (GP0, GP1, GND), and its debug plug goes on the three pins marked DEBUG in the middle of
the Pico, which aren't on the breadboard at all.

## The screen talking back

SDO(MISO), screen pin 9, goes to GP4: Pico pin 6, so **line a or b at 4,** the sixth column from the USB end on
the TX/RX edge. It crosses over the Pico to get there.

Checked with a multimeter before wiring (31 Dec 2026, screen powered): VCC 5V; T_IRQ, which rests at the board's
own "high" level, 3.3V; SDO itself about 1V, drifting, because the chip lets go of that wire when it isn't
answering. So the board's signals are 3.3V, safe for a Pico pin. For the first try a resistor (1k to 10k) in the
wire is belt and braces.

## After wiring

Plug both USB cables back in. The screen stays dark until the program starts and switches the backlight on
(since 1 Jan 2027, when the LED wire moved to a Pico pin).

## Changing the pictures

They're drawn by `python tools/draw_wiring.py` from a short list of wires at the top of that file, into
`diagrams/` (an SVG and a PNG each). Change the list, run it, and the pictures follow.
