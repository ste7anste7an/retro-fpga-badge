#!/usr/bin/env bash
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
python3 "$repo/scripts/make_setup_rom.py"
"$repo/combined/scripts/build.sh" "$@"
python3 "$repo/scripts/package_firmware.py"
