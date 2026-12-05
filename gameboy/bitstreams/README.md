# Game Boy FPGA image

`gameboy.bin` is the tested AG10KL144H ROM-only DMG image with green VGA,
PS/2, host SPI and mono four-channel APU audio. Original startup source and
VerilogBoy-derived core source/license are included in this repository.
Game cartridges are uploaded separately by the ESP32; no commercial cartridge
ROM is inside this FPGA image.

Regenerate with `gameboy/scripts/generate_bitstream.sh` from the repository root.
