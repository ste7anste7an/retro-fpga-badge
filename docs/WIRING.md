# Wiring

Target: TU Delft CTF 2026 badge, ESP32-S3-WROOM-1 with **8 MB flash**, and
**AGM AG10KL144H FPGA**. ESP32 GPIO numbers and FPGA Fxx package signals are
separate numbering schemes. Connect grounds together and wire with power off.
The on-board ESP32/FPGA connections already exist; do not add duplicate wires.

## ILI9341 320×240 SPI TFT

The module may be sold as a 2.4-inch **240×320** panel; the firmware uses it in
landscape. It must accept 3.3 V logic. Supply voltage depends on the module's
regulator: use the voltage specified on that module, not an assumed 5 V.

| TFT signal | ESP32 GPIO | Notes |
|---|---:|---|
| SCK / CLK | 41 | SPI clock |
| SDI / MOSI | 42 | Data to TFT |
| CS | 9 | Chip select |
| DC / A0 / RS | 3 | Command/data; strapping pin, do not force at reset |
| RESET / RST | 2 | Hardware reset |
| SDO / MISO | — | Not connected; display writes only |
| GND | GND | Common ground |
| VCC | Module-rated supply | Check module documentation |
| BL / LED control | 21, optional | 3.3 V transistor-control input only |

TRS-80 web settings save SCK/MOSI/CS/DC/RESET and MADCTL orientation for **both**
emulators. Defaults are the pins above and MADCTL **0x28 / decimal 40**.
The LCD runs at 20 MHz. Keep SPI wires short. TFT touch/SD connectors are not
used. GPIO45 is not a recommended replacement because it is a flash-voltage
strapping pin. Saved LCD pins must be unique, from 2, 3, 9, 21, 41, 42, 47, 48.

Optional backlight: wire GPIO21 to a documented transistor BL/EN control input,
replacing a fixed control connection. Keep a separate module supply and ground.
A raw backlight LED supply needs an appropriate driver; do not power it directly
from an ESP32 GPIO. At `/backlight`, enable control and choose brightness.
Control defaults disabled, GPIO21, 100%, active-high; select inverted polarity
if the driver is active-low. Settings are shared and saved. GPIO21 also drives
the badge green LED; alternatives GPIO47/48 share yellow/red LEDs. A TFT signal
pin cannot simultaneously control the backlight.

## VGA and PS/2 (FPGA header J2)

| Badge signal | J2 pin | External connection |
|---|---:|---|
| F38 | 1 | Green video through 270 Ω series resistor |
| F39 | 2 | VGA HSync, DE-15 pin 13 |
| F42 | 3 | VGA VSync, DE-15 pin 14 |
| F43 | 4 | PS/2 clock, through level interface as needed |
| F44 | 5 | PS/2 data, through level interface as needed |
| F46 | 6 | Audio output, through filter below |
| F49 | 7 | Spare |
| GND | Badge GND | VGA grounds, keyboard interface, amplifier ground |

For direct VGA, connect the resistor's other end to **green pin 2**. Connect
VGA pins 5/6/7/8/10 to common ground as appropriate for the adapter. Red pin 1
and blue pin 3 remain disconnected for green-only video. Leave VGA +5 V and
DDC unconnected. Output timing is 640×480, 60 Hz with negative sync.
Use connector pin numbers from the connector's mating-face diagram: viewing
a solder side mirrors the layout.

### Olimex DUINOMITE-IO Rev B

See the [manufacturer schematic](https://www.olimex.com/Products/Duino/Duinomite/DUINOMITE-IO/resources/DUINOMITE-IO-REV-B.pdf).
Check the EXT1 pin-1 marking; do not infer orientation from wire colours.

| EXT1 pin | Signal | Badge connection |
|---|---|---|
| 1 | 3.3 V header net | Not needed for passive VGA |
| 2 | GND | Common ground |
| 3 | KBD_CLK | F43 via PS/2 interface |
| 4 | KBD_DATA | F44 via PS/2 interface |
| 5 | VGA_HSYNC | F39 |
| 6 | VGA_VSYNC | F42 |
| 7 | VIDEO | F38 through 270 Ω resistor |
| 8 | SOUND | Filtered F46 audio path |
| 9 | Keyboard +5 V | Regulated 5 V, never an FPGA signal |
| 10 | VGA_GND | Common ground |

**Rev B ties red, green and blue together on VIDEO.** For green-only output,
use a VGA adapter/cable that connects only green (red/blue signal paths open),
or isolate the green connector pin from VIDEO and wire it separately. The
270 Ω resistor assumes one 75 Ω monitor green termination. The board does
not supply that video attenuation resistor.

### PS/2 voltage levels

The FPGA uses 3.3 V I/O. Power a keyboard according to its rating (normally
5 V) and use a bidirectional open-collector level interface when its data or
clock can rise to 5 V. Use 4.7 kΩ pull-ups to 3.3 V on the FPGA side.

The development board's R1/R2 PS/2 pull-ups were unpopulated, but a keyboard
can have internal 5 V pull-ups. To check: disconnect FPGA clock/data, power
the keyboard, and measure idle KBD_CLK and KBD_DATA to ground. A 5 V reading
requires level shifting. A low/floating reading is inconclusive; it does not
establish that a direct connection is safe. Connect PS/2 keyboards before power-up.

## Audio

F46 is a 3.3 V digital pulse-density output, not an analog speaker driver.
Use this attenuator/reconstruction filter before a **powered amplifier line input**:

```text
F46 ---- 10 kΩ ----+---- 1 µF nonpolar ---- amplifier input
                  |
                  +---- 2.2 kΩ ---- GND
                  |
                  +---- 10 nF ----- GND
```

Keep the ground shared. On an Olimex Rev B the R3/R4 audio footprints can host
10 kΩ series / 2.2 kΩ shunt resistors; add 10 nF at their output node to ground
and a 1 µF series output capacitor. The original board has no reconstruction
or coupling capacitor and no audio amplifier. The stock 0 Ω R3 arrangement
is not the filter above. Do not connect a bare speaker or headphones directly.
The 1 µF capacitor goes **in series toward the amplifier**, not from F46 to GND.

Use short audio wires and keep their return away from VGA signal returns.
Unfiltered switching can interfere with VGA even at low nonzero volume.
Sound starts muted; raise it from the web slider or configured gamepad +/−.

## On-board buses (reference only)

ESP32 GPIO10/11/12/13 are FPGA SPI CS/MOSI/SCLK/MISO, respectively; FPGA
signals F64/F66/F67/F65. Passive serial configuration uses ESP GPIO4 DCLK,
5 DATA0, 6 nCONFIG, 7 nSTATUS, 8 CONF_DONE, 16 core power and 18 oscillator
enable. Firmware loads both images from ESP flash as required; no JTAG
programmer or Quartus installation is needed for normal use.
