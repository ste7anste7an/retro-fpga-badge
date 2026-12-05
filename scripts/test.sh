#!/usr/bin/env bash
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo"
mkdir -p build/tests
pad=combined/ESP/components/gamepad
gcc -Wall -Wextra -Werror -I "$pad" combined/tests/gamepad_test.c "$pad/pad_map.c" "$pad/pad_hid.c" -o build/tests/gamepad
build/tests/gamepad
gcc -Wall -Wextra -Werror -I "$pad" combined/tests/gamepad_peer_test.c "$pad/pad_peer.c" -o build/tests/peer
build/tests/peer
gcc -Wall -Wextra -Werror -I shared -I combined/tests/backlight_stubs combined/tests/backlight_test.c shared/backlight_policy.c -o build/tests/backlight
build/tests/backlight
iverilog -g2012 -s setup_rom_tb -o build/tests/setup-rom starter/RTL/tv80/*.v starter/RTL/trs80_soc.sv starter/RTL/cassette.sv starter/RTL/ps2_receiver.sv starter/RTL/audio_dac.sv tests/setup_rom_tb.sv
vvp build/tests/setup-rom
python3 tests/validate_package.py
