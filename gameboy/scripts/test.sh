#!/usr/bin/env bash
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo"
mkdir -p build
gcc -std=gnu11 -Wall -Wextra -Werror -O2 -I ../starter/tests/host_stubs -I ESP/main tests/lcd_test.c ESP/main/lcd_render.c ESP/main/settings_schema.c -o build/lcd-test
build/lcd-test
gcc -std=gnu11 -Wall -Wextra -Werror -O2 -pthread -I tests/frame_stubs -I ESP/main tests/frame_test.c ESP/main/frame.c -o build/frame-test
build/frame-test
python3 scripts/make_roms.py --check
iverilog -g2012 -s spi_video_tb -o build/spi-video-test RTL/gameboy_video.sv RTL/spi_bridge.sv tests/spi_video_tb.sv
vvp build/spi-video-test
iverilog -g2012 -IRTL/core -s sound_tb -o build/sound-test RTL/core/sound*.v RTL/core/clk_div.v RTL/core/edgedet.v tests/sound_tb.sv
vvp build/sound-test
verilator --cc --exe --build -O3 -Wno-fatal --top-module gameboy_soc -IRTL/core \
 --Mdir "$repo/build/sim" -CFLAGS '-O3' RTL/core/*.v RTL/gameboy_soc.sv RTL/gameboy_video.sv "$repo/tests/system_sim.cpp" > build/verilator-build.log 2>&1
build/sim/Vgameboy_soc
