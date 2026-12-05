#!/usr/bin/env bash
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
python - "$repo" <<'PY'
import sys
from pathlib import Path
r=Path(sys.argv[1]);bits=(r/'bitstreams/gameboy.bin').read_bytes();app=(r/'ESP/build/gameboy_firmware.bin').read_bytes()
assert len(bits)>200000 and bits in app,'Rebuild the combined firmware with the final FPGA image'
assert (r/'roms/demo.gb').read_bytes() in app,'Missing original demo'
PY
python -m esptool --chip esp32s3 --port "${1:-/dev/ttyACM0}" --baud 460800 --before default-reset --after hard-reset write-flash --flash-mode dio --flash-size 8MB --flash-freq 80m 0x10000 "$repo/ESP/build/gameboy_firmware.bin"
