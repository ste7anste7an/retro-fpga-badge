# Retro FPGA Badge — TRS-80 and Game Boy

A combined ESP32-S3 / AGM AG10KL144H firmware for the **TU Delft CTF 2026 badge**.
Select a TRS-80 Model I or Game Boy from a Wi-Fi web page. The ESP32 loads the
selected FPGA bitstream over passive serial at boot; both images are embedded
in one application, so changing emulators does not require reflashing.

- Browser, 320×240 ILI9341 TFT, and green VGA display outputs.
- Direct BLE gamepad, browser keyboard and PS/2 keyboard input.
- TRS-80: Z80, 32 KiB RAM, optional user-supplied Level II BASIC ROM, cassette
  files, instant CMD/SYSTEM loading, web debugger and Z80 disassembler.
- Game Boy: ROM-only 16/32 KiB `.gb` cartridges, original built-in demo and
  four-channel mono sound. MBC, cartridge RAM and CGB-only games are unsupported.
- Shared Wi-Fi, boot choice, TFT wiring, adjustable backlight and configurable
  gamepad mappings. FPGA audio volume starts muted.

## Install without a compiler

Use the [browser installer](site/index.html) after hosting `site/` on GitHub
Pages. On GitHub the HTML link displays source; follow [publishing instructions](docs/PUBLISHING.md)
to get a working HTTPS installer URL. Chrome or Edge on a desktop computer is
recommended. Prebuilt firmware is in [site/firmware](site/firmware/).

1. Wire the optional display/input/audio peripherals using [WIRING](docs/WIRING.md).
2. Open the hosted installer and connect the badge over a data-capable USB cable.
3. For a new badge, choose **First installation** and acknowledge storage
   initialization. For an existing installation, use **Update application**.
4. If needed, hold BOOT, tap RESET and release BOOT to enter download mode.
5. Click Install, choose the ESP32 USB serial device, and wait for verification.
6. Join the badge's `GameBoy-XXXX` Wi-Fi with password **gameboy-2026**, then
   open **http://192.168.4.1/**. Configure your own Wi-Fi through the settings.

The initial Game Boy demo is original and included. For TRS-80 BASIC, select
TRS-80 at `/launcher`, upload a **12,288-byte Model I Level II ROM** using its
System ROM panel, then restart. Without it, an original setup screen is shown.
[ROM preparation](docs/USAGE.md#trs-80-system-rom) explains how to combine ROM A/B.

## Documentation

- [Wiring: TFT, VGA, Olimex adapter, PS/2 and audio](docs/WIRING.md)
- [Browser and command-line installation](docs/INSTALLING.md)
- [Using Wi-Fi, emulators, ROMs, tapes and gamepad](docs/USAGE.md)
- [Build firmware and FPGA images](docs/BUILDING.md)
- [Publish on GitHub and enable browser installation](docs/PUBLISHING.md)
- [Source provenance and component licenses](THIRD_PARTY_NOTICES.md)

## Source layout

| Directory | Contents |
|---|---|
| `combined/ESP` | Main combined ESP-IDF application and launcher/gamepad components |
| `starter/RTL`, `starter/FPGA` | TRS-80 HDL, constraints and Quartus/Supra project |
| `gameboy/RTL`, `gameboy/FPGA` | Game Boy HDL and FPGA project |
| `starter/ESP/main/trs80`, `gameboy/ESP/main` | Emulator services and web interfaces |
| `shared` | Shared backlight control and web settings |
| `scripts` | Build, packaging, flashing and ROM preparation |
| `site` | GitHub Pages installer, manual and prebuilt ESP32 firmware |
| `*/bitstreams` | Prebuilt FPGA images and build provenance |

See `docs/VALIDATION.md` for the checks performed on this publication package.
