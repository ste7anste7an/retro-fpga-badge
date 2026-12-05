# Operation

## Wi-Fi and emulator selection

A new badge boots Game Boy in AP mode: SSID `GameBoy-XXXX`, password
`gameboy-2026`, URL `http://192.168.4.1/`. `XXXX` is derived from the badge MAC.
If TRS-80 was initialized first, its default AP is `TRS80-XXXX` / `trs80-2026`.
The combined application shares saved network settings across both modes.

In web settings choose station mode, enter your existing 2.4 GHz Wi-Fi SSID
and password, save and restart. Find its DHCP address in your router or USB
logs. Hostnames are `gameboy-XXXX` / `trs80-XXXX`. If station connection fails,
a recovery AP becomes available after roughly 30 seconds; open 192.168.4.1.
The firmware has no Improv Wi-Fi provisioning, so configure it using this page.

At `/launcher`, select **Game Boy** or **TRS-80 Model I**, and Save/restart.
Boot choice survives power-off. A switch restarts the FPGA and loses current
RAM/game state; stored files remain. The TFT, VGA and web display can be used
together. Browser and TFT frame rates are lower than native VGA.

## Game Boy

Use the built-in original demo, or upload `.gb` ROMs through the game library.
Supported: **16,384 or 32,768 bytes**, cartridge type 0 (ROM-only), ROM size
code 0, RAM size code 0, valid header checksum, and DMG-compatible. CGB-only
files, MBC/battery RAM, 64 KiB and larger images are unsupported.

Browser: click the canvas, then arrows, **Z=A**, **X=B**, **Enter=Start**,
**Shift=Select**. On the tested Q36, right shoulder = Start and left shoulder
= Select. Physical numbering may vary: use Learn in `/gamepad` as needed.
The TFT scales 160×144 to 266×240 with side borders; VGA shows green shades.

## TRS-80 system ROM

The public binary boots an original setup monitor until a user ROM is supplied.
Switch to TRS-80, find **TRS-80 system ROM** in the web page, choose a combined
**12,288-byte Model I Level II** ROM and click Upload/restart. It is stored as
`model1-level2.rom` in the shared filesystem and reused across reboots/updates.

If you have the split ROMs (8192-byte A and 4096/8192-byte B), combine locally:

```bash
python3 scripts/prepare_trs80_rom.py rom_a.bin rom_b.bin -o model1-level2.rom
```

The first 4096 bytes of B are used; any padding is discarded. Reference images
and layout are documented by [RetroStack](https://github.com/RetroStack/TRS-80-Model-I-System-ROMs),
pinned revision `3f31faebde2214214acb74f87f06b836df3914d2`, Level II 1.3 unpatched.
System ROM rights remain with their original owners. The setup monitor is not BASIC.

After BASIC starts, press Enter at `MEMORY SIZE?`. Browser typing, UART console,
PS/2 and configurable gamepad keyboard actions are available. Keyboard UART:
ESP GPIO43 TX / GPIO44 RX, 115200 baud, 8N1, common ground and 3.3 V logic.
Those ESP32 GPIOs are separate from FPGA F43/F44 PS/2 signals.

## Programs, cassette and debugger

Upload `.cas` or `.cmd` files in the TRS-80 page. **Instant load** is faster than
cassette playback for supported SYSTEM CAS or CMD machine-code programs within
32 KiB RAM. BASIC tapes use **Play** then `CLOAD`; BASIC program saving uses
Record/`CSAVE`. Stop recording to finish writing its flash file. Download files
from the library to keep copies. Bundled `starter/examples/audio-test.cmd` is
an original test tone program. No commercial games are included.

The web debugger offers pause/resume, single stepping, registers, RAM reads,
breakpoints and Z80 disassembly using SPI to the FPGA. Disable debugger polling
when playing if not needed. Malformed semigraphics in games may reflect the
original compact font/compatibility limits rather than display speed.

## BLE gamepad

Open `/gamepad`. Set the Q36 side switch to **D**, game mode (red LED),
disconnect it from other hosts, press Pair, Scan and Connect once. Afterward
the badge remembers it in flash and automatically reconnects after reboot.
It prefers the exact saved address; one match on the saved Q36 name **or**
first five address bytes handles address changes. Multiple fallback matches
require selection. Wake it with Home; use Pair if not advertising. Allow about
10–30 seconds. Disconnect disables reconnect for that session; Forget removes
the saved peer but keeps mappings. Media-mode commands are flagged in the page.

Use **Learn** for a physical control, then choose actions independently for
Game Boy and TRS-80. Up to two simultaneous actions are supported. Save then
release all controls. The 14 rows include Start/Select separately from volume.
Q36 +/− are HID buttons 12/11 on the tested unit. Defaults: Game Boy directions,
A/B, Start/Select; TRS-80 arrows, A=Space, B=Enter, button 5=Clear. Labels can
vary; Learn resolves the actual hardware. Existing custom mappings are retained.

## Backlight and audio

At `/backlight` enable a properly wired transistor control input and select
GPIO21, brightness and polarity. Save applies immediately and survives reboot.
It defaults disabled. TFT GPIOs cannot double as backlight controls.

Audio starts muted after ESP/FPGA restart. Use the volume slider or +/− (5%
steps; hold repeats). Filter/amplifier wiring is in [WIRING](WIRING.md). Current
volume is not saved. A Z80-only reset preserves gain; emulator switching mutes.
