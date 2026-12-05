#!/usr/bin/env bash
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$repo"
build="$repo/combined/ESP/build/trs80-pad-sim"
mkdir -p "$build"
gcc -O2 -I combined/ESP/components/gamepad -c combined/ESP/components/gamepad/pad_map.c -o "$build/pad_map.o"
verilator --cc --exe --build -O3 -Wno-fatal --no-timing --top-module trs80_soc \
 --Mdir "$build" -CFLAGS "-O3 -I$repo/combined/ESP/components/gamepad" -LDFLAGS "$build/pad_map.o" \
 starter/RTL/tv80/*.v starter/RTL/trs80_soc.sv starter/RTL/cassette.sv \
 starter/RTL/ps2_receiver.sv starter/RTL/audio_dac.sv \
 "$repo/combined/tests/trs80_gamepad_sim.cpp" > "$build/build.log" 2>&1
"$build/Vtrs80_soc"
