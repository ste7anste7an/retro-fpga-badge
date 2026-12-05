#!/usr/bin/env bash
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo"
mkdir -p build/tests
python3 scripts/generate_font.py --check
rtl=(RTL/tv80/*.v RTL/trs80_soc.sv RTL/cassette.sv RTL/ps2_receiver.sv RTL/audio_dac.sv)
gcc -Wall -Wextra -Werror -std=c11 -I ESP/main/trs80 tests/codec_test.c ESP/main/trs80/codec.c -o build/tests/codec-test
gcc -Wall -Wextra -Werror -std=gnu11 -I tests/host_stubs -I ESP/main/trs80 tests/settings_test.c ESP/main/trs80/settings_schema.c -o build/tests/settings-test
build/tests/settings-test
gcc -Wall -Wextra -Werror -std=gnu11 -I ESP/main/trs80 tests/program_test.c ESP/main/trs80/program.c -o build/tests/program-test
build/tests/program-test
gcc -Wall -Wextra -Werror -std=gnu11 -I ESP/main/trs80 tests/disasm_test.c -o build/tests/disasm-test
build/tests/disasm-test
iverilog -g2012 -s debug_tb -o build/tests/debug-test "${rtl[@]}" tests/debug_tb.sv
vvp build/tests/debug-test
iverilog -g2012 -s audio_dac_tb -o build/tests/audio-dac-test RTL/audio_dac.sv tests/audio_dac_tb.sv
vvp build/tests/audio-dac-test
iverilog -g2012 -s audio_tb -o build/tests/audio-test "${rtl[@]}" tests/audio_tb.sv
vvp build/tests/audio-test
build/tests/codec-test
iverilog -g2012 -DVERILATOR -IRTL -s io_tb -o build/tests/io-test "${rtl[@]}" RTL/top.sv RTL/spi_bridge.sv RTL/video_clock.v RTL/trs80_vga.sv tests/io_tb.sv
vvp build/tests/io-test
iverilog -g2012 -IRTL -s vga_tb -o build/tests/vga-test RTL/trs80_vga.sv tests/vga_tb.sv
vvp build/tests/vga-test
gcc -O2 -c -I ESP/main/trs80 ESP/main/trs80/codec.c -o "$repo/build/tests/codec.o"
gcc -O2 -c -I ESP/main/trs80 ESP/main/trs80/program.c -o "$repo/build/tests/program.o"
verilator --cc --exe --build -O3 -Wno-fatal --no-timing --top-module trs80_soc \
 --Mdir "$repo/build/tests/system" -CFLAGS "-O3 -I$repo/ESP/main/trs80" \
 -LDFLAGS "$repo/build/tests/codec.o $repo/build/tests/program.o" "${rtl[@]}" "$repo/tests/system_sim.cpp" > build/tests/verilator-build.log 2>&1
build/tests/system/Vtrs80_soc --tape
