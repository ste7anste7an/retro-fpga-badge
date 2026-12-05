#!/usr/bin/env bash
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ ${1:-} == --fpga || ! -s "$repo/bitstreams/gameboy.bin" ]]; then "$repo/scripts/generate_bitstream.sh"; fi
idf.py -C "$repo/ESP" -B "$repo/ESP/build" -DGB_FPGA_IMAGE="$repo/bitstreams/gameboy.bin" build
