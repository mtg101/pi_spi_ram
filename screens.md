# The screens

What the shop listings say about the two kinds of screen, read from saved copies of the pages on 31 Dec 2026.
**Everything here is "as listed": nothing is measured or tested yet.** The pictures it was read from are in
`reference/` on Russell's PC (not in git: they're the sellers' and customers' pictures).

## The big one: LAFVIN 4.0" TFT (Amazon UK B0CQ87KN3Q)

| | |
|---|---|
| Size and dots | 4.0", 480x320 |
| Colours | RGB, 65K (16 bits a dot) |
| Chip | ST7796S |
| Connection | 4-wire SPI |
| Power (VCC) | 3.3V to 5V |
| Touch | Resistive, with a stylus. The touch chip is marked XPT2046 in the picture of the back |
| SD card | A slot on the back, with its own 4 pads on the far edge: SD_CS, SD_MOSI, SD_MISO, SD_SCK |
| Board | 61.74 x 108.04 mm; picture area 55.68 x 83.52 mm; 71 g; printed "4.0'' TFT SPI 480X320 V1.1" |

### Its 14 pins, in order

Pin 1 (VCC) is at the end marked on the board; the labels are printed on the back.

| Pin | Label | What the listing says | Used at first? |
|---|---|---|---|
| 1 | VCC | 5V/3.3V power input | Yes |
| 2 | GND | Ground | Yes |
| 3 | CS | Chip select, low to enable | Yes |
| 4 | RESET | Reset, low to reset | Yes |
| 5 | DC/RS | Command or data (see the warning below) | Yes |
| 6 | SDI(MOSI) | Data into the screen | Yes |
| 7 | SCK | Clock | Yes |
| 8 | LED | Backlight: high is lit; connect to 3.3V for always on | Yes |
| 9 | SDO(MISO) | Data out of the screen; not needed if nothing is read back | No |
| 10 | T_CLK | Touch clock | No |
| 11 | T_CS | Touch chip select, low to enable | No |
| 12 | T_DIN | Touch data in | No |
| 13 | T_DO | Touch data out | No |
| 14 | T_IRQ | Touch interrupt, low when touched | No |

This order matches the wiring table in [IDEA.md](IDEA.md).

### Things to know

- **DC/RS: the listing is probably the wrong way round.** It says "high level: command, low level: data". The
  usual rule for this family of chips is the opposite: low for a command, high for data. Start with the usual rule;
  if the screen stays blank at the first-picture step, this is the first thing to swap.
- **Backlight straight onto 3.3V** is what the listing itself suggests, as IDEA.md plans.
- **There's a small jumper marked J1** by the power chip on the back. Not explained in the listing. A guess, from
  the small screen below which labels its own: it is for running the board from 3.3V instead of 5V. Leave it alone.
- **The seller's example code** (seen in a customer's picture) is Arduino code using libraries called LCDWIKI_GUI,
  LCDWIKI_SPI and LCDWIKI_TOUCH, in a pack called "4.0inch_SPI_Module". So the board looks like the LCD Wiki
  4.0" SPI module, whose pages should have the chip's start-up commands. Not fetched yet.

## The small ones: DollaTek 1.8" TFT (Amazon UK B07F9JH2LN), two bought

| | |
|---|---|
| Size and dots | 1.8", 128x160 |
| Colours | 65K |
| Chip | ST7735 |
| Connection | SPI |
| Board | 5 x 4.3 x 1.3 cm, printed "1.8 SPI 128X160" and "1.8 TFT MODULE" |
| Touch | None |
| SD card | A slot on the back, on a separate row of 16 holes with no pins fitted |

### Its 8 pins, in order (the fitted yellow header)

| Pin | Label | What it is |
|---|---|---|
| 1 | RST | Reset |
| 2 | CS | Chip select |
| 3 | D/C | Command or data |
| 4 | DIN | Data into the screen (MOSI) |
| 5 | CLK | Clock |
| 6 | VCC | Power |
| 7 | BL | Backlight |
| 8 | GND | Ground |

### Things to know

- **Power jumper J1,** printed on the back: "VCC=5V: J1 OPEN" and "VCC=3V: J1 SHORT". As delivered it's presumably
  open (for 5V); check before wiring.
- No way to read data back on the 8-pin header (no MISO pin), which is fine: nothing needs reading.
- The other row (16 holes) repeats the screen's pins and adds the SD card's (CS, MOSI, MISO, CLK).
