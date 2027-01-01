# The Pico 2 W

The board this project runs on: what it is, its pins, and how it's wired here. The screens have their own page:
[screens.md](screens.md).

## Official documents

- The pin picture: https://datasheets.raspberrypi.com/picow/pico-2-w-pinout.pdf
- The board's datasheet: https://datasheets.raspberrypi.com/picow/pico-2-w-datasheet.pdf
- The chip's datasheet (RP2350): https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf
- The Pico pages: https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html
- The Debug Probe pages: https://www.raspberrypi.com/documentation/microcontrollers/debug-probe.html

## What it is

| | | How we know |
|---|---|---|
| Chip | RP2350 | The debugger reports "RP2350 rev 2" |
| Cores | Two ARM (Cortex-M33) and two RISC-V; a build uses one pair. We use ARM | The debugger finds both ARM cores |
| Speed | 150,000,000 Hz (150 MHz) system clock | Measured: the hello-world prints it |
| RAM | 520 KiB: a main block of 512 KiB and two side blocks of 4 KiB (the stacks go there) | The build's memory map |
| Flash | 4,096 KiB (4 MB), a W25Q32 chip | The debugger reports it when flashing |
| Wireless | A separate chip (CYW43439) for Wi-Fi and Bluetooth. Not used, except that the onboard LED hangs off it | The SDK's firmware name, `w43439` |
| Floating point | The ARM cores have hardware for it (single precision); the RISC-V cores have none | The SDK's build settings |

Where the memory goes in our build, byte by byte: [memory-report.txt](memory-report.txt).

## The pins

Looking down on the Pico with the USB socket at the top and the chips facing you. Pin 1 is top left; the numbers
run down the left side and back up the right. The layout is the same as every other Pico's.

```
   Used for            Name   Pin              Pin   Name       Used for
                                   +--[USB]--+
   probe UART: Pico    GP0      1  |o       o|  40   VBUS       screen VCC (5V from USB)
     talks (yellow)
   probe UART: Pico    GP1      2  |o       o|  39   VSYS
     listens (orange)
   probe UART: GND     GND      3  |o       o|  38   GND        screen GND
     (black)
                       GP2      4  |o       o|  37   3V3_EN
                       GP3      5  |o       o|  36   3V3(OUT)
   screen SDO (later)  GP4      6  |o       o|  35   ADC_VREF
                       GP5      7  |o       o|  34   GP28
                       GND      8  |o       o|  33   GND
                       GP6      9  |o       o|  32   GP27
                       GP7     10  |o       o|  31   GP26
                       GP8     11  |o       o|  30   RUN
                       GP9     12  |o       o|  29   GP22
                       GND     13  |o       o|  28   GND
                       GP10    14  |o       o|  27   GP21       screen LED (backlight)
                       GP11    15  |o       o|  26   GP20       screen RESET
                       GP12    16  |o       o|  25   GP19       screen SDI (MOSI)
                       GP13    17  |o       o|  24   GP18       screen SCK
                       GND     18  |o       o|  23   GND
                       GP14    19  |o       o|  22   GP17       screen CS
   the light's button  GP15    20  |o       o|  21   GP16       screen DC/RS
                                   +---------+

   debug (the probe's D socket): three pins marked DEBUG in the middle of the board, just above the
   metal can of the wireless chip. Left to right with the USB socket at the top: SWCLK, GND, SWDIO.
```

Checked against the official pin picture on 31 Dec 2026: all 40 pins and the debug pins agree. The official
picture is still the one to trust if they ever differ.

The official picture also shows what else each pin can do. The ones that matter here: GP0 and GP1 are UART0's
talk and listen pins; GP18 and GP19 are SPI0's clock and data-out pins; GP4 is one of SPI0's data-in pins.

### Good to know

- **The ground pins** (3, 8, 13, 18, 23, 28, 33, 38) have squared-off pads on the board's edge; the rest are
  rounded. A quick way to find your place when counting.
- **GP pins are 3.3V only.** VBUS (pin 40) is 5V from the USB cable: power only, never to a GP pin.
- **3V3(OUT)** (pin 36) is the Pico's own 3.3V supply, for powering small things.
- **RUN** (pin 30): connect it to ground for a moment to restart the Pico.
- **The debug pins** are separate from the 40 pins: three in the middle of the board, marked DEBUG.
- **The onboard LED** isn't on any of these pins: it's on the wireless chip, so the wireless chip's driver has to
  be started before the LED can be switched.

## What's wired, and what's tested

Unplug both USB cables before moving any wire.

### The debug probe

The probe has two sockets: **D** (debug: puts programs on, lets a debugger look inside) and **U** (UART: carries
the program's printed messages).

| Probe socket | Probe wire | Goes to on the Pico 2 W | Tested? |
|---|---|---|---|
| D | The 3-pin cable | The Pico's 3-pin debug connector (SWCLK, GND, SWDIO) | **Yes, 31 Dec 2026:** programs go on through it |
| U | Orange (probe talks) | GP1, pin 2 (the Pico listens here) | Wired; not tested (nothing is sent to the Pico yet) |
| U | Yellow (probe listens) | GP0, pin 1 (the Pico talks here) | **Yes, 31 Dec 2026:** the hello lines arrive on the probe's port |
| U | Black (GND) | GND, pin 3 | **Yes, 31 Dec 2026** |

If the wires are on and nothing arrives, swap orange and yellow: it does no harm to try.

UART is two signal wires, one for each direction (one side's "talk" goes to the other side's "listen"), plus a
shared ground. "115200 baud" is the speed, 115,200 bits a second; both ends must be set the same.

### The screen

Wired and working (31 Dec 2026): the table and the reasons are in [IDEA.md](IDEA.md), the breadboard pictures
in [wiring.md](wiring.md), and the screen's own pins in
[screens.md](screens.md).

## Putting a program on, and seeing its messages

- **Through the probe:** the "Flash" task in VS Code. It worked when the output ended "Programming Finished",
  "Verified OK", "Resetting Target".
- **Without the probe:** hold the BOOTSEL button while plugging in the Pico's USB, and copy
  `build/pi_spi_ram.uf2` onto the drive that appears.
- **Messages:** a serial monitor at 115200 baud. The program prints to the Pico's own USB and to the
  probe's UART; both work. The port names (COM numbers) differ from PC to PC.
- **An error to ignore:** OpenOCD (the program that talks to the probe) may print "could not get configuration
  descriptor" for some other USB device on the PC while it looks for the probe. It appears on working runs too.
- **"unable to find a matching CMSIS-DAP device"** means the probe itself isn't plugged in or powered.
