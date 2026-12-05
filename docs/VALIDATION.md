# Validation of publication package

Prepared 5 December 2026 for ESP32-S3 / AGM AG10KL144H.

- Clean ESP-IDF v6.0.1 build from this directory, using only the source and
  included FPGA/demo/setup images. No dependency on the parent development tree.
- Prebuilt public application fits the unchanged 2 MiB app partition. Its
  system ROM is the generated original setup monitor, not Level II BASIC.
- The commercial Model I system ROM used during development is absent from the
  public application; commercial games and personal flash/NVS dumps are excluded.
- Unit tests cover HID button/hat/axis/keyboard decoding, independent emulator
  mappings, Start/Select vs volume, legacy mapping migration, repeat/clamp,
  reconnect matching (exact address, name-only, prefix-only and ambiguity),
  and backlight GPIO/brightness/polarity policy.
- Real TV80/TRS-80 RTL simulation executes the generated setup ROM and verifies
  every displayed setup character in video RAM.
- Image validation checks SHA-256, installation offsets/bounds, included FPGA
  images, setup/demo ROMs and the app-only update manifest.
- Isolated Chrome checks the TRS-80 client including wrong-size ROM rejection
  and exact 12 KiB raw upload. Other checks cover the existing cassette,
  keyboard, debugger, display and settings controls.
- The browser installer is tested with a mocked serial loader: application-only
  update, explicit storage initialization, four first-install offsets,
  no full-chip erase, checksum/wrong-chip rejection, progress and port release.

The preceding development firmware was tested on the physical badge with both
FPGA cores, TFT, VGA, configurable gamepad, volume registers and automatic Q36
reconnect. The supplied FPGA images are those tested images. This public build
adds the setup-ROM/file loader and browser installer; those additions have not
been physically flashed in this publication task. The current running badge
was left as configured. GitHub-hosted CI/Pages workflows have been prepared,
but cannot be considered deployed until run in the destination repository.
