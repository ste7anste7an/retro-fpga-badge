# Source provenance

Game Boy CPU, PPU, DMA, timer, serial and APU: VerilogBoy by Wenting Zhang
(zephray), https://github.com/zephray/VerilogBoy , pinned commit
`ba256042fbd3274090df86828d84d09527559113`.
The complete upstream HDL license (Open Hardware Description License 1.0) is
retained in `RTL/core/LICENSE`. Upstream headers are retained. The unused mbc5
module is included as upstream source but is not instantiated.

Local core changes: active-low JOYP row selection and edge interrupts; IE/IF
reset; OAM/HRAM allocation in logic and WRAM/VRAM in M9Ks; original generated
startup in place of file-loaded boot ROM; APU start/reset initialization,
correct first frequency load, right-shift sweep arithmetic, pulse duty clock
enable replacing data-derived clocks, DAC/length disable gating, and complete combinational read
sensitivity. These changes do not claim cycle-perfect DMG behavior.

FPGA SPI bridge, PS/2 receiver, PLL wrapper and ESP board-config loader/logging,
network/settings helpers originate in the TRS-80 work in `../starter`, whose
board firmware came from https://github.com/bbvandermark/TUDCTF2026-firmware-starter .
Their existing notices are retained; this file does not override upstream terms.

cJSON 1.7.19 is retained under the MIT license in its source headers.
The compact font, startup program and interactive demo are original code from
this workspace. No Nintendo startup ROM or commercial game image is included.
External Blargg diagnostic ROMs used during validation were fetched separately
from https://github.com/retrio/gb-test-roms and are not redistributed here.
