# Sound boards

The Pico has no sound output, so sound leaves it through a small sound board. Two kinds are to be tried
([PLAN.md](PLAN.md)). Both kinds of board and the speakers are ordered (1 Jan 2027, due Sunday 3 January).
**Neither is wired or tested yet:** everything here is from makers' pages, read
1 Jan 2027, unless it says otherwise. Sources are at the bottom.

## How the Pico talks to them: I2S

Both boards take sound as **I2S**: numbers sent down three signal wires. (The name looks like I2C, the two-wire
bus the little OLED screens use, but it's a different thing.)

| Wire | What it does | Other names for it |
|---|---|---|
| Bit clock | Ticks once for every bit, like the screen's SCK | BCK, BCLK |
| Left/right clock | Says whether the number now arriving is for the left speaker or the right | LRC, LCK, LRCK, WSEL |
| Data | The sound itself, one bit per tick | DIN |

The Pico has no I2S unit of its own. It makes the three signals with its programmable pin hardware (PIO), on
any free pins, at 3.3V: safe for both boards, and neither board sends a signal back.

## Board 1: PCM5102A (stereo, into a powered speaker)

A chip that turns the numbers into two ordinary sound signals, left and right, at "line level": the quiet
signal a powered speaker or a hi-fi input expects. It has a 3.5 mm socket. **It can't drive headphones or a
bare speaker** (Adafruit: "the output is for no less than 1K ohm loads").

It comes in two common shapes, with different names printed on the same pins:

| What the pin is | Adafruit's board | The cheap purple "GY-PCM5102" board |
|---|---|---|
| Power in | VIN: 3.3 to 5V | VIN: 3.3 to 5.5V (the shop listing's figure, untested) |
| Ground | GND | GND |
| Bit clock | BCK | BCK |
| Left/right clock | WSEL | LCK on the front, LRCK on the back |
| Data | DIN | DIN |
| Main clock (not needed) | MCK: leave unconnected | SCK: must be joined to ground |
| Mute | MU: low is silent | XSMT |
| Other settings (filter, de-emphasis, format) | FIL, DE, FM: the defaults are right | FLT, DEMP, FMT |

The purple board's names are as printed on it, read from the shop listing's photos (1 Jan 2027).

- **Signals are 3.3V only** on Adafruit's board, which is what the Pico gives.
- Sound numbers can be 16, 24 or 32 bits; the chip works out which by itself.
- **The purple board's catch:** it has four solder pads on the back that must be set before it makes any sound,
  and some arrive unset. One guide's setting: 1 = L, 2 = L, 3 = H, 4 = L. That may mean a dab of solder. From
  memory, not from the pages read: the four are the filter, de-emphasis, mute and format, and "3 = H" is "not
  muted". Adafruit's board needs no soldering beyond its header pins.
- **The purple board's pads, from the listing's photo of the back:** four groups marked H1L, H2L, H3L and H4L,
  each three tiny pads in a row (H side, middle, L side). A blob of solder joining the middle to one side sets
  it. They look bare in the photo: check the real boards.
- **The purple board's second row of holes** (nine, along the long edge): FLT, DEMP, XSMT, FMT, A3V3, AGND,
  ROUT, AGND, LROUT. It can stay without pins: the sound also comes out of the 3.5 mm socket. **A3V3 is an
  output** (3.3V the board makes for itself): never join it to the Pico's 3V3 pin.

## Board 2: MAX98357A (its own amplifier, driving a bare speaker)

A chip that takes the same numbers and drives a loudspeaker directly. One channel: by default it plays left
and right mixed together. Screw terminals for the speaker's two wires.

| Pin | What it does |
|---|---|
| Vin | Power, 2.5 to 5.5V. More volts, more loudness |
| GND | Ground |
| BCLK | Bit clock |
| LRC | Left/right clock |
| DIN | Data |
| GAIN | How loud. Unconnected: the middle setting (9 dB). Joined to ground is louder (12 dB), to Vin quieter (6 dB) |
| SD | Off switch and channel choice. Joined to ground: off. Left alone on a 5V supply: left and right mixed |

- Signals "can be 3.3-5V logic": the Pico's 3.3V is fine even with the board powered from 5V.
- **Speaker:** a moving-coil loudspeaker of 4 ohms or more. Power it can give (the maker's figures): at 5V,
  2.5 W into 4 ohms or 1.4 W into 8; at 3.3V, 1.0 W into 4 ohms or 0.6 W into 8.
- **The speaker's two wires go only to the board's two terminals.** Neither is ground (they are "bridge-tied"),
  so never join one to ground or to anything else. It is not for feeding another amplifier or a powered speaker.
- **Power to watch:** flat out at 5V it can draw 650 mA, more than a USB port has to give with the screen's
  light on as well. An 8 ohm speaker and modest volume (the program sets the volume) keep it well under. How
  much it really draws: to be measured.
- Which sample rates it accepts wasn't on the page read. From memory: 8 to 96 thousand a second.

## What to buy

| Thing | Notes |
|---|---|
| A PCM5102A board | **Chosen (Russell, 1 Jan 2027): a pack of three purple boards**, two of them spares for soldering practice. Header pins from Russell's spares (the standard 2.54 mm spacing). Adafruit's needs no jumper soldering but costs about as much for one |
| A MAX98357A board | **Ordered (1 Jan 2027): a pack of three purple copies** of Adafruit's board, each with a 7-pin header strip and a screw terminal to solder on (nine joints a board). Pin names to be checked against the table above when they arrive |
| A small speaker | **Ordered (1 Jan 2027): a pack of four, 8 ohms 3 W** (the listing's figures), each sealed in its own small plastic box, with red and black wires attached. The wires end in a small white plug that fits nothing here: snip it off and strip the ends for the screw terminal |
| A 3.5 mm lead | From the first board to the powered speaker. Russell has one |
| Jumper wires | Five for each board. Russell has them |

Both boards usually come with their header pins loose: **they need soldering on** to go in a breadboard,
unless the listing says "pre-soldered".

## Pins on the Pico (proposed, untested)

Free pins next to each other on the Pico's left side, away from the screen's wires. One board at a time at
first, on the same three pins.

| Signal | Pico pin | Physical pin |
|---|---|---|
| Data (DIN) | GP10 | 14 |
| Bit clock (BCK / BCLK) | GP11 | 15 |
| Left/right clock (LCK / WSEL / LRC) | GP12 | 16 |
| Ground | GND | 13 |
| Power, PCM5102A | 3V3 | 36 |
| Power, MAX98357A | VBUS (5V, straight from the USB) | 40 |

The 5V goes only to the amplifier board's Vin, never to a Pico GPIO pin. The full wiring, hole by hole, comes
when the boards are here ([wiring.md](wiring.md)).

## Sources

- Adafruit, "PCM510x I2S DAC": https://learn.adafruit.com/adafruit-pcm510x-i2s-dac
- Adafruit, "MAX98357 I2S Class-D Mono Amp", pinouts: https://learn.adafruit.com/adafruit-max98357-i2s-class-d-mono-amp/pinouts
- mt32-pi wiki, "GY-PCM5102 DAC module": https://github.com/dwhinham/mt32-pi/wiki/GY-PCM5102-DAC-module
