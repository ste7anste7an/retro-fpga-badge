#!/usr/bin/env bash
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ ${1:-} == --initial ]]; then
 shift
 python3 -m esptool --chip esp32s3 --port "${1:-/dev/ttyACM0}" --baud 460800 write-flash --flash-mode dio --flash-size 8MB --flash-freq 80m \
  0x0 "$repo/site/firmware/bootloader.bin" 0x8000 "$repo/site/firmware/partitions.bin" \
  0x10000 "$repo/site/firmware/app.bin" 0x210000 "$repo/site/firmware/storage.bin"
else
 python3 -m esptool --chip esp32s3 --port "${1:-/dev/ttyACM0}" --baud 460800 write-flash --flash-mode dio --flash-size 8MB --flash-freq 80m \
  0x10000 "$repo/site/firmware/app.bin"
fi
