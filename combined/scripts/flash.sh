#!/usr/bin/env bash
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
python - "$repo" <<'PY'
import sys
from pathlib import Path
r=Path(sys.argv[1]);app=(r/'combined/ESP/build/badge_emulators.bin').read_bytes()
assert len(app)<=0x200000,'Application does not fit the existing partition'
for name in ['starter/bitstreams/trs80-volume.bin','gameboy/bitstreams/gameboy.bin','starter/roms/setup-monitor.bin','gameboy/roms/demo.gb']:
 image=(r/name).read_bytes();assert image in app,'Missing or stale embedded asset: '+name
assert (r/'combined/ESP/partitions.csv').read_bytes()==(r/'gameboy/ESP/partitions.csv').read_bytes(),'Partition layout changed'
print('Both FPGA images, original setup monitor and Game Boy demo verified in combined application')
PY
python -m esptool --chip esp32s3 --port "${1:-/dev/ttyACM0}" --baud 460800 \
 --before default-reset --after hard-reset write-flash --flash-mode dio --flash-size 8MB --flash-freq 80m \
 0x10000 "$repo/combined/ESP/build/badge_emulators.bin"
