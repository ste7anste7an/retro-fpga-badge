# Install and update

## Browser installer (recommended)

Open the project's GitHub Pages installer in desktop Chrome or Edge over
**HTTPS**. The project includes that page in `site/`; publishing it is described
in [PUBLISHING](PUBLISHING.md). Downloading/opening HTML as `file://` is not enough.
For local testing: `python3 -m http.server 8000 --directory site`, then open
`http://localhost:8000` (localhost is an allowed secure development context).

1. Use a USB **data** cable. The badge is an ESP32-S3 with 8 MB flash.
2. Close serial monitors and disconnect any other browser Web Serial session.
3. Choose **Update application** for a configured badge. It writes only the
   app partition at `0x10000`; saved Wi-Fi, paired controller, programs and ROMs
   are retained. The installer never issues a full-chip erase.
4. For a blank badge choose **First installation**, and tick the explicit
   storage-initialization acknowledgement. This writes the bootloader,
   partition table, application and an initialized empty filesystem. It
   replaces existing files if used on a configured badge. Existing NVS is
   retained; a blank badge naturally starts with default settings.
5. Hold BOOT, tap RESET and release BOOT if automatic download mode fails.
6. Click **Install**, then select the Espressif USB serial device in the browser.
7. Keep USB connected until transfer verification completes. The badge resets
   into the selected emulator. If it stays in download mode, press RESET.

The installer checks downloaded files against release SHA-256 values before
writing and checks the chip is ESP32-S3. It uses version-pinned Espressif
[esptool-js](https://github.com/espressif/esptool-js), imported from unpkg, so
internet access is needed for the flasher module. No website receives your
serial data, Wi-Fi password or game files.

Join `GameBoy-XXXX` with password **gameboy-2026**, then open
**http://192.168.4.1/**. Use `/launcher` to choose an emulator. A fresh TRS-80
installation shows a setup screen until its system ROM is uploaded through
its own web page. The first public release is intentionally supplied with the
original Game Boy demo and setup monitor rather than commercial ROM images.

## Other browser tool

[Espressif's web flasher](https://espressif.github.io/esptool-js/) also works.
Use the prebuilt files in `site/firmware/` with the addresses below. Leave its
full-chip erase option disabled for an update. A first installation needs all
four images; an update needs only `app.bin`.

| File | Offset | When |
|---|---|---|
| `bootloader.bin` | `0x0` | First installation |
| `partitions.bin` | `0x8000` | First installation |
| `app.bin` | `0x10000` | First installation and update |
| `storage.bin` | `0x210000` | First installation; replaces saved files |

Flash settings: **DIO**, **80 MHz**, **8 MB**, 460800 baud (115200 if needed).
The FPGA bitstreams are already inside `app.bin`.

## Command-line upload

Install Python 3 and esptool (`python3 -m pip install 'esptool>=5,<6'`).
From the repository root, using the prebuilt release files:

```bash
./scripts/flash.sh /dev/ttyACM0              # app update; preserves files
./scripts/flash.sh --initial /dev/ttyACM0    # first install; initializes storage
```

On Windows, run the matching `python -m esptool` command from that script in
PowerShell, replacing `/dev/ttyACM0` by e.g. `COM5`; Bash is only a convenience.
Do not use a normal ESP-IDF app flash alone to initialize a blank filesystem.

## Troubleshooting

- **Port busy:** another terminal or Chrome tab owns USB. Disconnect its Web
  Serial session or close it. Keeping the Wi-Fi emulator page open is fine.
- **No port:** check data cable, OS USB serial driver and permissions; try BOOT/RESET.
- **Wi-Fi page unavailable after flash:** reconnect to the badge AP or find the
  station IP in your router. Check serial logs if required, releasing the port afterward.
- **Storage error:** an empty/new badge needs `storage.bin` once. An app update
  deliberately does not format storage. Back up files before reinitializing.
- **TFT blank but VGA/web works:** check supply, CS/DC/RESET and SPI pins, then
  backlight wiring/polarity. GPIO backlight control starts disabled.
- **TRS-80 setup screen instead of BASIC:** upload the combined 12 KiB system ROM.
