#!/usr/bin/env bash
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
if [[ ${1:-} == --fpga ]]; then
 "$repo/starter/scripts/generate_bitstream.sh" --name trs80-volume
 "$repo/gameboy/scripts/generate_bitstream.sh"
elif (( $# )); then
 echo 'Usage: build.sh [--fpga]' >&2; exit 2
fi
for image in starter/bitstreams/trs80-volume.bin gameboy/bitstreams/gameboy.bin; do
 test -s "$repo/$image" || { echo "Missing $image; build with --fpga first" >&2; exit 1; }
done
idf.py -C "$repo/combined/ESP" -B "$repo/combined/ESP/build" build
